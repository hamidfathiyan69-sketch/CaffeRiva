#!/usr/bin/env python3
"""Deterministic source-only native-Mint helper; never enumerate VM storage."""
import argparse
import hashlib
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parent
FILES = ('Native-Mint.ps1', 'Native.Common.ps1', 'README-FA.md', 'INSPECT.cmd',
         'INSTALL-QEMU.cmd', 'PREPARE.cmd', 'START-NATIVE.cmd', 'ROLLBACK.cmd')
TARGET = ROOT / 'packages/Arena-Mint-Native.zip'


def build():
    output = BytesIO()
    with ZipFile(output, 'w', compression=ZIP_DEFLATED) as archive:
        for name in FILES:
            data = (ROOT / 'native-linux' / name).read_bytes().replace(b'\r\n', b'\n')
            if name.endswith('.cmd'):
                data = data.replace(b'\n', b'\r\n')
            info = ZipInfo('Arena-Mint-Native/' + name, date_time=(2026, 11, 29, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            info.compress_type = ZIP_DEFLATED
            archive.writestr(info, data)
    return output.getvalue()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    data = build()
    checksum = hashlib.sha256(data).hexdigest() + '  ' + TARGET.name + '\n'
    sums = TARGET.with_suffix('.sha256')
    if args.check:
        if not TARGET.exists() or TARGET.read_bytes() != data or not sums.exists() or sums.read_text() != checksum:
            raise SystemExit('Native helper ZIP is stale. Run python virtual-machines/build_native.py')
    else:
        TARGET.parent.mkdir(parents=True, exist_ok=True)
        TARGET.write_bytes(data)
        sums.write_text(checksum, encoding='ascii')
    print(checksum, end='')


if __name__ == '__main__':
    main()
