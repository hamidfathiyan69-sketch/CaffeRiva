# Clipboard add-on 1.0.1. Run ONLY after guest shutdown; never deletes VM data.
[CmdletBinding()]
param([string]$ProjectRoot = $PSScriptRoot)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$lock = $null
$pending = $null

function Get-ClipboardArguments {
    return '-chardev qemu-vdagent,id=arena_clipboard,clipboard=on,mouse=off -device virtio-serial-pci,id=arena_clipboard_serial -device virtserialport,bus=arena_clipboard_serial.0,chardev=arena_clipboard,name=com.redhat.spice.0'
}
function ConvertTo-ClipboardUi {
    param([string]$Text)
    $old = 'await UI.rfb.sendText(text);'
    $new = 'UI.rfb.clipboardPasteFrom(text);'
    if ($Text.Contains($old)) {
        if ([regex]::Matches($Text, [regex]::Escape($old)).Count -ne 1) { throw 'Unexpected noVNC send handler; no configuration was applied.' }
        $Text = $Text.Replace($old, $new)
    } elseif (-not $Text.Contains($new)) {
        throw 'Unsupported noVNC UI. Its send handler must be reviewed before patching.'
    }
    # Update the panel hint at runtime, without mounting vnc.html. Upstream's
    # audio.sh must be able to sed -i (rename) that HTML during every startup.
    $marker = '// Arena text clipboard hint'
    $anchor = 'openClipboardPanel() {'
    if (-not $Text.Contains($marker)) {
        if ([regex]::Matches($Text, [regex]::Escape($anchor)).Count -ne 1) { throw 'Unsupported noVNC clipboard panel.' }
        $hint = "openClipboardPanel() {`n        $marker`n        const hint = document.querySelector('#noVNC_clipboard .noVNC_subheading');`n        if (hint) { hint.textContent = 'Send sets the Linux clipboard; paste inside Linux. Copied Linux text appears here: select it and press Ctrl+C for Windows. Text only.'; }"
        $Text = $Text.Replace($anchor, $hint)
    }
    return $Text
}
function Set-ClipboardCompose {
    param($Compose)
    if ($Compose.name -ne 'arena-linux-vm') { throw 'Unexpected Compose project name.' }
    $machine = $Compose.services.machine
    if ($machine.environment.BOOT -ne 'mint') { throw 'Only the shipped Linux Mint configuration is supported.' }
    if (@($machine.ports).Count -ne 1 -or $machine.ports[0] -ne '127.0.0.1:8007:8006') { throw 'Unexpected viewer ports; keep the viewer local.' }
    $arguments = $machine.environment.PSObject.Properties['ARGUMENTS']
    if ($null -ne $arguments -and [string]$arguments.Value -notin @('', (Get-ClipboardArguments))) { throw 'Custom QEMU arguments found. They will not be overwritten.' }
    $mounts = @('./.clipboard/ui.js:/usr/share/novnc/app/ui.js:ro')
    # Accept and remove the add-on 1.0.0 HTML mount when migrating. Even a
    # writable single-file bind cannot support sed's atomic rename over it.
    $legacyMount = './.clipboard/vnc.html:/usr/share/novnc/vnc.html:ro'
    $base = @('./storage:/storage', './shared:/shared')
    foreach ($volume in @($machine.volumes)) {
        if ($volume -notin ($base + $mounts + @($legacyMount))) { throw 'Custom mounts found. Review them before enabling clipboard.' }
    }
    foreach ($volume in $base) {
        if ($volume -notin @($machine.volumes)) { throw 'Expected persistent storage/shared mounts are missing.' }
    }
    $machine.environment | Add-Member -MemberType NoteProperty -Name ARGUMENTS -Value (Get-ClipboardArguments) -Force
    $machine.volumes = $base + $mounts
}
function Assert-LocalPath {
    param([string]$Path)
    if (Test-Path -LiteralPath $Path) {
        if ((Get-Item -LiteralPath $Path -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Reparse/cloud path not supported: $Path" }
    }
}
function Invoke-ClipboardDocker {
    param([string[]]$Arguments)
    $errorFile = [IO.Path]::GetTempFileName()
    try {
        $previous = $ErrorActionPreference
        try {
            $ErrorActionPreference = 'Continue'
            $output = @(& docker @Arguments 2> $errorFile)
            $code = $LASTEXITCODE
        } finally { $ErrorActionPreference = $previous }
        if ($code -ne 0) { throw "Docker failed (exit $code): $([IO.File]::ReadAllText($errorFile))" }
        return $output
    } finally { Remove-Item -LiteralPath $errorFile -Force -ErrorAction SilentlyContinue }
}
function Get-OwnedStoppedContainer {
    param([string]$Id, [string]$Root)
    $inspection = ((Invoke-ClipboardDocker -Arguments @('inspect','--format','{{json .}}',$Id)) -join "`n") | ConvertFrom-Json
    $property = $inspection.Config.Labels.PSObject.Properties['com.docker.compose.project.working_dir']
    if ($null -eq $property -or [IO.Path]::GetFullPath([string]$property.Value).TrimEnd('\') -ine $Root) { throw 'Container belongs to another project directory. No container will be removed.' }
    if ($inspection.State.Status -notin @('exited','created') -or $inspection.State.Running) { throw 'Guest/container is still running. Shut down INSIDE Mint, then run STOP.cmd before retrying.' }
    return $inspection
}
try {
    if ($env:OS -ne 'Windows_NT') { throw 'This add-on targets the Windows-hosted Linux Mint kit.' }
    $root = [IO.Path]::GetFullPath($ProjectRoot).TrimEnd('\')
    $ancestor = $root
    while ($ancestor) {
        Assert-LocalPath $ancestor
        $next = Split-Path $ancestor -Parent
        if ($next -eq $ancestor) { break }
        $ancestor = $next
    }
    foreach ($name in @('project.json','compose.yaml','.env','storage','storage\mint','storage\mint\data.img','.clipboard')) { Assert-LocalPath (Join-Path $root $name) }
    if (Test-Path -LiteralPath (Join-Path $root '.restore-in-progress')) { throw 'An interrupted restore must be resolved before configuring clipboard.' }
    $config = Get-Content -LiteralPath (Join-Path $root 'project.json') -Raw | ConvertFrom-Json
    if ($config.kind -ne 'linux' -or $config.name -ne 'arena-linux-vm') { throw 'Not the Linux Mint kit.' }
    $disk = Get-Item -LiteralPath (Join-Path $root 'storage\mint\data.img')
    if ($disk.Length -le 0 -or -not (Test-Path -LiteralPath (Join-Path $root 'storage\mint\boot.iso.disabled'))) { throw 'Complete installation and eject the installer before enabling clipboard.' }
    if (-not (Get-Command docker -ErrorAction SilentlyContinue)) {
        foreach ($bin in @("$env:LOCALAPPDATA\Programs\DockerDesktop\resources\bin", "$env:ProgramFiles\Docker\Docker\resources\bin")) {
            if (Test-Path -LiteralPath (Join-Path $bin 'docker.exe')) { $env:Path = "$bin;$env:Path"; break }
        }
    }
    $lock = [IO.File]::Open((Join-Path $root '.vm-operation.lock'),[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
    $composePath = Join-Path $root 'compose.yaml'
    $original = [IO.File]::ReadAllBytes($composePath)
    $compose = [Text.Encoding]::UTF8.GetString($original).TrimStart([char]0xFEFF) | ConvertFrom-Json
    if ($compose.services.machine.image -ne $config.image) { throw 'Unexpected runtime image configuration.' }
    Set-ClipboardCompose $compose
    $ids = @(Invoke-ClipboardDocker -Arguments @('ps','--all','--quiet','--filter','label=com.docker.compose.project=arena-linux-vm','--filter','label=com.docker.compose.service=machine'))
    $ids = @($ids | Where-Object { $_ -match '^[a-f0-9]{12,64}$' })
    if ($ids.Count -ne 1) { throw 'Expected one existing stopped VM container. Do not recreate disks; inspect STATUS first.' }
    $id = $ids[0]
    $inspection = Get-OwnedStoppedContainer -Id $id -Root $root
    # Probe the SAME locally cached image, without network, devices, guest boot or a pull.
    $backends = (Invoke-ClipboardDocker -Arguments @('run','--rm','--pull','never','--network','none','--entrypoint','qemu-system-x86_64',$inspection.Image,'-chardev','help')) -join "`n"
    if ($backends -notmatch '(?m)^\s*qemu-vdagent\s*$') { throw 'This QEMU image does not advertise qemu-vdagent. No configuration was changed.' }
    Write-Host 'Clipboard shares text with the guest. Never use this with an untrusted guest or copy secrets unnecessarily.'
    if ((Read-Host 'Confirm Mint is shut down. Type CLIPBOARD to enable text sharing and replace ONLY its stopped runtime container') -cne 'CLIPBOARD') { throw 'Cancelled.' }
    $assets = Join-Path $root '.clipboard'
    New-Item -ItemType Directory -Path $assets -Force | Out-Null
    $ui = Join-Path $assets 'ui.js'
    Assert-LocalPath $ui
    # docker cp works on stopped containers; retain upstream license headers.
    $token = [Guid]::NewGuid().ToString('N')
    $rawUi = Join-Path $assets ("ui-$token.tmp")
    try {
        Invoke-ClipboardDocker -Arguments @('cp',"${id}:/usr/share/novnc/app/ui.js",$rawUi) | Out-Null
        $patchedUi = ConvertTo-ClipboardUi ([IO.File]::ReadAllText($rawUi))
        $utf8 = New-Object Text.UTF8Encoding($false)
        [IO.File]::WriteAllText($ui, $patchedUi, $utf8)
    } finally {
        foreach ($path in @($rawUi)) { if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Force } }
    }
    $pending = Join-Path $assets ("compose-$token.json")
    [IO.File]::WriteAllText($pending, ($compose | ConvertTo-Json -Depth 30), (New-Object Text.UTF8Encoding($false)))
    Invoke-ClipboardDocker -Arguments @('compose','--project-directory',$root,'--env-file',(Join-Path $root '.env'),'-f',$pending,'-p','arena-linux-vm','config','--quiet') | Out-Null
    $backup = Join-Path $root ("compose.before-clipboard-$token.json")
    [IO.File]::WriteAllBytes($backup, $original)
    Get-OwnedStoppedContainer -Id $id -Root $root | Out-Null
    # No --force, --volumes, down, prune, or disk operations. A running container refuses rm.
    Invoke-ClipboardDocker -Arguments @('rm',$id) | Out-Host
    [IO.File]::WriteAllBytes($composePath, [IO.File]::ReadAllBytes($pending))
    Write-Host 'SUCCESS: Clipboard channel configured; only ui.js is overlaid. HTML remains writable inside the container. VM has NOT been started.'
    Write-Host "Original Compose saved at: $backup"
    Write-Host 'Start normally using the same project folder. Then hard-refresh the browser and use Clipboard -> Send.'
} catch {
    Write-Host ("FAILED: " + $_.Exception.Message) -ForegroundColor Red
    Write-Host 'Do not delete storage or reinstall. Send this error; any stopped-container removal preserves the guest disk.'
    exit 1
} finally {
    if ($pending -and (Test-Path -LiteralPath $pending)) { Remove-Item -LiteralPath $pending -Force -ErrorAction SilentlyContinue }
    if ($null -ne $lock) { $lock.Dispose() }
}
