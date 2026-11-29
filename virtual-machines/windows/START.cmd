@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0Run.ps1" -Action Start
set "result=%ERRORLEVEL%"
echo.
pause
exit /b %result%
