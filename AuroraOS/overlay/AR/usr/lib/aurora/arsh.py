#!/usr/bin/python3
"""Aurora Shell: an interactive system shell with native Linux command execution."""
import json
import os
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

import runner

CONFIG = Path("/AR/etc/aurora.json")
HISTORY = Path("/AR/home/root/.arsh_history")
THEMES = {
    "aurora": (36, 35), "mint": (42, 36), "amber": (33, 31),
    "ultraviolet": (35, 95), "ice": (34, 36), "mono": (37, 90),
}
HELP = {
    "System": "aurorafetch status ver about uname arch lscpu free df lsblk lspci lsusb dmesg htop top ps uptime date",
    "Files": "ls dir pwd cd cp mv rm mkdir rmdir touch cat less head tail find grep sed awk chmod chown ln du file stat tree",
    "GNU Coreutils": (
        "basename cat chmod chown cksum comm cp csplit cut date dd df dir dirname du echo env "
        "expand expr false fmt fold head id install join ln ls md5sum mkdir mkfifo mktemp mv "
        "nice nl nohup nproc od paste printenv printf pwd readlink realpath rm rmdir seq "
        "sha1sum sha256sum sha512sum shred shuf sleep sort split stat stty sync tac tail tee "
        "test timeout touch tr true truncate uname unexpand uniq unlink wc whoami yes"
    ),
    "GNU Text": "grep egrep fgrep sed awk gawk cut sort uniq head tail less find xargs diff cmp patch file tree",
    "GNU Process": "mount umount lsblk findmnt blkid fdisk ps top htop free uptime kill renice ionice dmesg",
    "Aurora": "help settings set theme root new edit pngview banner history clear exit shutdown reboot",
    "Desktop": "desktop install | desktop start | desktop status — minimal XFCE on Xorg",
    "Development": "root run root new python3 pip gcc g++ make rustc cargo nasm as ld objdump gdb git nano",
    "Network": "net ip ping wget curl ssh scp gitclone nslookup traceroute ifconfig route",
    "Packages": "pkg pacman search add del info list update upgrade",
    "Examples": "root run hello.py | root new cpp demo | desktop install | pngview /AR/share/wallpapers/AuroraLogo.png",
}


def load_config():
    try:
        return json.loads(CONFIG.read_text())
    except (OSError, ValueError):
        return {}


def save_config(cfg):
    CONFIG.parent.mkdir(parents=True, exist_ok=True)
    temporary = CONFIG.with_suffix(".tmp")
    temporary.write_text(json.dumps(cfg, indent=2, sort_keys=True) + "\n")
    temporary.replace(CONFIG)


def call(args, **kwargs):
    try:
        return subprocess.run([str(arg) for arg in args], **kwargs).returncode
    except FileNotFoundError as error:
        print(f"arsh: command not found: {error.filename}")
        return 127
    except subprocess.SubprocessError as error:
        print(f"arsh: {error}")
        return 1


def show_help(topic=None):
    if topic in (None, "", "all"):
        print("\033[1;36mAurora Shell command reference\033[0m")
        for category, commands in HELP.items():
            print(f"\n\033[1;35m{category}\033[0m\n  {commands}")
        print("\nAny installed Linux command can also be executed directly. Pipes and redirection use /bin/sh.")
        print("root run compiles changed C/C++/Rust/ASM sources and executes Python scripts directly.")
        return
    for category, commands in HELP.items():
        if topic.lower() == category.lower():
            print(commands)
            return
    matches = [word for commands in HELP.values() for word in commands.split() if topic.lower() in word.lower()]
    print("Related commands:", " ".join(matches) if matches else "no match; use help all")


def banner(cfg):
    accent, second = THEMES.get(cfg.get("theme", "aurora"), THEMES["aurora"])
    print(f"\033[1;{accent}m        _                         ____   _____")
    print("       / \\   _   _ _ __ ___  _ __ / _ \\ / ____|")
    print("      / _ \\ | | | | '__/ _ \\| '__| | | | (___")
    print(f"     / ___ \\| |_| | | | (_) | |  | |_| |\\___ \\")
    print(f"    /_/   \\_\\__,_|_|  \\___/|_|   \\___/|_____/\033[0m")
    print(f"\033[1;{second}m          AuroraOS 1.1.0 / Neon Dawn / Arch Linux + UEFI\033[0m")


def default_interface():
    interfaces = sorted(
        path.name for path in Path("/sys/class/net").iterdir()
        if path.name != "lo"
    )
    return interfaces[0] if interfaces else "eth0"


def network(arguments):
    action = arguments[0].lower() if arguments else "show"
    if action in ("show", "status"):
        rc = call(["/sbin/ip", "-brief", "address"])
        call(["/sbin/ip", "route", "show"])
        resolv = Path("/etc/resolv.conf")
        if resolv.exists():
            print("DNS:", resolv.read_text().strip())
        return rc
    if action == "up":
        interface = arguments[1] if len(arguments) > 1 else default_interface()
        call(["/sbin/ip", "link", "set", interface, "up"])
        return call(["/bin/busybox", "udhcpc", "-i", interface, "-q", "-n", "-s", "/usr/share/udhcpc/default.script"])
    if action == "down":
        interface = arguments[1] if len(arguments) > 1 else default_interface()
        return call(["/sbin/ip", "link", "set", interface, "down"])
    if action == "test":
        url = arguments[1] if len(arguments) > 1 else "https://example.org"
        return call(["/usr/bin/curl", "-I", "--max-time", "10", url])
    print("net [show|up IF|down IF|test URL]")
    return 2


def package_manager(arguments):
    if not arguments:
        print("pkg search TEXT | pkg add NAME | pkg del NAME | pkg info NAME | pkg list | pkg update | pkg upgrade")
        return 0
    action = arguments[0].lower()
    pacman = "/usr/bin/pacman"
    if action in ("add", "install"):
        if not arguments[1:]:
            print("pkg add NAME [NAME ...]")
            return 2
        # Arch does not support partial upgrades: refresh and upgrade together.
        return call([pacman, "-Syu", "--needed", *arguments[1:]])
    if action in ("del", "remove"):
        if not arguments[1:]:
            print("pkg del NAME [NAME ...]")
            return 2
        return call([pacman, "-Rs", *arguments[1:]])
    if action == "search":
        return call([pacman, "-Ss", *arguments[1:]])
    if action == "info":
        if len(arguments) != 2:
            print("pkg info NAME")
            return 2
        return call([pacman, "-Qi", arguments[1]])
    if action == "list":
        return call([pacman, "-Q", *arguments[1:]])
    if action == "update":
        return call([pacman, "-Sy"])
    if action == "upgrade":
        return call([pacman, "-Syu"])
    print(f"pkg: unsupported action {action}")
    return 2


def desktop_manager(arguments):
    import desktop
    return desktop.main(arguments)


def update_setting(cfg, key, value):
    boolean_keys = {"motd", "fetch_on_start", "network"}
    integer_keys = {"history_size", "png_width", "rust_opt"}
    if key in boolean_keys:
        if value.lower() not in ("1", "0", "on", "off", "true", "false", "yes", "no"):
            raise ValueError("expected on/off")
        cfg[key] = value.lower() in ("1", "on", "true", "yes")
    elif key in integer_keys:
        number = int(value)
        limits = {"history_size": (10, 100000), "png_width": (10, 400), "rust_opt": (0, 3)}
        low, high = limits[key]
        if not low <= number <= high:
            raise ValueError(f"expected {low}..{high}")
        cfg[key] = number
    elif key == "theme":
        if value not in THEMES:
            raise ValueError("themes: " + ", ".join(THEMES))
        cfg[key] = value
    elif key in {"editor", "pager", "png_width", "c_flags", "cpp_flags", "prompt", "welcome", "git_name", "git_email", "locale"}:
        cfg[key] = value
    else:
        raise KeyError(key)
    save_config(cfg)
    if key == "git_name":
        call(["/usr/bin/git", "config", "--global", "user.name", value])
    if key == "git_email":
        call(["/usr/bin/git", "config", "--global", "user.email", value])
    print(f"{key} = {cfg[key]}")


def execute(line, cfg, history):
    args = shlex.split(line)
    if not args:
        return 0
    command, arguments = args[0].lower(), args[1:]
    if command in ("exit", "logout", "quit"):
        raise EOFError
    if command in ("help", "?"):
        show_help(arguments[0] if arguments else None)
        return 0
    if command == "cd":
        target = arguments[0] if arguments else str(Path.home())
        os.chdir(os.path.expanduser(target))
        return 0
    if command == "pwd":
        print(os.getcwd())
        return 0
    if command == "clear":
        print("\033[2J\033[H", end="")
        return 0
    if command == "banner":
        banner(cfg)
        return 0
    if command in ("aurorafetch", "fetch", "sysinfo"):
        return call(["/usr/bin/aurorafetch", *arguments])
    if command in ("about", "ver", "status"):
        print("AuroraOS 1.1.0 Neon Dawn | Arch Linux |", os.uname().release, "| Aurora Shell 1.1 | /AR")
        return 0
    if command == "settings":
        print(json.dumps(cfg, indent=2, sort_keys=True))
        return 0
    if command == "set":
        if len(arguments) < 2:
            print("set KEY VALUE; use settings to list keys")
            return 2
        update_setting(cfg, arguments[0], " ".join(arguments[1:]))
        return 0
    if command == "theme":
        if not arguments:
            print("Themes:", ", ".join(THEMES))
            return 0
        update_setting(cfg, "theme", arguments[0])
        return 0
    if command == "root":
        return runner.main(arguments, cfg)
    if command == "run":
        return runner.main(["run", *arguments], cfg)
    if command == "new":
        return runner.main(["new", *arguments], cfg)
    if command == "edit":
        return call([cfg.get("editor", "/usr/bin/nano"), *arguments])
    if command == "history":
        for index, item in enumerate(history, 1):
            print(f"{index:4}  {item}")
        return 0
    if command == "net":
        return network(arguments)
    if command == "pkg":
        return package_manager(arguments)
    if command == "desktop":
        return desktop_manager(arguments)
    if command == "gitclone":
        if not arguments:
            print("gitclone URL [DIRECTORY]")
            return 2
        return call(["/usr/bin/git", "clone", *arguments])
    if command in ("shutdown", "poweroff", "reboot"):
        answer = input(f"Really {command}? [y/N] ")
        if answer.lower() != "y":
            return 1
        # BusyBox -f bypasses init; flush and close ext4 cleanly before QEMU exits.
        call(["/bin/busybox", "sync"])
        call(["/bin/busybox", "mount", "-o", "remount,ro", "/"])
        return call(["/bin/busybox", "poweroff" if command != "reboot" else "reboot", "-f"])
    if command == "pngview":
        return call(["/usr/bin/pngview", *arguments])
    if any(character in line for character in ("|", ">", "<", "&&", "||", ";", "`")):
        return subprocess.run(line, shell=True, executable="/bin/sh").returncode
    return call(args)


def main():
    cfg = load_config()
    os.environ["HOME"] = "/AR/home/root"
    os.environ["GIT_CONFIG_GLOBAL"] = "/AR/home/root/.gitconfig"
    os.environ["LC_ALL"] = cfg.get("locale", "C.UTF-8")
    os.environ["LANG"] = cfg.get("locale", "C.UTF-8")
    os.chdir("/AR")
    history = []
    try:
        import readline
        readline.set_history_length(int(cfg.get("history_size", 1000)))
        try:
            readline.read_history_file(HISTORY)
            history = [readline.get_history_item(i) for i in range(1, readline.get_current_history_length() + 1)]
        except OSError:
            pass
    except ImportError:
        readline = None
    banner(cfg)
    if cfg.get("motd", True):
        print(cfg.get("welcome", "Welcome to AuroraOS. Type help for commands."))
    if cfg.get("fetch_on_start", True):
        call(["/usr/bin/aurorafetch"])
    while True:
        try:
            accent, second = THEMES.get(cfg.get("theme", "aurora"), THEMES["aurora"])
            cwd = os.getcwd().replace("/AR/home/root", "~", 1)
            if cfg.get("prompt", "full") == "short":
                prompt = f"\033[1;{accent}m{cwd} #\033[0m "
            else:
                prompt = f"\033[1;{accent}mroot@AuroraOS\033[0m:\033[1;{second}m{cwd}\033[0m# "
            line = input(prompt).strip()
            if not line:
                continue
            if not history or history[-1] != line:
                history.append(line)
            code = execute(line, cfg, history)
            if code:
                print(f"\033[90m[exit {code}]\033[0m")
        except KeyboardInterrupt:
            print("^C")
        except EOFError:
            print("\nLeaving Aurora Shell.")
            break
        except (OSError, ValueError, KeyError) as error:
            print(f"arsh: {error}")
    if readline:
        try:
            readline.write_history_file(HISTORY)
        except OSError:
            pass
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
