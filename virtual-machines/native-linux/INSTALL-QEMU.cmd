@echo off
echo Installs native x64 QEMU through Windows Package Manager.
echo This does NOT remove Docker or modify the Mint disk.
winget install --id SoftwareFreedomConservancy.QEMU --exact --source winget --architecture x64 --interactive
set "result=%errorlevel%"
echo.
pause
exit /b %result%
