# Native Mint helper 1.0.0. Functions only; safe to import for mocked tests.
Set-StrictMode -Version Latest

$script:OriginalManagerHash = 'eff16881a117532a5bad8c02df1b0e275ef6071054e2a7845d04a549831fd129'
$script:NativeGuard = @'
# BEGIN ARENA NATIVE OWNER 1
if (Test-Path -LiteralPath (Join-Path $ProjectRoot '.native\owner.json')) {
    throw 'Native QEMU owns this project. Use Native-Mint.ps1; run its Rollback action while ALL VMs are off before using Docker launchers.'
}
# END ARENA NATIVE OWNER 1
'@

function Assert-RealPath {
    param([string]$Path)
    $current = [IO.Path]::GetFullPath($Path)
    while ($current) {
        if (Test-Path -LiteralPath $current) {
            $item = Get-Item -LiteralPath $current -Force
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Reparse point/cloud placeholder is unsupported: $current" }
        }
        $next = Split-Path $current -Parent
        if ($next -eq $current) { break }
        $current = $next
    }
}
function Set-NativePrivate {
    param([string]$Path, [switch]$Directory)
    Assert-RealPath $Path
    $acl = if ($Directory) { New-Object Security.AccessControl.DirectorySecurity } else { New-Object Security.AccessControl.FileSecurity }
    $acl.SetAccessRuleProtection($true, $false)
    $inherit = if ($Directory) { [Security.AccessControl.InheritanceFlags]'ContainerInherit, ObjectInherit' } else { [Security.AccessControl.InheritanceFlags]::None }
    foreach ($identity in @([Security.Principal.WindowsIdentity]::GetCurrent().User, (New-Object Security.Principal.SecurityIdentifier('S-1-5-18')))) {
        $acl.AddAccessRule((New-Object Security.AccessControl.FileSystemAccessRule($identity, 'FullControl', $inherit, [Security.AccessControl.PropagationFlags]::None, 'Allow')))
    }
    if ($PSVersionTable.PSVersion.Major -le 5) {
        if ($Directory) { [IO.Directory]::SetAccessControl($Path, $acl) } else { [IO.File]::SetAccessControl($Path, $acl) }
    } else { [IO.FileSystemAclExtensions]::SetAccessControl((Get-Item -LiteralPath $Path -Force), $acl) }
}
function Write-NativeJson {
    param([string]$Path, $Value)
    Assert-RealPath $Path
    $temp = $Path + '.tmp'
    Assert-RealPath $temp
    [IO.File]::WriteAllText($temp, ($Value | ConvertTo-Json -Depth 12), (New-Object Text.UTF8Encoding($false)))
    Set-NativePrivate $temp
    Move-Item -LiteralPath $temp -Destination $Path -Force
}
function Write-ManagerAtomic {
    param([string]$Path, [string]$Text)
    Assert-RealPath $Path
    $temp = Join-Path (Split-Path $Path -Parent) '.native\manager.pending'
    Assert-RealPath $temp
    [IO.File]::WriteAllText($temp, $Text, (New-Object Text.UTF8Encoding($false)))
    Set-NativePrivate $temp
    # Same-volume atomic replacement; null backup name means NO backup copy.
    # PowerShell coerces $null to an empty string for this .NET overload.
    # NullString is required to request no backup file on BOTH PS 5.1 and 7.
    [IO.File]::Replace($temp, $Path, [System.Management.Automation.Language.NullString]::Value)
}
function Quote-NativeArgument {
    param([AllowEmptyString()][string]$Value)
    # Windows CRT quoting: preserve nested JSON, spaces, quotes and trailing slashes.
    $escaped = [regex]::Replace($Value, '(\\*)"', '$1$1\"')
    $escaped = [regex]::Replace($escaped, '(\\+)$', '$1$1')
    return '"' + $escaped + '"'
}
function Join-NativeArguments {
    param([string[]]$Values)
    return (($Values | ForEach-Object { Quote-NativeArgument $_ }) -join ' ')
}
function Invoke-NativeProbe {
    param([string]$Executable, [string[]]$Arguments, [string]$InputText = '', [int]$Timeout = 20)
    $info = New-Object Diagnostics.ProcessStartInfo
    $info.FileName = $Executable
    $info.Arguments = Join-NativeArguments $Arguments
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $info.RedirectStandardInput = $true
    $process = New-Object Diagnostics.Process
    $process.StartInfo = $info
    try {
        [void]$process.Start()
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        if ($InputText) { $process.StandardInput.WriteLine($InputText) }
        $process.StandardInput.Close()
        if (-not $process.WaitForExit($Timeout * 1000)) {
            # Only a disk-free diagnostic process created in THIS function.
            $process.Kill()
            $process.WaitForExit()
            throw 'Diagnostic timeout. No guest disk was attached to the probe.'
        }
        return [pscustomobject]@{ Code = $process.ExitCode; Output = ($stdout.Result + "`n" + $stderr.Result).Trim() }
    } finally { $process.Dispose() }
}
function Get-NativeSettings {
    param([string]$Root)
    $file = Join-Path $Root '.env'
    Assert-RealPath $file
    $values = @{}
    foreach ($line in [IO.File]::ReadAllLines($file)) {
        if ($line -match '^(VM_RAM|VM_CPUS|VM_DISK)=(.*)$') {
            if ($values.ContainsKey($matches[1])) { throw 'Duplicate resource setting in .env.' }
            $values[$matches[1]] = $matches[2]
        }
    }
    if ($values['VM_RAM'] -notmatch '^[1-9][0-9]?G$' -or $values['VM_CPUS'] -notmatch '^([1-9]|[12][0-9]|3[0-2])$' -or $values['VM_DISK'] -notmatch '^[1-9][0-9]{1,3}G$') { throw 'Invalid/missing VM_RAM, VM_CPUS or VM_DISK. No setting was changed.' }
    return [pscustomobject]@{ RamGiB = [int]($values['VM_RAM'].TrimEnd('G')); Cpus = [int]$values['VM_CPUS']; DiskGiB = [int]($values['VM_DISK'].TrimEnd('G')) }
}
function Get-QemuExecutable {
    param([string]$ExplicitPath)
    if ($ExplicitPath) {
        Assert-RealPath $ExplicitPath
        if (-not (Test-Path -LiteralPath $ExplicitPath -PathType Leaf) -or [IO.Path]::GetFileName($ExplicitPath) -ne 'qemu-system-x86_64.exe') { throw 'QemuPath must name the installed qemu-system-x86_64.exe.' }
        return [IO.Path]::GetFullPath($ExplicitPath)
    }
    $command = Get-Command qemu-system-x86_64.exe -ErrorAction SilentlyContinue
    if ($command) { Assert-RealPath $command.Source; return $command.Source }
    $default = Join-Path $env:ProgramFiles 'qemu\qemu-system-x86_64.exe'
    if (Test-Path -LiteralPath $default -PathType Leaf) { Assert-RealPath $default; return $default }
    throw 'Native QEMU not installed. See INSTALL-QEMU.cmd and README-FA.md. Docker has NOT been removed.'
}
function Convert-DockerHostPath {
    param([string]$Path)
    $value = $Path.Replace('\', '/')
    if ($value -match '^/(?:run/desktop/mnt/host|host_mnt)/([a-zA-Z])/(.*)$') { return ($matches[1] + ':/' + $matches[2]).TrimEnd('/').ToLowerInvariant() }
    if ($value -match '^[a-zA-Z]:/') { return $value.TrimEnd('/').ToLowerInvariant() }
    throw "Unrecognized Docker host path; ownership cannot be proven: $Path"
}
function Invoke-NativeDocker {
    param([string[]]$Arguments)
    $exe = (Get-Command docker.exe -ErrorAction Stop).Source
    $result = Invoke-NativeProbe -Executable $exe -Arguments $Arguments -Timeout 25
    if ($result.Code -ne 0) { throw "Docker check failed: $($result.Output)" }
    return $result.Output
}
function Get-OwnedContainer {
    param([string]$Root)
    $ids = Invoke-NativeDocker -Arguments @('ps','-aq','--filter','label=com.docker.compose.project=arena-linux-vm','--filter','label=com.docker.compose.service=machine')
    $found = @($ids -split '\s+' | Where-Object { $_ })
    if ($found.Count -ne 1 -or $found[0] -notmatch '^[a-f0-9]{12,64}$') { throw 'Expected exactly one original Mint container. Start Docker Desktop (not a new VM) and run Inspect; do not delete storage.' }
    $data = Invoke-NativeDocker -Arguments @('inspect','--format','{{json .}}',$found[0]) | ConvertFrom-Json
    $labels = $data.Config.Labels
    $owner = $labels.PSObject.Properties['com.docker.compose.project.working_dir']
    if (-not $owner -or (Convert-DockerHostPath $owner.Value) -ne (Convert-DockerHostPath $Root)) { throw 'Compose working directory differs from this VM folder.' }
    $mount = @($data.Mounts | Where-Object { $_.Destination -eq '/storage' -and $_.Type -eq 'bind' })
    if ($mount.Count -ne 1 -or (Convert-DockerHostPath $mount[0].Source) -ne (Convert-DockerHostPath ([IO.Path]::Combine($Root, 'storage')))) { throw 'Container /storage is not bound to THIS folder.' }
    if ($data.Config.Image -ne 'qemux/qemu:7.50') { throw 'Only the reviewed qemux/qemu:7.50 profile is supported.' }
    return $data
}
function Assert-NoQemuProcess {
    $found = @(Get-Process -Name 'qemu-system-*' -ErrorAction SilentlyContinue)
    if ($found.Count) { throw 'A native QEMU process already exists. Shut down its guest normally; this helper never kills a VM.' }
}
function Assert-NoStorageContainer {
    param([string]$Root, [string]$AllowedStoppedId = '')
    $ids = Invoke-NativeDocker -Arguments @('ps','-aq')
    foreach ($id in @($ids -split '\s+' | Where-Object { $_ })) {
        if ($id -notmatch '^[a-f0-9]{12,64}$') { throw 'Unexpected Docker container identifier.' }
        $container = Invoke-NativeDocker -Arguments @('inspect','--format','{{json .}}',$id) | ConvertFrom-Json
        if ($AllowedStoppedId -and $container.Id -eq $AllowedStoppedId -and $container.State.Status -eq 'exited' -and [int]$container.State.ExitCode -eq 0) { continue }
        foreach ($mount in @($container.Mounts | Where-Object { $_.Type -eq 'bind' })) {
            $source = Convert-DockerHostPath $mount.Source
            $storage = Convert-DockerHostPath ([IO.Path]::Combine($Root, 'storage'))
            # Include parent and nested binds, not just one exact container name.
            if ($source -eq $storage -or $source.StartsWith($storage + '/') -or $storage.StartsWith($source + '/')) { throw 'A Docker container still references this storage. Native boot refused, even if that container is stopped.' }
        }
    }
}
function Assert-DockerUnavailableOrDetached {
    param([string]$Root, [switch]$AllowOriginalStopped)
    if (Get-Command docker.exe -ErrorAction SilentlyContinue) {
        try { [void](Invoke-NativeDocker -Arguments @('info','--format','{{.OSType}}')) } catch {
            $backend = @(Get-Process -Name 'com.docker.backend','Docker Desktop' -ErrorAction SilentlyContinue)
            if ($backend.Count) { throw 'Docker is present but cannot be inspected. Quit Docker Desktop fully and retry.' }
            return
        }
        $allowed = ''
        if ($AllowOriginalStopped) {
            try {
                $original = Get-OwnedContainer $Root
                if ($original.State.Status -eq 'exited' -and [int]$original.State.ExitCode -eq 0) { $allowed = $original.Id }
            } catch { $allowed = '' }
        }
        Assert-NoStorageContainer -Root $Root -AllowedStoppedId $allowed
    } elseif (@(Get-Process -Name 'com.docker.backend','Docker Desktop' -ErrorAction SilentlyContinue).Count) { throw 'Docker processes exist but Docker CLI is unavailable; cannot prove storage is detached.' }
}
function Test-GptEsp {
    param([string]$Path)
    # Read only the GPT header/table (max 4 MiB); never repair a partition table.
    $stream = [IO.File]::Open($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
    try {
        $reader = New-Object IO.BinaryReader($stream)
        [void]$stream.Seek(512, [IO.SeekOrigin]::Begin)
        $header = $reader.ReadBytes(92)
        if ($header.Length -ne 92 -or [Text.Encoding]::ASCII.GetString($header,0,8) -ne 'EFI PART') { return $false }
        $lba = [BitConverter]::ToUInt64($header,72)
        $count = [BitConverter]::ToUInt32($header,80)
        $width = [BitConverter]::ToUInt32($header,84)
        if ($count -lt 1 -or $count -gt 4096 -or $width -lt 128 -or $width -gt 1024 -or ($width % 8) -ne 0 -or $lba -gt [Math]::Floor($stream.Length / 512)) { throw 'Unsupported GPT table geometry.' }
        $offset = [long]$lba * 512
        $length = [long]$count * $width
        if ($offset -lt 1024 -or $offset + $length -gt $stream.Length) { throw 'GPT table lies outside the disk.' }
        [void]$stream.Seek($offset, [IO.SeekOrigin]::Begin)
        $table = $reader.ReadBytes([int]$length)
        $esp = '28732ac11ff8d211ba4b00a0c93ec93b'
        for ($index = 0; $index -lt $count; $index++) {
            $hex = [BitConverter]::ToString($table, [int]($index * $width), 16).Replace('-','').ToLowerInvariant()
            if ($hex -eq $esp) { return $true }
        }
        return $false
    } finally { $stream.Dispose() }
}
function Get-NativeLayout {
    param([string]$Root, $Settings)
    $folder = Join-Path $Root 'storage\mint'
    $disk = Join-Path $folder 'data.img'
    $rom = Join-Path $folder 'uefi.rom'
    $vars = Join-Path $folder 'uefi.vars'
    foreach ($file in @($disk,$rom,$vars)) {
        Assert-RealPath $file
        if (-not (Test-Path -LiteralPath $file -PathType Leaf) -or (Get-Item -LiteralPath $file).Length -le 0) { throw "Expected existing installed Mint file missing/empty: $file. No replacement will be created." }
    }
    foreach ($file in @('secure.vars','windows.vars','windows_secure.vars','data.qcow2','data.raw','data.vmdk')) {
        if (Test-Path -LiteralPath (Join-Path $folder $file)) { throw 'Custom/secure/mixed storage detected. Run Inspect and review manually; no firmware conversion is attempted.' }
    }
    $item = Get-Item -LiteralPath $disk -Force
    if ($item.Length -ne ([long]$Settings.DiskGiB * 1073741824)) { throw 'Disk length does not match VM_DISK. No resize will be attempted.' }
    if ($item.Attributes -band [IO.FileAttributes]'SparseFile, Compressed, Encrypted') { throw 'Sparse/compressed/encrypted raw disk needs an allocation review; low-space native boot refused.' }
    $drive = New-Object IO.DriveInfo([IO.Path]::GetPathRoot($disk))
    if ($drive.DriveFormat -ne 'NTFS' -or $drive.AvailableFreeSpace -lt [long]4294967296) { throw 'Native boot requires local NTFS with at least 4 GiB free. No cleanup/shrink is performed.' }
    if (((Get-Item -LiteralPath $rom).Length + (Get-Item -LiteralPath $vars).Length) -ne 4194304) { throw 'Expected matching 4 MiB OVMF ROM + NVRAM. No replacement firmware will be guessed.' }
    if (-not (Test-GptEsp $disk)) { throw 'No supported GPT EFI partition found; legacy/custom installs need a separate reviewed launcher.' }
    return [pscustomobject]@{ Disk=$disk; Rom=$rom; Vars=$vars; DiskBytes=$item.Length; RomHash=(Get-FileHash -LiteralPath $rom -Algorithm SHA256).Hash; VarsBytes=(Get-Item -LiteralPath $vars).Length }
}
function Get-GuardedManagerText {
    param([string]$Text)
    $anchor = '$lock = $null'
    if (($Text.Split(@($anchor), [StringSplitOptions]::None)).Count -ne 2) { throw 'Manager anchor is not unique.' }
    return $Text.Replace($anchor, ($anchor + "`n" + $script:NativeGuard))
}
function Get-UnguardedManagerText {
    param([string]$Text)
    $block = "`n" + $script:NativeGuard
    if (($Text.Split(@($block), [StringSplitOptions]::None)).Count -ne 2) { throw 'Native guard is missing/modified; automatic rollback refused.' }
    return $Text.Replace($block, '')
}
function Get-NativeBootArguments {
    param($Layout, $Settings, [string]$Mac)
    if ($Mac -notmatch '^([0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}$') { throw 'Invalid saved MAC address.' }
    $block = @{ driver='raw'; 'node-name'='osdisk'; file=@{ driver='file'; filename=$Layout.Disk } } | ConvertTo-Json -Compress
    return @('-name','CaffeRiva-Mint-Native','-nodefaults','-machine','q35,smm=off,vmport=off,hpet=off',
        '-accel','whpx,kernel-irqchip=off','-cpu','qemu64','-m',("$($Settings.RamGiB * 1024)M"),
        '-smp',("$($Settings.Cpus),sockets=1,cores=$($Settings.Cpus),threads=1"),
        '-drive',("file=$($Layout.Rom),if=pflash,unit=0,format=raw,readonly=on"),
        '-drive',("file=$($Layout.Vars),if=pflash,unit=1,format=raw"),
        '-blockdev',$block,'-device','virtio-scsi-pci,id=scsi0,bus=pcie.0,addr=0xa,hotplug=off','-device','scsi-hd,drive=osdisk,bus=scsi0.0,channel=0,scsi-id=0,lun=0,bootindex=1',
        '-device','virtio-vga','-device','qemu-xhci,id=xhci','-device','usb-tablet,bus=xhci.0',
        '-device','usb-kbd,bus=xhci.0','-netdev','user,id=net0','-device',("virtio-net-pci,netdev=net0,mac=$Mac"),
        '-display','gtk,gl=off','-rtc','base=utc','-boot','order=c,menu=on','-serial','none','-monitor','none')
}
