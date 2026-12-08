@echo off
setlocal EnableExtensions
cd /d "%~dp0"
title K-UEFI + AuroraOS QEMU

rem Usage:
rem   run.cmd
rem   run.cmd "D:\OVMF\OVMF_CODE.fd" "D:\OVMF\OVMF_VARS.fd"
rem Optional environment: KUEFI_ACCEL=whpx (default: tcg)
rem Optional environment: KUEFI_FULLSCREEN=0 (default: fullscreen; Ctrl+Alt+F toggles)
rem Optional environment: KUEFI_WIDTH=1920 and KUEFI_HEIGHT=1080 (native guest mode)
rem Optional environment: KUEFI_DIRECT_AURORA=1 (skip K-UEFI and boot AuroraOS)
rem Optional environment: KUEFI_AURORA_DISK=D:\path\AuroraOS.img
rem Optional environment: KUEFI_DISK_GB=8 (AuroraOS disk size in GB, skips the question; 0 = keep)
rem Optional environment: QEMU_EXTRA=-device virtio-rng-pci

set "ROOT=%CD%"
set "QEMU="
if defined QEMU_BIN if exist "%QEMU_BIN%" set "QEMU=%QEMU_BIN%"
if not defined QEMU if exist "C:\Program Files\qemu\qemu-system-x86_64.exe" set "QEMU=C:\Program Files\qemu\qemu-system-x86_64.exe"
if not defined QEMU for /f "delims=" %%Q in ('where qemu-system-x86_64.exe 2^>nul') do if not defined QEMU set "QEMU=%%Q"
if not defined QEMU (
  echo ERROR: qemu-system-x86_64.exe was not found.
  echo Install the full 64-bit QEMU for Windows package, including its DLLs.
  exit /b 29
)
echo QEMU: %QEMU%
"%QEMU%" --version >nul 2>nul
if not "%errorlevel%"=="0" (
  echo ERROR: QEMU could not start. Windows error code: %errorlevel%
  echo Code -1073741515 means 0xC0000135: a required QEMU DLL was not found.
  echo Reinstall the complete 64-bit QEMU package with all DLL components.
  echo Do not copy qemu-system-x86_64.exe without its accompanying files.
  exit /b 36
)
set "ACCEL=tcg"
if not defined KUEFI_RAM_MB for /f %%M in ('powershell -NoProfile -Command "[int]([math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory/1GB)/2*1024)"') do set "KUEFI_RAM_MB=%%M"
if not defined KUEFI_RAM_MB set "KUEFI_RAM_MB=2048"
echo Guest RAM: %KUEFI_RAM_MB% MB, half of host RAM
if not defined KUEFI_POINTER set "KUEFI_POINTER=-device virtio-mouse-pci"
if defined KUEFI_ACCEL set "ACCEL=%KUEFI_ACCEL%"
if not defined KUEFI_WIDTH set "KUEFI_WIDTH=1920"
if not defined KUEFI_HEIGHT set "KUEFI_HEIGHT=1080"
set "QEMU_DISPLAY=gtk,full-screen=on,zoom-to-fit=off"
if /i "%KUEFI_FULLSCREEN%"=="0" set "QEMU_DISPLAY=gtk,zoom-to-fit=off"
set "QEMU_VGA=VGA,edid=on,xres=%KUEFI_WIDTH%,yres=%KUEFI_HEIGHT%"
echo Acceleration: %ACCEL%
echo Native display: %KUEFI_WIDTH%x%KUEFI_HEIGHT%, aspect-preserving output

if not exist "%ROOT%\esp\EFI\BOOT\BOOTX64.EFI" (
  echo ERROR: esp\EFI\BOOT\BOOTX64.EFI is missing. Run build.cmd first.
  exit /b 30
)
if not exist "%ROOT%\esp\EFI\AuroraOS\AuroraOS.efi" (
  echo ERROR: the AuroraOS EFI loader is missing. Run build.cmd first.
  exit /b 37
)
if not exist "%ROOT%\esp\EFI\K-UEFI\VirtioInputDxe.efi" (
  echo ERROR: the VirtIO UEFI input driver is missing. Run build.cmd first.
  exit /b 41
)
if not exist "%ROOT%\esp\EFI\AuroraOS\vmlinuz" (
  echo ERROR: the AuroraOS kernel is missing from esp\EFI\AuroraOS.
  exit /b 38
)
if not exist "%ROOT%\esp\EFI\AuroraOS\initramfs.gz" (
  echo ERROR: the AuroraOS initramfs is missing from esp\EFI\AuroraOS.
  exit /b 39
)
set "AURORA_DISK=%ROOT%\aurora\AuroraOS.img"
if defined KUEFI_AURORA_DISK set "AURORA_DISK=%KUEFI_AURORA_DISK%"
echo(%AURORA_DISK%| findstr /i /c:"PhysicalDrive" >nul
if not errorlevel 1 (
  echo ERROR: physical host disks are forbidden as the AuroraOS virtual disk.
  echo Set KUEFI_AURORA_DISK to a regular raw image file only.
  exit /b 42
)
rem Ask how many GB the AuroraOS virtual disk should have. It is only ever grown. KUEFI_DISK_GB=N skips the question, 0 keeps the size silently.
if exist "%ROOT%\tools\disk.ps1" powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\tools\disk.ps1" -Path "%AURORA_DISK%" -Gb "%KUEFI_DISK_GB%" -Direct "%KUEFI_DIRECT_AURORA%"
if not exist "%AURORA_DISK%" (
  echo ERROR: AuroraOS virtual disk not found: %AURORA_DISK%
  echo Use the complete bundle or set KUEFI_AURORA_DISK to its raw image.
  exit /b 40
)

set "CODE="
set "VARS="
if not "%~1"=="" set "CODE=%~1"
if not "%~2"=="" set "VARS=%~2"
if not defined CODE if exist "%ROOT%\firmware\OVMF_CODE.fd" set "CODE=%ROOT%\firmware\OVMF_CODE.fd"
if not defined VARS if exist "%ROOT%\firmware\OVMF_VARS.fd" set "VARS=%ROOT%\firmware\OVMF_VARS.fd"
if not defined CODE if exist "C:\OVMF\OVMF_CODE.fd" set "CODE=C:\OVMF\OVMF_CODE.fd"
if not defined VARS if exist "C:\OVMF\OVMF_VARS.fd" set "VARS=C:\OVMF\OVMF_VARS.fd"

if not defined CODE (
  echo ERROR: OVMF firmware was not found.
  echo Run build-ovmf.cmd, or use:
  echo   run.cmd "C:\path\OVMF_CODE.fd" "C:\path\OVMF_VARS.fd"
  exit /b 31
)
if not exist "%CODE%" (
  echo ERROR: CODE firmware not found: %CODE%
  exit /b 32
)
if not defined VARS (
  echo ERROR: OVMF_VARS.fd was not supplied. NVRAM persistence requires a VARS image.
  exit /b 33
)
if not exist "%VARS%" (
  echo ERROR: VARS firmware not found: %VARS%
  exit /b 34
)
if not exist "%ROOT%\runtime" mkdir "%ROOT%\runtime"
if not exist "%ROOT%\runtime\OVMF_VARS.fd" copy /y "%VARS%" "%ROOT%\runtime\OVMF_VARS.fd" >nul
rem Keep guest writes away from the source ESP; refresh its boot payload each run.
xcopy "%ROOT%\esp\*" "%ROOT%\runtime\esp\" /E /I /Y >nul
if errorlevel 1 (
  echo ERROR: could not prepare runtime\esp.
  exit /b 35
)
if /i "%KUEFI_DIRECT_AURORA%"=="1" (
  copy /y "%ROOT%\esp\EFI\AuroraOS\AuroraOS.efi" "%ROOT%\runtime\esp\EFI\BOOT\BOOTX64.EFI" >nul
  echo Direct boot: AuroraOS
)

echo Starting K-UEFI with QEMU...
echo CODE: %CODE%
echo VARS: %ROOT%\runtime\OVMF_VARS.fd
echo ESP : %ROOT%\runtime\esp
echo OS  : %AURORA_DISK%
echo Display: %QEMU_DISPLAY% ^(Ctrl+Alt+F toggles fullscreen^)
echo Close the VM window or use K-UEFI Power ^> Shut down.
"%QEMU%" -machine q35 -accel %ACCEL% -cpu qemu64 -m %KUEFI_RAM_MB%M -smp 1 ^
  -drive if=pflash,format=raw,readonly=on,file="%CODE%" ^
  -drive if=pflash,format=raw,file="%ROOT%\runtime\OVMF_VARS.fd" ^
  -drive format=raw,file=fat:rw:"%ROOT%\runtime\esp" ^
  -drive if=virtio,format=raw,file="%AURORA_DISK%" ^
  -display %QEMU_DISPLAY% -device %QEMU_VGA% %KUEFI_POINTER% ^
  -device virtio-net-pci,netdev=kunet0 -netdev user,id=kunet0 ^
  -rtc base=utc,clock=host ^
  -debugcon file:"%ROOT%\runtime\debug.log" -global isa-debugcon.iobase=0x402 ^
  %QEMU_EXTRA%
set "RC=%errorlevel%"
echo QEMU exited with code %RC%.
exit /b %RC%
