@echo off
title NuLimitPy - Pure Native C# WPF .EXE Builder
echo ===============================================================
echo   NuLimitPy v2.0 - Pure Native C# WPF .EXE Compiler (No Browser)
echo ===============================================================
powershell -NoProfile -ExecutionPolicy Bypass -Command "$fw = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319'; if (!(Test-Path (Join-Path $fw 'csc.exe'))) { $fw = Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319' }; $csc = Join-Path $fw 'csc.exe'; $wpf = Join-Path $fw 'WPF'; New-Item -ItemType Directory -Force -Path release | Out-Null; & $csc /nologo /target:winexe /optimize+ /win32icon:assets\nulimitpy.ico \"/r:$fw\System.dll\" \"/r:$fw\System.Core.dll\" \"/r:$fw\System.Xaml.dll\" \"/r:$wpf\WindowsBase.dll\" \"/r:$wpf\PresentationCore.dll\" \"/r:$wpf\PresentationFramework.dll\" /out:release\NuLimitPy.exe native\NuLimitPyStudio.cs; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; Copy-Item release\NuLimitPy.exe .\NuLimitPy.exe -Force"
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [ERROR] C# compilation failed.
    pause
    exit /b %ERRORLEVEL%
)
echo.
echo [OK] Standalone C# Native App ready: NuLimitPy.exe
pause
