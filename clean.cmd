@echo off
setlocal EnableExtensions
cd /d "%~dp0"
if /i "%~1"=="all" (
  echo Removing K-UEFI build output, local EDK II and runtime state...
  if exist .edk2 rmdir /s /q .edk2
  if exist runtime rmdir /s /q runtime
) else (
  echo Removing compiled K-UEFI output only...
  if exist .edk2\Build\KUefiPkg rmdir /s /q .edk2\Build\KUefiPkg
)
if exist dist rmdir /s /q dist
if exist esp\EFI\BOOT\BOOTX64.EFI del /q esp\EFI\BOOT\BOOTX64.EFI
if exist esp\EFI\AuroraOS\AuroraOS.efi del /q esp\EFI\AuroraOS\AuroraOS.efi
if exist esp\EFI\K-UEFI\VirtioInputDxe.efi del /q esp\EFI\K-UEFI\VirtioInputDxe.efi
echo Clean complete.
exit /b 0
