@echo off
setlocal EnableExtensions
cd /d "%~dp0"
title K-UEFI OVMF firmware build

rem Optional: build a matching OVMF instead of supplying distro/prebuilt firmware.
rem Requires the same tools as build.cmd plus ACPICA iasl.exe in PATH.
where iasl >nul 2>nul || (
  echo ERROR: iasl.exe is required to compile OVMF ACPI tables.
  echo Install ACPICA iasl and put it in PATH, then run this file again.
  exit /b 20
)
call "%~dp0build.cmd" || exit /b %errorlevel%

set "ROOT=%CD%"
set "WORKSPACE=%ROOT%\.edk2"
set "PACKAGES_PATH=%ROOT%"
set "EDK_TOOLS_PATH=%WORKSPACE%\BaseTools"
set "PYTHON_COMMAND=python"
set "TOOL_CHAIN_TAG=VS2022"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%V in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%V"
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
pushd "%WORKSPACE%"
call edksetup.bat >nul
popd
set "WORKSPACE=%ROOT%\.edk2"
set "PACKAGES_PATH=%ROOT%"
set "EDK_TOOLS_PATH=%WORKSPACE%\BaseTools"

echo Building OVMF X64 RELEASE firmware...
build -a X64 -t %TOOL_CHAIN_TAG% -b RELEASE -p OvmfPkg/OvmfPkgX64.dsc || exit /b 21
set "FV=%WORKSPACE%\Build\OvmfPkgX64\RELEASE_%TOOL_CHAIN_TAG%\FV"
if not exist "%FV%\OVMF_CODE.fd" goto :combined_only
if not exist "%ROOT%\firmware" mkdir "%ROOT%\firmware"
copy /y "%FV%\OVMF_CODE.fd" "%ROOT%\firmware\OVMF_CODE.fd" >nul
copy /y "%FV%\OVMF_VARS.fd" "%ROOT%\firmware\OVMF_VARS.fd" >nul
if exist "%FV%\OVMF.fd" copy /y "%FV%\OVMF.fd" "%ROOT%\firmware\OVMF.fd" >nul
echo SUCCESS: firmware\OVMF_CODE.fd and firmware\OVMF_VARS.fd
echo Run K-UEFI with run.cmd
exit /b 0

:combined_only
if exist "%FV%\OVMF.fd" (
  if not exist "%ROOT%\firmware" mkdir "%ROOT%\firmware"
  copy /y "%FV%\OVMF.fd" "%ROOT%\firmware\OVMF.fd" >nul
  echo Built firmware\OVMF.fd only. Use a split CODE/VARS OVMF for persistent NVRAM.
  exit /b 0
)
echo ERROR: no OVMF firmware output found.
exit /b 22
