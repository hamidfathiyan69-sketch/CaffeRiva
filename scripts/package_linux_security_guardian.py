#!/usr/bin/env python3
"""Deterministic standalone guardian ZIP, sharing the existing Persian renderer."""
import argparse
import hashlib
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'scripts/linux-security-guardian'
DISPLAY = ROOT / 'scripts/mint-control-center'
TARGET = ROOT / 'virtual-machines/packages/Linux-Security-Guardian.zip'


def build():
    files = [(name, SOURCE / name) for name in ('app.py', 'guardian.py', 'install.sh', 'README.fa.md')]
    files.append(('rtl.py', DISPLAY / 'rtl.py'))
    for path in sorted((DISPLAY / 'vendor').rglob('*')):
        if path.is_file() and '__pycache__' not in path.parts and path.suffix != '.pyc':
            files.append((str(path.relative_to(DISPLAY)), path))
    output = BytesIO()
    with ZipFile(output, 'w', compression=ZIP_DEFLATED) as archive:
        for name, path in files:
            if path.is_symlink():
                raise SystemExit('Unexpected source symlink: ' + str(path))
            info = ZipInfo('Linux-Security-Guardian/' + name, date_time=(2026, 11, 29, 0, 0, 0))
            info.create_system = 3
            info.external_attr = (0o100755 if name.endswith('.sh') else 0o100644) << 16
            info.compress_type = ZIP_DEFLATED
            archive.writestr(info, path.read_bytes())
    return output.getvalue()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    data = build()
    checksum = hashlib.sha256(data).hexdigest() + '  ' + TARGET.name + '\n'
    sums = TARGET.with_suffix('.sha256')
    if args.check:
        if not TARGET.is_file() or TARGET.read_bytes() != data or not sums.is_file() or sums.read_text() != checksum:
            raise SystemExit('Guardian ZIP differs from source; rebuild with scripts/package_linux_security_guardian.py')
    else:
        TARGET.parent.mkdir(parents=True, exist_ok=True)
        TARGET.write_bytes(data)
        sums.write_text(checksum, encoding='ascii')
    print(checksum, end='')


if __name__ == '__main__':
    main()
