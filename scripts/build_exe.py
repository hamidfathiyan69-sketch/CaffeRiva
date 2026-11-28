#!/usr/bin/env python3
"""
NuLimitPy Automated `.EXE` Builder for VS Code (`Ctrl+Shift+B`).
1. Generates a multi-layer custom Windows `.ico` icon (zero external image libraries needed).
2. Builds the optimized production UI (`npm run build` -> `dist/`).
3. Bundles `desktop_app.py` + `engine/` + `dist/` via PyInstaller into a single standalone executable.
"""

from __future__ import annotations

import os
import pathlib
import shutil
import struct
import subprocess
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent


def create_png_icon(size: int = 64) -> bytes:
    """Render a sleek dark obsidian + cyan-glow 3D icon as valid PNG bytes using stdlib zlib."""
    rows = bytearray()
    cx, cy = (size - 1) / 2.0, (size - 1) / 2.0
    radius = size * 0.45
    for y in range(size):
        rows.append(0)  # PNG filter type 0
        for x in range(size):
            dx, dy = x - cx, y - cy
            dist = (dx * dx + dy * dy) ** 0.5
            if dist > radius + 1.0:
                rows.extend((0, 0, 0, 0))
                continue
            alpha = 255 if dist <= radius else int(max(0.0, (radius + 1.0 - dist)) * 255)
            # Subtle glowing cyan rim
            if radius - 2.2 <= dist <= radius:
                rows.extend((56, 189, 248, alpha))
                continue
            # Obsidian 3D convex body
            shade = max(0.0, 1.0 - ((x / size) * 0.45 + (y / size) * 0.55))
            r = int(16 + shade * 24)
            g = int(20 + shade * 38)
            b = int(28 + shade * 58)
            # Crisp 'N' / pipeline glyph in center
            nx = (x - size * 0.28) / (size * 0.44)
            ny = (y - size * 0.26) / (size * 0.48)
            in_glyph = False
            if 0.0 <= ny <= 1.0 and 0.0 <= nx <= 1.0:
                if nx < 0.20 or nx > 0.80 or abs(nx - ny) < 0.16:
                    in_glyph = True
            if in_glyph:
                rows.extend((232, 240, 252, alpha))
            else:
                rows.extend((r, g, b, alpha))

    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(rows), level=9)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")


def write_ico(ico_path: pathlib.Path) -> None:
    ico_path.parent.mkdir(parents=True, exist_ok=True)
    png_data = create_png_icon(64)
    header = struct.pack("<HHH", 0, 1, 1)
    entry = struct.pack("<BBBBHHII", 64, 64, 0, 0, 1, 32, len(png_data), 6 + 16)
    ico_path.write_bytes(header + entry + png_data)


def run_step(cmd: list[str], label: str) -> None:
    print(f"\n==> {label}")
    print("    $", " ".join(cmd))
    subprocess.run(cmd, cwd=ROOT, check=True)


def main() -> None:
    npm_cmd = "npm.cmd" if os.name == "nt" else "npm"
    if not shutil.which(npm_cmd):
        sys.exit("Error: npm is not installed or not on PATH.")

    ico_path = ROOT / "assets" / "nulimitpy.ico"
    write_ico(ico_path)
    print(f"==> Generated application icon: {ico_path.relative_to(ROOT)}")

    if not (ROOT / "node_modules").is_dir():
        run_step([npm_cmd, "install"], "Installing frontend dependencies")

    run_step([npm_cmd, "run", "build"], "Building NuLimitPy production Web UI (dist/)")

    try:
        import PyInstaller  # type: ignore # noqa: F401
    except ImportError:
        run_step([sys.executable, "-m", "pip", "install", "pyinstaller"], "Installing PyInstaller")

    sep = ";" if os.name == "nt" else ":"
    release_dir = ROOT / "release"
    build_tmp = ROOT / "build" / "pyinstaller"

    pyi_cmd = [
        sys.executable,
        "-m",
        "PyInstaller",
        "--noconfirm",
        "--clean",
        "--onefile",
        "--windowed",
        "--name",
        "NuLimitPy",
        "--icon",
        str(ico_path),
        "--distpath",
        str(release_dir),
        "--workpath",
        str(build_tmp),
        "--specpath",
        str(build_tmp),
        "--add-data",
        f"{ROOT / 'dist'}{sep}dist",
        "--add-data",
        f"{ROOT / 'engine'}{sep}engine",
        str(ROOT / "desktop_app.py"),
    ]
    run_step(pyi_cmd, "Packaging standalone NuLimitPy executable")

    exe_name = "NuLimitPy.exe" if os.name == "nt" else "NuLimitPy"
    out_bin = release_dir / exe_name
    print(f"\n[SUCCESS] Final executable ready: {out_bin}")


if __name__ == "__main__":
    main()
