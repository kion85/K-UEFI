#!/usr/bin/env bash
# K-UEFI + AuroraOS launcher for Linux (QEMU + OVMF). Mirrors run.cmd.
#
# Usage:
#   ./run.sh
#   ./run.sh /path/OVMF_CODE.fd /path/OVMF_VARS.fd
# Environment (same names as run.cmd):
#   KUEFI_ACCEL=kvm|tcg         default: tcg (kvm is faster if /dev/kvm is usable)
#   KUEFI_FULLSCREEN=0          default: fullscreen (Ctrl+Alt+F toggles)
#   KUEFI_WIDTH, KUEFI_HEIGHT   default: 1920x1080
#   KUEFI_DIRECT_AURORA=1       skip K-UEFI and boot AuroraOS directly
#   KUEFI_AURORA_DISK=/path/AuroraOS.img
#   KUEFI_DISK_GB=8             AuroraOS disk size in GB, skips the question (0 = keep)
#   KUEFI_POINTER="-device virtio-mouse-pci"
#   KUEFI_RAM_MB=N              default: half of the host RAM
#   QEMU_BIN=/path/qemu-system-x86_64   QEMU_EXTRA="-serial file:runtime/serial.log"
set -u
cd "$(dirname "$(readlink -f "$0")")" || exit 1
ROOT=$PWD
die() { echo "ERROR: $1" >&2; exit "${2:-1}"; }

QEMU=${QEMU_BIN:-$(command -v qemu-system-x86_64 || true)}
{ [ -n "$QEMU" ] && [ -x "$QEMU" ]; } || die "qemu-system-x86_64 was not found. Install QEMU (apt install qemu-system-x86 / dnf install qemu-system-x86)." 29
echo "QEMU: $QEMU"

ACCEL=${KUEFI_ACCEL:-tcg}
if [ "$ACCEL" = kvm ] && [ ! -w /dev/kvm ]; then
  echo "WARNING: /dev/kvm is not usable, falling back to tcg."
  ACCEL=tcg
fi
W=${KUEFI_WIDTH:-1920}
H=${KUEFI_HEIGHT:-1080}
if [ "${KUEFI_FULLSCREEN:-1}" = 0 ]; then
  DISPLAY_OPT="gtk,zoom-to-fit=off"
else
  DISPLAY_OPT="gtk,full-screen=on,zoom-to-fit=off"
fi
POINTER=${KUEFI_POINTER:--device virtio-mouse-pci}

if [ -z "${KUEFI_RAM_MB:-}" ]; then
  kb=$(awk '/^MemTotal:/ {print $2}' /proc/meminfo 2>/dev/null || echo 0)
  gb=$(( (kb + 524288) / 1048576 ))
  KUEFI_RAM_MB=$(( gb * 1024 / 2 ))
  [ "$KUEFI_RAM_MB" -ge 1024 ] || KUEFI_RAM_MB=2048
fi
echo "Acceleration: $ACCEL, guest RAM: ${KUEFI_RAM_MB} MB, display: ${W}x${H}"

[ -f esp/EFI/BOOT/BOOTX64.EFI ] || die "esp/EFI/BOOT/BOOTX64.EFI is missing. Unpack a release archive or build the project first." 30
[ -f esp/EFI/AuroraOS/AuroraOS.efi ] || die "the AuroraOS EFI loader is missing." 37
[ -f esp/EFI/K-UEFI/VirtioInputDxe.efi ] || die "the VirtIO UEFI input driver is missing." 41
[ -f esp/EFI/AuroraOS/vmlinuz ] || die "the AuroraOS kernel is missing from esp/EFI/AuroraOS." 38
[ -f esp/EFI/AuroraOS/initramfs.gz ] || die "the AuroraOS initramfs is missing from esp/EFI/AuroraOS." 39

AURORA_DISK=${KUEFI_AURORA_DISK:-$ROOT/aurora/AuroraOS.img}

# Ask how many GB the AuroraOS virtual disk should have. It is only ever grown.
# KUEFI_DISK_GB=N skips the question, KUEFI_DISK_GB=0 keeps the size silently.
DISK_REQ=${KUEFI_DISK_GB:-}
if [ -z "$DISK_REQ" ] && [ -t 0 ]; then
  if [ -f "$AURORA_DISK" ]; then
    cur_gb=$(( $(stat -c %s "$AURORA_DISK") / 1073741824 ))
    read -r -p "AuroraOS disk size in GB (currently $cur_gb GB, Enter = keep): " DISK_REQ
  elif [ "${KUEFI_DIRECT_AURORA:-0}" != 1 ]; then
    read -r -p "AuroraOS disk not found. Size of a new empty disk in GB (Enter = 4): " DISK_REQ
    DISK_REQ=${DISK_REQ:-4}
  fi
fi
case $DISK_REQ in
  '') ;;
  *[!0-9]*) echo "Not a whole number of GB: disk size left unchanged." ;;
  *)
    DISK_REQ=$((10#$DISK_REQ))
    if [ "$DISK_REQ" -ge 1 ]; then
      want=$(( DISK_REQ * 1073741824 ))
      if [ ! -f "$AURORA_DISK" ]; then
        if [ "${KUEFI_DIRECT_AURORA:-0}" = 1 ]; then
          echo "AuroraOS disk not found: the real image is required for direct boot."
        else
          mkdir -p "$(dirname "$AURORA_DISK")" && truncate -s "${DISK_REQ}G" "$AURORA_DISK" \
            && echo "Created an empty $DISK_REQ GB disk: $AURORA_DISK (enough for K-UEFI, AuroraOS needs its real image)."
        fi
      else
        have=$(stat -c %s "$AURORA_DISK")
        if [ "$want" -gt "$have" ]; then
          truncate -s "${DISK_REQ}G" "$AURORA_DISK" && echo "Disk grown to $DISK_REQ GB."
          if command -v e2fsck >/dev/null 2>&1 && command -v resize2fs >/dev/null 2>&1; then
            e2fsck -fp "$AURORA_DISK" >/dev/null 2>&1
            if [ $? -le 1 ] && resize2fs "$AURORA_DISK" >/dev/null 2>&1; then
              echo "Filesystem grown to use all $DISK_REQ GB."
            else
              echo "Could not grow the filesystem on the host. Run inside AuroraOS: resize2fs /dev/vda"
            fi
          else
            echo "e2fsprogs not found. To use the new space run inside AuroraOS: resize2fs /dev/vda"
          fi
        elif [ "$want" -lt "$have" ]; then
          echo "Shrinking is not supported because it would destroy data. Keeping $(( have / 1073741824 )) GB."
        fi
      fi
    fi
    ;;
esac

[ -f "$AURORA_DISK" ] || die "AuroraOS virtual disk not found (it must be a regular raw image file): $AURORA_DISK
For K-UEFI alone an empty file is enough: mkdir -p aurora && truncate -s 64M aurora/AuroraOS.img" 40

CODE=${1:-}
VARS=${2:-}
if [ -z "$CODE" ] && [ -f firmware/OVMF_CODE.fd ]; then CODE=$ROOT/firmware/OVMF_CODE.fd; fi
if [ -z "$VARS" ] && [ -f firmware/OVMF_VARS.fd ]; then VARS=$ROOT/firmware/OVMF_VARS.fd; fi
if [ -z "$CODE" ] && [ -z "$VARS" ]; then
  for pair in \
    "/usr/share/OVMF/OVMF_CODE_4M.fd:/usr/share/OVMF/OVMF_VARS_4M.fd" \
    "/usr/share/OVMF/OVMF_CODE.fd:/usr/share/OVMF/OVMF_VARS.fd" \
    "/usr/share/edk2/ovmf/OVMF_CODE.fd:/usr/share/edk2/ovmf/OVMF_VARS.fd" \
    "/usr/share/edk2/x64/OVMF_CODE.4m.fd:/usr/share/edk2/x64/OVMF_VARS.4m.fd" \
    "/usr/share/edk2/x64/OVMF_CODE.fd:/usr/share/edk2/x64/OVMF_VARS.fd" \
    "/usr/share/ovmf/x64/OVMF_CODE.fd:/usr/share/ovmf/x64/OVMF_VARS.fd"; do
    c=${pair%%:*}
    v=${pair##*:}
    if [ -f "$c" ] && [ -f "$v" ]; then CODE=$c; VARS=$v; break; fi
  done
fi
[ -n "$CODE" ] || die "OVMF firmware was not found. Install it (apt install ovmf / dnf install edk2-ovmf / pacman -S edk2-ovmf) or run: ./run.sh CODE.fd VARS.fd" 31
[ -f "$CODE" ] || die "CODE firmware not found: $CODE" 32
[ -n "$VARS" ] || die "OVMF_VARS.fd was not supplied. NVRAM persistence requires a VARS image." 33
[ -f "$VARS" ] || die "VARS firmware not found: $VARS" 34

mkdir -p runtime/esp
[ -f runtime/OVMF_VARS.fd ] || cp "$VARS" runtime/OVMF_VARS.fd
# Keep guest writes away from the source ESP; refresh its boot payload each run.
cp -a esp/. runtime/esp/ || die "could not prepare runtime/esp." 35
if [ "${KUEFI_DIRECT_AURORA:-0}" = 1 ]; then
  cp -f esp/EFI/AuroraOS/AuroraOS.efi runtime/esp/EFI/BOOT/BOOTX64.EFI
  echo "Direct boot: AuroraOS"
fi

echo "Starting K-UEFI with QEMU..."
echo "CODE: $CODE"
echo "VARS: $ROOT/runtime/OVMF_VARS.fd"
echo "ESP : $ROOT/runtime/esp"
echo "OS  : $AURORA_DISK"
echo "Display: $DISPLAY_OPT (Ctrl+Alt+F toggles fullscreen, Ctrl+Alt+G releases the mouse)"

# shellcheck disable=SC2086
exec "$QEMU" -machine q35 -accel "$ACCEL" -cpu qemu64 -m "${KUEFI_RAM_MB}M" -smp 1 \
  -drive if=pflash,format=raw,readonly=on,file="$CODE" \
  -drive if=pflash,format=raw,file="$ROOT/runtime/OVMF_VARS.fd" \
  -drive format=raw,file=fat:rw:"$ROOT/runtime/esp" \
  -drive if=virtio,format=raw,file="$AURORA_DISK" \
  -display "$DISPLAY_OPT" -device "VGA,edid=on,xres=$W,yres=$H" $POINTER \
  -device virtio-net-pci,netdev=kunet0 -netdev user,id=kunet0 \
  -rtc base=utc,clock=host \
  -debugcon file:"$ROOT/runtime/debug.log" -global isa-debugcon.iobase=0x402 \
  ${QEMU_EXTRA:-}
