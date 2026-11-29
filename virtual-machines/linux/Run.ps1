# Works both in the repository and in the independently packaged project.
param([ValidateSet('Start','Stop','Check','Status','Logs','Open','Backup','Restore','FinishInstall','Detach')][string]$Action = 'Start')
$ErrorActionPreference = 'Stop'
$manager = Join-Path $PSScriptRoot 'Manage-VM.ps1'
if (-not (Test-Path -LiteralPath $manager)) {
    $manager = Join-Path (Split-Path $PSScriptRoot -Parent) 'shared\Manage-VM.ps1'
}
& $manager -Action $Action -ProjectRoot $PSScriptRoot
