# Third-party components

- KUefiPkg/VirtioInputDxe: derived from EDK II OvmfPkg/VirtioInputDxe,
  BSD-2-Clause-Patent, Copyright Red Hat, Inc. / Advanced Micro Devices, Inc.
  The original file headers are kept.
- EDK II (downloaded at build time): BSD-2-Clause-Patent.
- OVMF firmware (built by build-ovmf.cmd): BSD-2-Clause-Patent and other
  licenses, see the firmware's own copyright file.
- KUefiPkg/KUefi/font8x8_basic.h: font8x8, see the header of that file for its terms.
- AuroraOS images (built by AuroraOS/build-aurora.py): Arch Linux packages and
  the Alpine Linux kernel (GPL-2.0), each under its own license.

## License texts
The license texts are in the LICENSES folder (EDK II / BSD-2-Clause-Patent, OVMF, GPL-2.0).

## Linux kernel and initramfs (release archive)
vmlinuz and the kernel modules inside initramfs.gz are the Alpine Linux virt kernel 6.18.66,
licensed GPL-2.0-only (with the Linux syscall note), see LICENSES/GPL-2.0.txt. The initramfs
also contains BusyBox (GPL-2.0) and other Alpine packages under their own licenses.
Corresponding source: kernel sources from https://kernel.org and Alpine build files from
https://gitlab.alpinelinux.org/alpine/aports (main/linux-lts). On request (open an issue in
this repository) the exact source of the distributed binaries will be provided for at least
three years.
