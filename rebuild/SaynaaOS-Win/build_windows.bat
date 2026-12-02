@echo off
setlocal EnableDelayedExpansion

cd /d "%~dp0"

if not exist "dist" mkdir "dist"
if not exist "build\obj" mkdir "build\obj"

set "CORE_SRCS=src\hal\framebuffer.cpp src\hal\keyboard.cpp src\hal\memory.cpp src\hal\serial_timer.cpp src\fs\pathutil.cpp src\fs\vfs.cpp src\fs\devfs.cpp src\fs\ext2.cpp src\sys\process.cpp src\sys\syscall.cpp src\userspace\programs.cpp src\userspace\shell.cpp src\gui\canvas.cpp src\gui\desktop.cpp src\kernel.cpp src\platform\win32_window.cpp"

echo ============================================================
echo   Saynaa OS v0.2.0 - Graphical Desktop C++20 EXE Builder
echo ============================================================

:: 1. Check if MSVC cl.exe is already in PATH
where cl.exe >nul 2>nul
if %ERRORLEVEL% EQU 0 goto :build_msvc

:: 2. Auto-detect Visual Studio / C++ Build Tools via vswhere.exe
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        set "VS_PATH=%%i"
    )
    if defined VS_PATH (
        if exist "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" (
            echo [Toolchain] Found Visual Studio C++ at: !VS_PATH!
            call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >nul
            where cl.exe >nul 2>nul
            if !ERRORLEVEL! EQU 0 goto :build_msvc
        )
    )
)

:: 3. Check MinGW-w64 / MSYS2 g++.exe
where g++.exe >nul 2>nul
if %ERRORLEVEL% EQU 0 goto :build_mingw

:: Common MSYS2 / WinLibs / WinGet locations if PATH has not refreshed yet
for %%P in (
    "C:\msys64\ucrt64\bin"
    "C:\msys64\mingw64\bin"
    "C:\mingw64\bin"
    "C:\TDM-GCC-64\bin"
    "%LOCALAPPDATA%\Microsoft\WinGet\Links"
) do (
    if exist "%%~P\g++.exe" (
        set "PATH=%%~P;%PATH%"
        goto :build_mingw
    )
)

for /d %%D in ("%LOCALAPPDATA%\Microsoft\WinGet\Packages\BrechtSanders.WinLibs*") do (
    if exist "%%~fD\mingw64\bin\g++.exe" (
        set "PATH=%%~fD\mingw64\bin;%PATH%"
        goto :build_mingw
    )
)

:: 4. Check LLVM clang++.exe
where clang++.exe >nul 2>nul
if %ERRORLEVEL% EQU 0 goto :build_clang

echo.
echo [ERROR] No C++20 compiler found!
echo Run "install_compiler.bat" (or install Visual Studio C++ Build Tools / MinGW-w64),
echo then reopen VS Code and press Ctrl+Shift+B again.
echo.
exit /b 1

:build_msvc
echo [Toolchain] Building Release x64 with MSVC (cl.exe)...
set "RES_OBJ="
where rc.exe >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    rc.exe /nologo /fo build\obj\saynaa.res resources\saynaa.rc
    if !ERRORLEVEL! EQU 0 set "RES_OBJ=build\obj\saynaa.res"
)

cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /W4 /permissive- ^
    /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /DSAYNAA_WIN32_SUBSYSTEM ^
    /Iinclude %CORE_SRCS% src\main.cpp %RES_OBJ% ^
    /Fobuild\obj\ /Fedist\SaynaaOS.exe ^
    /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%

cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /W4 /permissive- ^
    /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS ^
    /Iinclude %CORE_SRCS% src\main.cpp ^
    /Fobuild\obj\ /Fedist\SaynaaOS-cli.exe ^
    /link /SUBSYSTEM:CONSOLE user32.lib gdi32.lib shell32.lib
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%

cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /W4 /permissive- ^
    /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS ^
    /Iinclude %CORE_SRCS% tests\kernel_tests.cpp ^
    /Fobuild\obj\ /Febuild\saynaa_tests.exe ^
    /link /SUBSYSTEM:CONSOLE user32.lib gdi32.lib shell32.lib
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%
goto :run_tests_and_done

:build_mingw
echo [Toolchain] Building standalone static x64 EXE with MinGW-w64 (g++.exe)...
set "RES_OBJ="
where windres.exe >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    windres.exe resources\saynaa.rc -O coff -o build\obj\saynaa_res.o
    if !ERRORLEVEL! EQU 0 set "RES_OBJ=build\obj\saynaa_res.o"
)

g++.exe -std=c++20 -O2 -Wall -Wextra -Wpedantic ^
    -DSAYNAA_WIN32_SUBSYSTEM -Iinclude ^
    %CORE_SRCS% src\main.cpp %RES_OBJ% ^
    -mwindows -static -static-libgcc -static-libstdc++ ^
    -luser32 -lgdi32 -lshell32 -pthread ^
    -o dist\SaynaaOS.exe
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%

g++.exe -std=c++20 -O2 -Wall -Wextra -Wpedantic ^
    -Iinclude %CORE_SRCS% src\main.cpp ^
    -static -static-libgcc -static-libstdc++ ^
    -luser32 -lgdi32 -lshell32 -pthread ^
    -o dist\SaynaaOS-cli.exe
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%

g++.exe -std=c++20 -O2 -Wall -Wextra -Wpedantic ^
    -Iinclude %CORE_SRCS% tests\kernel_tests.cpp ^
    -static -static-libgcc -static-libstdc++ ^
    -luser32 -lgdi32 -lshell32 -pthread ^
    -o build\saynaa_tests.exe
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%
goto :run_tests_and_done

:build_clang
echo [Toolchain] Building Release x64 with Clang (clang++.exe)...
clang++.exe -std=c++20 -O2 -Wall -Wextra ^
    -DSAYNAA_WIN32_SUBSYSTEM -Iinclude ^
    %CORE_SRCS% src\main.cpp ^
    -luser32 -lgdi32 -lshell32 ^
    -Xlinker /SUBSYSTEM:WINDOWS ^
    -o dist\SaynaaOS.exe
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%

clang++.exe -std=c++20 -O2 -Wall -Wextra ^
    -Iinclude %CORE_SRCS% tests\kernel_tests.cpp ^
    -luser32 -lgdi32 -lshell32 ^
    -o build\saynaa_tests.exe
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%

:run_tests_and_done
echo.
echo [Verify] Running automated C++20 kernel test suite...
"build\saynaa_tests.exe"
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Kernel self-tests failed!
    exit /b 1
)

echo.
echo ============================================================
echo   BUILD SUCCESSFUL!
echo   GUI Executable:     %~dp0dist\SaynaaOS.exe
echo   Console Executable: %~dp0dist\SaynaaOS-cli.exe
echo ============================================================
exit /b 0
