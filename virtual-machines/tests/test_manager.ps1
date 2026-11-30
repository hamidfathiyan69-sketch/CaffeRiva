# Dependency-free regression test. Mocks Docker; never starts or changes a VM.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$manager = Join-Path (Split-Path $PSScriptRoot -Parent) 'shared\Manage-VM.ps1'
$tokens = $null
$parseErrors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile($manager, [ref]$tokens, [ref]$parseErrors)
if ($parseErrors.Count -gt 0) { throw 'Manager parse failed.' }
$definitions = @($ast.FindAll({ param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Assert-ProjectLocation'
}, $true))
if ($definitions.Count -ne 1) { throw 'Expected one location guard.' }
# Load only the pure guard. Do not evaluate the manager entry point.
. ([scriptblock]::Create($definitions[0].Extent.Text))
$script:testId = 'abcdef123456'
$script:labelJson = ''
$script:calls = 0
function Get-MachineId { return $script:testId }
function Invoke-Docker {
    param([string[]]$Arguments)
    $script:calls += 1
    if ($Arguments.Count -ne 4 -or $Arguments[0] -ne 'inspect' -or $Arguments[1] -ne '--format' -or $Arguments[2] -cne '{{json .Config.Labels}}' -or $Arguments[3] -ne $script:testId) {
        throw 'Unexpected inspect argument contract.'
    }
    if ($Arguments[2].Contains('"')) { throw 'Embedded native quotes reintroduced.' }
    return $script:labelJson
}
function Assert-Rejected {
    param([string]$Json)
    $script:labelJson = $Json
    $rejected = $false
    try { Assert-ProjectLocation } catch {
        if (-not $_.Exception.Message.StartsWith('Another copy of this VM project')) { throw }
        $rejected = $true
    }
    if (-not $rejected) { throw 'An unowned/mismatched directory was accepted.' }
}
$script:root = 'C:\Arena VM Files\Linux'
$script:labelJson = @{ 'com.docker.compose.project.working_dir' = $script:root } | ConvertTo-Json -Compress
Assert-ProjectLocation
$script:labelJson = @{ 'com.docker.compose.project.working_dir' = 'c:\arena vm files\linux\' } | ConvertTo-Json -Compress
Assert-ProjectLocation
Assert-Rejected (@{ 'com.docker.compose.project.working_dir' = 'C:\Other VM\Linux' } | ConvertTo-Json -Compress)
Assert-Rejected '{}'
Assert-Rejected 'null'
$script:testId = ''
$before = $script:calls
Assert-ProjectLocation
if ($script:calls -ne $before) { throw 'Inspect was called for an absent machine.' }
Write-Host 'PASS: 6 mocked location-guard cases. No Docker/VM runtime was tested.'
