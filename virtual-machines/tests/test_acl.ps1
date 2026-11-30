# Windows-only ACL regression. Uses a disposable temp directory; no Docker or VM.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$manager = Join-Path (Split-Path $PSScriptRoot -Parent) 'shared\Manage-VM.ps1'
$tokens = $null
$parseErrors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile($manager, [ref]$tokens, [ref]$parseErrors)
if ($parseErrors.Count -gt 0) { throw 'Manager parse failed.' }
foreach ($name in @('Assert-NotReparsePoint', 'New-PrivateAccessControl', 'Set-PrivateAccessControl', 'Set-PrivateDirectory')) {
    $definitions = @($ast.FindAll({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name
    }, $true))
    if ($definitions.Count -ne 1) { throw "Expected one definition: $name" }
    . ([scriptblock]::Create($definitions[0].Extent.Text))
}
function Assert-PrivateAcl {
    param([Security.AccessControl.FileSystemSecurity]$Acl, [switch]$Directory)
    if (-not $Acl.AreAccessRulesProtected) { throw 'DACL inheritance is enabled.' }
    $rules = @($Acl.GetAccessRules($true, $true, [Security.Principal.SecurityIdentifier]))
    if ($rules.Count -ne 2) { throw 'Expected exactly two access rules.' }
    $expected = @([Security.Principal.WindowsIdentity]::GetCurrent().User.Value, 'S-1-5-18')
    foreach ($rule in $rules) {
        if ($rule.IdentityReference.Value -notin $expected -or $rule.IsInherited -or
            $rule.AccessControlType -ne 'Allow' -or $rule.FileSystemRights -ne 'FullControl') {
            throw 'Unexpected private access rule.'
        }
        $flags = if ($Directory) { 'ContainerInherit, ObjectInherit' } else { 'None' }
        if ($rule.InheritanceFlags.ToString() -ne $flags) { throw 'Incorrect inheritance flags.' }
    }
}
foreach ($directory in @($false, $true)) {
    $acl = New-PrivateAccessControl -Directory:$directory
    Assert-PrivateAcl -Acl $acl -Directory:$directory
    # No owner/group/SACL section should be replayed by this descriptor.
    $otherSections = [Security.AccessControl.AccessControlSections]'Owner, Group, Audit'
    if ($acl.GetSecurityDescriptorSddlForm($otherSections)) { throw 'Non-DACL security sections found.' }
}
$testRoot = Join-Path ([IO.Path]::GetTempPath()) ('arena-acl-test-' + [Guid]::NewGuid().ToString('N'))
try {
    New-Item -ItemType Directory -Path $testRoot | Out-Null
    $owner = (Get-Acl -LiteralPath $testRoot).Owner
    Set-PrivateDirectory $testRoot
    Set-PrivateDirectory $testRoot  # Idempotent on an already protected directory.
    $result = Get-Acl -LiteralPath $testRoot
    Assert-PrivateAcl -Acl $result -Directory
    if ($result.Owner -ne $owner) { throw 'Directory owner was changed.' }
    $file = Join-Path $testRoot 'settings.tmp'
    [IO.File]::WriteAllText($file, 'non-secret test fixture')
    $fileOwner = (Get-Acl -LiteralPath $file).Owner
    Set-PrivateAccessControl -Path $file
    $fileResult = Get-Acl -LiteralPath $file
    Assert-PrivateAcl -Acl $fileResult
    if ($fileResult.Owner -ne $fileOwner) { throw 'File owner was changed.' }
    Move-Item -LiteralPath $file -Destination (Join-Path $testRoot 'settings.env')
    Assert-PrivateAcl -Acl (Get-Acl -LiteralPath (Join-Path $testRoot 'settings.env'))
    Write-Host 'PASS: fresh DACLs, directory repeat, file ACL/move, and unchanged owners. No VM tested.'
} finally {
    if (Test-Path -LiteralPath $testRoot) { Remove-Item -LiteralPath $testRoot -Recurse -Force }
}
