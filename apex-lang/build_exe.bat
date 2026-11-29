@echo off
title APEX Lang - EXE Builder (cmd, absolute paths)
echo [1/3] Checking Python...
python --version >nul 2>&1 || (echo Python not found. Install from python.org first. & pause & exit /b 1)
echo [2/3] Installing PyInstaller if needed...
python -m pip show pyinstaller >nul 2>&1 || python -m pip install pyinstaller
echo [3/3] Building ApexLang.exe...
set ROOT=%~dp0
python -m PyInstaller --onefile --name ApexLang --add-data "%ROOT%modules;modules" --distpath "%ROOT%dist" --workpath "%ROOT%build_tmp" --specpath "%ROOT%build_tmp" "%ROOT%apex.py"
if errorlevel 1 goto :fail
echo.
echo DONE: %ROOT%dist\ApexLang.exe  (also copied to your Desktop)
copy /y "%ROOT%dist\ApexLang.exe" "%USERPROFILE%\Desktop\ApexLang.exe" >nul
echo Try it:  "%USERPROFILE%\Desktop\ApexLang.exe" examples\06_classes.apx
pause
exit /b 0
:fail
echo BUILD FAILED
pause
exit /b 1
