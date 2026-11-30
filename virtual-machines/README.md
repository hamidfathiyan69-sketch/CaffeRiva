# Real local virtual machines (separate from the React demonstration)

Two independently packaged projects for an **x86-64 Windows 11 laptop with Docker Desktop, Linux containers, and working nested KVM virtualization**:

| Project | Runtime | Browser viewer | Persistent disk |
|---|---|---|---|
| `linux` | `qemux/qemu:7.50`, Linux Mint installer | http://127.0.0.1:8007 | `linux/storage/` |
| `windows` | `dockurr/windows:6.06`, Windows 11 Pro installer | http://127.0.0.1:8008 | `windows/storage/` |

These are complete **launcher/configuration projects**, not preinstalled OS disk images or replacements for Windows licensing. A browser streams the real guest's display; it does not emulate the OS in JavaScript. The existing React shell at `/` is unchanged and is not pretending to control these guests.

**Support gate:** upstream explicitly excludes Docker Desktop on Windows 10, Linux Desktop and macOS for this KVM approach. Windows 11 is necessary but not sufficient: BIOS virtualization, nested virtualization, the WSL/Docker engine and the laptop CPU must expose `/dev/kvm` and `/dev/net/tun` to the actual container. `CHECK.cmd` tests device accessibility and fails with guidance. It does not reconfigure BIOS/WSL or prove the guest has booted. If this fails, use a conventional Hyper-V/VMware/VirtualBox VM; browser streaming for that is a separate integration, not an automatic fallback shipped here.

## On the user's Windows computer

1. Download and extract **one** ZIP into a local NTFS directory, for example `C:\ArenaVMs\Linux` or `C:\ArenaVMs\Windows`. Avoid OneDrive, cloud-synced folders, junctions, USB FAT filesystems and network shares. Each ZIP has one project root with `START.cmd`; open that root.
2. Install Docker Desktop from https://www.docker.com/products/docker-desktop/ (check its current license/requirements). Select the WSL 2 engine and **Linux containers**. Enable virtualization using your machine manufacturer's instructions, not a script from an untrusted source. Start Docker Desktop and wait until its engine is ready.
3. Recommended: **16 GB or more host RAM**, 80 GB free per guest, a 64-bit Intel/AMD CPU with virtualization, and sufficient Docker VM RAM for the 4 GB guest plus runtime overhead. Running both guests simultaneously needs more resources, typically 24–32 GB host RAM. Disk use grows with installed software/downloads. Do not interpret a sparse 64 GB guest disk as a 64 GB physical allocation guarantee.
4. Double-click `CHECK.cmd`. The pinned hypervisor container image may download; no OS ISO is started by the check. A KVM error must be resolved before continuing.
5. Double-click `START.cmd`. The viewer opens before the guest is ready; OS downloads and installation can take many minutes and require several GB of internet traffic. Use `LOGS.cmd` and the viewer to follow progress. A "container started" message is **not** a successful installation.
6. Linux: perform the graphical installer in the viewer. Windows: follow the automatic installation in the viewer and apply your valid license. Read each project's `README-FA.md` before installing.

There is no `npm install`, Vite server, Excel file or standalone `.exe` launcher in these projects. `.cmd` files are ordinary inspectable Windows launchers. They invoke only the included PowerShell script with a **per-process** execution-policy bypass; no global execution policy is changed and no host admin privileges are requested. Managed computers may forbid this; do not circumvent your organization's policies.

## Persistent files and safe operation

- The entire guest disk and firmware/install state live in the project's **`storage` bind mount**. Installed programs, guest accounts, files, browser profile/cookies and settings survive container stop/start and container recreation **as long as the same intact disk remains mounted** and the application itself saves its work.
- Closing a browser tab does not stop the VM. Keep Docker running to keep guest processes alive. Shutting down the guest does not save unsaved application documents/RAM. Power loss can corrupt a disk; this is not an always-on cloud desktop or a RAM snapshot system.
- Before stopping Docker/Windows or backing up, **shut down inside the guest first**, wait for the viewer to show it has stopped, then run `STOP.cmd`. The script allows up to two minutes for shutdown; an unresponsive guest can still be force-stopped by Docker. Never use this as a substitute for guest shutdown.
- `START.cmd` uses `up --no-recreate` to avoid silently applying config changes. Moving/deleting `storage`, changing the Compose project identity, reinstalling over the disk or switching OS settings can lose data. Never run reset/prune/down-volume commands as a troubleshooting shortcut.
- `shared/` is the **only** explicit host file-exchange folder; your Windows user directory and Docker socket are not mounted. Windows exposes it through the upstream Shared folder. Linux can mount it inside the guest with `sudo mkdir -p /mnt/host-shared` then `sudo mount -t 9p -o trans=virtio,version=9p2000.L shared /mnt/host-shared` if that guest supports 9p. This manual mount is per boot unless you deliberately configure the guest's fstab.
- `BACKUP.cmd` requires a stopped container, checks free space, copies disk/shared/settings/credentials, verifies SHA-256 and only marks a backup complete when successful. Full disk copying/hashing can take a long time; sparse files may expand, using substantially more physical space. `.partial` folders are NOT completed backups. Backups are not encrypted.
- Before moving a project or restoring into a fresh copy, shut down the original guest and run `STOP.cmd` then `DETACH.cmd` **from the original directory**. Detach requires an explicit `DETACH` confirmation and removes only the stopped runtime container, never volumes/disks. A location guard refuses to reuse a container whose recorded working directory belongs to another extracted copy; this prevents silently booting the old disk after a restore.
- `RESTORE.cmd` verifies manifest hashes/type/path safety and restores **only into a fresh extraction with no existing settings or nonempty data folders**. Run it **before START** in that fresh copy. Paste the full backup-directory path when prompted and confirm `RESTORE`. Do not start the old and restored copy simultaneously: their Compose identity/port deliberately coincide. An interrupted restore leaves a marker that blocks Start; extract another fresh project and restore there instead of deleting the marker.
- Use host full-disk encryption (for example BitLocker where available) and a private external backup as appropriate. Local NTFS ACLs protect generated credentials/backups from other normal accounts but do not defend against administrators, malware, someone controlling Docker, or an unlocked desktop.

### Linux Mint host-space budget (manager 1.0.4)

For the shipped `BOOT=mint` raw image at `storage/mint/data.img`, first creation requires the configured disk capacity **plus** the configured initial free-space reserve (12 GiB by default). This is deliberately conservative; the old 12 GiB-only creation gate was insufficient on Windows bind mounts. For an existing, nonempty, non-sparse, non-compressed raw file on NTFS, startup budgets only requested growth plus a **4 GiB host free-space floor**. It refuses shrinking, zero-length disks, a missing disk after installer ejection, and recognized alternate disk formats. Sparse/compressed files or other filesystems receive no allocation credit: logical length is not physical disk use. This is a capacity check, not validation of guest installation or disk health. The Windows guest's existing startup policy is unchanged.

The 4 GiB runtime floor is an operational policy, **not a guarantee against exhaustion**. Free more space when possible, monitor both host and guest filesystems, and never place a full backup/snapshot on a nearly full VM drive. Docker/WSL data can also consume the Windows system drive independently of the guest's bind-mounted disk. No files are automatically deleted, compacted or resized by this check.

## Credentials and network boundary

Windows initializes a unique high-entropy account password once in `.env` and `secrets/WINDOWS-LOGIN.txt` (user `ArenaUser`). Both are private local files, not shipped in the ZIP. Do not screenshot or share them. Editing `.env` after installation does **not** reset the installed guest's password; change it inside Windows. Linux credentials are chosen by the user in the installer.

Only `127.0.0.1` viewer ports are published. No RDP/VNC port is published, no public tunnel/reverse proxy is enabled, and no authentication server is deployed. The viewer itself is **not a hardened authenticated remote-access portal**: other processes/users on the host can reach the localhost viewer and control the guest console. Guest login is not a substitute for securing console access. Do not change bindings to `0.0.0.0`, forward these ports to a LAN/the internet, or run untrusted code on the host. Multiuser/public deployment needs an authenticated TLS gateway and a separate security design.

A VM is not a guarantee that arbitrary malware is safe to run. Only install trusted, licensed software; shared folders and the guest's internet access remain attack surfaces. The Windows guest supports compatible Windows `.exe` applications, not every driver, game anti-cheat, GPU workload or hardware-dependent program. Linux uses Linux applications/packages; it does not magically execute all Windows software.

## Optional Linux text clipboard (kit 1.0.6)

Clipboard sharing is **off by default**. Inside the installed Mint desktop, enable its network if necessary with `nmcli networking on`, then run `sudo apt update` and `sudo apt install spice-vdagent`. The package alone does not connect the clipboard. Save work, shut down **inside Mint**, and run `STOP.cmd` if the container is still running. Then run `powershell -NoProfile -ExecutionPolicy Bypass -File .\Enable-Clipboard.ps1` from the Linux project root (or pass its full path with `-ProjectRoot`). Confirm `CLIPBOARD` only after shutdown.

The helper locks project operations, verifies ownership and stopped state, probes the **already cached runtime image** for the `qemu-vdagent` backend without network/devices, and refuses custom ports, mounts or QEMU arguments. It adds a dedicated virtio serial clipboard channel (`mouse=off` preserves the original input device). It also extracts the installed noVNC UI from the stopped container and changes its ASCII-keystroke Send handler to the actual noVNC clipboard API. Only recognized handlers are patched; upstream license headers remain intact. Only the read-only `app/ui.js` overlay lives in `.clipboard/`; keep this folder with the kit. The helper updates the panel hint through JavaScript, never by mounting `vnc.html`. Upstream audio startup edits that HTML with `sed -i`, so a single-file HTML bind mount (even writable) would fail with `Device or resource busy`. Add-on 1.0.1 migrates the failing 1.0.0 setup by dropping only that legacy HTML mount; its unused local HTML file can remain. A unique `compose.before-clipboard-*.json` records the original configuration. Only the stopped runtime container is removed (no force/volume deletion); `storage`, `.env`, guest accounts, disk size and local-only ports are preserved. The helper does **not** start the guest or guarantee end-to-end clipboard delivery.

Start using the normal manager, log into Mint, and hard-refresh the browser (`Ctrl+F5`). Expand noVNC's left control bar and open **Clipboard**:

- **Windows to Mint:** copy text in Windows, paste into the Clipboard panel, click **Send**, then paste in the guest application (`Ctrl+Shift+V` in its terminal; usually `Ctrl+V` in a text editor). Send sets a clipboard buffer, rather than automatically typing/executing commands.
- **Mint to Windows:** copy guest text (`Ctrl+Shift+C` for terminal text, usually `Ctrl+C` elsewhere). It should appear in the Clipboard panel. Select/copy that panel's text with Windows `Ctrl+C` and paste into a Windows editor.
- Test a harmless English and Persian phrase in a **text editor**, not a shell. Browser restrictions mean automatic system-clipboard synchronization and direct host-to-canvas Ctrl+V are **not promised**. No files, images, passwords or history are stored by this helper. Clipboard sharing does expose copied guest text to the connected viewer; do not use it with an untrusted guest or sensitive clipboard content.

If a probe/patch fails, stop and share the error; do not delete storage or reinstall. If the desktop boots but text does not transfer, inspect `ls /dev/virtio-ports` and `pgrep -a spice` **inside Mint** to diagnose the channel/session agent. Reverting: shut down the guest, run STOP then DETACH with confirmation from the original directory, restore the specific pre-clipboard Compose backup to `compose.yaml`, and start normally. Keep the same disk and settings; do not restore a whole kit over your data. The guest package can remain installed. These clipboard transformations/guards are tested in CI; actual guest/noVNC clipboard operation still requires target-machine validation.

For **file transfer**, use the separately documented `shared`/9p mount. Clipboard sharing is text-only.

## Settings and updates

`.env` accepts `VM_RAM=4G`, `VM_CPUS=2`, `VM_DISK=64G`; do not shrink an existing disk. A larger virtual disk may require extending its guest partition. Changes to container environment are intentionally **not silently applied** by Start. After a verified stopped backup, advanced users can review `docker compose --env-file .env -f compose.yaml config --quiet`, then run `docker compose --env-file .env -f compose.yaml up -d --force-recreate` themselves from the correct project directory. Keep the same storage/project identity and understand that this starts the guest. Do not use `down -v`, delete files, or change guest OS selectors to "repair" an existing disk.

Runtime image versions are explicit tags (not `latest`). Tags are upstream-controlled, not immutable digests; Docker caches a pulled image, and Start does not automatically upgrade it. An administrator can audit/pin a trusted digest before production use. Linux `BOOT=mint` and Windows `VERSION=11` are upstream download selectors, **not OS patch-version pins**; exact downloaded OS media depends on the upstream release. Keep guests patched from inside the OS. No ISO is redistributed, and Windows activation/license is your responsibility.

For a custom, verified official ISO, upstream supports a read-only bind mount `./installer.iso:/boot.iso:ro` for QEMU or `./installer.iso:/custom.iso:ro` for Windows. This is an advanced manual Compose change; do it only for a fresh VM and verify the vendor's published media checksum first. Do not switch installation media on an existing production disk without a backup.

## Source, packaging and validation

```bash
python3 virtual-machines/build_kits.py
python3 -m unittest discover -s virtual-machines/tests -v
```

The deterministic builder uses an explicit source allowlist and packages each project independently with its own manager script, English/Farsi guides, command launchers, pinned Compose config, version/source metadata and SHA-256 file inventory. It never recurses into `storage`, `shared`, `secrets`, `.env`, backups or caches. The small generated source-kit ZIPs in `packages/` are intentionally versioned deliverables; VM disks, ISO files, credentials and personal data are ignored by Git. The source projects also run from this repo with `Run.ps1` falling back to `../shared/Manage-VM.ps1`.

**Validation boundary:** configuration/inventory/security-invariant tests and PowerShell grammar parsing can be performed in the development sandbox. This sandbox has no Docker daemon, KVM, Windows guest or PowerShell runtime. No claim is made that OS downloads, Docker pulls, VM installation, browser streaming, ACL behavior or backup/restore have been runtime-tested here. Verify `CHECK → first install → save test file → guest shutdown → STOP → START → verify file → stopped BACKUP → fresh-copy RESTORE` on the target laptop before trusting important data. Neither project alters the React app.

Upstream references verified when preparing these kits:
- https://github.com/qemus/qemu/tree/v7.50 — QEMU integration (MIT project; its bundled software has separate licenses).
- https://github.com/dockur/windows/tree/v6.06 — Windows integration (MIT project; Windows is separately licensed).
- https://github.com/qemus/qemu#requirements and https://github.com/dockur/windows#requirements — host/KVM requirements.

Only our integration text/configuration/scripts are packaged. Third-party images, operating-system media and binaries are downloaded by Docker/upstream on your host and remain subject to their own licenses and terms.
