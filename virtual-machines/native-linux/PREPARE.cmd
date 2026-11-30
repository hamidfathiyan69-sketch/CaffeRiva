@echo off
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0Native-Mint.ps1" -Action Prepare
set "result=%errorlevel%"
echo.
pause
exit /b %result%
