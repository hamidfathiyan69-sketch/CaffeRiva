# Native Mint launcher 1.0.0: existing disk only; never removes Docker Desktop.
[CmdletBinding()]
param(
    [ValidateSet('Inspect','Prepare','Start','Rollback')][string]$Action = 'Inspect',
    [string]$ProjectRoot = 'E:\Arena-Linux-VM',
    [string]$QemuPath = ''
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
. (Join-Path $PSScriptRoot 'Native.Common.ps1')
$lock = $null
$vm = $null

function Assert-Host {
    if ($env:OS -ne 'Windows_NT' -or [Environment]::Is64BitOperatingSystem -ne $true -or $env:PROCESSOR_ARCHITECTURE -ne 'AMD64') { throw 'Use 64-bit PowerShell on an Intel/AMD Windows host, not inside Mint/WSL.' }
    if ([int](Get-CimInstance Win32_OperatingSystem).BuildNumber -lt 22000) { throw 'This reviewed profile targets Windows 11 x64.' }
}
function Assert-QemuReady {
    param([string]$Executable)
    $version = Invoke-NativeProbe -Executable $Executable -Arguments @('--version')
    if ($version.Code -ne 0 -or $version.Output -notmatch 'version ([0-9]+)\.([0-9]+)') { throw 'Could not read native QEMU version.' }
    if ([int]$matches[1] -lt 9 -or ([int]$matches[1] -eq 9 -and [int]$matches[2] -lt 2)) { throw 'QEMU >= 9.2 is required by this helper. Install/update the native x64 build.' }
    $display = Invoke-NativeProbe -Executable $Executable -Arguments @('-display','help')
    if ($display.Code -ne 0 -or $display.Output -notmatch '(?m)^gtk\s*$') { throw 'This QEMU build has no GTK native window support. See README; do not use a guessed display mode.' }
    $accelerators = Invoke-NativeProbe -Executable $Executable -Arguments @('-accel','help')
    if ($accelerators.Code -ne 0 -or $accelerators.Output -notmatch '(?m)^whpx\s*$') { throw 'WHPX accelerator is unavailable in this native QEMU build.' }
    # WHPX initialization with no VM disk/NVRAM; -S executes no BIOS/guest instructions.
    $probe = Invoke-NativeProbe -Executable $Executable -Arguments @('-nodefaults','-machine','q35,smm=off','-accel','whpx,kernel-irqchip=off','-cpu','qemu64','-m','128M','-S','-display','none','-serial','none','-monitor','stdio') -InputText 'quit'
    if ($probe.Code -ne 0) { throw "WHPX initialization failed (no guest disk was opened). Enable Windows Hypervisor Platform and reboot if needed. $($probe.Output)" }
    return $version.Output.Split("`n")[0]
}
function Read-Owner {
    if (-not (Test-Path -LiteralPath $script:ownerPath -PathType Leaf)) { throw 'Run Prepare first while Docker is still installed; no native owner record exists.' }
    Assert-RealPath $script:ownerPath
    $owner = [IO.File]::ReadAllText($script:ownerPath) | ConvertFrom-Json
    if ($owner.version -ne 1 -or $owner.root -ne $script:root) { throw 'Native owner record belongs to another folder/version. Do not move/delete it.' }
    return $owner
}
function Test-ManagerGuard {
    param($Owner)
    $manager = Join-Path $script:root 'Manage-VM.ps1'
    if (-not (Test-Path -LiteralPath $manager -PathType Leaf)) { throw 'Original manager is missing; inspect manually.' }
    Assert-RealPath $manager
    $text = [IO.File]::ReadAllText($manager)
    if (-not $text.Contains($script:NativeGuard)) { throw 'Docker manager safety guard is missing. Native boot refused.' }
    $unguarded = Get-UnguardedManagerText $text
    $bytes = (New-Object Text.UTF8Encoding($false)).GetBytes($unguarded)
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $hash = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-','').ToLowerInvariant() } finally { $sha.Dispose() }
    if ($hash -ne $Owner.originalManagerHash) { throw 'Manager has unrelated changes. Do not bypass its guard; review manually.' }
}
function Assert-HostResources {
    param($Settings)
    $os = Get-CimInstance Win32_OperatingSystem
    $available = [long]$os.FreePhysicalMemory * 1024
    if ($available -lt (($Settings.RamGiB + 1) * [long]1073741824)) { throw 'Not enough AVAILABLE RAM for the guest plus 1 GiB reserve. Close applications or quit Docker Desktop after Prepare, then retry. No RAM setting was changed.' }
    if ($Settings.Cpus -gt [Environment]::ProcessorCount) { throw 'Requested VM_CPUS exceeds host logical CPU count.' }
}

try {
    Assert-Host
    $script:root = [IO.Path]::GetFullPath($ProjectRoot).TrimEnd('\')
    if ($script:root -notmatch '^[A-Za-z]:\\' -or $script:root -match '[,"\r\n]') { throw 'Use a local drive path without comma, quote or newline (spaces are supported).' }
    Assert-RealPath $script:root
    $configFile = Join-Path $script:root 'project.json'
    Assert-RealPath $configFile
    $config = [IO.File]::ReadAllText($configFile) | ConvertFrom-Json
    if ($config.kind -ne 'linux' -or $config.name -ne 'arena-linux-vm' -or $config.image -ne 'qemux/qemu:7.50') { throw 'Not the reviewed installed Arena Linux Mint project.' }
    $settings = Get-NativeSettings $script:root
    $state = Join-Path $script:root '.native'
    Assert-RealPath $state
    if (-not (Test-Path -LiteralPath $state)) { New-Item -ItemType Directory -Path $state | Out-Null }
    Set-NativePrivate -Path $state -Directory
    $script:ownerPath = Join-Path $state 'owner.json'
    $lockPath = Join-Path $script:root '.vm-operation.lock'
    Assert-RealPath $lockPath
    $lock = [IO.File]::Open($lockPath, [IO.FileMode]::OpenOrCreate, [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)

    if ($Action -eq 'Inspect') {
        $qemu = ''; $qemuNote = ''
        try { $qemu = Get-QemuExecutable $QemuPath; $qemuNote = (Invoke-NativeProbe -Executable $qemu -Arguments @('--version')).Output.Split("`n")[0] } catch { $qemuNote = $_.Exception.Message }
        $dockerNote = ''; $containerState = ''; $containerExit = $null
        try { $container = Get-OwnedContainer $script:root; $containerState = $container.State.Status; $containerExit = $container.State.ExitCode; $dockerNote = 'Original container ownership verified.' } catch { $dockerNote = $_.Exception.Message }
        $files = @()
        foreach ($directory in @((Join-Path $script:root 'storage'),(Join-Path $script:root 'storage\mint'))) {
            if (Test-Path -LiteralPath $directory -PathType Container) {
                Assert-RealPath $directory
                $files += @(Get-ChildItem -LiteralPath $directory -File -Force | Select-Object -Property @('Name','Length','Attributes'))
            }
        }
        $drives = @()
        foreach ($name in @([IO.Path]::GetPathRoot($script:root),[IO.Path]::GetPathRoot($env:SystemRoot)) | Select-Object -Unique) {
            $drive = New-Object IO.DriveInfo($name)
            $drives += [pscustomobject]@{ Drive=$name; FreeGiB=[Math]::Round($drive.AvailableFreeSpace / 1073741824,2); Format=$drive.DriveFormat }
        }
        $report = [ordered]@{ helperVersion='1.0.0'; timestampUtc=[DateTime]::UtcNow.ToString('o'); root=$script:root; settings=$settings;
            hostBuild=(Get-CimInstance Win32_OperatingSystem).BuildNumber; freeRamGiB=[Math]::Round(((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1048576),2);
            drives=$drives; nativeQemu=$qemu; qemuStatus=$qemuNote; dockerStatus=$dockerNote; containerState=$containerState; containerExitCode=$containerExit; storageFiles=$files;
            nativeOwnerExists=(Test-Path -LiteralPath $script:ownerPath); backupCreated=$false; guestBootTested=$false;
            note='Metadata only; no guest disk opened/written, no VM stopped or deleted. Review paths before sharing. Inspect is not a migration readiness certificate.' }
        Write-NativeJson -Path (Join-Path $state 'inspection.json') -Value $report
        $report | ConvertTo-Json -Depth 8 | Write-Host
        Write-Host "Inspection saved: $state\inspection.json"
        exit 0
    }

    Assert-NoQemuProcess
    if (Test-Path -LiteralPath (Join-Path $script:root '.restore-in-progress')) { throw 'An interrupted restore marker exists. Native operations refused; no marker will be removed.' }
    if ($Action -eq 'Rollback') {
        $owner = Read-Owner
        Assert-DockerUnavailableOrDetached -Root $script:root -AllowOriginalStopped
        # Exclusive probes only; no data is modified. All VMs must remain off.
        foreach ($path in @((Join-Path $script:root 'storage\mint\data.img'), (Join-Path $script:root 'storage\mint\uefi.vars'))) {
            Assert-RealPath $path
            $probeFile = [IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::None)
            $probeFile.Dispose()
        }
        $manager = Join-Path $script:root 'Manage-VM.ps1'
        Assert-RealPath $manager
        $current = [IO.File]::ReadAllText($manager)
        if ($current.Contains($script:NativeGuard)) { Test-ManagerGuard $owner; $restored = Get-UnguardedManagerText $current }
        elseif ((Get-FileHash -LiteralPath $manager -Algorithm SHA256).Hash -eq $script:OriginalManagerHash) { $restored = $current }
        else { throw 'Unexpected manager content; no automatic rollback.' }
        if ((Read-Host 'All VMs must be off. Enable Docker launchers again, keeping disk/NVRAM as they are? Type ROLLBACK') -cne 'ROLLBACK') { throw 'Cancelled.' }
        Write-ManagerAtomic -Path $manager -Text $restored
        Remove-Item -LiteralPath $script:ownerPath
        Write-Host 'Launcher rollback completed. This does NOT undo guest-disk or NVRAM writes. Start Docker Desktop and use original START.cmd only after native QEMU is fully closed.'
        exit 0
    }

    $executable = Get-QemuExecutable $QemuPath
    $qemuVersion = Assert-QemuReady $executable
    $layout = Get-NativeLayout -Root $script:root -Settings $settings
    if ($Action -eq 'Prepare') {
        if (Test-Path -LiteralPath $script:ownerPath) { throw 'Native preparation/ownership already exists. Use Inspect, Start or Rollback; do not delete the marker.' }
        $container = Get-OwnedContainer $script:root
        if ($container.State.Status -ne 'exited' -or [int]$container.State.ExitCode -ne 0) { throw 'Guest must have shut down cleanly: expected exited with code 0. Shut down from Mint first; do not force-stop or kill it.' }
        Assert-NoStorageContainer -Root $script:root -AllowedStoppedId $container.Id
        $manager = Join-Path $script:root 'Manage-VM.ps1'
        Assert-RealPath $manager
        if ((Get-FileHash -LiteralPath $manager -Algorithm SHA256).Hash -ne $script:OriginalManagerHash) { throw 'Installed manager is not the exact reviewed 1.0.4 file. Run Inspect and review; it will not be overwritten.' }
        $macFile = Join-Path $script:root 'storage\mint\qemu.mac'
        $mac = '52:54:00:43:41:46'
        if (Test-Path -LiteralPath $macFile -PathType Leaf) { Assert-RealPath $macFile; $mac = [IO.File]::ReadAllText($macFile).Trim() }
        [void](Get-NativeBootArguments -Layout $layout -Settings $settings -Mac $mac)
        Write-Host "Native QEMU: $qemuVersion"
        Write-Host "Existing disk (NO copy/convert/resize): $($layout.Disk)"
        Write-Host 'No backup will be made, at your request. Native boot writes to the original disk and NVRAM.'
        Write-Host 'Only the stopped container is removed; Docker Desktop, image, storage, settings and shared files are NOT deleted.'
        Write-Host 'Original Docker manager receives a reversible native-owner guard. Clipboard and 9p shared-folder are NOT carried over in this first native profile.'
        if ((Read-Host 'Accept no-backup risk and prepare native ownership? Type NATIVE-NO-BACKUP') -cne 'NATIVE-NO-BACKUP') { throw 'Cancelled. No container or manager changed.' }
        # Recheck after user confirmation, before the ownership transition.
        $again = Get-OwnedContainer $script:root
        if ($again.Id -ne $container.Id -or $again.State.Status -ne 'exited' -or [int]$again.State.ExitCode -ne 0) { throw 'Container state changed during confirmation. No transition performed.' }
        Assert-NoStorageContainer -Root $script:root -AllowedStoppedId $container.Id
        $owner = [ordered]@{ version=1; root=$script:root; phase='preparing'; originalManagerHash=$script:OriginalManagerHash;
            diskBytes=$layout.DiskBytes; romHash=$layout.RomHash; varsBytes=$layout.VarsBytes; mac=$mac; backupCreated=$false; guestBootTested=$false; timestampUtc=[DateTime]::UtcNow.ToString('o') }
        Write-NativeJson -Path $script:ownerPath -Value $owner
        $guarded = Get-GuardedManagerText ([IO.File]::ReadAllText($manager))
        Write-ManagerAtomic -Path $manager -Text $guarded
        Test-ManagerGuard ([pscustomobject]$owner)
        [void](Invoke-NativeDocker -Arguments @('rm',$container.Id))
        Assert-NoStorageContainer $script:root
        $owner.phase = 'prepared'
        Write-NativeJson -Path $script:ownerPath -Value $owner
        Write-Host 'Prepared, NOT boot-tested. Quit Docker Desktop to release its RAM, then run START-NATIVE.cmd. Do NOT uninstall Docker yet.'
        exit 0
    }

    $owner = Read-Owner
    if ($owner.phase -ne 'prepared') { throw 'Preparation was interrupted. Use Inspect and Rollback; do not boot or delete the ownership record.' }
    Test-ManagerGuard $owner
    if ($owner.diskBytes -ne $layout.DiskBytes -or $owner.romHash -ne $layout.RomHash -or $owner.varsBytes -ne $layout.VarsBytes) { throw 'Disk size/firmware no longer matches the prepared profile. No resize or firmware replacement attempted.' }
    Assert-DockerUnavailableOrDetached $script:root
    Assert-HostResources $settings
    foreach ($path in @($layout.Disk,$layout.Vars)) {
        $probeFile = [IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::None)
        $probeFile.Dispose()
    }
    $bootArguments = Get-NativeBootArguments -Layout $layout -Settings $settings -Mac $owner.mac
    Write-Host 'Native boot uses the ORIGINAL disk and NVRAM, without a backup. Shut down from the Mint menu. Keep this console open; do not use taskkill or close the QEMU window to stop it.'
    Write-Host 'Internet uses user-mode NAT; no host ports, browser console, clipboard integration or 9p share are exposed by this profile.'
    if ((Read-Host 'Boot the existing Mint disk now? Type START') -cne 'START') { throw 'Cancelled.' }
    Assert-NoQemuProcess
    Assert-DockerUnavailableOrDetached $script:root
    $startInfo = New-Object Diagnostics.ProcessStartInfo
    $startInfo.FileName = $executable
    $startInfo.Arguments = Join-NativeArguments $bootArguments
    $startInfo.UseShellExecute = $false
    $vm = New-Object Diagnostics.Process
    $vm.StartInfo = $startInfo
    [void]$vm.Start()
    $vm.WaitForExit()
    if ($vm.ExitCode -ne 0) { throw "QEMU exited with code $($vm.ExitCode). Do NOT reinstall or format Mint. Keep Docker installed and send the console error." }
    Write-Host 'QEMU exited normally. This alone does not verify guest files or boot success. Docker has not been uninstalled.'
} catch {
    Write-Host ('FAILED: ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
} finally {
    # Never kill a guest on a script error; ownership guard stays in place.
    if ($vm) { if (-not $vm.HasExited) { Write-Warning 'QEMU is still running. Shut down inside Mint; the native owner guard remains.' }; $vm.Dispose() }
    if ($lock) { $lock.Dispose() }
}
