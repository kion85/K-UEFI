AuroraOS 1.1.0 - Neon Dawn / Arch Linux
=======================================

Aurora Shell commands: help, help all, settings, set KEY VALUE, theme NAME.
System information: aurorafetch (or aurorafetch --json).
GNU commands: help "GNU Coreutils", help "GNU Text", help "GNU Process".
Network: net, net up [INTERFACE], net test https://example.org.
Packages: pkg search NAME, pkg add NAME, pkg list, pkg upgrade (pacman).
Desktop: desktop status, desktop install, desktop start.
Git: git ... or gitclone URL [DIRECTORY].
PNG: pngview /AR/share/wallpapers/AuroraLogo.png

The optional desktop is a minimal XFCE session on Xorg. desktop install asks
for confirmation and downloads signed packages from official Arch core/extra
repositories. It does not install a display manager or start automatically.
Log out from XFCE to return to Aurora Shell. The X session log is in
/AR/log/desktop.log.

Applications
------------
root list
root run hello.py one two
root run hello.c
root run hello.cpp
root run hello.rs
root run hello.asm
root new py myprogram
root edit /AR/apps/myprogram.py
root run myprogram.py
root clean

C, C++, Rust and NASM sources are compiled on demand into /AR/cache/bin.
Changed sources are rebuilt automatically. Python programs are interpreted.
All normal Linux commands are available through the shell; pipes and redirects
are handled by /bin/sh. The persistent workspace and configuration live in /AR.

Settings are stored in /AR/etc/aurora.json. Use settings to inspect them.
Examples: set theme mint, set png_width 80, set fetch_on_start off,
set network off, set prompt short, set git_name "Your Name".

Shutdown and reboot ask for confirmation. The disk is virtual; do not replace
it with a host physical device. The included QEMU configuration uses user
networking and a VirtIO root disk.
