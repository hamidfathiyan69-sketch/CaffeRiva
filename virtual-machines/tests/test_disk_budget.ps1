# Pure budget regression: no Docker, disk images, or host configuration changes.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$manager = Join-Path (Split-Path $PSScriptRoot -Parent) 'shared\Manage-VM.ps1'
$tokens = $null
$parseErrors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile($manager, [ref]$tokens, [ref]$parseErrors)
if ($parseErrors.Count -gt 0) { throw 'Manager parse failed.' }
$definitions = @($ast.FindAll({ param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Get-DiskSpacePlan'
}, $true))
if ($definitions.Count -ne 1) { throw 'Expected one budget function.' }
. ([scriptblock]::Create($definitions[0].Extent.Text))
function Assert-Budget {
    param([hashtable]$Arguments, [long]$Expected, [string]$Phase)
    $plan = Get-DiskSpacePlan @Arguments
    if ($plan.RequiredBytes -ne $Expected -or $plan.Phase -ne $Phase) {
        throw "Wrong budget: $($plan | ConvertTo-Json -Compress)"
    }
}
Assert-Budget @{ RequestedBytes=64GB; InitialReserveBytes=12GB } 76GB 'create'
Assert-Budget @{ RequestedBytes=32GB; InitialReserveBytes=0 } 36GB 'create'
Assert-Budget @{ RequestedBytes=32GB; InitialReserveBytes=12GB; HasExistingDisk=$true; ExistingBytes=32GB; CreditExistingAllocation=$true } 4GB 'resume existing raw disk'
Assert-Budget @{ RequestedBytes=64GB; InitialReserveBytes=12GB; HasExistingDisk=$true; ExistingBytes=32GB; CreditExistingAllocation=$true } 36GB 'grow existing raw disk'
Assert-Budget @{ RequestedBytes=32GB; InitialReserveBytes=12GB; HasExistingDisk=$true; ExistingBytes=32GB } 36GB 'unverified allocation'
Assert-Budget @{ RequestedBytes=64GB; InitialReserveBytes=12GB; HasExistingDisk=$true; ExistingBytes=32GB } 68GB 'unverified allocation'
foreach ($case in @(
    @{ RequestedBytes=0; InitialReserveBytes=12GB },
    @{ RequestedBytes=32GB; InitialReserveBytes=-1 },
    @{ RequestedBytes=32GB; InitialReserveBytes=12GB; HasExistingDisk=$true; ExistingBytes=0 },
    @{ RequestedBytes=32GB; InitialReserveBytes=12GB; HasExistingDisk=$true; ExistingBytes=64GB; CreditExistingAllocation=$true }
)) {
    $failed = $false
    try { Get-DiskSpacePlan @case | Out-Null } catch { $failed = $true }
    if (-not $failed) { throw 'Unsafe/invalid disk state was accepted.' }
}
# Exact reported case: 5.24 GiB passes the existing allocation reserve, not creation.
$resume = Get-DiskSpacePlan -RequestedBytes 32GB -InitialReserveBytes 12GB -HasExistingDisk -ExistingBytes 32GB -CreditExistingAllocation
if (5.24GB -lt $resume.RequiredBytes -or 3.99GB -ge $resume.RequiredBytes) { throw 'Resume reserve boundary failed.' }
Write-Host 'PASS: 11 disk-budget cases. No actual disk or VM was tested.'
