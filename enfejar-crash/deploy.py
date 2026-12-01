#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Enfejar Tactical — Windows .exe build pipeline
==============================================
Builds the self-contained Windows executable via `dotnet publish`, optionally
code-signs it with signtool, and zips the result.

Requires (on Windows):
    - .NET 8 SDK
    - Microsoft.Web.WebView2.Runtime (ships with Win11; install on Win10)
    - signtool.exe (Windows SDK) + cert_config.json for signing (optional)

Usage:
    python deploy.py                # full: publish -> sign -> zip
    python deploy.py --sign-only    # sign an existing publish/ folder
    python deploy.py --no-zip       # publish + sign, skip zip
"""
from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
APP_CSPROJ = ROOT / "src" / "EnfejarCrash.App" / "EnfejarCrash.App.csproj"
PUBLISH = ROOT / "publish"
OUT_ZIP = ROOT / "EnfejarCrash.exe.zip"
CERT = ROOT / "cert_config.json"


def run(cmd: list[str]) -> None:
    print("+", " ".join(cmd))
    r = subprocess.run(cmd, cwd=str(ROOT))
    if r.returncode != 0:
        sys.exit(r.returncode)


def build() -> None:
    if PUBLISH.exists():
        shutil.rmtree(PUBLISH)
    PUBLISH.mkdir(parents=True)
    run([
        "dotnet", "publish", str(APP_CSPROJ), "-c", "Release",
        "-r", "win-x64", "--self-contained", "true", "-o", str(PUBLISH),
    ])


def sign() -> None:
    if not CERT.exists():
        print("! cert_config.json not found -> skipping signing")
        return
    cfg = json.loads(CERT.read_text(encoding="utf-8"))
    pfx = Path(cfg["pfx_path"])
    pw = cfg.get("password", "")
    signtool = shutil.which("signtool")
    if not signtool:
        print("! signtool.exe not found -> skipping signing")
        return
    files = sorted(PUBLISH.rglob("*.exe")) + sorted(PUBLISH.rglob("*.dll"))
    for f in files:
        run([
            signtool, "sign", "/f", str(pfx), "/p", pw, "/fd", "sha256",
            "/t", cfg.get("tsp_server", "http://timestamp.digicert.com"), str(f),
        ])


def zipit() -> None:
    with zipfile.ZipFile(OUT_ZIP, "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(PUBLISH.rglob("*")):
            if f.is_file():
                z.write(f, f"{PUBLISH.name}/{f.relative_to(PUBLISH)}")
    print(f"created {OUT_ZIP}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--sign-only", action="store_true")
    ap.add_argument("--no-zip", action="store_true")
    a = ap.parse_args()
    if not a.sign_only:
        build()
    sign()
    if not a.no_zip:
        zipit()
    print(f"done -> {PUBLISH}")


if __name__ == "__main__":
    main()
