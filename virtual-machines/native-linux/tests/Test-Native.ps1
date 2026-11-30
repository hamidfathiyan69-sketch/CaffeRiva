# Function and mocked ownership tests only; NEVER boots QEMU or opens a real VM.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$folder = Split-Path $PSScriptRoot -Parent
. (Join-Path $folder 'Native.Common.ps1')
$script:count = 0
function Assert-True { param([bool]$Value, [string]$Message); if (-not $Value) { throw $Message }; $script:count++ }
function Assert-Fails {
    param([scriptblock]$Operation, [string]$Match = '')
    $failed = $false
    try { & $Operation | Out-Null } catch { if ($Match -and $_.Exception.Message -notmatch $Match) { throw }; $failed = $true }
    Assert-True $failed 'Expected failure was not raised.'
}
$temp = Join-Path ([IO.Path]::GetTempPath()) ('native-mint-test-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $temp | Out-Null
try {
    $originalFile = Join-Path (Split-Path $folder -Parent) 'shared\Manage-VM.ps1'
    $original = [IO.File]::ReadAllText($originalFile)
    Assert-True ((Get-FileHash -LiteralPath $originalFile -Algorithm SHA256).Hash -eq $script:OriginalManagerHash) 'Reviewed manager hash changed; re-audit migration before updating allowlist.'
    $guarded = Get-GuardedManagerText $original
    Assert-True ($guarded.Contains($script:NativeGuard)) 'Guard not inserted.'
    Assert-True ((Get-UnguardedManagerText $guarded) -ceq $original) 'Guard round trip changed original manager.'
    Assert-Fails { Get-GuardedManagerText 'no anchor' }
    Assert-Fails { Get-GuardedManagerText ('$lock = $null' + '$lock = $null') }
    Assert-Fails { Get-UnguardedManagerText $original }
    $tokens=$null; $errors=$null
    [void][Management.Automation.Language.Parser]::ParseInput($guarded,[ref]$tokens,[ref]$errors)
    Assert-True ($errors.Count -eq 0) 'Guarded manager does not parse.'

    $utf8 = New-Object Text.UTF8Encoding($false)
    [IO.File]::WriteAllText((Join-Path $temp '.env'), "VM_RAM=4G`nVM_CPUS=2`nVM_DISK=32G`nIGNORED=secret", $utf8)
    $settings = Get-NativeSettings $temp
    Assert-True ($settings.RamGiB -eq 4 -and $settings.Cpus -eq 2 -and $settings.DiskGiB -eq 32) 'Resource parse failed.'
    [IO.File]::AppendAllText((Join-Path $temp '.env'), "`nVM_CPUS=4", $utf8)
    Assert-Fails { Get-NativeSettings $temp } 'Duplicate'
    [IO.File]::WriteAllText((Join-Path $temp '.env'), "VM_RAM=4G;evil`nVM_CPUS=2`nVM_DISK=32G", $utf8)
    Assert-Fails { Get-NativeSettings $temp } 'Invalid'

    Assert-True ((Convert-DockerHostPath 'E:\Arena-Linux-VM\storage') -eq 'e:/arena-linux-vm/storage') 'Drive normalization failed.'
    Assert-True ((Convert-DockerHostPath '/run/desktop/mnt/host/e/Arena-Linux-VM/storage') -eq 'e:/arena-linux-vm/storage') 'WSL Docker bind normalization failed.'
    Assert-True ((Convert-DockerHostPath '/host_mnt/e/Arena-Linux-VM/storage') -eq 'e:/arena-linux-vm/storage') 'Older Docker bind normalization failed.'
    Assert-Fails { Convert-DockerHostPath '/unknown/path' }

    $layout = [pscustomobject]@{ Disk='E:\My Mint\storage\mint\data.img'; Rom='E:\My Mint\storage\mint\uefi.rom'; Vars='E:\My Mint\storage\mint\uefi.vars' }
    $boot = Get-NativeBootArguments -Layout $layout -Settings $settings -Mac '52:54:00:12:34:56'
    Assert-True ($boot -contains 'whpx,kernel-irqchip=off') 'Missing hardware acceleration.'
    Assert-True ($boot -contains 'gtk,gl=off') 'Wrong display.'
    Assert-True ($boot -contains 'user,id=net0') 'Wrong networking.'
    Assert-True (($boot -join ' ') -notmatch 'hostfwd|cache=unsafe|locking=off|snapshot|boot.iso|/dev/kvm') 'Unsafe/platform-inappropriate argument.'
    $block = $boot[[Array]::IndexOf($boot, '-blockdev') + 1] | ConvertFrom-Json
    Assert-True ($block.driver -eq 'raw' -and $block.file.filename -ceq $layout.Disk) 'Disk path was transformed or raw format lost.'
    Assert-Fails { Get-NativeBootArguments -Layout $layout -Settings $settings -Mac 'x;evil' }

    # Real Windows process round-trip, but only Python echo (no VM).
    $python = (Get-Command python.exe -ErrorAction Stop).Source
    $persian = -join @([char]0x0641,[char]0x0627,[char]0x0631,[char]0x0633,[char]0x06CC)
    $values = @('plain','has spaces','{"file":"E:\\My Mint\\data.img"}','ends\','a"b','', $persian)
    $echo = Invoke-NativeProbe -Executable $python -Arguments (@('-c','import sys,json; print(json.dumps(sys.argv[1:]))') + $values)
    Assert-True ($echo.Code -eq 0) 'Echo process failed.'
    $decoded = ConvertFrom-Json -InputObject $echo.Output
    Assert-True ($decoded.Count -eq $values.Count) 'Windows argument count changed.'
    for ($index=0; $index -lt $values.Count; $index++) { Assert-True ($decoded[$index] -ceq $values[$index]) "Windows quoting changed argument $index." }
    Assert-Fails { Invoke-NativeProbe -Executable $python -Arguments @('-c','import time; time.sleep(30)') -Timeout 1 } 'timeout'

    # Tiny synthetic GPT fixture (8 KiB, NOT a VM image).
    $data = New-Object byte[] 8192
    [Array]::Copy([Text.Encoding]::ASCII.GetBytes('EFI PART'),0,$data,512,8)
    [Array]::Copy([BitConverter]::GetBytes([UInt64]2),0,$data,584,8)
    [Array]::Copy([BitConverter]::GetBytes([UInt32]1),0,$data,592,4)
    [Array]::Copy([BitConverter]::GetBytes([UInt32]128),0,$data,596,4)
    $guid = [Guid]'c12a7328-f81f-11d2-ba4b-00a0c93ec93b'
    [Array]::Copy($guid.ToByteArray(),0,$data,1024,16)
    $fixture = Join-Path $temp 'tiny-gpt.bin'
    [IO.File]::WriteAllBytes($fixture, $data)
    Assert-True (Test-GptEsp $fixture) 'EFI partition not detected.'
    $data[1024]=0
    [IO.File]::WriteAllBytes($fixture, $data)
    Assert-True (-not (Test-GptEsp $fixture)) 'Unknown partition called EFI.'
    $data[512]=0
    [IO.File]::WriteAllBytes($fixture, $data)
    Assert-True (-not (Test-GptEsp $fixture)) 'Non-GPT called EFI.'
    $data[512]=69
    [Array]::Copy([BitConverter]::GetBytes([UInt32]999999),0,$data,592,4)
    [IO.File]::WriteAllBytes($fixture, $data)
    Assert-Fails { Test-GptEsp $fixture } 'geometry'

    # Atomic text replacement does not create a backup or modify unrelated files.
    New-Item -ItemType Directory -Path (Join-Path $temp '.native') | Out-Null
    $manager = Join-Path $temp 'manager.ps1'
    [IO.File]::WriteAllText($manager, 'original', $utf8)
    Write-ManagerAtomic -Path $manager -Text 'guarded'
    Assert-True ([IO.File]::ReadAllText($manager) -ceq 'guarded') 'Atomic replacement failed.'
    Assert-True (-not (Test-Path -LiteralPath (Join-Path $temp '.native\manager.pending'))) 'Pending replacement file remains.'

    # Mock Docker queries; never contact Docker.
    $script:fakeId = ('a' * 64)
    $script:fakeContainer = [pscustomobject]@{ Id=$script:fakeId; Config=[pscustomobject]@{ Image='qemux/qemu:7.50'; Labels=[pscustomobject]@{ 'com.docker.compose.project.working_dir'='E:\Arena-Linux-VM' } }; State=[pscustomobject]@{ Status='exited'; ExitCode=0 }; Mounts=@([pscustomobject]@{ Type='bind'; Source='/run/desktop/mnt/host/e/Arena-Linux-VM/storage'; Destination='/storage' }) }
    function Invoke-NativeDocker {
        param([string[]]$Arguments)
        if ($Arguments[0] -eq 'ps') { return $script:fakeId }
        if ($Arguments[0] -eq 'inspect') { return ($script:fakeContainer | ConvertTo-Json -Depth 8 -Compress) }
        throw 'Unexpected mocked Docker command.'
    }
    $owned = Get-OwnedContainer 'E:\Arena-Linux-VM'
    Assert-True ($owned.Id -eq $script:fakeId) 'Owned container not recognized.'
    Assert-Fails { Get-OwnedContainer 'E:\OtherVM' } 'directory'
    Assert-Fails { Assert-NoStorageContainer 'E:\Arena-Linux-VM' } 'references'
    Assert-NoStorageContainer -Root 'E:\Arena-Linux-VM' -AllowedStoppedId $script:fakeId
    $script:count++
    $script:fakeContainer.State.Status = 'running'
    Assert-Fails { Assert-NoStorageContainer -Root 'E:\Arena-Linux-VM' -AllowedStoppedId $script:fakeId } 'references'
    $script:fakeContainer.State.Status = 'exited'
    $script:fakeContainer.State.ExitCode = 137
    Assert-Fails { Assert-NoStorageContainer -Root 'E:\Arena-Linux-VM' -AllowedStoppedId $script:fakeId } 'references'
    $script:fakeContainer.Mounts[0].Source = 'E:\Arena-Linux-VM'
    Assert-Fails { Assert-NoStorageContainer 'E:\Arena-Linux-VM' } 'references'
    $script:fakeContainer.Mounts[0].Source = 'E:\OtherVM\storage'
    Assert-NoStorageContainer 'E:\Arena-Linux-VM'
    $script:count++
    $script:fakeContainer.Config.Image = 'unexpected/image'
    Assert-Fails { Get-OwnedContainer 'E:\Arena-Linux-VM' }
    Write-Host "PASS: $script:count native helper assertions. No QEMU, Docker engine, real guest disk, WHPX or guest boot was tested."
} finally {
    if ($temp -and (Split-Path $temp -Leaf) -like 'native-mint-test-*') { Remove-Item -LiteralPath $temp -Recurse -Force }
}
