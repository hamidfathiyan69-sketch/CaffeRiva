@echo off
title APEX Lang - EXE Builder (cmd)
echo [1/3] Checking Python...
python --version >nul 2>&1 || (echo Python not found. Install from python.org or run Build-Apex-EXE.ps1 & pause & exit /b 1)
echo [2/3] Installing PyInstaller if needed...
python -m pip show pyinstaller >nul 2>&1 || python -m pip install pyinstaller
echo [3/3] Building ApexLang.exe...
python -m PyInstaller --onefile --name ApexLang --add-data "modules;modules" --distpath dist --workpath build_tmp --specpath build_tmp apex.py
if errorlevel 1 goto :fail
echo.
echo DONE: dist\ApexLang.exe
echo Try it:  dist\ApexLang.exe examples\06_classes.apx
pause
exit /b 0
:fail
echo BUILD FAILED
pause
exit /b 1
