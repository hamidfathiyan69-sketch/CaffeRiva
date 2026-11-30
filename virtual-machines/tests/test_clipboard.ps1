# Pure clipboard/configuration regression. No VM, Docker, or clipboard access.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$path = Join-Path $root 'linux\Enable-Clipboard.ps1'
$tokens = $null
$parseErrors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile($path, [ref]$tokens, [ref]$parseErrors)
if ($parseErrors.Count -gt 0) { throw 'Clipboard script parse failed.' }
foreach ($name in @('Get-ClipboardArguments','ConvertTo-ClipboardUi','Set-ClipboardCompose','Get-OwnedStoppedContainer')) {
    $functions = @($ast.FindAll({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name
    }, $true))
    if ($functions.Count -ne 1) { throw "Missing function: $name" }
    . ([scriptblock]::Create($functions[0].Extent.Text))
}
function Assert-Fails {
    param([scriptblock]$Operation)
    $failed = $false
    try { & $Operation | Out-Null } catch { $failed = $true }
    if (-not $failed) { throw 'An unsupported or unsafe configuration was accepted.' }
}
$fixture = "// upstream license`nawait UI.rfb.sendText(text);`nopenClipboardPanel() {`n// preserve this"
$patched = ConvertTo-ClipboardUi $fixture
if ($patched -notmatch 'UI.rfb.clipboardPasteFrom' -or $patched -match 'await UI.rfb.sendText' -or $patched -notmatch 'Arena text clipboard hint' -or -not $patched.StartsWith('// upstream license') -or -not $patched.EndsWith('// preserve this')) { throw 'Unexpected UI patch.' }
if ((ConvertTo-ClipboardUi $patched) -cne $patched) { throw 'UI patch is not idempotent.' }
Assert-Fails { ConvertTo-ClipboardUi 'unknown UI' }
Assert-Fails { ConvertTo-ClipboardUi ($fixture + $fixture) }
Assert-Fails { ConvertTo-ClipboardUi 'await UI.rfb.sendText(text); unknown panel' }
$source = Get-Content -LiteralPath (Join-Path $root 'linux\compose.yaml') -Raw
$compose = $source | ConvertFrom-Json
Set-ClipboardCompose $compose
$once = $compose | ConvertTo-Json -Depth 30
Set-ClipboardCompose $compose
if (($compose | ConvertTo-Json -Depth 30) -cne $once) { throw 'Compose configuration is not idempotent.' }
$machine = $compose.services.machine
if ($machine.volumes.Count -ne 3 -or $machine.environment.ARGUMENTS -notmatch 'clipboard=on,mouse=off' -or $machine.environment.ARGUMENTS -notmatch 'com.redhat.spice.0') { throw 'Clipboard connection or mounts missing.' }
# Migrate the failing 1.0.0 setup. HTML must NOT be a bind mount, even read-write:
# upstream audio.sh uses sed -i, which atomically renames over vnc.html.
$legacy = $source | ConvertFrom-Json
$legacy.services.machine.environment | Add-Member NoteProperty ARGUMENTS (Get-ClipboardArguments)
$legacy.services.machine.volumes += @('./.clipboard/ui.js:/usr/share/novnc/app/ui.js:ro', './.clipboard/vnc.html:/usr/share/novnc/vnc.html:ro')
Set-ClipboardCompose $legacy
if (($legacy | ConvertTo-Json -Depth 30) -cne $once) { throw 'Legacy HTML mount was not safely removed.' }
if (@($legacy.services.machine.volumes | Where-Object { $_ -like '*:/usr/share/novnc/vnc.html*' }).Count -ne 0) { throw 'HTML is still mounted.' }
# Removing only the added settings must exactly recover the original config.
$machine.environment.PSObject.Properties.Remove('ARGUMENTS')
$machine.volumes = @('./storage:/storage', './shared:/shared')
if (($compose | ConvertTo-Json -Depth 30) -cne (($source | ConvertFrom-Json) | ConvertTo-Json -Depth 30)) { throw 'Unrelated configuration changed.' }
foreach ($change in @('arguments','mount','port','boot')) {
    $bad = $source | ConvertFrom-Json
    switch ($change) {
        'arguments' { $bad.services.machine.environment | Add-Member NoteProperty ARGUMENTS '-device custom' }
        'mount' { $bad.services.machine.volumes += './other:/storage' }
        'port' { $bad.services.machine.ports = @('0.0.0.0:8007:8006') }
        'boot' { $bad.services.machine.environment.BOOT = 'other' }
    }
    Assert-Fails { Set-ClipboardCompose $bad }
}
$script:testRoot = 'E:\Arena-Linux-VM'
$script:inspect = [pscustomobject]@{
    Config = @{ Labels = @{ 'com.docker.compose.project.working_dir' = $script:testRoot } }
    State = @{ Status = 'exited'; Running = $false }
}
function Invoke-ClipboardDocker {
    param([string[]]$Arguments)
    if (($Arguments -join '|') -cne 'inspect|--format|{{json .}}|abcdef123456') { throw 'Unexpected inspect command.' }
    return ($script:inspect | ConvertTo-Json -Depth 10)
}
Get-OwnedStoppedContainer -Id 'abcdef123456' -Root $script:testRoot | Out-Null
$script:inspect.State.Status = 'running'
$script:inspect.State.Running = $true
Assert-Fails { Get-OwnedStoppedContainer -Id 'abcdef123456' -Root $script:testRoot }
$script:inspect.State.Status = 'exited'
$script:inspect.State.Running = $false
$script:inspect.Config.Labels['com.docker.compose.project.working_dir'] = 'C:\Other VM'
Assert-Fails { Get-OwnedStoppedContainer -Id 'abcdef123456' -Root $script:testRoot }
Write-Host 'PASS: clipboard transforms, idempotence, unchanged disk/ports/resources, and stopped-owner guards. No real clipboard tested.'
