@echo off
title Saynaa Portable - Windows 11
echo ============================================
echo  Saynaa Language - Portable for Windows 11
echo ============================================
echo.
echo [1] hello_win11.sa   (quick demo)
echo [2] run ALL examples
echo.
set /p choice=Run which? (1/2): 
if "%choice%"=="1" "%~dp0saynaa.exe" "%~dp0examples\hello_win11.sa"
if "%choice%"=="2" for %%f in ("%~dp0examples\*.sa") do (
  echo.
  echo --- %%~nxf ---
  "%~dp0saynaa.exe" "%%f"
)
echo.
echo Done.
pause
