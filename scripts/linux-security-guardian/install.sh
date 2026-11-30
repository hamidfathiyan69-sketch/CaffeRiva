#!/usr/bin/env bash
# Installs the local guardian only. Never modifies firewall/SSH/project settings.
set -euo pipefail
[ "$(id -u)" -ne 0 ] || { echo 'Run without sudo, as your normal Mint user.' >&2; exit 1; }
[ "$(uname -s)" = Linux ] || { echo 'Linux Mint desktop is required.' >&2; exit 1; }
source_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
/usr/bin/python3 -c 'import sys; assert sys.version_info >= (3,10)'
if ! /usr/bin/python3 -c 'import tkinter' 2>/dev/null; then
    echo 'The desktop UI requires python3-tk. Only this prerequisite will be installed.'
    read -r -p 'Allow apt update + install python3-tk? Type YES: ' answer
    [ "$answer" = YES ] || { echo 'Cancelled. Nothing installed.'; exit 1; }
    sudo apt-get update
    sudo apt-get install -y python3-tk
fi
parent="$HOME/.local/share"
state="$HOME/.local/state/cafferiva-security-guardian"
target="$parent/cafferiva-security-guardian"
for path in "$HOME/.local" "$parent" "$HOME/.local/state" "$state" "$target"; do
    [ ! -L "$path" ] || { echo "Unexpected symlink: $path" >&2; exit 1; }
done
mkdir -p "$parent" "$state"
chmod 700 "$state"
[ ! -L "$state/operation.lock" ] || { echo 'Unexpected lock symlink.' >&2; exit 1; }
exec 9>>"$state/operation.lock"
flock -n 9 || { echo 'Close the guardian before installing/updating.' >&2; exit 1; }
stage="$(mktemp -d "$parent/.guardian-stage.XXXXXXXX")"
# Never recursively delete user paths; a failed stage is kept for diagnosis.
trap 'if [ -n "${stage:-}" ] && [ -d "$stage" ]; then rmdir "$stage" 2>/dev/null || true; fi' EXIT
for name in app.py guardian.py README.fa.md; do
    [ -f "$source_dir/$name" ] && [ ! -L "$source_dir/$name" ] || { echo "Missing source: $name" >&2; exit 1; }
    cp -- "$source_dir/$name" "$stage/$name"
done
shared="$source_dir"
[ -f "$shared/rtl.py" ] || shared="$source_dir/../mint-control-center"
[ -f "$shared/rtl.py" ] && [ ! -L "$shared/rtl.py" ] && [ -d "$shared/vendor" ] && [ ! -L "$shared/vendor" ] || { echo 'Missing Persian display sources.' >&2; exit 1; }
if find "$shared/vendor" -type l -print -quit | grep -q .; then
    echo 'Unexpected symlink in display sources.' >&2; exit 1
fi
cp -- "$shared/rtl.py" "$stage/rtl.py"
cp -R -- "$shared/vendor" "$stage/vendor"
find "$stage" -type d -exec chmod 700 {} +
find "$stage" -type f -exec chmod 600 {} +
/usr/bin/python3 -m py_compile "$stage/app.py" "$stage/guardian.py" "$stage/rtl.py"
PYTHONPATH="$stage" /usr/bin/python3 -c 'from rtl import visual; from guardian import VERSION; assert visual("سلام") != "سلام"; print("Guardian sources verified:", VERSION)'
if [ -e "$target" ]; then
    [ -d "$target" ] || { echo 'Unexpected target type.' >&2; exit 1; }
    mv -- "$target" "$parent/cafferiva-security-guardian.previous-$(date +%s)-$$"
fi
mv -- "$stage" "$target"
stage=''
/usr/bin/python3 - "$target" <<'PY'
from pathlib import Path
import subprocess
import sys
home = Path.home()
install = Path(sys.argv[1])
def quote(value):
    return '"' + str(value).replace('\\', '\\\\').replace('"', '\\"').replace('`', '\\`').replace('$', '\\$').replace('%', '%%') + '"'
content = ('[Desktop Entry]\nType=Application\nVersion=1.0\nName=Linux Security Guardian\n'
           'Comment=Local unprivileged Linux security observations\nIcon=security-high\n'
           f'Exec=/usr/bin/python3 {quote(install / "app.py")}\n'
           'Terminal=false\nCategories=System;Security;Utility;\n')
applications = home / '.local/share/applications'
try:
    result = subprocess.run(['xdg-user-dir', 'DESKTOP'], capture_output=True, text=True, timeout=5)
    desktop = Path(result.stdout.strip()) if result.returncode == 0 and result.stdout.strip() else home / 'Desktop'
except (OSError, subprocess.TimeoutExpired):
    desktop = home / 'Desktop'
if not desktop.is_absolute() or not desktop.is_relative_to(home) or desktop == home:
    desktop = home / 'Desktop'
for directory in (applications, desktop):
    if any(part.is_symlink() for part in (directory, *directory.parents)):
        raise SystemExit('Unexpected launcher directory symlink.')
    directory.mkdir(parents=True, exist_ok=True)
    launcher = directory / 'linux-security-guardian.desktop'
    if launcher.is_symlink():
        raise SystemExit('Unexpected launcher symlink.')
    launcher.write_text(content, encoding='utf-8')
    launcher.chmod(0o700)
    if directory == desktop:
        try:
            subprocess.run(['gio', 'set', str(launcher), 'metadata::trusted', 'true'], capture_output=True, timeout=5)
        except (OSError, subprocess.TimeoutExpired):
            pass
    print('Launcher:', launcher)
PY
flock -u 9
exec 9>&-
echo 'Installed Linux Security Guardian. No autostart, network scan or configuration changes.'
if [ "${1:-}" = --launch ]; then
    exec /usr/bin/python3 "$target/app.py"
fi
