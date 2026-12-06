@echo off
setlocal EnableExtensions
cd /d "%~dp0"
set "KUEFI_DIRECT_AURORA=1"
call "%~dp0run.cmd" %*
exit /b %errorlevel%
