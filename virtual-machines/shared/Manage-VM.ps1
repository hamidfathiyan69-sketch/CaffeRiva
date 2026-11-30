# Manager 1.0.4 - Windows PowerShell 5.1 / PowerShell 7.
# No host installation or elevation is performed.
[CmdletBinding()]
param(
    [ValidateSet('Start','Stop','Check','Status','Logs','Open','Backup','Restore','FinishInstall','Detach')]
    [string]$Action = 'Start',
    [Parameter(Mandatory=$true)][string]$ProjectRoot
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$lock = $null

function Invoke-Docker {
    param(
        [Parameter(Mandatory=$true)][string[]]$Arguments,
        [switch]$IncludeStandardError
    )
    # A file avoids PowerShell 5 treating native stderr progress as a terminating error.
    $errorFile = [IO.Path]::GetTempFileName()
    try {
        $previousPreference = $ErrorActionPreference
        try {
            $ErrorActionPreference = 'Continue'
            $output = @(& docker @Arguments 2> $errorFile)
            $code = $LASTEXITCODE
        } finally { $ErrorActionPreference = $previousPreference }
        if ($code -ne 0) {
            $detail = [IO.File]::ReadAllText($errorFile)
            # Do not echo command arguments: they may eventually contain sensitive data.
            throw "Docker command failed (exit $code). $detail"
        }
        # Docker logs can place guest failures on stderr even when the CLI exits 0.
        if ($IncludeStandardError) {
            $detail = [IO.File]::ReadAllText($errorFile)
            if ($detail) { $output += @('--- captured stderr (use timestamps for ordering) ---', $detail) }
        }
        return $output
    } finally { Remove-Item -LiteralPath $errorFile -Force -ErrorAction SilentlyContinue }
}
function Invoke-Compose {
    param([string[]]$Arguments)
    $base = @('compose','--project-directory',$script:root,'--env-file',(Join-Path $script:root '.env'),'-f',(Join-Path $script:root 'compose.yaml'),'-p',$script:config.name)
    Invoke-Docker -Arguments ($base + $Arguments)
}
function Assert-NotReparsePoint {
    param([string]$Path)
    if (Test-Path -LiteralPath $Path) {
        $item = Get-Item -LiteralPath $Path -Force
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Symlinks, junctions and cloud placeholders are not supported: $Path" }
    }
}
function New-PrivateAccessControl {
    param([switch]$Directory)
    # A fresh descriptor marks ONLY the DACL for writing. Reusing Get-Acl can
    # replay owner/group/audit sections and demand SeSecurityPrivilege on PS 5.1.
    # Preserve the existing owner and SACL; never request elevation or take ownership.
    $acl = if ($Directory) { New-Object Security.AccessControl.DirectorySecurity } else { New-Object Security.AccessControl.FileSecurity }
    $acl.SetAccessRuleProtection($true, $false)
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent().User
    $inherit = if ($Directory) { [Security.AccessControl.InheritanceFlags]'ContainerInherit, ObjectInherit' } else { [Security.AccessControl.InheritanceFlags]::None }
    $propagation = [Security.AccessControl.PropagationFlags]::None
    $acl.AddAccessRule((New-Object Security.AccessControl.FileSystemAccessRule($identity,'FullControl',$inherit,$propagation,'Allow')))
    $system = New-Object Security.Principal.SecurityIdentifier('S-1-5-18')
    $acl.AddAccessRule((New-Object Security.AccessControl.FileSystemAccessRule($system,'FullControl',$inherit,$propagation,'Allow')))
    return $acl
}
function Set-PrivateAccessControl {
    param([string]$Path, [switch]$Directory)
    Assert-NotReparsePoint $Path
    $acl = New-PrivateAccessControl -Directory:$Directory
    # Bypass the Set-Acl provider: it can persist all descriptor sections even
    # with a fresh DACL. Direct .NET persistence writes only modified sections.
    if ($PSVersionTable.PSVersion.Major -le 5) {
        if ($Directory) { [IO.Directory]::SetAccessControl($Path, $acl) }
        else { [IO.File]::SetAccessControl($Path, $acl) }
    } else {
        $item = Get-Item -LiteralPath $Path -Force
        [IO.FileSystemAclExtensions]::SetAccessControl($item, $acl)
    }
}
function Set-PrivateDirectory {
    param([string]$Path)
    Assert-NotReparsePoint $Path
    New-Item -ItemType Directory -Path $Path -Force | Out-Null
    Set-PrivateAccessControl -Path $Path -Directory
}
function Read-Settings {
    $envPath = Join-Path $script:root '.env'
    if (-not (Test-Path -LiteralPath $envPath)) { throw 'Run START.cmd first to initialize settings.' }
    Assert-NotReparsePoint $envPath
    $values = @{}
    foreach ($line in [IO.File]::ReadAllLines($envPath)) {
        if ($line -match '^([A-Z_]+)=(.*)$') { $values[$matches[1]] = $matches[2] }
    }
    foreach ($key in @('VM_RAM','VM_CPUS','VM_DISK')) { if (-not $values.ContainsKey($key)) { throw "Missing $key in .env." } }
    if ($values.VM_RAM -notmatch '^[1-9][0-9]?G$') { throw 'VM_RAM must be an integer in G, for example 4G.' }
    if ($values.VM_CPUS -notmatch '^([1-9]|[12][0-9]|3[0-2])$') { throw 'VM_CPUS must be between 1 and 32.' }
    if ($values.VM_DISK -notmatch '^[1-9][0-9]{1,3}G$') { throw 'VM_DISK must be a disk size such as 64G. Do not shrink an existing disk.' }
    if ($script:config.kind -eq 'windows' -and $values.VM_PASSWORD -notmatch '^[A-Za-z0-9]{24,128}$') { throw 'VM_PASSWORD must have 24-128 alphanumeric characters. Keep the generated password; use Windows Settings to change the guest login later.' }
    # Compose otherwise gives inherited shell values precedence over the validated file.
    foreach ($key in @('VM_RAM','VM_CPUS','VM_DISK','VM_PASSWORD')) {
        if ($values.ContainsKey($key)) { [Environment]::SetEnvironmentVariable($key, $values[$key], 'Process') }
    }
}
function Initialize-Settings {
    Set-PrivateDirectory (Join-Path $script:root 'secrets')
    $envPath = Join-Path $script:root '.env'
    if (-not (Test-Path -LiteralPath $envPath)) {
        $existingDisk = Join-Path $script:root 'storage'
        if ((Test-Path -LiteralPath $existingDisk) -and @(Get-ChildItem -LiteralPath $existingDisk -Force).Count -gt 0) { throw 'Existing VM data found but .env is missing. Restore your original settings/credentials from backup; a new guest password must not be generated for an existing disk.' }
        $lines = @('VM_RAM=4G','VM_CPUS=2','VM_DISK=64G')
        if ($script:config.kind -eq 'windows') {
            $bytes = New-Object byte[] 24
            $rng = [Security.Cryptography.RandomNumberGenerator]::Create()
            try { $rng.GetBytes($bytes) } finally { $rng.Dispose() }
            # Fixed mixed-case prefix satisfies Windows policy; entropy is in the random suffix.
            $password = 'Aa9' + (($bytes | ForEach-Object { $_.ToString('x2') }) -join '')
            $lines += "VM_PASSWORD=$password"
            [IO.File]::WriteAllText((Join-Path $script:root 'secrets\WINDOWS-LOGIN.txt'), "Username: ArenaUser`r`nPassword: $password`r`nThis credential is for the guest Windows, not your Dell account.`r`n")
        }
        # Store privately first, then copy with a protected ACL before revealing any credential.
        $privateEnv = Join-Path $script:root 'secrets\settings.tmp'
        [IO.File]::WriteAllLines($privateEnv, $lines, (New-Object Text.UTF8Encoding($false)))
        Set-PrivateAccessControl -Path $privateEnv
        Move-Item -LiteralPath $privateEnv -Destination $envPath
    }
    Read-Settings
}
function Assert-DockerHost {
    if (-not (Get-Command docker -ErrorAction SilentlyContinue)) { throw 'Docker Desktop is missing. Install it from https://www.docker.com/products/docker-desktop/ and enable the WSL 2 Linux-container engine.' }
    $info = ((Invoke-Docker -Arguments @('info','--format','{{json .}}')) -join "`n") | ConvertFrom-Json
    if ($info.OSType -ne 'linux') { throw 'Switch Docker Desktop to Linux containers. Windows containers cannot run these projects.' }
    if ($info.Architecture -notin @('x86_64','amd64')) { throw 'These packages target x86-64 Intel/AMD Dell computers, not ARM Windows.' }
    Invoke-Docker -Arguments @('compose','version') | Out-Host
    if ([int](Get-CimInstance Win32_OperatingSystem).BuildNumber -lt 22000) { throw 'This Docker-based VM setup requires Windows 11 with nested virtualization. Windows 10 Docker Desktop does not expose KVM. See README-FA.md for alternatives.' }
    $ram = (Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1073741824
    if ($ram -lt 12) { Write-Warning 'Less than 12 GB host RAM detected. A 4 GB guest may leave too little memory for Windows and Docker. 16 GB host RAM is recommended; do not run both VMs together on a low-memory laptop.' }
}
function Get-DiskSpacePlan {
    param(
        [long]$RequestedBytes,
        [long]$InitialReserveBytes,
        [switch]$HasExistingDisk,
        [long]$ExistingBytes = 0,
        [switch]$CreditExistingAllocation
    )
    if ($RequestedBytes -le 0 -or $InitialReserveBytes -lt 0) { throw 'Invalid disk-space budget.' }
    $reserve = [long]4294967296 # 4 GiB operational floor, not a capacity guarantee.
    if (-not $HasExistingDisk) {
        return [pscustomobject]@{ RequiredBytes = $RequestedBytes + [Math]::Max($reserve, $InitialReserveBytes); Phase = 'create' }
    }
    if ($ExistingBytes -le 0) { throw 'Existing disk is empty. Do not recreate or delete it automatically.' }
    if ($ExistingBytes -gt $RequestedBytes) { throw 'VM_DISK is smaller than the existing raw disk. Shrinking is not supported; restore the original setting.' }
    if (-not $CreditExistingAllocation) {
        # Logical length is NOT physical allocation for sparse/compressed images.
        return [pscustomobject]@{ RequiredBytes = $RequestedBytes + $reserve; Phase = 'unverified allocation' }
    }
    $growth = $RequestedBytes - $ExistingBytes
    $phase = if ($growth -gt 0) { 'grow existing raw disk' } else { 'resume existing raw disk' }
    return [pscustomobject]@{ RequiredBytes = $growth + $reserve; Phase = $phase }
}
function Assert-Resources {
    $driveRoot = [IO.Path]::GetPathRoot($script:root)
    $drive = New-Object IO.DriveInfo($driveRoot)
    $required = [long]$script:config.minimumFreeGB * 1073741824
    $phase = 'configured startup minimum'
    # This layout is specific to the shipped BOOT=mint/raw Linux kit. Keep the
    # Windows policy unchanged; do not guess at custom or qcow2 disk layouts.
    if ($script:config.kind -eq 'linux') {
        $storage = Join-Path $script:root 'storage'
        $mint = Join-Path $storage 'mint'
        foreach ($path in @($storage, $mint)) { Assert-NotReparsePoint $path }
        foreach ($name in @('data.qcow2','data.raw')) {
            if (Test-Path -LiteralPath (Join-Path $mint $name)) { throw 'Custom disk format found. Review its allocation before starting; no disk was changed.' }
        }
        $diskPath = Join-Path $mint 'data.img'
        Assert-NotReparsePoint $diskPath
        $hasDisk = Test-Path -LiteralPath $diskPath -PathType Leaf
        $length = [long]0
        $credit = $false
        if ($hasDisk) {
            $disk = Get-Item -LiteralPath $diskPath -Force
            $length = $disk.Length
            $special = [IO.FileAttributes]'SparseFile, Compressed'
            $credit = $drive.DriveFormat -eq 'NTFS' -and -not ($disk.Attributes -band $special)
        } elseif (Test-Path -LiteralPath (Join-Path $mint 'boot.iso.disabled')) {
            throw 'Installer was disabled but data.img is missing. Do not create a replacement disk; locate the original.'
        }
        $requested = [long]($env:VM_DISK.TrimEnd('G')) * 1073741824
        $plan = Get-DiskSpacePlan -RequestedBytes $requested -InitialReserveBytes $required -HasExistingDisk:$hasDisk -ExistingBytes $length -CreditExistingAllocation:$credit
        $required = $plan.RequiredBytes
        $phase = $plan.Phase
    }
    $freeGB = [Math]::Round($drive.AvailableFreeSpace / 1073741824, 2)
    $requiredGB = [Math]::Round($required / 1073741824, 2)
    if ($drive.AvailableFreeSpace -lt $required) { throw "Not enough free space on $driveRoot for $phase. Need $requiredGB GiB free; have $freeGB GiB. No disk was resized or deleted. Free space or use a larger drive." }
    if ($drive.AvailableFreeSpace -lt ([long]$script:config.minimumFreeGB * 1073741824)) {
        Write-Warning "Only $freeGB GiB free on $driveRoot. The existing-disk reserve passed, but space is low. Avoid snapshots, backups on this drive, and large shared-folder copies; monitor host and guest free space."
    }
    Write-Host "Storage check: $phase; $freeGB GiB free, $requiredGB GiB required. Logical disk size alone does not prove a valid OS."
    $listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, [int]$script:config.port)
    try { $listener.Start() } catch { throw "Port $($script:config.port) is already in use. Run STATUS.cmd; do not start a second copy of this project." } finally { $listener.Stop() }
}
function Assert-Kvm {
    Write-Host 'Checking KVM and TUN in the actual Docker engine (the runtime image may be downloaded)...'
    try {
        Invoke-Docker -Arguments @('run','--rm','--network','none','--device','/dev/kvm','--device','/dev/net/tun','--entrypoint','/bin/sh',$script:config.image,'-c','test -c /dev/kvm && test -r /dev/kvm && test -w /dev/kvm && test -c /dev/net/tun') | Out-Host
    } catch { throw "KVM/TUN check failed. Enable CPU virtualization in BIOS and nested virtualization in a supported Windows 11 / WSL2 / Docker Desktop setup. A React page or changing an npm script cannot fix missing KVM. This launcher will not silently use unusably slow software emulation. Original error: $($_.Exception.Message)" }
}
function Get-MachineId {
    $ids = @(Invoke-Docker -Arguments @('ps','--all','--quiet','--filter',"label=com.docker.compose.project=$($script:config.name)",'--filter','label=com.docker.compose.service=machine'))
    $ids = @($ids | Where-Object { $_ -match '^[a-f0-9]{12,64}$' })
    if ($ids.Count -eq 0) { return '' }
    if ($ids.Count -ne 1) { throw 'Unexpected container count. Inspect with STATUS.cmd.' }
    return $ids[0]
}
function Get-MachineState {
    $id = Get-MachineId
    if (-not $id) { return 'absent' }
    return ((Invoke-Docker -Arguments @('inspect','--format','{{.State.Status}}',$id)) -join '').Trim()
}
function Assert-ProjectLocation {
    $id = Get-MachineId
    if (-not $id) { return }
    # Embedded quotes in a Go template are stripped by Windows PowerShell 5.1
    # native argument marshalling. Fetch label JSON without embedded quotes,
    # then look up the dotted label name inside PowerShell instead.
    $labelJson = (Invoke-Docker -Arguments @('inspect','--format','{{json .Config.Labels}}',$id)) -join "`n"
    $labels = $labelJson | ConvertFrom-Json
    $property = if ($null -ne $labels) { $labels.PSObject.Properties['com.docker.compose.project.working_dir'] } else { $null }
    $workingDir = if ($null -ne $property) { [string]$property.Value } else { '' }
    if (-not $workingDir -or [IO.Path]::GetFullPath($workingDir).TrimEnd('\') -ine $script:root) {
        throw "Another copy of this VM project already owns the container (directory: $workingDir). Shut down the guest, then run STOP.cmd and DETACH.cmd from THAT original directory before starting/moving/restoring this copy. No disk was changed."
    }
}
function Assert-Stopped {
    $state = Get-MachineState
    if ($state -notin @('absent','exited','created')) { throw "The VM must be fully stopped, not running/paused/restarting (current state: $state). Shut down the guest OS, then run STOP.cmd. No backup or restore was performed." }
}
function Get-BackupFiles {
    param([string]$Base)
    $paths = @((Join-Path $Base '.env'))
    foreach ($folder in @('storage','shared','secrets')) {
        $path = Join-Path $Base $folder
        if (Test-Path -LiteralPath $path) {
            Assert-NotReparsePoint $path
            $items = @(Get-ChildItem -LiteralPath $path -Recurse -Force)
            foreach ($item in $items) { Assert-NotReparsePoint $item.FullName }
            $paths += @($items | Where-Object { -not $_.PSIsContainer } | ForEach-Object { $_.FullName })
        }
    }
    foreach ($path in $paths) { Assert-NotReparsePoint $path; if (Test-Path -LiteralPath $path -PathType Leaf) { Get-Item -LiteralPath $path -Force } }
}
function Backup-Machine {
    Assert-Stopped
    if (-not (Test-Path -LiteralPath (Join-Path $script:root 'storage'))) { throw 'There is no VM disk to back up yet.' }
    $files = @(Get-BackupFiles $script:root)
    $total = ($files | Measure-Object Length -Sum).Sum
    $free = (New-Object IO.DriveInfo([IO.Path]::GetPathRoot($script:root))).AvailableFreeSpace
    if ($free -lt ($total + 1073741824)) { throw 'Insufficient space for a full backup. Sparse disks may expand to their logical size when copied. Use an external disk and the manual procedure in the README.' }
    $parent = Join-Path $script:root 'backups'
    Set-PrivateDirectory $parent
    $target = Join-Path $parent ((Get-Date).ToUniversalTime().ToString('yyyyMMdd-HHmmss') + '-' + [Guid]::NewGuid().ToString('N').Substring(0,8) + '.partial')
    Set-PrivateDirectory $target
    $manifest = @()
    Write-Host 'Copying the stopped VM disk and calculating SHA-256. This can take a long time.'
    foreach ($file in $files) {
        $relative = $file.FullName.Substring($script:root.Length + 1)
        $destination = Join-Path $target $relative
        New-Item -ItemType Directory -Path (Split-Path $destination -Parent) -Force | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $destination
        $sourceHash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
        $copyHash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
        if ($sourceHash -ne $copyHash) { throw 'Backup verification failed. The .partial backup is not a valid restore point.' }
        $manifest += @{ path=$relative.Replace('\','/'); size=$file.Length; sha256=$copyHash }
    }
    @{ schema=1; kind=$script:config.kind; image=$script:config.image; createdUtc=[DateTime]::UtcNow.ToString('o'); files=$manifest } | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $target 'backup.json') -Encoding UTF8
    $final = $target.Substring(0, $target.Length - '.partial'.Length)
    Move-Item -LiteralPath $target -Destination $final
    Write-Host "Verified backup saved to: $final"
    Write-Warning 'This backup includes passwords, browser profiles and personal files. Keep it private. A disk backup does not save running RAM state.'
}
function Restore-Machine {
    Assert-Stopped
    if ((Get-MachineState) -ne 'absent') { throw 'Detach the old stopped container with DETACH.cmd from its original project before restoring into a fresh copy. Disks are not removed by Detach.' }
    $backup = Read-Host 'Paste the full path of a completed backup directory (no quotes)'
    $backup = [IO.Path]::GetFullPath($backup)
    Assert-NotReparsePoint $backup
    if ($backup.EndsWith('.partial')) { throw 'Incomplete .partial backups cannot be restored.' }
    $manifest = Get-Content -LiteralPath (Join-Path $backup 'backup.json') -Raw | ConvertFrom-Json
    if ($manifest.schema -ne 1 -or $manifest.kind -ne $script:config.kind) { throw 'This backup belongs to a different project or schema.' }
    foreach ($folder in @('storage','shared','secrets')) {
        $path = Join-Path $script:root $folder
        Assert-NotReparsePoint $path
        if ((Test-Path -LiteralPath $path) -and @(Get-ChildItem -LiteralPath $path -Force).Count -ne 0) { throw 'Restore only into a freshly extracted project with empty storage/shared/secrets folders. Existing data is never overwritten.' }
    }
    if (Test-Path -LiteralPath (Join-Path $script:root '.env')) { throw 'Restore into a fresh project BEFORE running START.cmd. Existing settings are never overwritten.' }
    $checked = @()
    $seen = @{}
    foreach ($entry in $manifest.files) {
        $relative = [string]$entry.path
        if ($relative -notmatch '^(\.env|(?:storage|shared|secrets)/[^:]+)$' -or $relative -match '(^|[/\\])\.\.([/\\]|$)' -or $relative.Contains('\')) { throw 'Unsafe backup path.' }
        if ($seen.ContainsKey($relative.ToLowerInvariant()) -or [string]$entry.sha256 -notmatch '^[a-fA-F0-9]{64}$' -or [long]$entry.size -lt 0) { throw 'Duplicate or invalid backup manifest entry.' }
        $seen[$relative.ToLowerInvariant()] = $true
        $source = [IO.Path]::GetFullPath((Join-Path $backup $relative))
        if (-not $source.StartsWith($backup.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Backup path escapes its directory.' }
        $parent = $source
        while ($parent.Length -ge $backup.Length) { Assert-NotReparsePoint $parent; $parent = Split-Path $parent -Parent; if (-not $parent) { break } }
        $file = Get-Item -LiteralPath $source -Force
        if ($file.PSIsContainer -or $file.Length -ne $entry.size -or (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $entry.sha256) { throw "Backup integrity check failed: $relative" }
        $checked += @{ source=$source; relative=$relative }
    }
    if (-not (@($checked | Where-Object { $_.relative -eq '.env' }).Count -eq 1) -or -not (@($checked | Where-Object { $_.relative.StartsWith('storage/') }).Count -gt 0)) { throw 'Backup is missing settings or a VM disk.' }
    $required = ($manifest.files | Measure-Object size -Sum).Sum
    if ((New-Object IO.DriveInfo([IO.Path]::GetPathRoot($script:root))).AvailableFreeSpace -lt ($required + 1073741824)) { throw 'Not enough free disk space to stage this restore.' }
    if ((Read-Host 'This restores a PRIVATE disk backup. Type RESTORE to continue') -cne 'RESTORE') { throw 'Restore cancelled.' }
    # Stage privately. Never overwrite a project that already contains data.
    [IO.File]::WriteAllText((Join-Path $script:root '.restore-in-progress'), 'Do not start. A restore is in progress or failed. Use a fresh extraction if interrupted.')
    $stage = Join-Path $script:root ('restore-' + [Guid]::NewGuid().ToString('N') + '.partial')
    Set-PrivateDirectory $stage
    foreach ($entry in $checked) {
        $destination = Join-Path $stage $entry.relative
        New-Item -ItemType Directory -Path (Split-Path $destination -Parent) -Force | Out-Null
        Copy-Item -LiteralPath $entry.source -Destination $destination
        if ((Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash -ne (Get-FileHash -LiteralPath $entry.source -Algorithm SHA256).Hash) { throw 'Restored copy failed verification. Do not start the VM.' }
    }
    foreach ($item in @(Get-ChildItem -LiteralPath $stage -Force)) {
        $destination = Join-Path $script:root $item.Name
        if (Test-Path -LiteralPath $destination) { Remove-Item -LiteralPath $destination -ErrorAction Stop }
        Move-Item -LiteralPath $item.FullName -Destination $destination
    }
    Remove-Item -LiteralPath $stage
    Remove-Item -LiteralPath (Join-Path $script:root '.restore-in-progress')
    Write-Host 'Restore verified. Run START.cmd. If you changed the guest login after installation, use the password from inside that restored guest.'
}
try {
    if ($env:OS -ne 'Windows_NT') { throw 'These launchers are for a local Windows 11 x86-64 host. Native Linux users can use the Compose files directly with Docker/KVM; see the README.' }
    $script:root = [IO.Path]::GetFullPath($ProjectRoot).TrimEnd('\')
    Assert-NotReparsePoint $script:root
    # Reject junction ancestors too; store real disk files outside OneDrive/cloud folders.
    $ancestor = Split-Path $script:root -Parent
    while ($ancestor) { Assert-NotReparsePoint $ancestor; $next = Split-Path $ancestor -Parent; if ($next -eq $ancestor) { break }; $ancestor = $next }
    $script:config = Get-Content -LiteralPath (Join-Path $script:root 'project.json') -Raw | ConvertFrom-Json
    if ($script:config.kind -notin @('linux','windows')) { throw 'Invalid project configuration.' }
    $lock = [IO.File]::Open((Join-Path $script:root '.vm-operation.lock'),[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
    if ($Action -eq 'Open') { Start-Process "http://127.0.0.1:$($script:config.port)/"; exit 0 }
    Assert-DockerHost
    if ($Action -eq 'Check') { Assert-Kvm; Write-Host 'Docker/KVM prerequisites passed. This is not proof that a guest OS is installed.'; exit 0 }
    if ($Action -notin @('Status','Restore')) { Assert-ProjectLocation }
    if ($Action -eq 'Detach') {
        Assert-Stopped
        $id = Get-MachineId
        if ($id) {
            if ((Read-Host 'Remove ONLY this stopped container, keeping all storage files? Type DETACH') -cne 'DETACH') { throw 'Detach cancelled.' }
            Invoke-Docker -Arguments @('rm',$id) | Out-Host
        }
        Write-Host 'Stopped container detached. Disk, settings, shared files and backups remain untouched. You can now move or restore the project.'
        exit 0
    }
    # Status/restore must work before a password has been initialized.
    if ($Action -eq 'Status') { Write-Host ('Container state: ' + (Get-MachineState)); Write-Host 'This is not a guest-readiness check.'; exit 0 }
    if ($Action -eq 'Restore') {
        Restore-Machine
        exit 0
    }
    if ($Action -eq 'Logs') {
        $id = Get-MachineId
        if (-not $id) { throw 'No container exists for this project. No VM was started or changed.' }
        Write-Host 'Read-only diagnostics. Review private data before sharing. Container timestamps preserve ordering between streams.'
        Invoke-Docker -Arguments @('inspect','--format','{{json .State}}',$id) | Out-Host
        Invoke-Docker -Arguments @('logs','--tail','100','--timestamps',$id) -IncludeStandardError | Out-Host
        exit 0
    }
    if (Test-Path -LiteralPath (Join-Path $script:root '.restore-in-progress')) { throw 'An interrupted restore exists. Do not boot a partially restored disk. Extract a fresh kit and restore your verified backup there.' }
    if ($Action -eq 'Start') { Initialize-Settings } else { Read-Settings }
    Invoke-Compose -Arguments @('config','--quiet') | Out-Host
    switch ($Action) {
        'Start' {
            $state = Get-MachineState
            if ($state -eq 'running') { Write-Host 'VM container is already running. Installation may still be in progress.' }
            elseif ($state -notin @('absent','exited','created')) { throw "Unexpected container state: $state. See STATUS.cmd." }
            else {
                Assert-Resources
                Assert-Kvm
                foreach ($folder in @('storage','shared')) { Set-PrivateDirectory (Join-Path $script:root $folder) }
                Invoke-Compose -Arguments @('up','--detach','--no-recreate') | Out-Host
            }
            Write-Host 'Container started; guest installation/boot is NOT complete yet. Use LOGS.cmd for progress.'
            Write-Host "Open http://127.0.0.1:$($script:config.port)/ in Chrome/Edge. Keep Docker Desktop running."
            Start-Process "http://127.0.0.1:$($script:config.port)/"
        }
        'Stop' { Invoke-Compose -Arguments @('stop','--timeout','120') | Out-Host; Assert-Stopped; Write-Host 'Container stopped. Disk files have NOT been deleted. Always shut down from inside the guest first to minimize corruption risk.' }
        'Backup' { Backup-Machine }
        'FinishInstall' {
            if ($script:config.kind -ne 'linux') { throw 'This command is for the Linux installer only.' }
            Assert-Stopped
            if ((Read-Host 'Only AFTER installing Linux to the VM disk and shutting it down: type INSTALLED') -cne 'INSTALLED') { throw 'Installer eject cancelled.' }
            $media = @(Get-ChildItem -LiteralPath (Join-Path $script:root 'storage') -Filter 'boot.iso' -File -Recurse)
            if ($media.Count -eq 0) { throw 'No boot.iso installer media found. See README-FA.md.' }
            foreach ($file in $media) { Assert-NotReparsePoint $file.FullName; Move-Item -LiteralPath $file.FullName -Destination ($file.FullName + '.disabled') -ErrorAction Stop }
            Write-Host 'Installer media disabled, not deleted. Run START.cmd to boot the installed disk. Never reinstall or format your existing disk to recover a boot error.'
        }
    }
} catch {
    Write-Host "`nFAILED: $($_.Exception.Message)" -ForegroundColor Red
    Write-Host ('Manager line: ' + $_.InvocationInfo.ScriptLineNumber)
    Write-Host 'No host OS, BIOS, WSL or firewall settings were automatically changed. Read README-FA.md.'
    exit 1
} finally { if ($null -ne $lock) { $lock.Dispose() } }
