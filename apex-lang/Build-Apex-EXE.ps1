# ============================================================
#  APEX Lang - One-Command Windows EXE Builder
#  Builds a single self-contained ApexLang.exe with PyInstaller.
#  Run:  powershell -NoProfile -ExecutionPolicy Bypass -File ".\Build-Apex-EXE.ps1"
# ============================================================
$ErrorActionPreference = "Stop"
Write-Host "==============================================================" -ForegroundColor Cyan
Write-Host "  APEX Lang v2.0 - Windows EXE Builder" -ForegroundColor Cyan
Write-Host "==============================================================" -ForegroundColor Cyan

# 1) ensure Python 3
$py = $null
foreach ($cand in @("python", "py")) {
  try {
    $v = & $cand --version 2>$null
    if ($v -match "Python 3") { $py = $cand; break }
  } catch { }
}
if (-not $py) {
  Write-Host "  [0/4] Python not found - installing via winget..." -ForegroundColor Yellow
  winget install -e --id Python.Python.3.12 --accept-source-agreements --accept-package-agreements
  $env:Path = [System.Environment]::GetEnvironmentVariable("Path", "Machine") + ";" +
              [System.Environment]::GetEnvironmentVariable("Path", "User")
  $py = "python"
}
Write-Host ("  [1/4] Using: " + $py + " (" + (& $py --version) + ")") -ForegroundColor Green

# 2) ensure PyInstaller
$pi = & $py -m PyInstaller --version 2>$null
if (-not $pi) {
  Write-Host "  [2/4] Installing PyInstaller (one-time)..." -ForegroundColor Yellow
  & $py -m pip install --quiet pyinstaller
} else {
  Write-Host ("  [2/4] PyInstaller " + $pi + " present") -ForegroundColor Green
}

# 3) build one-file exe (bundles the modules/ folder too)
Write-Host "  [3/4] Building ApexLang.exe (this takes ~1 minute)..." -ForegroundColor Cyan
$extra = @()
$ico = Join-Path (Split-Path $PSScriptRoot -Parent) "assets\nulimitpy.ico"
if (Test-Path $ico) { $extra += @("--icon", $ico) }
& $py -m PyInstaller --onefile --name ApexLang `
  --add-data "modules;modules" `
  --distpath dist --workpath build_tmp --specpath build_tmp `
  @extra apex.py
if ($LASTEXITCODE -ne 0) { throw "PyInstaller failed with exit code $LASTEXITCODE" }

# 4) copy to Desktop + smoke test
$exe = Join-Path (Get-Location) "dist\ApexLang.exe"
$dest = Join-Path $env:USERPROFILE "Desktop\ApexLang.exe"
Copy-Item $exe $dest -Force
Write-Host "  [4/4] Smoke test:" -ForegroundColor Green
& $dest -e 'print("APEX EXE works!  6*7 = ${6*7}")'
if ($LASTEXITCODE -ne 0) { throw "smoke test failed" }
Write-Host "==============================================================" -ForegroundColor Cyan
Write-Host ("  [OK] " + $dest + "  is ready!") -ForegroundColor Green
Write-Host "  Usage: ApexLang.exe script.apx   |   ApexLang.exe   (REPL)"
Write-Host "==============================================================" -ForegroundColor Cyan
