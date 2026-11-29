#!/usr/bin/env python3
"""
NuLimitPy Local HTTP Bridge & Static Asset Server.
Serves `/api/health`, `/api/run`, `/api/analyze`, and optional bundled `dist/` UI assets
when running as a standalone desktop `.exe` application.
"""

from __future__ import annotations

import argparse
import http.server
import json
import mimetypes
import os
import pathlib
import platform
import sys
import urllib.parse
from typing import Any

# Ensure engine package resolves whether invoked from root or frozen bundle
ROOT_DIR = pathlib.Path(__file__).resolve().parent.parent
if str(ROOT_DIR) not in sys.path:
    sys.path.insert(0, str(ROOT_DIR))

from engine.nulimitpy_engine import VERSION, Parser, analyze_ast, execute_with_trace, tokenize  # noqa: E402


class NuLimitRequestHandler(http.server.BaseHTTPRequestHandler):
    static_dir: pathlib.Path | None = None

    def _send_json(self, status: int, payload: dict[str, Any]) -> None:
        raw = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(raw)

    def do_GET(self) -> None:
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path == "/api/heartbeat":
            self._send_json(200, {"ok": True})
            return

        if parsed.path == "/api/health":
            self._send_json(
                200,
                {
                    "ok": True,
                    "name": "NuLimitPy",
                    "version": VERSION,
                    "python": platform.python_version(),
                    "platform": f"{platform.system()} {platform.release()}",
                    "pid": os.getpid(),
                },
            )
            return

        if parsed.path == "/wallpaper":
            wp_url = "/api/wallpaper-4k.jpg"
            html = (
                "<!DOCTYPE html><html dir=\"rtl\"><head><meta charset=\"utf-8\">"
                "<title>NuLimitPy 4K Wallpaper</title>"
                "<style>body{margin:0;background:#0b0d12;color:#e4e7ee;font-family:Consolas,monospace;text-align:center}"
                ".bar{padding:10px 16px;font-size:16px;color:#7dd3fc;background:#0d0f14}"
                "img{width:100vw;height:auto;display:block;cursor:default}</style></head><body>"
                "<div class=\"bar\">حالا روی خود عکس راست‌کلیک کن \u2192 «Set as desktop background» را بزن \u2014 تمام!</div>"
                "<img src=\"" + wp_url + "\" alt=\"NuLimitPy 4K Wallpaper\">"
                "</body></html>"
            )
            body = html.encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if parsed.path in ("/api/wallpaper-4k.jpg", "/api/wallpaper-4k.png"):
            name = "NuLimitPy-Wallpaper-4K.jpg" if parsed.path.endswith(".jpg") else "NuLimitPy-Wallpaper-4K.png"
            wp_file = ROOT_DIR / "wallpaper" / name
            if wp_file.is_file():
                data = wp_file.read_bytes()
                self.send_response(200)
                self.send_header("Content-Type", "image/png" if name.endswith(".png") else "image/jpeg")
                self.send_header("Content-Disposition", 'inline; filename="' + name + '"')
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return

        if parsed.path == "/api/saynaa-ide.zip":
            ide_file = ROOT_DIR / "Saynaa-IDE-Portable-Win11.zip"
            if ide_file.is_file():
                data = ide_file.read_bytes()
                self.send_response(200)
                self.send_header("Content-Type", "application/zip")
                self.send_header("Content-Disposition", 'attachment; filename="Saynaa-IDE-Portable-Win11.zip"')
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return

        if parsed.path == "/api/saynaa-portable.zip":
            kit_file = ROOT_DIR / "Saynaa-Portable-Win11.zip"
            if kit_file.is_file():
                data = kit_file.read_bytes()
                self.send_response(200)
                self.send_header("Content-Type", "application/zip")
                self.send_header("Content-Disposition", 'attachment; filename="Saynaa-Portable-Win11.zip"')
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return

        if parsed.path == "/api/installer-ps1":
            ps1_file = ROOT_DIR / "Setup-NuLimitPy.ps1"
            if ps1_file.is_file():
                data = ps1_file.read_bytes()
                self.send_response(200)
                self.send_header("Content-Type", "application/octet-stream")
                self.send_header("Content-Disposition", 'attachment; filename="Setup-NuLimitPy.ps1"')
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return

        if self.static_dir and self.static_dir.is_dir():
            rel = parsed.path.lstrip("/") or "index.html"
            candidate = (self.static_dir / rel).resolve()
            if self.static_dir in candidate.parents or candidate == self.static_dir / "index.html":
                if candidate.is_file():
                    self._serve_file(candidate)
                    return
            index_file = self.static_dir / "index.html"
            if index_file.is_file():
                self._serve_file(index_file)
                return

        self._send_json(404, {"ok": False, "error": f"Route not found: {parsed.path}"})

    def _serve_file(self, path: pathlib.Path) -> None:
        data = path.read_bytes()
        ctype, _ = mimetypes.guess_type(str(path))
        self.send_response(200)
        self.send_header("Content-Type", ctype or "application/octet-stream")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self) -> None:
        parsed = urllib.parse.urlparse(self.path)
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            length = 0
        if length > 256_000:
            self._send_json(413, {"ok": False, "error": "Payload exceeds 256 KB limit."})
            return

        body_bytes = self.rfile.read(length) if length > 0 else b"{}"
        try:
            payload = json.loads(body_bytes.decode("utf-8"))
        except Exception:
            self._send_json(400, {"ok": False, "error": "Invalid JSON request body."})
            return

        code = str(payload.get("code", ""))

        if parsed.path == "/api/shutdown":
            self._send_json(200, {"ok": True})
            return

        if parsed.path == "/api/run":
            result = execute_with_trace(code, web_mode=True)
            self._send_json(200, result)
            return

        if parsed.path == "/api/analyze":
            try:
                pos_tokens = tokenize(code, with_positions=True)
                raw_tokens = [(t["kind"], t["value"]) for t in pos_tokens]
                stmts = Parser(raw_tokens).parse_program()
                analysis = analyze_ast(stmts)
                self._send_json(200, {"ok": True, "tokens": pos_tokens[:-1], "analysis": analysis})
            except Exception as exc:
                self._send_json(200, {"ok": False, "error": f"{type(exc).__name__}: {exc}"})
            return

        self._send_json(404, {"ok": False, "error": f"Unknown API endpoint: {parsed.path}"})

    def log_message(self, fmt: str, *args: Any) -> None:
        # Quiet clean logs unless error
        pass


def create_server(host: str = "127.0.0.1", port: int = 8765, static_dir: pathlib.Path | None = None) -> http.server.ThreadingHTTPServer:
    class Handler(NuLimitRequestHandler):
        pass

    Handler.static_dir = static_dir.resolve() if static_dir else None
    return http.server.ThreadingHTTPServer((host, port), Handler)


def main() -> None:
    parser = argparse.ArgumentParser(description="NuLimitPy Engine HTTP Server")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--static", default=None, help="Optional path to built dist/ directory")
    args = parser.parse_args()

    static_path = pathlib.Path(args.static) if args.static else None
    srv = create_server(args.host, args.port, static_path)
    actual_port = srv.server_address[1]
    print(f"[NuLimitPy v{VERSION}] Engine API listening on http://{args.host}:{actual_port}", flush=True)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        srv.server_close()


if __name__ == "__main__":
    main()
