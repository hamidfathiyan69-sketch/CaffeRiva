#!/usr/bin/env python3
"""Build deterministic independent source kits. Never enumerate user VM data."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parent
VERSION = "1.0.5"
ACTIONS = ("START", "STOP", "CHECK", "STATUS", "LOGS", "OPEN", "BACKUP", "RESTORE", "DETACH")


def read_source(path: Path) -> bytes:
    data = path.read_bytes().replace(b"\r\n", b"\n")
    return data.replace(b"\n", b"\r\n") if path.suffix == ".cmd" else data


def payload(kind: str) -> dict[str, bytes]:
    if kind not in {"linux", "windows"}:
        raise ValueError("Unknown kit")
    folder = ROOT / kind
    local_names = ["project.json", "compose.yaml", ".env.example", "README-FA.md", "Run.ps1"]
    local_names += [name + ".cmd" for name in ACTIONS]
    if kind == "linux":
        local_names += ["FINISH-INSTALL.cmd", "Enable-Clipboard.ps1"]
    files = {name: read_source(folder / name) for name in local_names}
    files["Manage-VM.ps1"] = read_source(ROOT / "shared" / "Manage-VM.ps1")
    files["README.md"] = read_source(ROOT / "README.md")
    files["LICENSE.txt"] = read_source(ROOT / "shared" / "LICENSE.txt")
    files[".gitignore"] = (
        ".env\nstorage/\nshared/\nsecrets/\nbackups/\n.vm-operation.lock\n"
        ".restore-in-progress\n*.partial/\n.clipboard/\ncompose.before-clipboard-*.json\n"
    ).encode("utf-8")
    inventory = {
        "kitVersion": VERSION,
        "kind": kind,
        "runtimeTested": False,
        "requires": "Windows 11 x86-64, Docker Desktop Linux engine, nested KVM/TUN",
        "files": {name: hashlib.sha256(data).hexdigest() for name, data in sorted(files.items())},
    }
    files["MANIFEST.json"] = (json.dumps(inventory, indent=2) + "\n").encode("utf-8")
    return files


def build(output: Path) -> list[Path]:
    output.mkdir(parents=True, exist_ok=True)
    archives = []
    for kind in ("linux", "windows"):
        name = f"Arena-{kind.title()}-VM"
        path = output / (name + ".zip")
        with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
            for relative, data in sorted(payload(kind).items()):
                info = zipfile.ZipInfo(f"{name}/{relative}", date_time=(2026, 11, 29, 0, 0, 0))
                info.compress_type = zipfile.ZIP_DEFLATED
                info.create_system = 3
                info.external_attr = 0o100644 << 16
                archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
        with zipfile.ZipFile(path) as archive:
            if archive.testzip():
                raise RuntimeError(f"Invalid ZIP: {path}")
        archives.append(path)
    checksums = "".join(f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n" for path in archives)
    (output / "SHA256SUMS.txt").write_text(checksums, encoding="utf-8", newline="\n")
    return archives


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "packages")
    args = parser.parse_args()
    for result in build(args.output):
        print(f"{result}: {result.stat().st_size:,} bytes")
