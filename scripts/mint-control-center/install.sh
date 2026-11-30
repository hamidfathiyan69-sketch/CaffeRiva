#!/usr/bin/env bash
# Installs only the LOCAL panel + launchers. Project setup is a separate approval.
set -euo pipefail
[ "$(id -u)" -ne 0 ] || { echo 'Run as your normal Mint user, without sudo.' >&2; exit 1; }
[ "$(uname -s)" = 'Linux' ] || { echo 'This installer targets Linux Mint.' >&2; exit 1; }
source_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
command -v /usr/bin/python3 >/dev/null || { echo 'System Python 3 is required.' >&2; exit 1; }
/usr/bin/python3 -c 'import sys; assert sys.version_info >= (3,10), "Python >= 3.10 required"'
packages=()
/usr/bin/python3 -c 'import tkinter' 2>/dev/null || packages+=(python3-tk)
command -v pkexec >/dev/null 2>&1 || packages+=(pkexec)
if [ "${#packages[@]}" -gt 0 ]; then
    printf '\nPanel prerequisites needed: %s\n' "${packages[*]}"
    echo 'No Node/project installation starts here. Authentication stays in this terminal.'
    read -r -p 'Allow apt update + install ONLY these prerequisites? Type YES: ' answer
    [ "$answer" = 'YES' ] || { echo 'Cancelled. No panel installed.'; exit 1; }
    sudo apt-get update
    sudo apt-get install -y "${packages[@]}"
    /usr/bin/python3 -c 'import tkinter'
fi
parent="$HOME/.local/share"
state="$HOME/.local/state/cafferiva-control-center"
target="$parent/cafferiva-control-center"
for path in "$HOME/.local" "$parent" "$HOME/.local/state" "$state" "$target"; do
    [ ! -L "$path" ] || { echo "Refusing symlink: $path" >&2; exit 1; }
done
mkdir -p "$parent" "$state"
chmod 700 "$state"
[ ! -L "$state/operation.lock" ] || { echo 'Unexpected lock symlink.' >&2; exit 1; }
exec 9>>"$state/operation.lock"
flock -n 9 || { echo 'Close the existing panel before installing/updating it.' >&2; exit 1; }
stage="$(mktemp -d "$parent/.cafferiva-panel.XXXXXXXX")"
trap 'if [ -n "${stage:-}" ] && [ -d "$stage" ]; then rmdir "$stage" 2>/dev/null || true; fi' EXIT
for file in core.py app.py rtl.py node-toolchain.sh README.fa.md; do
    [ -f "$source_dir/$file" ] && [ ! -L "$source_dir/$file" ] || { echo "Missing source file: $file" >&2; exit 1; }
    cp -- "$source_dir/$file" "$stage/$file"
done
[ -d "$source_dir/vendor" ] && [ ! -L "$source_dir/vendor" ] || { echo 'Missing display dependencies.' >&2; exit 1; }
if find "$source_dir/vendor" -type l -print -quit | grep -q .; then
    echo 'Unexpected symlink in display dependencies.' >&2; exit 1
fi
cp -R -- "$source_dir/vendor" "$stage/vendor"
find "$stage/vendor" -type d -exec chmod 700 {} +
find "$stage/vendor" -type f -exec chmod 600 {} +
chmod 700 "$stage" "$stage/node-toolchain.sh"
chmod 600 "$stage/core.py" "$stage/app.py" "$stage/rtl.py" "$stage/README.fa.md"
/usr/bin/python3 -m py_compile "$stage/core.py" "$stage/app.py" "$stage/rtl.py"
PYTHONPATH="$stage" /usr/bin/python3 -c 'from rtl import visual; assert visual("سلام") != "سلام"'
# Keep the previous app code only. Never move/delete project, VM or user reports.
if [ -e "$target" ]; then
    [ -d "$target" ] || { echo 'Unexpected install target.' >&2; exit 1; }
    backup="$parent/cafferiva-control-center.previous-$(date +%s)-$$"
    mv -- "$target" "$backup"
    echo "Previous PANEL CODE kept at: $backup"
fi
mv -- "$stage" "$target"
stage=''
/usr/bin/python3 - "$target" <<'PY'
import os, subprocess, sys
from pathlib import Path
install = Path(sys.argv[1])
sys.path.insert(0, str(install))
from core import desktop_entry
home = Path.home()
applications = home / '.local/share/applications'
if applications.is_symlink():
    raise SystemExit('Unexpected applications directory symlink.')
applications.mkdir(parents=True, exist_ok=True)
try:
    result = subprocess.run(['xdg-user-dir', 'DESKTOP'], capture_output=True, text=True, timeout=5)
    desktop = Path(result.stdout.strip()) if result.returncode == 0 and result.stdout.strip() else home / 'Desktop'
except (OSError, subprocess.TimeoutExpired):
    desktop = home / 'Desktop'
if not desktop.is_relative_to(home) or desktop == home or desktop.is_symlink():
    desktop = home / 'Desktop'
desktop.mkdir(parents=True, exist_ok=True)
for folder in (applications, desktop):
    target = folder / 'cafferiva-control-center.desktop'
    if target.is_symlink():
        raise SystemExit('Unexpected desktop launcher symlink.')
    target.write_text(desktop_entry(install), encoding='utf-8')
    target.chmod(0o700)
    if folder == desktop:
        try:
            subprocess.run(['gio', 'set', str(target), 'metadata::trusted', 'true'], capture_output=True, timeout=5)
        except (OSError, subprocess.TimeoutExpired):
            pass
    print('Launcher:', target)
PY
flock -u 9
exec 9>&-
echo 'Panel installed. Nothing was added to autostart. No project files were modified.'
echo 'Find CaffeRiva Control Center on the desktop or in the application menu.'
if [ "${1:-}" = '--launch' ]; then
    exec /usr/bin/python3 "$target/app.py"
fi
