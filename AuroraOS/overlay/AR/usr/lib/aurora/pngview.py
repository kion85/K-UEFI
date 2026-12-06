#!/usr/bin/python3
"""Dependency-free PNG decoder and ANSI true-color viewer for AuroraOS."""
import argparse
import json
import os
import struct
import sys
import zlib
from pathlib import Path

CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    return a if pa <= pb and pa <= pc else (b if pb <= pc else c)


def decode_png(path):
    raw = Path(path).read_bytes()
    if raw[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG file")
    pos = 8
    header = None
    compressed = bytearray()
    palette = None
    transparency = b""
    while pos + 12 <= len(raw):
        length = struct.unpack_from(">I", raw, pos)[0]
        kind = raw[pos + 4:pos + 8]
        data = raw[pos + 8:pos + 8 + length]
        crc = struct.unpack_from(">I", raw, pos + 8 + length)[0]
        if zlib.crc32(kind + data) & 0xFFFFFFFF != crc:
            raise ValueError(f"CRC mismatch in {kind.decode(errors='replace')} chunk")
        pos += length + 12
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", data)
        elif kind == b"PLTE":
            palette = data
        elif kind == b"tRNS":
            transparency = data
        elif kind == b"IDAT":
            compressed.extend(data)
        elif kind == b"IEND":
            break
    if header is None:
        raise ValueError("PNG has no IHDR chunk")
    width, height, depth, color, compression, filtering, interlace = header
    if color not in CHANNELS or depth not in (8, 16):
        raise ValueError("supported formats: 8/16-bit gray, RGB, RGBA, gray-alpha and 8-bit palette")
    if color == 3 and depth != 8:
        raise ValueError("palette PNG must use 8-bit indices")
    if compression != 0 or filtering != 0 or interlace != 0:
        raise ValueError("interlaced or nonstandard PNG compression is not supported")
    channels = CHANNELS[color]
    sample = depth // 8
    bpp = channels * sample
    stride = width * bpp
    decoded = zlib.decompress(bytes(compressed))
    expected = height * (stride + 1)
    if len(decoded) != expected:
        raise ValueError(f"unexpected decompressed size: {len(decoded)} instead of {expected}")
    previous = bytearray(stride)
    rows = []
    offset = 0
    for _ in range(height):
        mode = decoded[offset]
        offset += 1
        source = decoded[offset:offset + stride]
        offset += stride
        row = bytearray(stride)
        for x, value in enumerate(source):
            left = row[x - bpp] if x >= bpp else 0
            up = previous[x]
            upper_left = previous[x - bpp] if x >= bpp else 0
            if mode == 0:
                result = value
            elif mode == 1:
                result = value + left
            elif mode == 2:
                result = value + up
            elif mode == 3:
                result = value + ((left + up) // 2)
            elif mode == 4:
                result = value + paeth(left, up, upper_left)
            else:
                raise ValueError(f"invalid PNG row filter {mode}")
            row[x] = result & 255
        pixels = []
        for x in range(width):
            samples = []
            for channel in range(channels):
                index = x * bpp + channel * sample
                samples.append(row[index])
            if color == 0:
                r = g = b = samples[0]
                alpha = 255
            elif color == 2:
                r, g, b = samples
                alpha = 255
            elif color == 3:
                index = samples[0]
                if palette is None or index * 3 + 2 >= len(palette):
                    raise ValueError("invalid PNG palette")
                r, g, b = palette[index * 3:index * 3 + 3]
                alpha = transparency[index] if index < len(transparency) else 255
            elif color == 4:
                r = g = b = samples[0]
                alpha = samples[1]
            else:
                r, g, b, alpha = samples
            pixels.append((r, g, b, alpha))
        rows.append(pixels)
        previous = row
    return width, height, rows


def composite(pixel, background=(10, 14, 26)):
    r, g, b, alpha = pixel
    if alpha == 255:
        return r, g, b
    return tuple((channel * alpha + base * (255 - alpha)) // 255 for channel, base in zip((r, g, b), background))


def scaled(rows, width, height, target_width):
    target_width = max(1, min(target_width, width * 4))
    target_height = max(2, round(height * target_width / width))
    if target_height % 2:
        target_height += 1
    output = []
    for y in range(target_height):
        source_y = min(height - 1, y * height // target_height)
        output.append([composite(rows[source_y][min(width - 1, x * width // target_width)]) for x in range(target_width)])
    return output


def write_ppm(path, width, height, rows):
    with open(path, "wb") as output:
        output.write(f"P6\n{width} {height}\n255\n".encode())
        for row in rows:
            for pixel in row:
                output.write(bytes(composite(pixel, (255, 255, 255))))


def main():
    cfg = {}
    try:
        cfg = json.loads(Path("/AR/etc/aurora.json").read_text())
    except (OSError, ValueError):
        pass
    parser = argparse.ArgumentParser(description="Decode and display PNG images in the AuroraOS console")
    parser.add_argument("file", help="input PNG file")
    parser.add_argument("--width", type=int, default=int(cfg.get("png_width", 100)), help="terminal width in cells")
    parser.add_argument("--output", help="also export the decoded original image as binary PPM")
    args = parser.parse_args()
    width, height, rows = decode_png(args.file)
    if args.output:
        write_ppm(args.output, width, height, rows)
    try:
        terminal = os.get_terminal_size().columns if sys.stdout.isatty() else args.width
    except OSError:
        terminal = args.width
    if terminal <= 0:
        terminal = args.width
    target = max(1, min(args.width, terminal))
    image = scaled(rows, width, height, target)
    print(f"PNG {width}x{height} -> {target}x{len(image)} terminal pixels: {args.file}")
    for y in range(0, len(image), 2):
        line = []
        for x in range(target):
            top = image[y][x]
            bottom = image[y + 1][x]
            line.append(f"\033[38;2;{top[0]};{top[1]};{top[2]}m\033[48;2;{bottom[0]};{bottom[1]};{bottom[2]}m▀")
        line.append("\033[0m")
        print("".join(line))
    print("\033[0m")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, zlib.error) as error:
        print(f"pngview: {error}", file=sys.stderr)
        raise SystemExit(1)
