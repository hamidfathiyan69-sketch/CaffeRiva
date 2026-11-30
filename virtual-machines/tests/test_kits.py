"""Standard-library checks; these are not Docker/Windows runtime tests."""
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("build_kits", ROOT / "build_kits.py")
builder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(builder)


class KitTests(unittest.TestCase):
    def test_services_use_separate_localhost_ports(self):
        ports = []
        for kind in ("linux", "windows"):
            config = json.loads((ROOT / kind / "project.json").read_text())
            compose = json.loads((ROOT / kind / "compose.yaml").read_text())
            service = compose["services"]["machine"]
            self.assertEqual(service["ports"], [f"127.0.0.1:{config['port']}:8006"])
            self.assertEqual(compose["name"], config["name"])
            ports.append(config["port"])
        self.assertEqual(len(set(ports)), 2)

    def test_images_are_explicit_version_tags(self):
        for kind, image in (("linux", "qemux/qemu:7.50"), ("windows", "dockurr/windows:6.06")):
            compose = json.loads((ROOT / kind / "compose.yaml").read_text())
            self.assertEqual(compose["services"]["machine"]["image"], image)
            self.assertEqual(json.loads((ROOT / kind / "project.json").read_text())["image"], image)

    def test_real_disks_are_persistent_and_host_access_is_limited(self):
        for kind in ("linux", "windows"):
            service = json.loads((ROOT / kind / "compose.yaml").read_text())["services"]["machine"]
            self.assertEqual(service["volumes"], ["./storage:/storage", "./shared:/shared"])
            self.assertEqual(service["devices"], ["/dev/kvm:/dev/kvm", "/dev/net/tun:/dev/net/tun"])
            self.assertEqual(service["cap_add"], ["NET_ADMIN"])
            self.assertNotIn("privileged", service)
            self.assertEqual(service["restart"], "no")
            self.assertEqual(service["stop_grace_period"], "2m")

    def test_windows_requires_private_password_not_public_default(self):
        windows = json.loads((ROOT / "windows" / "compose.yaml").read_text())
        env = windows["services"]["machine"]["environment"]
        self.assertIn("VM_PASSWORD:?", env["PASSWORD"])
        self.assertEqual(env["USERNAME"], "ArenaUser")
        self.assertEqual(env["VERSION"], "11")
        self.assertNotIn("VM_PASSWORD=", (ROOT / "windows" / ".env.example").read_text())

    def test_safety_guards_exist_without_reset_commands(self):
        manager = (ROOT / "shared" / "Manage-VM.ps1").read_text()
        for guard in ("RandomNumberGenerator", "SetAccessRuleProtection", "Assert-Kvm", "Assert-Stopped", "--no-recreate", "SHA256", "ReparsePoint", ".restore-in-progress", "FileShare]::None", "Number", "FAILED:"):
            self.assertIn(guard, manager)
        self.assertNotIn("'down'", manager)
        self.assertNotIn("system prune", manager)
        self.assertNotIn("Invoke-Expression", manager)
        self.assertNotIn("Set-ExecutionPolicy", manager)

    def test_windows_native_inspection_avoids_embedded_quotes(self):
        manager = (ROOT / "shared" / "Manage-VM.ps1").read_text()
        self.assertIn("'{{json .Config.Labels}}'", manager)
        self.assertIn("$labels.PSObject.Properties['com.docker.compose.project.working_dir']", manager)
        self.assertNotIn('{{index .Config.Labels "', manager)

    def test_logs_need_no_credentials_and_include_stderr(self):
        manager = (ROOT / "shared" / "Manage-VM.ps1").read_text()
        logs = manager.index("if ($Action -eq 'Logs')")
        settings = manager.index("if ($Action -eq 'Start') { Initialize-Settings }")
        self.assertLess(logs, settings)
        self.assertIn("'{{json .State}}'", manager[logs:settings])
        self.assertIn("-IncludeStandardError", manager[logs:settings])
        self.assertIn("$output += @('--- captured stderr", manager)

    def test_private_acl_is_fresh_and_dacl_only(self):
        manager = (ROOT / "shared" / "Manage-VM.ps1").read_text()
        self.assertIn('New-Object Security.AccessControl.DirectorySecurity', manager)
        self.assertIn('New-Object Security.AccessControl.FileSecurity', manager)
        self.assertIn('WindowsIdentity]::GetCurrent().User', manager)
        self.assertNotIn('= Get-Acl', manager)
        self.assertNotIn('.SetOwner(', manager)
        self.assertNotIn('.SetAuditRule(', manager)
        self.assertNotIn('Set-Acl -', manager)
        self.assertIn('[IO.Directory]::SetAccessControl($Path, $acl)', manager)
        self.assertIn('[IO.File]::SetAccessControl($Path, $acl)', manager)
        self.assertIn('[IO.FileSystemAclExtensions]::SetAccessControl($item, $acl)', manager)
        self.assertIn('Set-PrivateAccessControl -Path $Path -Directory', manager)
        self.assertIn('Set-PrivateAccessControl -Path $privateEnv', manager)

    def test_linux_space_guard_accounts_for_existing_allocation(self):
        manager = (ROOT / 'shared' / 'Manage-VM.ps1').read_text()
        for text in ('function Get-DiskSpacePlan', 'SparseFile, Compressed', "$drive.DriveFormat -eq 'NTFS'", '$growth + $reserve', '$RequestedBytes + [Math]::Max', 'Shrinking is not supported', 'Installer was disabled but data.img is missing'):
            self.assertIn(text, manager)
        self.assertIn("if ($script:config.kind -eq 'linux')", manager)
        self.assertIn('if ($drive.AvailableFreeSpace -lt $required)', manager)

    def test_clipboard_is_opt_in_and_only_linux_packages_helper(self):
        linux = builder.payload('linux')
        self.assertIn('Enable-Clipboard.ps1', linux)
        self.assertNotIn('Enable-Clipboard.ps1', builder.payload('windows'))
        compose = json.loads((ROOT / 'linux' / 'compose.yaml').read_text())
        self.assertNotIn('ARGUMENTS', compose['services']['machine']['environment'])
        self.assertEqual(len(compose['services']['machine']['volumes']), 2)
        self.assertIn('.clipboard/', linux['.gitignore'].decode())

    def test_clipboard_helper_preserves_vm_and_rejects_unknown_ui(self):
        source = (ROOT / 'linux' / 'Enable-Clipboard.ps1').read_text()
        for guard in ('Get-OwnedStoppedContainer', 'FileShare]::None', 'Unsupported noVNC', 'Custom QEMU arguments', 'Custom mounts', 'qemu-vdagent', 'clipboard=on,mouse=off', 'com.redhat.spice.0', 'UI.rfb.clipboardPasteFrom(text);', "@('rm',$id)", "'--pull','never'", "'--network','none'"):
            self.assertIn(guard, source)
        for unsafe in ("@('rm','--force'", "'down'", 'system prune', 'Set-ExecutionPolicy', 'Invoke-Expression'):
            self.assertNotIn(unsafe, source)
        self.assertIn('compose.before-clipboard-', source)
        self.assertIn(':/usr/share/novnc/app/ui.js:ro', source)

    def test_clipboard_does_not_mount_runtime_mutated_html(self):
        source = (ROOT / 'linux' / 'Enable-Clipboard.ps1').read_text()
        self.assertIn("$mounts = @('./.clipboard/ui.js:/usr/share/novnc/app/ui.js:ro')", source)
        self.assertIn("$legacyMount = './.clipboard/vnc.html:/usr/share/novnc/vnc.html:ro'", source)
        self.assertIn('$machine.volumes = $base + $mounts', source)
        self.assertNotIn('ConvertTo-ClipboardHtml', source)
        self.assertNotIn('[IO.File]::WriteAllText($html', source)
        self.assertIn('document.querySelector', source)

    def test_all_launchers_reference_included_script_and_action(self):
        for kind in ("linux", "windows"):
            files = builder.payload(kind)
            for name, data in files.items():
                if name.endswith(".cmd"):
                    self.assertIn(b'%~dp0Run.ps1', data)
                    self.assertIn(b'-NoProfile', data)
                    self.assertIn(b'%ERRORLEVEL%', data)
                    self.assertIn(b'\r\n', data)
            self.assertEqual(files["Run.ps1"], (ROOT / "shared" / "Run.ps1").read_bytes())

    def test_manifest_hashes_every_payload_file(self):
        for kind in ("linux", "windows"):
            files = builder.payload(kind)
            manifest = json.loads(files.pop("MANIFEST.json"))
            self.assertFalse(manifest["runtimeTested"])
            self.assertEqual(set(manifest["files"]), set(files))
            for name, data in files.items():
                self.assertEqual(manifest["files"][name], hashlib.sha256(data).hexdigest())

    def test_no_guest_disk_credentials_or_nested_archives_are_packaged(self):
        for kind in ("linux", "windows"):
            for name, data in builder.payload(kind).items():
                self.assertNotIn(name, (".env", "WINDOWS-LOGIN.txt"))
                self.assertNotIn("/", name)
                self.assertFalse(name.endswith((".iso", ".img", ".qcow2", ".zip", ".exe")))
                self.assertLess(len(data), 100_000)

    def test_builder_never_scans_project_directory(self):
        source = (ROOT / "build_kits.py").read_text()
        self.assertNotIn("rglob(", source)
        self.assertNotIn("os.walk(", source)
        self.assertNotIn("glob(", source)

    def test_archives_are_deterministic_and_independent(self):
        with tempfile.TemporaryDirectory() as first, tempfile.TemporaryDirectory() as second:
            a, b = builder.build(Path(first)), builder.build(Path(second))
            for left, right in zip(a, b):
                self.assertEqual(left.read_bytes(), right.read_bytes())
                with zipfile.ZipFile(left) as archive:
                    self.assertIsNone(archive.testzip())
                    names = archive.namelist()
                    self.assertTrue(all(n.startswith(left.stem + "/") for n in names))
                    self.assertIn(left.stem + "/Manage-VM.ps1", names)
                    self.assertIn(left.stem + "/README-FA.md", names)
                    self.assertFalse(any(".." in Path(n).parts for n in names))

    def test_tracked_packages_match_current_sources(self):
        with tempfile.TemporaryDirectory() as folder:
            for result in builder.build(Path(folder)):
                self.assertEqual(result.read_bytes(), (ROOT / "packages" / result.name).read_bytes(), "Rebuild kits after editing source files")


if __name__ == "__main__":
    unittest.main()
