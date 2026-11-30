#!/usr/bin/env python3
"""Build/check a small deterministic source-only panel ZIP (no VM or node_modules)."""
import argparse
import hashlib
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'scripts/mint-control-center'
TARGET = ROOT / 'virtual-machines/packages/CaffeRiva-Mint-Control-Center.zip'
FILES = ('app.py', 'core.py', 'node-toolchain.sh', 'install.sh', 'README.fa.md', 'rtl.py')


def build():
    output = BytesIO()
    with ZipFile(output, 'w', compression=ZIP_DEFLATED) as archive:
        vendor = sorted(str(p.relative_to(SOURCE)) for p in (SOURCE / 'vendor').rglob('*')
                        if p.is_file() and '__pycache__' not in p.parts and p.suffix != '.pyc')
        for name in (*FILES, *vendor):
            info = ZipInfo('CaffeRiva-Mint-Control-Center/' + name, date_time=(2026, 11, 29, 0, 0, 0))
            info.create_system = 3
            info.external_attr = (0o100755 if name.endswith('.sh') else 0o100644) << 16
            info.compress_type = ZIP_DEFLATED
            archive.writestr(info, (SOURCE / name).read_bytes())
    return output.getvalue()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    data = build()
    checksum = f'{hashlib.sha256(data).hexdigest()}  {TARGET.name}\n'
    sums = TARGET.with_suffix('.sha256')
    if args.check:
        if not TARGET.is_file() or TARGET.read_bytes() != data or not sums.is_file() or sums.read_text() != checksum:
            raise SystemExit('Panel package differs from source. Run scripts/package_mint_control_center.py')
    else:
        TARGET.parent.mkdir(parents=True, exist_ok=True)
        TARGET.write_bytes(data)
        sums.write_text(checksum, encoding='ascii')
    print(checksum, end='')


if __name__ == '__main__':
    main()
