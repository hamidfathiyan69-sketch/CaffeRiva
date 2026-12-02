@echo off
setlocal

echo ============================================================
echo   Installing C++20 Compiler (WinLibs MinGW-w64) via WinGet
echo ============================================================

where winget.exe >nul 2>nul
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] winget is not available on this Windows version.
    echo Please download Visual Studio Build Tools or MSYS2 from:
    echo   https://www.msys2.org/
    pause
    exit /b 1
)

winget install --id=BrechtSanders.WinLibs.POSIX.UCRT -e --accept-package-agreements --accept-source-agreements
echo.
echo [DONE] Please close and reopen VS Code so PATH refreshes, then press Ctrl+Shift+B!
pause
