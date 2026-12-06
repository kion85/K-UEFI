#!/usr/bin/env python3
"""Rebuild the Arch-based AuroraOS root disk and initramfs on x86-64 Linux.

No chroot, mounting, Docker, WSL, or host root account is required. Official
Arch bootstrap and signed pacman packages are used. mke2fs populates an
unmounted sparse ext4 image. Python 3.12+, zstandard, GnuPG, Bash, GCC and
e2fsprogs are required on the build host.
"""

import argparse
import gzip
import hashlib
import os
from pathlib import Path
import shutil
import stat
import subprocess
import tarfile
import urllib.request

ARCH_RELEASE = "2026.11.01"
ARCHIVE_NAME = f"archlinux-bootstrap-{ARCH_RELEASE}-x86_64.tar.zst"
ARCHIVE_SHA256 = "655bc99849b80859173fa39338a6c910185e952173f6a1a61526cfa34ab8339c"
BOOTSTRAP_URLS = [
    f"https://mirror.rackspace.com/archlinux/iso/{ARCH_RELEASE}/{ARCHIVE_NAME}",
    f"https://geo.mirror.pkgbuild.com/iso/{ARCH_RELEASE}/{ARCHIVE_NAME}",
]
REPOSITORIES = (
    "Server = https://fastly.mirror.pkgbuild.com/$repo/os/$arch\n"
    "Server = https://mirror.rackspace.com/archlinux/$repo/os/$arch\n"
    "Server = https://geo.mirror.pkgbuild.com/$repo/os/$arch\n"
)
PACKAGES = [
    "filesystem", "bash", "coreutils", "file", "findutils", "gawk",
    "grep", "sed", "gzip", "tar", "xz", "zstd", "util-linux",
    "procps-ng", "psmisc", "iproute2", "iputils", "pciutils", "usbutils",
    "shadow", "openssl", "ca-certificates", "curl", "git", "python",
    "python-pip", "gcc", "binutils", "make", "nasm", "rust", "gdb",
    "nano", "less", "tree", "which", "openssh", "traceroute", "dnsutils",
    "wget", "busybox", "htop", "net-tools", "diffutils", "patch",
]
EXECUTABLES = [
    "sbin/init", "usr/bin/arsh", "usr/bin/aurorafetch", "usr/bin/pngview",
    "usr/share/udhcpc/default.script",
    "AR/usr/lib/aurora/arsh.py", "AR/usr/lib/aurora/aurorafetch.py",
    "AR/usr/lib/aurora/pngview.py", "AR/usr/lib/aurora/runner.py",
    "AR/usr/lib/aurora/desktop.py",
]


def run(arguments, **kwargs):
    print("+", " ".join(str(argument) for argument in arguments), flush=True)
    return subprocess.run([str(argument) for argument in arguments], check=True, **kwargs)


def tool(name):
    path = shutil.which(name)
    if path:
        return path
    for directory in ("/sbin", "/usr/sbin"):
        candidate = Path(directory) / name
        if candidate.exists():
            return str(candidate)
    raise SystemExit(f"ERROR: required build tool was not found: {name}")


def arch(rootfs, program):
    """Run an Arch binary with its own loader and libraries, without chroot."""
    return [
        rootfs / "usr/lib/ld-linux-x86-64.so.2",
        "--library-path", rootfs / "usr/lib",
        rootfs / program,
    ]


def copy_overlay(source, destination):
    for item in sorted(source.rglob("*")):
        relative = item.relative_to(source)
        target = destination / relative
        if item.is_dir():
            target.mkdir(parents=True, exist_ok=True)
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        if target.exists() or target.is_symlink():
            target.unlink()
        if item.is_symlink():
            target.symlink_to(os.readlink(item))
        else:
            shutil.copy2(item, target)


def download_bootstrap(work):
    archive = work / ARCHIVE_NAME
    if archive.exists() and archive.stat().st_size > 0:
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        if digest == ARCHIVE_SHA256:
            return archive
        archive.unlink()
    for url in BOOTSTRAP_URLS:
        for attempt in range(3):
            try:
                offset = archive.stat().st_size if archive.exists() else 0
                request = urllib.request.Request(url, headers={"Range": f"bytes={offset}-"} if offset else {})
                print(f"Downloading {url} (attempt {attempt + 1}, offset {offset})", flush=True)
                with urllib.request.urlopen(request, timeout=60) as response:
                    mode = "ab" if offset and response.status == 206 else "wb"
                    with archive.open(mode) as output:
                        shutil.copyfileobj(response, output, length=1024 * 1024)
                digest = hashlib.sha256()
                with archive.open("rb") as source:
                    for block in iter(lambda: source.read(8 * 1024 * 1024), b""):
                        digest.update(block)
                if digest.hexdigest() != ARCHIVE_SHA256:
                    raise RuntimeError("SHA-256 mismatch for the official Arch bootstrap")
                return archive
            except Exception as error:
                print(f"Download attempt failed: {error}", flush=True)
    raise SystemExit("ERROR: could not download and verify the official Arch bootstrap")


def extract_bootstrap(archive, work, rootfs):
    try:
        import zstandard
    except ImportError as error:
        raise SystemExit("ERROR: install the Python zstandard module") from error
    staging = work / "bootstrap"
    if staging.exists():
        shutil.rmtree(staging)
    staging.mkdir(parents=True)
    with archive.open("rb") as raw, zstandard.ZstdDecompressor().stream_reader(raw) as reader:
        with tarfile.open(fileobj=reader, mode="r|") as bundle:
            bundle.extractall(staging, filter="tar")
    if rootfs.exists():
        shutil.rmtree(rootfs)
    (staging / "root.x86_64").rename(rootfs)
    shutil.rmtree(staging)
    for path in rootfs.rglob("*"):
        if not path.is_symlink():
            path.chmod(path.stat().st_mode | stat.S_IWUSR)


def make_fakeuid(work):
    """Satisfy pacman's build-time euid check; QEMU uses real root normally."""
    library = work / "fakeuid.so"
    source = work / "fakeuid.c"
    source.write_text(
        "#include <sys/types.h>\n"
        "uid_t getuid(void) { return 0; }\n"
        "uid_t geteuid(void) { return 0; }\n"
    )
    run([tool("gcc"), "-shared", "-fPIC", "-O2", "-o", library, source])
    return library


def initialize_keyring(rootfs, work, fakeuid):
    """Use pacman-key itself: local master key, lsigning and revoked keys."""
    wrappers = work / "wrappers"
    wrappers.mkdir(exist_ok=True)
    for name in ("gpg", "gpgconf", "pacman-conf", "vercmp"):
        wrapper = wrappers / name
        wrapper.write_text(
            "#!/bin/sh\n"
            f"exec {rootfs}/usr/lib/ld-linux-x86-64.so.2 "
            f"--library-path {rootfs}/usr/lib {rootfs}/usr/bin/{name} \"$@\"\n"
        )
        wrapper.chmod(0o755)
    environment = os.environ.copy()
    environment.update({
        "LD_PRELOAD": str(fakeuid),
        "PATH": f"{wrappers}:/usr/bin:/bin",
        "MAKEPKG_LIBRARY": str(rootfs / "usr/share/makepkg"),
    })
    keyring = rootfs / "usr/bin/pacman-key"
    common = [
        tool("bash"), keyring,
        "--config", rootfs / "etc/pacman.conf",
        "--gpgdir", rootfs / "etc/pacman.d/gnupg",
        "--populate-from", rootfs / "usr/share/pacman/keyrings",
    ]
    if not (rootfs / "etc/pacman.d/gnupg/trustdb.gpg").exists():
        run([*common, "--init"], env=environment)
    run([*common, "--populate", "archlinux"], env=environment)
    # Do not leave live GnuPG agent sockets in the ext4 source tree.
    subprocess.run([
        str(wrappers / "gpgconf"), "--homedir",
        str(rootfs / "etc/pacman.d/gnupg"), "--kill", "all",
    ], env=environment, check=False)


def prepare_rootfs(project, work, fresh):
    rootfs = work / "rootfs"
    if fresh and rootfs.exists():
        shutil.rmtree(rootfs)
    if not (rootfs / "usr/bin/pacman").exists():
        archive = download_bootstrap(work)
        extract_bootstrap(archive, work, rootfs)
    fakeuid = work / "fakeuid.so"
    if not fakeuid.exists():
        fakeuid = make_fakeuid(work)
    (rootfs / "etc/pacman.d").mkdir(parents=True, exist_ok=True)
    (rootfs / "etc/pacman.d/mirrorlist").write_text(REPOSITORIES)
    config = rootfs / "etc/pacman.conf"
    lines = []
    for line in config.read_text().splitlines():
        stripped = line.strip()
        if stripped.startswith("DownloadUser") or stripped.startswith("#DownloadUser") or stripped.startswith("##DownloadUser"):
            lines.append("#DownloadUser = alpm")
        else:
            lines.append(line)
    text = "\n".join(lines) + "\n"
    config.write_text(text)
    build_config = work / "pacman-build.conf"
    build_config.write_text(text.replace(
        "Include = /etc/pacman.d/mirrorlist",
        f"Include = {rootfs}/etc/pacman.d/mirrorlist",
    ))
    initialize_keyring(rootfs, work, fakeuid)
    hooks = work / "empty-hooks"
    hooks.mkdir(exist_ok=True)
    cache = rootfs / "var/cache/pacman/pkg"
    cache.mkdir(parents=True, exist_ok=True)
    environment = os.environ.copy()
    environment["LD_PRELOAD"] = str(fakeuid)
    run(arch(rootfs, "usr/bin/pacman") + [
        "--root", rootfs, "--config", build_config,
        "--gpgdir", rootfs / "etc/pacman.d/gnupg", "--hookdir", hooks,
        "--cachedir", cache, "--noconfirm", "--needed", "--noscriptlet", "-Syu", *PACKAGES,
    ], env=environment)
    # When bubblewrap is available, run non-service image hooks in an isolated
    # root view. The custom init also refreshes CA trust on every real boot.
    bwrap = shutil.which("bwrap")
    if bwrap:
        isolated = [
            bwrap, "--bind", rootfs, "/", "--dev", "/dev", "--proc", "/proc",
            "--tmpfs", "/run", "--tmpfs", "/tmp", "--unshare-all",
            "--die-with-parent",
        ]
        run([*isolated, "/usr/bin/update-ca-trust", "extract"])
        run([*isolated, "/usr/bin/ldconfig"])
    copy_overlay(project / "AuroraOS/overlay", rootfs)
    prune_rootfs(rootfs)
    for relative in EXECUTABLES:
        (rootfs / relative).chmod(0o755)
    for directory in ("AR/cache/bin", "AR/tmp", "AR/log", "AR/home/root", "tmp", "var/tmp"):
        (rootfs / directory).mkdir(parents=True, exist_ok=True)
    (rootfs / "AR/tmp").chmod(0o1777)
    (rootfs / "tmp").chmod(0o1777)
    (rootfs / "var/tmp").chmod(0o1777)
    return rootfs


def prune_rootfs(rootfs):
    """Remove caches and documentation, preserving the complete toolchains."""
    removed_bytes = 0
    removed_files = 0

    def remove_path(path):
        nonlocal removed_bytes, removed_files
        if path.is_symlink() or path.is_file() or stat.S_ISSOCK(path.stat().st_mode):
            if not path.is_symlink():
                removed_bytes += path.stat().st_size
                removed_files += 1
            path.unlink(missing_ok=True)
        elif path.is_dir():
            for child in path.rglob("*"):
                if child.is_file() and not child.is_symlink():
                    removed_bytes += child.stat().st_size
                    removed_files += 1
            shutil.rmtree(path, ignore_errors=True)

    for relative in (
        "var/cache/pacman/pkg", "usr/share/doc", "usr/share/man",
        "usr/share/info", "usr/share/gtk-doc", "usr/lib/debug",
    ):
        path = rootfs / relative
        if path.exists():
            if relative == "var/cache/pacman/pkg":
                for child in path.iterdir():
                    remove_path(child)
            else:
                remove_path(path)
    for path in sorted(rootfs.rglob("*.pyc")):
        remove_path(path)
    for path in sorted(rootfs.rglob("__pycache__"), reverse=True):
        if path.is_dir() and not any(path.iterdir()):
            path.rmdir()
    for path in sorted(rootfs.rglob("test")):
        if path.is_dir() and "python" in path.as_posix() and "site-packages" not in path.as_posix():
            remove_path(path)
    for name in ("lto1", "lto-dump", "rustdoc"):
        for path in sorted(rootfs.rglob(name)):
            remove_path(path)
    for pattern in ("S.gpg-agent*", "*.kbx~"):
        for path in sorted(rootfs.rglob(pattern)):
            remove_path(path)
    print(
        f"Pruned {removed_files} files ({removed_bytes / (1024 * 1024):.1f} MiB) "
        "from the release rootfs", flush=True,
    )


def rebuild_initramfs(project, work, rootfs):
    source = project / "AuroraOS/initramfs/init"
    payload = project / "esp/EFI/AuroraOS/initramfs.gz"
    if not payload.exists():
        raise SystemExit(f"ERROR: included initramfs is missing: {payload}")
    root = work / "initramfs-root"
    if root.exists():
        shutil.rmtree(root)
    root.mkdir(parents=True)
    run(arch(rootfs, "bin/busybox") + ["cpio", "-idm", "--quiet"],
        cwd=root, input=gzip.decompress(payload.read_bytes()))
    shutil.copy2(source, root / "init")
    (root / "init").chmod(0o755)
    entries = ["."]
    entries.extend("./" + path.relative_to(root).as_posix() for path in sorted(root.rglob("*")))
    packed = run(
        arch(rootfs, "bin/busybox") + ["cpio", "-o", "-H", "newc"],
        cwd=root, input=("\n".join(entries) + "\n").encode(), stdout=subprocess.PIPE,
    ).stdout
    temporary = payload.with_suffix(".gz.tmp")
    temporary.write_bytes(gzip.compress(packed, compresslevel=9, mtime=0))
    temporary.replace(payload)
    print(f"Initramfs: {payload} ({payload.stat().st_size} bytes)")


def build_disk(rootfs, output, size_gib):
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("wb") as image:
        image.truncate(size_gib * 1024 * 1024 * 1024)
    temporarily_readable = []
    for path in rootfs.rglob("*"):
        mode = path.lstat().st_mode
        if stat.S_ISREG(mode) and not os.access(path, os.R_OK):
            temporarily_readable.append((path, mode))
            path.chmod(mode | stat.S_IRUSR)
    try:
        run([tool("mke2fs"), "-F", "-q", "-t", "ext4", "-L", "AURORA",
             "-E", "root_owner=0:0", "-d", rootfs, output])
    finally:
        for path, mode in temporarily_readable:
            path.chmod(mode)
    run([tool("e2fsck"), "-fn", output])
    digest = hashlib.sha256()
    with output.open("rb") as image:
        for block in iter(lambda: image.read(8 * 1024 * 1024), b""):
            digest.update(block)
    print(f"Disk: {output} ({output.stat().st_size} bytes)")
    print(f"SHA-256: {digest.hexdigest()}")


def main():
    project = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work-dir", type=Path, default=project / "AuroraOS/build")
    parser.add_argument("--output", type=Path, default=project / "aurora/AuroraOS.img")
    parser.add_argument("--disk-size-gib", type=int, default=4)
    parser.add_argument("--fresh", action="store_true", help="delete and re-download the Arch rootfs")
    args = parser.parse_args()
    if os.name != "posix":
        raise SystemExit("Build the preinstalled Linux payload on an x86-64 Linux host.")
    if args.disk_size_gib < 3:
        raise SystemExit("Use at least 3 GiB; 4 GiB is recommended for the optional XFCE desktop.")
    work = args.work_dir.resolve()
    work.mkdir(parents=True, exist_ok=True)
    rootfs = prepare_rootfs(project, work, args.fresh)
    rebuild_initramfs(project, work, rootfs)
    build_disk(rootfs, args.output.resolve(), args.disk_size_gib)


if __name__ == "__main__":
    main()
