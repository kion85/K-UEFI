@echo off
setlocal EnableExtensions
cd /d "%~dp0"
title K-UEFI native Windows build

rem Requirements: Git, Python 3, NASM, Visual Studio Build Tools (C++ x64/x86).
rem Everything is driven from CMD. No WSL, Docker or PowerShell is required.
set "ROOT=%CD%"
set "EDK2_TAG=edk2-stable202611"
set "TOOL_CHAIN_TAG=VS2022"
set "WORKSPACE=%ROOT%\.edk2"
set "EDK_TOOLS_PATH=%WORKSPACE%\BaseTools"
set "PYTHON_COMMAND=python"

echo ============================================================
echo  K-UEFI %EDK2_TAG% / X64 / %TOOL_CHAIN_TAG%
echo ============================================================

where git >nul 2>nul || goto :no_git
where python >nul 2>nul || goto :no_python
where nasm >nul 2>nul || goto :no_nasm

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :no_vs
set "VSROOT="
for /f "usebackq tokens=*" %%V in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%V"
if not defined VSROOT goto :no_vs
if not exist "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" goto :no_vs
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto :toolchain_error

if not exist "%WORKSPACE%\.git" (
  echo [1/4] Cloning EDK II %EDK2_TAG%...
  git clone --depth 1 --branch %EDK2_TAG% https://github.com/tianocore/edk2.git "%WORKSPACE%" || goto :clone_error
  pushd "%WORKSPACE%"
  git submodule update --init --depth 1 || (popd & goto :clone_error)
  popd
) else (
  echo [1/4] EDK II tree already present.
)

if not exist "%WORKSPACE%\.kuefi-basetools-ready" (
  echo [2/4] Building EDK II BaseTools...
  pushd "%WORKSPACE%"
  call edksetup.bat Rebuild || (popd & goto :toolchain_error)
  popd
  type nul > "%WORKSPACE%\.kuefi-basetools-ready"
) else (
  echo [2/4] BaseTools already built.
  pushd "%WORKSPACE%"
  call edksetup.bat >nul || (popd & goto :toolchain_error)
  popd
)

rem The project package is external to the EDK II WORKSPACE.
set "WORKSPACE=%ROOT%\.edk2"
set "PACKAGES_PATH=%ROOT%"
set "EDK_TOOLS_PATH=%WORKSPACE%\BaseTools"
set "PYTHON_COMMAND=python"

echo [3/4] Compiling K-UEFI...
set "BASE_TOOLS_PATH=%EDK_TOOLS_PATH%"
set "EDK_TOOLS_BIN=%EDK_TOOLS_PATH%\Bin\Win32"
set "PATH=%EDK_TOOLS_PATH%\Bin\Win32;%EDK_TOOLS_PATH%\BinWrappers\WindowsLike;%PATH%"
set "EDKBUILD="
if exist "%EDK_TOOLS_PATH%\BinWrappers\WindowsLike\build.bat" set "EDKBUILD=%EDK_TOOLS_PATH%\BinWrappers\WindowsLike\build.bat"
if not defined EDKBUILD for /r "%EDK_TOOLS_PATH%" %%P in (build.bat) do if exist "%%P" if not defined EDKBUILD set "EDKBUILD=%%P"
if not defined EDKBUILD (echo ERROR: build.bat not found under %EDK_TOOLS_PATH% & goto :toolchain_error)
echo Using %EDKBUILD%
call "%EDKBUILD%" -a X64 -t %TOOL_CHAIN_TAG% -b RELEASE -p KUefiPkg/KUefiPkg.dsc || goto :build_error

set "OUT=%WORKSPACE%\Build\KUefiPkg\RELEASE_%TOOL_CHAIN_TAG%\X64\KUefi.efi"
set "AURORA_OUT=%WORKSPACE%\Build\KUefiPkg\RELEASE_%TOOL_CHAIN_TAG%\X64\AuroraLoader.efi"
set "VIRTIO_OUT=%WORKSPACE%\Build\KUefiPkg\RELEASE_%TOOL_CHAIN_TAG%\X64\VirtioInputDxe.efi"
if not exist "%OUT%" goto :missing_output
if not exist "%AURORA_OUT%" goto :missing_output
if not exist "%VIRTIO_OUT%" goto :missing_output
if not exist "%ROOT%\esp\EFI\BOOT" mkdir "%ROOT%\esp\EFI\BOOT"
if not exist "%ROOT%\esp\EFI\AuroraOS" mkdir "%ROOT%\esp\EFI\AuroraOS"
if not exist "%ROOT%\esp\EFI\K-UEFI" mkdir "%ROOT%\esp\EFI\K-UEFI"
if not exist "%ROOT%\dist" mkdir "%ROOT%\dist"
copy /y "%OUT%" "%ROOT%\esp\EFI\BOOT\BOOTX64.EFI" >nul
copy /y "%OUT%" "%ROOT%\dist\KUefi.efi" >nul
copy /y "%AURORA_OUT%" "%ROOT%\esp\EFI\AuroraOS\AuroraOS.efi" >nul
copy /y "%AURORA_OUT%" "%ROOT%\dist\AuroraLoader.efi" >nul
copy /y "%VIRTIO_OUT%" "%ROOT%\esp\EFI\K-UEFI\VirtioInputDxe.efi" >nul
copy /y "%VIRTIO_OUT%" "%ROOT%\dist\VirtioInputDxe.efi" >nul
for %%F in ("%OUT%") do echo [4/4] Built %%~nx1: %%~zF bytes
for %%F in ("%AURORA_OUT%") do echo [4/4] Built %%~nx1: %%~zF bytes
for %%F in ("%VIRTIO_OUT%") do echo [4/4] Built %%~nx1: %%~zF bytes
echo.
echo SUCCESS. Next: run.cmd
echo OVMF can be supplied to run.cmd or built with build-ovmf.cmd.
exit /b 0

:no_git
echo ERROR: git.exe is not in PATH. Install Git for Windows first.
exit /b 10
:no_python
echo ERROR: python.exe is not in PATH. Install Python 3 and enable PATH.
exit /b 11
:no_nasm
echo ERROR: nasm.exe is not in PATH. Install NASM first.
exit /b 12
:no_vs
echo ERROR: Visual Studio C++ Build Tools were not found.
echo Install "Desktop development with C++" including MSVC x64/x86 and a Windows SDK.
exit /b 13
:toolchain_error
echo ERROR: Visual Studio or EDK II BaseTools initialization failed.
exit /b 14
:clone_error
echo ERROR: EDK II clone/submodule initialization failed.
exit /b 15
:build_error
echo ERROR: K-UEFI compilation failed. See the diagnostics above.
exit /b 16
:missing_output
echo ERROR: build completed but one or more EFI outputs were not found.
echo Expected: "%OUT%"
echo Expected: "%AURORA_OUT%"
echo Expected: "%VIRTIO_OUT%"
exit /b 17
