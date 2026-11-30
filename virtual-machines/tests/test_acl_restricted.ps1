# Run in a dedicated PowerShell process: privilege removal lasts for this process.
# Only the test process token is restricted; no host policy/account is modified.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
public static class ArenaAclTestToken {
    [StructLayout(LayoutKind.Sequential)]
    struct Luid { public uint Low; public int High; }
    [StructLayout(LayoutKind.Sequential)]
    struct TokenPrivileges { public uint Count; public Luid Luid; public uint Attributes; }
    [DllImport("kernel32.dll")] static extern IntPtr GetCurrentProcess();
    [DllImport("kernel32.dll", SetLastError=true)] static extern bool CloseHandle(IntPtr handle);
    [DllImport("advapi32.dll", SetLastError=true)]
    static extern bool OpenProcessToken(IntPtr process, uint access, out IntPtr token);
    [DllImport("advapi32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern bool LookupPrivilegeValue(string system, string name, out Luid luid);
    [DllImport("advapi32.dll", SetLastError=true)]
    static extern bool AdjustTokenPrivileges(IntPtr token, bool disableAll, ref TokenPrivileges state,
        uint length, IntPtr previous, IntPtr required);
    public static void Remove(string name) {
        IntPtr token;
        if (!OpenProcessToken(GetCurrentProcess(), 0x28, out token))
            throw new Win32Exception(Marshal.GetLastWin32Error());
        try {
            Luid luid;
            if (!LookupPrivilegeValue(null, name, out luid))
                throw new Win32Exception(Marshal.GetLastWin32Error());
            var state = new TokenPrivileges { Count=1, Luid=luid, Attributes=4 };
            if (!AdjustTokenPrivileges(token, false, ref state, 0, IntPtr.Zero, IntPtr.Zero))
                throw new Win32Exception(Marshal.GetLastWin32Error());
            int error = Marshal.GetLastWin32Error();
            // ERROR_NOT_ALL_ASSIGNED means this privilege was already absent.
            if (error != 0 && error != 1300) throw new Win32Exception(error);
        } finally { CloseHandle(token); }
    }
}
'@
# CI runners can be admins. Remove these privileges, rather than merely disabling
# them: the ACL provider must not be able to silently enable them during the test.
foreach ($name in @('SeSecurityPrivilege', 'SeRestorePrivilege', 'SeTakeOwnershipPrivilege')) {
    [ArenaAclTestToken]::Remove($name)
}
Write-Host 'Test-process security/restore/take-ownership privileges removed.'
& (Join-Path $PSScriptRoot 'test_acl.ps1')
