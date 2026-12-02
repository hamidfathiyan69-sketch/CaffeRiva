param(
    [switch]$RunAfterBuild
)

$ErrorActionPreference = "Stop"
Set-Location -Path $PSScriptRoot

& cmd.exe /c "`"$PSScriptRoot\build_windows.bat`""
if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE"
}

$exePath = Join-Path $PSScriptRoot "dist\SaynaaOS.exe"
if (Test-Path $exePath) {
    $item = Get-Item $exePath
    Write-Host "`nReady: $($item.FullName) ($([Math]::Round($item.Length / 1KB, 1)) KB)" -ForegroundColor Green
    if ($RunAfterBuild) {
        Start-Process -FilePath $exePath
    }
}
