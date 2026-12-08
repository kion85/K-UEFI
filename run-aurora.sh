#!/usr/bin/env bash
# Boot AuroraOS directly (skips K-UEFI). Same options as run.sh.
cd "$(dirname "$(readlink -f "$0")")" || exit 1
export KUEFI_DIRECT_AURORA=1
exec ./run.sh "$@"
