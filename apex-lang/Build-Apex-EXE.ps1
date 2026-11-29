# ============================================================
#  APEX Lang v2.0 - Windows EXE Builder (v1.1 - absolute paths)
#  PyInstaller resolves --add-data relative to the SPEC dir, not
#  the current dir - this version passes absolute paths everywhere.
# ============================================================
$ErrorActionPreference = "Stop"
Write-Host "==============================================================" -ForegroundColor Cyan
Write-Host "  APEX Lang v2.0 - Windows EXE Builder (fixed paths)" -ForegroundColor Cyan
Write-Host "==============================================================" -ForegroundColor Cyan

$root = $PSScriptRoot
if (-not $root) { $root = (Get-Location).Path }
Set-Location $root
$py = $null
foreach ($cand in @("python", "py")) {
  try {
    $v = & $cand --version 2>$null
    if ("$v" -match "Python 3") { $py = $cand; break }
  } catch { }
}
if (-not $py) { throw "Python 3 not found. Install from python.org first." }
Write-Host ("  [1/4] Using: " + $py + " (" + (& $py --version) + ")") -ForegroundColor Green

$pi = & $py -m PyInstaller --version 2>$null
if (-not $pi) {
  Write-Host "  [2/4] Installing PyInstaller (one-time, needs internet)..." -ForegroundColor Yellow
  & $py -m pip install --quiet pyinstaller
} else {
  Write-Host ("  [2/4] PyInstaller " + $pi + " present") -ForegroundColor Green
}

Write-Host "  [3/4] Building ApexLang.exe (about a minute)..." -ForegroundColor Cyan
$modSrc = Join-Path $root "modules"
if (-not (Test-Path $modSrc)) { throw "modules folder not found next to this script: $modSrc" }
$distPath = Join-Path $root "dist"
$tmpPath  = Join-Path $root "build_tmp"
New-Item -ItemType Directory -Force -Path $tmpPath | Out-Null
New-Item -ItemType Directory -Force -Path $distPath | Out-Null
& $py -m PyInstaller --onefile --name ApexLang --add-data "$modSrc;modules" --distpath "$distPath" --workpath "$tmpPath" --specpath "$tmpPath" (Join-Path $root "apex.py")
if ($LASTEXITCODE -ne 0) { throw "PyInstaller failed with exit code $LASTEXITCODE" }

$exe = Join-Path $distPath "ApexLang.exe"
$dest = Join-Path $env:USERPROFILE "Desktop\ApexLang.exe"
Copy-Item $exe $dest -Force
Write-Host "  [4/4] Smoke test (file-based, quote-safe):" -ForegroundColor Green
$tmpSa = Join-Path $env:TEMP "apex_smoke.apx"
Set-Content -Path $tmpSa -Value 'print("APEX EXE works!  6*7 = ${6*7}")' -Encoding UTF8
& $dest $tmpSa
if ($LASTEXITCODE -ne 0) { throw "smoke test failed" }
Write-Host "==============================================================" -ForegroundColor Cyan
Write-Host ("  [OK] " + $dest + "  is ready!") -ForegroundColor Green
Write-Host "  Usage: ApexLang.exe script.apx   |   ApexLang.exe   (REPL)"
Write-Host "==============================================================" -ForegroundColor Cyan
