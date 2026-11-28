#!/usr/bin/env python3
"""
NuLimitPy Desktop Application Entrypoint (`NuLimitPy.exe`).
Launches the embedded NuLimitPy Python Engine + UI bundle inside a standalone desktop window.
"""

from __future__ import annotations

import os
import pathlib
import shutil
import subprocess
import sys
import threading
import webbrowser

from engine.server import create_server


def resolve_bundle_dir() -> pathlib.Path:
    meipass = getattr(sys, "_MEIPASS", None)
    if meipass:
        return pathlib.Path(meipass)
    return pathlib.Path(__file__).resolve().parent


def find_chromium_app_binary() -> str | None:
    if sys.platform == "win32":
        candidates = [
            os.path.expandvars(r"%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe"),
            os.path.expandvars(r"%ProgramFiles%\Microsoft\Edge\Application\msedge.exe"),
            os.path.expandvars(r"%ProgramFiles%\Google\Chrome\Application\chrome.exe"),
            os.path.expandvars(r"%LocalAppData%\Google\Chrome\Application\chrome.exe"),
        ]
        for c in candidates:
            if os.path.isfile(c):
                return c
    for name in ("microsoft-edge", "google-chrome", "chromium", "chromium-browser"):
        found = shutil.which(name)
        if found:
            return found
    return None


def main() -> None:
    bundle_dir = resolve_bundle_dir()
    dist_dir = bundle_dir / "dist"
    if not dist_dir.is_dir():
        raise FileNotFoundError(
            f"Built UI assets not found at {dist_dir}. Run `npm run build` before launching desktop mode."
        )

    server = create_server(host="127.0.0.1", port=0, static_dir=dist_dir)
    port = server.server_address[1]
    url = f"http://127.0.0.1:{port}"

    srv_thread = threading.Thread(target=server.serve_forever, daemon=True)
    srv_thread.start()

    # Tier 1: Native OS WebView window if pywebview is installed
    try:
        import webview  # type: ignore

        webview.create_window(
            "NuLimitPy — Tactical Pipeline IDE & Trace Analyzer",
            url,
            width=1380,
            height=880,
            min_size=(960, 640),
            background_color="#090a0d",
        )
        webview.start()
        server.shutdown()
        return
    except ImportError:
        pass

    # Tier 2: Frameless Native App Window via preinstalled Edge / Chromium
    browser_bin = find_chromium_app_binary()
    if browser_bin:
        proc = subprocess.Popen(
            [
                browser_bin,
                f"--app={url}",
                "--window-size=1380,880",
                "--disable-extensions",
            ]
        )
        try:
            proc.wait()
        except KeyboardInterrupt:
            proc.terminate()
        finally:
            server.shutdown()
        return

    # Tier 3: Standard default browser fallback
    print(f"NuLimitPy running at {url} (Press Ctrl+C to exit)")
    webbrowser.open(url)
    try:
        srv_thread.join()
    except KeyboardInterrupt:
        server.shutdown()


if __name__ == "__main__":
    main()
