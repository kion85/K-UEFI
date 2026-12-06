#!/usr/bin/python3
"""Optional XFCE desktop installation and startup for AuroraOS on Arch Linux."""
import os
from pathlib import Path
import shutil
import subprocess

PACMAN = "/usr/bin/pacman"
STARTXFCE = "/usr/bin/startxfce4"
STARTX = "/usr/bin/startx"
XINITRC = Path("/AR/home/root/.xinitrc")
DESKTOP_LOG = Path("/AR/log/desktop.log")

# Explicit components instead of the complete xfce4 group: no display manager,
# greeter, extras, artwork, or automatic boot service is installed.
PACKAGES = [
    "xorg-server", "xorg-xinit", "xorg-xrandr", "xorg-xset",
    "xf86-input-libinput", "mesa", "dbus",
    "xfce4-session", "xfce4-panel", "xfwm4", "xfdesktop",
    "xfce4-settings", "xfconf", "libxfce4ui", "libxfce4util",
    "garcon", "exo", "thunar", "xfce4-terminal", "xfce4-appfinder",
    "ttf-dejavu",
]

XINITRC_TEXT = """#!/bin/sh
export HOME=/AR/home/root
export LANG=C.UTF-8
export LC_ALL=C.UTF-8
export XDG_CONFIG_HOME=/AR/home/root/.config
export XDG_CACHE_HOME=/AR/cache/xdg
export XDG_DATA_HOME=/AR/home/root/.local/share
export XDG_RUNTIME_DIR=/AR/tmp/runtime-root
mkdir -p "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_DATA_HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
exec startxfce4
"""


def installed():
    return Path(STARTXFCE).is_file() and Path(STARTX).is_file()


def configure_session():
    XINITRC.parent.mkdir(parents=True, exist_ok=True)
    XINITRC.write_text(XINITRC_TEXT)
    XINITRC.chmod(0o755)
    DESKTOP_LOG.parent.mkdir(parents=True, exist_ok=True)
    # Arch may ship the literal "uninitialized"; --ensure keeps such a file.
    machine_id = Path("/etc/machine-id")
    try:
        value = machine_id.read_text().strip()
    except OSError:
        value = ""
    if len(value) != 32 or any(character not in "0123456789abcdefABCDEF" for character in value):
        machine_id.unlink(missing_ok=True)
    uuidgen = "/usr/bin/dbus-uuidgen"
    if Path(uuidgen).is_file():
        subprocess.run([uuidgen, "--ensure=/etc/machine-id"], check=False)


def status():
    print("Desktop: XFCE on Xorg (optional, no display manager)")
    print("State:", "installed" if installed() else "not installed")
    print("Repositories: official Arch core/extra via pacman")
    usage = shutil.disk_usage("/")
    print(f"Free disk space: {usage.free / (1024 ** 3):.2f} GiB")
    if installed():
        print("Run: desktop start")
        print("Log out from XFCE to return to Aurora Shell.")
    else:
        print("Run: desktop install")


def install():
    if not Path(PACMAN).is_file():
        print("desktop: pacman is unavailable; an Arch-based AuroraOS disk is required.")
        return 1
    print("This installs a minimal XFCE desktop, Xorg, input drivers and fonts")
    print("from the official Arch core/extra repositories. A full system upgrade")
    print("may be included because Arch does not support partial upgrades.")
    print("No desktop will be started automatically.")
    answer = input("Continue with desktop installation? [y/N] ")
    if answer.strip().lower() != "y":
        print("Desktop installation cancelled.")
        return 1
    # -Syu avoids the unsupported Arch partial-upgrade state.
    result = subprocess.run([PACMAN, "-Syu", "--needed", "--noconfirm", *PACKAGES]).returncode
    if result != 0:
        print("desktop: pacman failed; check networking, DNS, disk space and repository output.")
        return result
    configure_session()
    print("XFCE installation completed. Run: desktop start")
    return 0


def start():
    if not installed():
        print("XFCE is not installed. Run: desktop install")
        return 1
    if not os.environ.get("DISPLAY") and not Path("/dev/tty0").exists():
        print("desktop: a local QEMU graphical console is required.")
        return 1
    configure_session()
    env = os.environ.copy()
    env.update({
        "HOME": "/AR/home/root",
        "LANG": "C.UTF-8",
        "LC_ALL": "C.UTF-8",
        "XDG_CONFIG_HOME": "/AR/home/root/.config",
        "XDG_CACHE_HOME": "/AR/cache/xdg",
        "XDG_DATA_HOME": "/AR/home/root/.local/share",
        "XDG_RUNTIME_DIR": "/AR/tmp/runtime-root",
    })
    Path(env["XDG_RUNTIME_DIR"]).mkdir(parents=True, exist_ok=True)
    Path(env["XDG_RUNTIME_DIR"]).chmod(0o700)
    print("Starting XFCE. Log out from XFCE to return to Aurora Shell.")
    with DESKTOP_LOG.open("w") as log:
        # Aurora has one interactive VT and no display manager. Keep Xorg on that
        # VT instead of asking it to allocate/switch to an unavailable console.
        # Aurora Shell is already root in the disposable QEMU guest. Invoke the
        # real server directly; Xorg.wrap is for multi-user host console policy.
        result = subprocess.run(
            [STARTX, "--", "/usr/lib/Xorg", "vt1", "-keeptty"],
            env=env, stdout=log, stderr=subprocess.STDOUT
        ).returncode
    print(f"XFCE exited with status {result}. Log: {DESKTOP_LOG}")
    return result


def main(arguments):
    action = arguments[0].lower() if arguments else "status"
    if action == "status":
        status()
        return 0
    if action == "install":
        return install()
    if action == "start":
        return start()
    print("desktop install | desktop start | desktop status")
    return 2


if __name__ == "__main__":
    raise SystemExit(main(__import__("sys").argv[1:]))
