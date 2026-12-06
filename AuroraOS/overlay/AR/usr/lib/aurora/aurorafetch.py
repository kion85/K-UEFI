#!/usr/bin/python3
"""AuroraOS system information tool. Uses live Linux/QEMU data only."""
import argparse
import json
import os
import platform
import shutil
import socket
import subprocess
import time
from pathlib import Path

THEMES = {
    "aurora": ((0, 229, 255), (171, 71, 255)),
    "mint": ((45, 255, 180), (0, 188, 212)),
    "amber": ((255, 174, 45), (255, 99, 48)),
    "ultraviolet": ((196, 126, 255), (255, 102, 196)),
    "ice": ((100, 190, 255), (180, 230, 255)),
    "mono": ((230, 230, 230), (150, 150, 150)),
}

LOGO = [
    "        _                         ____   _____ ",
    "       / \\   _   _ _ __ ___  _ __ / _ \\ / ____|",
    "      / _ \\ | | | | '__/ _ \\| '__| | | | (___  ",
    "     / ___ \\| |_| | | | (_) | |  | |_| |\\___ \\ ",
    "    /_/   \\_\\__,_|_|  \\___/|_|   \\___/|_____/ ",
    "                                                ",
    "         A U R O R A O S  /  N E O N  D A W N   ",
    "                                                ",
]


def read(path, default=""):
    try:
        return Path(path).read_text(errors="replace").strip()
    except (OSError, ValueError):
        return default


def run(args):
    try:
        return subprocess.run(args, capture_output=True, text=True, timeout=4).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return ""


def size_text(value):
    value = float(value)
    for unit in ("B", "KiB", "MiB", "GiB", "TiB"):
        if value < 1024 or unit == "TiB":
            return f"{value:.1f} {unit}"
        value /= 1024


def settings():
    try:
        return json.loads(read("/AR/etc/aurora.json", "{}"))
    except (json.JSONDecodeError, TypeError):
        return {}


def collect():
    cfg = settings()
    meminfo = {}
    for line in read("/proc/meminfo").splitlines():
        parts = line.replace("kB", "").split()
        if len(parts) >= 2:
            meminfo[parts[0].rstrip(":")] = int(parts[1]) * 1024
    total = meminfo.get("MemTotal", 0)
    available = meminfo.get("MemAvailable", meminfo.get("MemFree", 0))
    cpu = platform.processor()
    cores = os.cpu_count() or 1
    for line in read("/proc/cpuinfo").splitlines():
        if line.startswith("model name"):
            cpu = line.split(":", 1)[1].strip()
            break
    disk = shutil.disk_usage("/")
    addresses = []
    ip_lines = run(["/sbin/ip", "-4", "-o", "addr", "show", "scope", "global"])
    for line in ip_lines.splitlines():
        fields = line.split()
        if "inet" in fields:
            addresses.append(f"{fields[1]} {fields[fields.index('inet') + 1]}")
    try:
        uptime_seconds = float(read("/proc/uptime", "0").split()[0])
    except (ValueError, IndexError):
        uptime_seconds = 0
    hours, remainder = divmod(int(uptime_seconds), 3600)
    minutes, seconds = divmod(remainder, 60)
    versions = {
        "Python": platform.python_version(),
        "Git": run(["/usr/bin/git", "--version"]).replace("git version ", ""),
        "GCC": run(["/usr/bin/gcc", "-dumpfullversion"]),
        "Rust": run(["/usr/bin/rustc", "--version"]).replace("rustc ", ""),
    }
    packages = len(run(["/usr/bin/pacman", "-Q"]).splitlines())
    data = {
        "OS": read("/usr/lib/os-release").split('PRETTY_NAME="', 1)[-1].split('"', 1)[0] if "PRETTY_NAME" in read("/usr/lib/os-release") else "AuroraOS 1.1.0",
        "Kernel": platform.release(),
        "Boot": "UEFI / K-UEFI" if Path("/sys/firmware/efi").exists() else "Linux direct boot",
        "Host": read("/sys/class/dmi/id/product_name", "QEMU"),
        "CPU": cpu or "x86_64 virtual CPU",
        "Cores": str(cores),
        "Memory": f"{size_text(total - available)} / {size_text(total)}",
        "Disk /": f"{size_text(disk.used)} / {size_text(disk.total)} ({disk.free * 100 // disk.total}% free)",
        "Uptime": f"{hours}h {minutes}m {seconds}s",
        "Network": ", ".join(addresses) if addresses else "offline / not configured",
        "Packages": f"{packages} pacman packages",
        "Shell": "Aurora Shell (arsh)",
        "Theme": cfg.get("theme", "aurora"),
        "Workspace": "/AR (persistent ext4)",
    }
    data.update({key: value or "not available" for key, value in versions.items()})
    return data


def main():
    parser = argparse.ArgumentParser(description="Display live AuroraOS system information")
    parser.add_argument("--json", action="store_true", help="emit machine-readable JSON")
    parser.add_argument("--no-color", action="store_true", help="disable ANSI colors")
    parser.add_argument("--theme", choices=sorted(THEMES), help="override the display theme")
    args = parser.parse_args()
    data = collect()
    if args.json:
        print(json.dumps(data, indent=2))
        return
    cfg = settings()
    theme = args.theme or cfg.get("theme", "aurora")
    accent, second = THEMES.get(theme, THEMES["aurora"])
    color = not args.no_color and os.isatty(1) and "NO_COLOR" not in os.environ
    a = f"\033[38;2;{accent[0]};{accent[1]};{accent[2]}m" if color else ""
    b = f"\033[38;2;{second[0]};{second[1]};{second[2]}m" if color else ""
    bold = "\033[1m" if color else ""
    reset = "\033[0m" if color else ""
    items = list(data.items())
    lines = max(len(LOGO), len(items))
    for index in range(lines):
        left = LOGO[index] if index < len(LOGO) else " " * len(LOGO[0])
        if index < len(items):
            key, value = items[index]
            right = f"{a}{key:<10}{reset} {value}"
        else:
            right = ""
        print(f"{b}{left}{reset}  {right}")
    if len(items) < lines:
        return
    print(f"\n{a}root@AuroraOS{reset}:{b}/AR{reset}  {bold}Real Linux. Real tools. Your workspace.{reset}")


if __name__ == "__main__":
    main()
