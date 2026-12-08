# K-UEFI 1.1.0 — Aurora

K-UEFI is a native X64 UEFI firmware workbench for QEMU/OVMF. It combines a BIOS-style TUI, an 11-page native GOP graphical interface with a working mouse cursor, and a command console with more than 70 documented commands and aliases. The bundle also includes AuroraOS, a persistent Linux-based development system that boots directly from the K-UEFI Boot Manager without an ISO, GRUB, or UEFI Shell.

This is a real PE32+ EFI application written in C for EDK II. It is loaded by OVMF through `EFI/BOOT/BOOTX64.EFI`; it is not a Windows simulation, a browser UI, a standalone motherboard firmware image, or a Libreboot fork.

## Quick start on Windows

The release uses an ordinary **Deflate ZIP**, supported by Windows Explorer and 7-Zip. Because the complete Arch-based bundle exceeds the per-file delivery limit, the ZIP may be supplied as sequential `.zip.001`, `.zip.002`, … parts. Place every part in one empty download directory, then assemble the ZIP once in CMD:

```bat
copy /b K-UEFI-1.1.0-Arch-Windows.zip.0* K-UEFI-1.1.0-Arch-Windows.zip
```

Extract the assembled ZIP normally to an **NTFS** or **ReFS** volume, not FAT32: `AuroraOS.img` is exactly 4 GiB, which exceeds the FAT32 maximum file size of 4 GiB − 1 byte. If Windows Explorer reports `0x80004005`, verify the target filesystem and free space, then retry with 7-Zip. Keep the parts unchanged and in their numeric order; `run.cmd` uses the included `aurora\AuroraOS.img`.

### Run the included EFI build

1. Install **QEMU for Windows** and either add it to `PATH` or use its default `C:\Program Files\qemu` location.
2. Open `cmd.exe` in this directory and run:

```bat
run.cmd
```

The Windows bundle includes tested split OVMF X64 files in `firmware`, so `run.cmd` finds them automatically. The included `esp\EFI\BOOT\BOOTX64.EFI` is already compiled, so building K-UEFI is optional. QEMU opens in GTK fullscreen by default at a native **1920×1080** guest mode; `zoom-to-fit=off` preserves the aspect ratio instead of stretching the image. Press **Ctrl+Alt+F** to toggle fullscreen. Set `KUEFI_FULLSCREEN=0` before launch to start in a window, or override `KUEFI_WIDTH` and `KUEFI_HEIGHT` for another EDID mode.

Select **Boot Manager → Launch AuroraOS** in the GUI, **Launch AuroraOS** in the TUI, or run `aurora` in the K-UEFI console. The complete OS, kernel, initramfs, and writable virtual disk are included; no ISO is requested. `run-aurora.cmd` is an optional direct-boot shortcut that skips the K-UEFI interface.

To use different OVMF files, supply their real paths explicitly:

```bat
run.cmd "D:\OVMF\OVMF_CODE.fd" "D:\OVMF\OVMF_VARS.fd"
```

The bundled OVMF files came from the Debian `ovmf` 2022.11-6+deb12u2 package and were tested with K-UEFI under QEMU 7.2.22. Upstream EDK II/OVMF license notices are retained in `firmware\OVMF-COPYRIGHT.txt`.

`run.cmd` uses TCG and one virtual CPU by default because this combination works without Windows hypervisor support and avoids known WHPX and TCG SMP failures during OVMF boot. It creates persistent NVRAM state in `runtime\OVMF_VARS.fd` and a separate writable ESP copy in `runtime\esp`. The source `esp` directory is refreshed into that runtime copy on every launch.

Mouse input uses `virtio-tablet-pci`. K-UEFI loads the included native EDK II `VirtioInputDxe.efi` driver from `ESP\EFI\K-UEFI` and connects controllers **once during initialization** before selecting a physical pointer interface. This is required because the bundled OVMF contains keyboard drivers but no mouse-capable VirtIO input driver; an empty ConSplitter protocol alone is not treated as a working mouse. GUI transitions no longer recursively reconnect every firmware handle or reset the console input stack, avoiding the F2 instability caused by those operations. The older `qemu-xhci`/`usb-tablet` pair is not required.

To try hardware acceleration through Windows Hypervisor Platform instead:

```bat
set "KUEFI_ACCEL=whpx"
run.cmd
```

If WHPX reports `Failed to emulate MMIO access`, `Failed to exec a virtual processor`, or exits with code 3, return to the default with `set "KUEFI_ACCEL=tcg"`. GTK icon-theme warnings do not prevent the VM from running.

To reset K-UEFI settings and other OVMF NVRAM state, close QEMU and delete `runtime\OVMF_VARS.fd`.

To select a specific complete QEMU installation, set `QEMU_BIN` before launching:

```bat
set "QEMU_BIN=D:\Programs\qemu\qemu-system-x86_64.exe"
run.cmd
```

### Troubleshooting QEMU on Windows

If `run.cmd` reports `QEMU exited with code -1073741515`, this is Windows error `0xC0000135` (`STATUS_DLL_NOT_FOUND`). Windows could not find a DLL required by QEMU; OVMF and K-UEFI have not started yet.

Check which executable CMD finds and test the default installation directly:

```bat
where qemu-system-x86_64.exe
"C:\Program Files\qemu\qemu-system-x86_64.exe" --version
```

If either command reports the same error, reinstall the complete 64-bit QEMU package. Do not copy only `qemu-system-x86_64.exe`: its accompanying DLLs and other program files must remain beside it. Download the installer through the [official QEMU Windows download page](https://www.qemu.org/download/#windows) or its linked [64-bit Windows installer directory](https://qemu.weilnetz.de/w64/), install all offered program/DLL components, and keep the default `C:\Program Files\qemu` directory when possible. Then open a new CMD window and run `run.cmd` again.

The included `run.cmd` prefers the default installation directory and performs a QEMU `--version` preflight before preparing or starting the VM, so a broken QEMU installation is reported separately from firmware or K-UEFI errors.

### Rebuild K-UEFI from source

Install and put in `PATH`:

- Git for Windows;
- Python 3;
- NASM;
- Visual Studio 2022 Build Tools with **Desktop development with C++**, MSVC x64/x86, and a Windows SDK.

Then run:

```bat
build.cmd
```

The script clones `edk2-stable202611`, initializes its submodules, builds BaseTools, compiles K-UEFI with the `VS2022` EDK II toolchain, and updates:

- `dist\KUefi.efi`, `dist\AuroraLoader.efi`, and `dist\VirtioInputDxe.efi`;
- `esp\EFI\BOOT\BOOTX64.EFI`;
- `esp\EFI\AuroraOS\AuroraOS.efi`;
- `esp\EFI\K-UEFI\VirtioInputDxe.efi`.

No WSL, Docker, PowerShell, or manual EDK II configuration is required.

### Build matching OVMF firmware too

Install ACPICA `iasl.exe`, add it to `PATH`, and run:

```bat
build-ovmf.cmd
```

This first builds K-UEFI, then builds `OvmfPkgX64.dsc` and copies split firmware files to `firmware`. After that, plain `run.cmd` finds them automatically.

### Rebuild the AuroraOS disk and initramfs

The release includes the ready-to-run disk, so this step is optional. On an x86-64 Linux host with Python 3.12+, the Python `zstandard` module, GnuPG, Bash, GCC, and `e2fsprogs`, run:

```sh
python3 AuroraOS/build-aurora.py --fresh
```

The builder downloads and SHA-256-verifies the official Arch 2026.11.01 bootstrap, initializes the real pacman keyring, and installs a fully upgraded development userland from the signed official `core`/`extra` repositories. Package signature verification remains enabled. It applies `AuroraOS/overlay`, removes caches, documentation, Python bytecode, debug symbols, and `rustdoc` while preserving the complete GCC, C++20, Rust, NASM, Python, pip, and Git toolchains. It rebuilds the initramfs and creates a checked **4 GiB sparse ext4** image at `aurora/AuroraOS.img`. No host root account, mounting, chroot, Docker, or WSL is required; a narrowly scoped build-time euid shim satisfies pacman's image-build check, while AuroraOS runs pacman as real root inside QEMU. If Bubblewrap is available, non-service CA/linker hooks also run in an isolated root view. `--work-dir PATH` changes the package/build cache and `--output PATH` selects another raw-image destination.

## Controls

### TUI

- **Up / Down**, **PageUp / PageDown**, **Home / End** — navigate.
- **Enter** or **1–9** — select.
- **Esc** — back.
- **F2** — open the native GUI.
- **F8** — open the command console.

### GUI

- **Mouse** — move, hover, and click through the included VirtIO absolute-pointer driver. Relative and absolute physical UEFI pointers are supported; automatic mode prefers absolute input.
- **Left / Right** or **number keys** — switch pages.
- **F1** or **Esc** — return to TUI.
- **F8** — open the console.
- **F10** — exit K-UEFI.

### Console

- **Up / Down** — command history.
- **Esc** or **Ctrl+C** — leave the console.
- `HELP` — quick help.
- `HELP ALL` — complete command reference.
- `HELP COMMAND` — syntax for one command.

## Interfaces and real operations

### TUI

Eleven main sections cover system information, devices and buses, boot management, storage and files, security and NVRAM, diagnostics, appearance, logs and capture, the console, GUI, and power.

### Native GUI

Eleven pages: Overview, System, Devices, Boot Manager, Storage, Security, Diagnostics, Appearance, Advanced, Console, and Power. The renderer uses the UEFI Graphics Output Protocol directly, with a back buffer, clipping, gradients, rounded panels, cards, buttons, an optional grid, scanlines, four cursor styles, and font scaling. Advanced contains pointer-source, contrast, compact-sidebar, autosave, logging, grid, and AuroraOS controls.

Six themes are included:

1. Neon Forge
2. Matrix Mint
3. Amber Core
4. Ultraviolet
5. Glacier Light
6. Monochrome

### Hardware and firmware inspection

- UEFI firmware vendor/revision and configuration tables.
- CPUID vendor, family/model, features, brand, and TSC properties.
- UEFI memory map and mapped-memory totals.
- PCI configuration space: bus/device/function, IDs, class, revision, and command register.
- Block I/O media, Simple Network Protocol, USB I/O, and input protocols.
- GOP modes and virtual-display mode switching.
- Secure Boot state and PK/KEK/db/dbx presence.
- TCG2 capability information when exposed by the VM.
- UEFI RTC read/set operations.

### Boot manager

K-UEFI reads and writes actual UEFI load options:

- enumerate `BootOrder`, `BootNext`, and `Boot####`;
- set or clear one-shot `BootNext`;
- reorder or delete entries;
- create a new `Boot####` entry from an ESP path;
- change the UEFI boot timeout;
- launch an entry with `LoadImage` / `StartImage`.

### AuroraOS: included persistent Linux system

AuroraOS is not a simulated shell or a from-scratch toy kernel. The native `AuroraLoader.efi` starts the included Linux EFI Stub with a real initramfs. The initramfs loads VirtIO block/network, AF_PACKET, ext4, SimpleDRM, and Bochs DRM support, mounts the separate **4 GiB Arch-based ext4 image** as a writable persistent root filesystem, and starts Aurora's own `/sbin/init` and Aurora Shell. Systemd is present only as an Arch library/package dependency; it is not Aurora's init. The normal interactive console is the QEMU GTK/VGA display; no serial-only workaround is used.

- `/AR` is the principal workspace, with applications, settings, home, logs, temporary files, and compiler cache.
- `aurorafetch` reports live OS, kernel, CPU, memory, disk, network, package, Python, Git, GCC, and Rust information.
- `root run NAME [ARGS...]` executes Python directly and compiles changed C, C++20, Rust, and NASM sources into `/AR/cache/bin` before execution.
- `root new LANG NAME` creates a source template; `root list`, `root edit`, and `root clean` manage applications.
- `help` lists Aurora and native Linux commands, including dedicated **GNU Coreutils**, **GNU Text**, and **GNU Process** groups. Pipes and redirection for external commands use `/bin/sh`.
- `pkg` wraps pacman: `pkg search`, `pkg add`, `pkg del`, `pkg info`, `pkg list`, `pkg update`, and `pkg upgrade`. Installation uses `-Syu` because Arch does not support partial upgrades. Direct `pacman` is also available.
- `desktop status` reports the optional desktop state and free space. `desktop install` asks for confirmation, then installs a minimal XFCE-on-Xorg desktop from official signed Arch repositories. `desktop start` launches it explicitly through `startx`, with no display manager or automatic startup. Log out of XFCE to return to Aurora Shell; X output goes to `/AR/log/desktop.log`.
- `pngview FILE --width N` decodes PNG chunks, CRC32, zlib streams, filters, alpha, and scaling in Python, then renders ANSI true-color half blocks. `--output FILE.ppm` also exports the decoded image.
- `net show`, `net up [INTERFACE]`, `net down [INTERFACE]`, and `net test URL` manage/test networking. Without an explicit interface, `net up`/`net down` auto-detect the first non-loopback interface, including predictable names such as `enp0s3`. DHCP, routing, and DNS are configured at boot when networking is enabled.
- `git`, `gitclone`, `pacman`, `curl`, `wget`, `ssh`, compilers, debuggers, and standard Linux utilities remain directly available.

Useful examples:

```text
aurorafetch
root run hello.py
root run hello.c
root run hello.cpp
root run hello.rs
root run hello.asm
root new cpp demo
pngview /AR/share/wallpapers/AuroraLogo.png --width 80
net test https://example.org
help "GNU Coreutils"
pkg info bash
desktop status
desktop install
desktop start
settings
set theme ice
```

XFCE is optional and is **not preinstalled** in the release disk; run `desktop install` only when needed. The session uses the real Xorg server on the existing virtual console, `systemd-udevd` only for device discovery, a system D-Bus, and standard devpts/shared-memory mounts; systemd is not PID 1. Under software-rendered TCG, the first XFCE startup can take about 70 seconds. Arch is rolling, so repository download sizes and package versions can change.

AuroraOS settings and files survive VM restarts on `aurora\AuroraOS.img`. Shutdown and reboot flush writes and remount the root filesystem read-only before powering off. K-UEFI settings separately persist in the virtual OVMF NVRAM. `KUEFI_AURORA_DISK` may select another **regular raw image file**; `run.cmd` rejects Windows `PhysicalDrive` paths. Never attach a physical host disk as the AuroraOS system disk.

### Storage and NVRAM

- enumerate volumes, labels, capacity, and free space;
- select `fsN:`, change directories, and list files;
- read text, preview hex, write, append, copy, move, create directories, and delete;
- enumerate UEFI variables and inspect their bytes;
- set/delete variables only in the private K-UEFI vendor namespace;
- save a session log and capture a real 32-bit BMP framebuffer screenshot.

Paths accept absolute, relative, `fs0:\...`, and `0:\...` forms. `.` and `..` are normalized. Text reads are bounded to 1 MiB; hex preview shows the first 256 bytes. File copies are bounded to 64 MiB.

### Diagnostics and customization

- read-only block-device diagnostic;
- memory SetMem/CopyMem benchmark;
- persistent default TUI/GUI mode, theme, mouse speed, font scale, cursor style, scanlines, animation, logging, confirmation, and autosave settings.

## Useful console examples

```text
STATUS
CPU
MEMMAP
PCI
VOL
LS fs0:\EFI\BOOT
BOOTLIST
SETTINGS
THEMES
THEME 3
SET MODE GUI
SAVE
SCREENSHOT
SAVELOG
```

Create a boot entry while safe mode is off:

```text
SET SAFE OFF
BOOTADD "K-UEFI" \EFI\BOOT\BOOTX64.EFI
```

Write a private test variable:

```text
SETVAR TestValue DEADBEEF
GETVAR TestValue
```

## Safety

Safe mode is enabled by default. Operations that change boot entries, delete files, move files, or delete private variables are blocked until `SET SAFE OFF`. Destructive operations request confirmation and are intended only inside the supplied QEMU virtual machine.

K-UEFI does not provide one-click or automatic deletion of PK/KEK/db/dbx. Do not flash real hardware, do not use this application as motherboard firmware, and do not treat it as a replacement for OVMF, Libreboot, or a vendor BIOS. The AuroraOS disk must remain a regular virtual raw image, never a physical host device.

## QEMU VVFAT note

The default `fat:rw:` ESP is convenient for automatic boot, but QEMU VVFAT writeback to the host is version-dependent and is not a reliable archival transport for guest-created files. K-UEFI's in-guest BMP output has been verified byte-for-byte for the correct header, dimensions, and size; nevertheless, always verify files exported through VVFAT. For important logs or screenshots, attach a raw FAT disk image and copy the files to that filesystem inside K-UEFI.

The runtime ESP copy prevents guest writes from modifying the source boot payload. Guest-created files normally appear under `runtime\esp`, subject to the VVFAT limitation above.

## Cleaning

```bat
clean.cmd
```

Removes compiled K-UEFI output. To remove the local EDK II clone and all runtime/NVRAM state as well:

```bat
clean.cmd all
```

## Verification status

Verified in this delivery environment:

- EDK II `edk2-stable202611` (`556dcfb466e9f05affeaff881d738807f8156d3c`), GCC X64 RELEASE compilation of K-UEFI, AuroraLoader, and VirtioInputDxe;
- PE32+ EFI application/driver execution with QEMU 7.2.22 and the bundled OVMF 2022 firmware;
- automatic OVMF/QEMU boot, TUI rendering, repeated F1/F2 TUI ↔ GUI cycles, and GUI → console switching without input-stack reconnects or freezes;
- actual VirtIO tablet movement and click automation through physical UEFI pointer protocols;
- native 1920×1080 GOP and XFCE output with aspect preservation and no stretching;
- mouse-only Advanced → Grid ON → Boot Manager → Launch AuroraOS navigation;
- direct Linux EFI Stub handoff, SimpleDRM/Bochs graphical console, boot stages, Aurora Shell, and `aurorafetch` on GTK/VGA;
- the pristine Arch release disk with 196 pacman packages, working DHCP/DNS/HTTPS, and `desktop status` reporting `not installed`;
- a separate signed-repository XFCE transaction (168 packages, 364 packages total), native desktop rendering, simultaneous mouse/keyboard input, a working terminal PTY, and logout back to Aurora Shell with status 0;
- successful `root run` execution of Python, C, C++20, Rust, and NASM examples;
- PNG 640×360 decoding/display and PPM export;
- local Git repository creation and commit, DHCP/DNS configuration, and an external HTTPS request returning HTTP 200;
- persistent AuroraOS theme and file verification in a fresh VM boot, plus persistent K-UEFI NVRAM settings;
- a from-scratch reproducible AuroraOS package/image build and a clean `e2fsck -fn` result;
- console commands including `STATUS`, `PCI`, `VOL`, `LS fs0:\...`, `BOOTLIST`, and `HELP ALL`, file overwrite truncation, and in-guest BMP header validation.

The Windows CMD scripts are provided for native Windows use, but a Windows/MSVC build, Windows GTK fullscreen, and WHPX execution could not be run in the Linux verification environment. The included EFI binaries and the complete QEMU path were built and tested with GCC/OVMF/QEMU.

## Source layout

```text
KUefiPkg/
  Include/KUefi.h
  KUefiPkg.dec
  KUefiPkg.dsc
  KUefi/
    KUefi.inf
    Main.c
    Core.c
    Hardware.c
    Boot.c
    Storage.c
    Console.c
    Tui.c
    Gui.c
    font8x8_basic.h
  AuroraLoader/
    AuroraLoader.c
  VirtioInputDxe/
    VirtioInput.c and related EDK II sources
AuroraOS/
  build-aurora.py
  initramfs/init
  overlay/
aurora/AuroraOS.img
build.cmd
build-ovmf.cmd
run.cmd
run-aurora.cmd
clean.cmd
dist/KUefi.efi, AuroraLoader.efi, VirtioInputDxe.efi
esp/EFI/BOOT/BOOTX64.EFI
```

The bundled 8×8 bitmap font is the Public Domain font by Daniel Hepper / Marcel Sondaar; attribution and license notes are retained in `font8x8_basic.h`. `VirtioInputDxe` is vendored from EDK II `OvmfPkg/VirtioInputDxe` and retains its Red Hat copyright and BSD-2-Clause-Patent notices.

## License

MIT, see LICENSE. Third-party parts: see THIRD_PARTY_NOTICES.md.

## Disk size

`run.cmd` and `run.sh` ask how many GB the AuroraOS virtual disk should have. The disk is only ever grown, never shrunk. Set `KUEFI_DISK_GB=8` to skip the question, `KUEFI_DISK_GB=0` to keep the current size silently. After growing, the filesystem inside the image must grow too: `run.sh` does it for you when `e2fsprogs` is installed; on Windows run `resize2fs /dev/vda` once inside AuroraOS.

## Linux

Requirements: qemu-system-x86 and OVMF (ovmf / edk2-ovmf). KVM is optional (KUEFI_ACCEL=kvm).

    ./run.sh           # K-UEFI
    ./run-aurora.sh    # boot AuroraOS directly (needs aurora/AuroraOS.img)

run.sh needs an image file at aurora/AuroraOS.img. For K-UEFI alone an empty one is enough, the script offers to create it. The real AuroraOS image is built on x86-64 Linux with AuroraOS/build-aurora.py. Options are environment variables with the same names as in run.cmd (KUEFI_ACCEL, KUEFI_RAM_MB, KUEFI_POINTER, ...). The ready-made EFI files come from a release archive; building from source on Linux is not supported yet.