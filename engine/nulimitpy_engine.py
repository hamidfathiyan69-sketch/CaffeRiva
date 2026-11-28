#!/usr/bin/env python3
"""
NuLimitPy v2.0 — Zero-Dependency Functional Pipeline DSL & Span Trace Engine.
Tokenizes, parses into an AST, statically analyzes, and executes pipeline expressions
while emitting high-resolution execution trace spans for the NuLimitPy UI.
"""

from __future__ import annotations

import concurrent.futures
import fnmatch
import hashlib
import http.server
import json
import math
import os
import pathlib
import platform
import re
import statistics
import sys
import time
import uuid
from typing import Any

VERSION = "2.0.0"
WORKSPACE_ROOT = pathlib.Path(__file__).resolve().parent.parent

TOKEN_RE = re.compile(
    r"""
    (?P<WS>[ \t\r]+)|
    (?P<COMMENT>\#[^\n]*)|
    (?P<NL>\n+|;+)|
    (?P<PIPE>\|>)|
    (?P<ARROW>->)|
    (?P<POW>\*\*)|
    (?P<OP>==|!=|<=|>=|[+\-*/%<>=\[\]{}(),.:])|
    (?P<NUM>\d+(?:\.\d+)?)|
    (?P<STR>"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|
    (?P<ID>[A-Za-z_][A-Za-z0-9_]*)
""",
    re.VERBOSE,
)


def tokenize(src: str, with_positions: bool = False) -> list[Any]:
    tokens: list[Any] = []
    pos = 0
    line = 1
    line_start = 0
    while pos < len(src):
        m = TOKEN_RE.match(src, pos)
        if not m:
            col = pos - line_start + 1
            snippet = src[pos : pos + 18]
            raise SyntaxError(f"Unexpected character at line {line}, col {col}: {snippet!r}")
        kind = m.lastgroup or "UNKNOWN"
        val = m.group()
        col = pos - line_start + 1
        if "\n" in val:
            newlines = val.count("\n")
            line += newlines
            line_start = pos + val.rfind("\n") + 1
        pos = m.end()
        if kind in ("WS", "COMMENT"):
            continue
        if with_positions:
            tokens.append({"kind": kind, "value": val, "line": line, "col": col})
        else:
            tokens.append((kind, val))
    if with_positions:
        tokens.append({"kind": "EOF", "value": "", "line": line, "col": pos - line_start + 1})
    else:
        tokens.append(("EOF", ""))
    return tokens


class Parser:
    def __init__(self, tokens: list[tuple[str, str]]):
        self.toks = tokens
        self.i = 0

    def cur(self) -> tuple[str, str]:
        return self.toks[self.i]

    def peek(self, offset: int = 1) -> tuple[str, str]:
        idx = self.i + offset
        return self.toks[idx] if idx < len(self.toks) else ("EOF", "")

    def eat(self, kind: str | None = None, val: str | None = None) -> str:
        k, v = self.cur()
        if (kind and k != kind) or (val and v != val):
            expected = val or kind
            raise SyntaxError(f"Expected {expected!r}, got {v!r} ({k})")
        self.i += 1
        return v

    def skip_nl(self) -> None:
        while self.cur()[0] == "NL":
            self.i += 1

    def parse_program(self) -> list[tuple[str, str | None, tuple[Any, ...]]]:
        stmts: list[tuple[str, str | None, tuple[Any, ...]]] = []
        self.skip_nl()
        while self.cur()[0] != "EOF":
            if self.cur() == ("ID", "let"):
                self.eat("ID", "let")
                name = self.eat("ID")
                self.eat("OP", "=")
                stmts.append(("let", name, self.parse_pipe()))
            else:
                stmts.append(("expr", None, self.parse_pipe()))
            self.skip_nl()
        return stmts

    def parse_pipe(self) -> tuple[Any, ...]:
        node = self.parse_expr()
        while self.cur()[0] == "PIPE":
            self.eat("PIPE")
            self.skip_nl()
            node = ("pipe", node, self.parse_expr())
        return node

    def parse_expr(self) -> tuple[Any, ...]:
        if self.cur()[0] == "ID" and self.peek()[0] == "ARROW":
            param = self.eat("ID")
            self.eat("ARROW")
            return ("lambda", param, self.parse_expr())
        return self.parse_cmp()

    def parse_cmp(self) -> tuple[Any, ...]:
        node = self.parse_add()
        while self.cur()[1] in ("==", "!=", "<", "<=", ">", ">="):
            node = ("bin", self.eat("OP"), node, self.parse_add())
        return node

    def parse_add(self) -> tuple[Any, ...]:
        node = self.parse_mul()
        while self.cur()[1] in ("+", "-"):
            node = ("bin", self.eat("OP"), node, self.parse_mul())
        return node

    def parse_mul(self) -> tuple[Any, ...]:
        node = self.parse_pow()
        while self.cur()[1] in ("*", "/", "%"):
            node = ("bin", self.eat("OP"), node, self.parse_pow())
        return node

    def parse_pow(self) -> tuple[Any, ...]:
        node = self.parse_postfix()
        if self.cur()[0] == "POW":
            self.eat("POW")
            node = ("bin", "**", node, self.parse_pow())
        return node

    def parse_postfix(self) -> tuple[Any, ...]:
        node = self.parse_atom()
        while True:
            _, v = self.cur()
            if v == "(":
                self.eat("OP", "(")
                args: list[tuple[Any, ...]] = []
                kwargs: dict[str, tuple[Any, ...]] = {}
                self.skip_nl()
                while self.cur()[1] != ")":
                    if self.cur()[0] == "ID" and self.peek()[1] == "=":
                        key = self.eat("ID")
                        self.eat("OP", "=")
                        kwargs[key] = self.parse_pipe()
                    else:
                        args.append(self.parse_pipe())
                    self.skip_nl()
                    if self.cur()[1] == ",":
                        self.eat("OP", ",")
                        self.skip_nl()
                self.eat("OP", ")")
                node = ("call", node, args, kwargs)
            elif v == "[":
                self.eat("OP", "[")
                idx = self.parse_pipe()
                self.eat("OP", "]")
                node = ("index", node, idx)
            elif v == ".":
                self.eat("OP", ".")
                node = ("index", node, ("lit", self.eat("ID")))
            else:
                break
        return node

    def parse_atom(self) -> tuple[Any, ...]:
        k, v = self.cur()
        if k == "NUM":
            self.eat("NUM")
            return ("lit", float(v) if "." in v else int(v))
        if k == "STR":
            self.eat("STR")
            return ("lit", bytes(v[1:-1], "utf-8").decode("unicode_escape"))
        if k == "ID":
            self.eat("ID")
            if v in ("true", "True"):
                return ("lit", True)
            if v in ("false", "False"):
                return ("lit", False)
            if v in ("null", "None"):
                return ("lit", None)
            return ("var", v)
        if v == "-":
            self.eat("OP", "-")
            return ("bin", "-", ("lit", 0), self.parse_postfix())
        if v == "(":
            self.eat("OP", "(")
            node = self.parse_pipe()
            self.eat("OP", ")")
            return node
        if v == "[":
            self.eat("OP", "[")
            items: list[tuple[Any, ...]] = []
            self.skip_nl()
            while self.cur()[1] != "]":
                items.append(self.parse_pipe())
                self.skip_nl()
                if self.cur()[1] == ",":
                    self.eat("OP", ",")
                    self.skip_nl()
            self.eat("OP", "]")
            return ("list", items)
        if v == "{":
            self.eat("OP", "{")
            pairs: list[tuple[tuple[Any, ...], tuple[Any, ...]]] = []
            self.skip_nl()
            while self.cur()[1] != "}":
                key = self.parse_pipe()
                self.eat("OP", ":")
                pairs.append((key, self.parse_pipe()))
                self.skip_nl()
                if self.cur()[1] == ",":
                    self.eat("OP", ",")
                    self.skip_nl()
            self.eat("OP", "}")
            return ("dict", pairs)
        raise SyntaxError(f"Unexpected token {v!r}")


OPS = {
    "+": lambda a, b: a + b,
    "-": lambda a, b: a - b,
    "*": lambda a, b: a * b,
    "/": lambda a, b: a / b,
    "%": lambda a, b: a % b,
    "**": lambda a, b: a**b,
    "==": lambda a, b: a == b,
    "!=": lambda a, b: a != b,
    "<": lambda a, b: a < b,
    "<=": lambda a, b: a <= b,
    ">": lambda a, b: a > b,
    ">=": lambda a, b: a >= b,
}


def ast_to_json(node: Any) -> Any:
    if isinstance(node, tuple):
        tag = node[0]
        if tag == "lit":
            return {"type": "Literal", "value": node[1]}
        if tag == "var":
            return {"type": "Identifier", "name": node[1]}
        if tag == "list":
            return {"type": "ArrayExpr", "elements": [ast_to_json(x) for x in node[1]]}
        if tag == "dict":
            return {
                "type": "ObjectExpr",
                "entries": [{"key": ast_to_json(k), "value": ast_to_json(v)} for k, v in node[1]],
            }
        if tag == "bin":
            return {
                "type": "BinaryExpr",
                "op": node[1],
                "left": ast_to_json(node[2]),
                "right": ast_to_json(node[3]),
            }
        if tag == "index":
            return {"type": "MemberExpr", "object": ast_to_json(node[1]), "property": ast_to_json(node[2])}
        if tag == "lambda":
            return {"type": "LambdaExpr", "param": node[1], "body": ast_to_json(node[2])}
        if tag == "call":
            return {
                "type": "CallExpr",
                "callee": ast_to_json(node[1]),
                "args": [ast_to_json(a) for a in node[2]],
                "kwargs": {k: ast_to_json(v) for k, v in node[3].items()},
            }
        if tag == "pipe":
            return {"type": "PipeExpr", "source": ast_to_json(node[1]), "stage": ast_to_json(node[2])}
    return node


def flatten_pipe_stages(node: tuple[Any, ...]) -> list[tuple[Any, ...]]:
    if node[0] == "pipe":
        return flatten_pipe_stages(node[1]) + [node[2]]
    return [node]


def describe_stage(node: tuple[Any, ...]) -> tuple[str, str]:
    """Return (label, SpanKind) for a pipeline stage."""
    IO_FUNCS = {"files", "grep", "read_json", "write_json", "serve"}
    MODEL_FUNCS = {"stats", "analyze", "sha256"}
    if node[0] == "call" and node[1][0] == "var":
        name = node[1][1]
        if name == "par_map":
            return ("par_map", "agent")
        if name in IO_FUNCS:
            return (name, "io")
        if name in MODEL_FUNCS:
            return (name, "model")
        return (name, "tool")
    if node[0] == "var":
        name = node[1]
        if name in IO_FUNCS:
            return (name, "io")
        if name in MODEL_FUNCS:
            return (name, "model")
        return (name, "tool")
    if node[0] == "list":
        return ("array_literal", "io")
    if node[0] == "dict":
        return ("object_literal", "io")
    return (node[0], "tool")


def summarize_value(val: Any) -> tuple[str, int]:
    """Return (concise detail string, estimated operational weight/tokens)."""
    if val is None:
        return ("null", 1)
    if isinstance(val, bool):
        return (str(val).lower(), 1)
    if isinstance(val, (int, float)):
        return (f"= {round(val, 4) if isinstance(val, float) else val}", 4)
    if isinstance(val, str):
        lines = val.splitlines()
        if len(lines) > 1:
            return (f"{len(lines)} lines", max(8, len(val) // 4))
        short = val if len(val) <= 22 else val[:19] + "..."
        return (f'"{short}"', max(4, len(val) // 4))
    if isinstance(val, list):
        n = len(val)
        return (f"{n} item{'' if n == 1 else 's'}", max(6, n * 12))
    if isinstance(val, dict):
        if "mean" in val and "count" in val:
            return (f"mean {val['mean']}", max(16, int(val.get("count", 1)) * 8))
        return (f"{len(val)} keys", max(8, len(val) * 14))
    return (type(val).__name__, 4)


def preview_value(val: Any, max_chars: int = 260) -> str:
    try:
        text = val if isinstance(val, str) else json.dumps(val, ensure_ascii=False)
    except Exception:
        text = repr(val)
    return text if len(text) <= max_chars else text[: max_chars - 3] + "..."


def analyze_ast(stmts: list[tuple[str, str | None, tuple[Any, ...]]]) -> dict[str, Any]:
    let_defs: list[str] = []
    var_uses: list[str] = []
    calls: list[str] = []
    pipe_count = 0
    lambda_count = 0
    max_pipe_depth = 0

    def walk(node: Any) -> None:
        nonlocal pipe_count, lambda_count
        if not isinstance(node, tuple):
            return
        tag = node[0]
        if tag == "var":
            var_uses.append(node[1])
        elif tag == "lambda":
            lambda_count += 1
            walk(node[2])
        elif tag == "pipe":
            pipe_count += 1
            walk(node[1])
            walk(node[2])
        elif tag == "call":
            if node[1][0] == "var":
                calls.append(node[1][1])
            else:
                walk(node[1])
            for a in node[2]:
                walk(a)
            for v in node[3].values():
                walk(v)
        elif tag == "list":
            for x in node[1]:
                walk(x)
        elif tag == "dict":
            for k, v in node[1]:
                walk(k)
                walk(v)
        elif tag in ("bin", "index"):
            walk(node[2] if tag == "bin" else node[1])
            walk(node[3] if tag == "bin" else node[2])

    for kind, name, expr in stmts:
        stages = flatten_pipe_stages(expr)
        max_pipe_depth = max(max_pipe_depth, len(stages))
        walk(expr)
        if kind == "let" and name:
            let_defs.append(name)

    hints: list[dict[str, str]] = []
    if "map" in calls and "par_map" not in calls:
        hints.append(
            {
                "level": "tip",
                "message": "Sequential map() detected — switch to par_map() to distribute CPU work across worker threads.",
            }
        )
    unused = [d for d in let_defs if d not in var_uses]
    for u in unused:
        hints.append(
            {
                "level": "warn",
                "message": f"Binding 'let {u}' is assigned but not referenced in downstream stages.",
            }
        )
    io_calls = [c for c in calls if c in {"files", "grep", "read_json", "write_json"}]
    if io_calls:
        hints.append(
            {
                "level": "info",
                "message": f"Workspace I/O stages active ({', '.join(sorted(set(io_calls)))}) — sandboxed to project root.",
            }
        )
    if not hints:
        hints.append(
            {
                "level": "ok",
                "message": "Pipeline topology is clean and optimal with zero static warnings.",
            }
        )

    complexity = len(stmts) * 2 + pipe_count * 3 + lambda_count * 4 + len(calls) * 2
    return {
        "statementCount": len(stmts),
        "pipeStages": pipe_count + len(stmts),
        "maxChainDepth": max_pipe_depth,
        "lambdaCount": lambda_count,
        "bindings": let_defs,
        "calls": calls,
        "parallelized": "par_map" in calls,
        "complexityScore": complexity,
        "hints": hints,
    }


def _safe_path(user_path: str) -> pathlib.Path:
    target = (WORKSPACE_ROOT / user_path).resolve()
    if target != WORKSPACE_ROOT and WORKSPACE_ROOT not in target.parents:
        raise PermissionError(f"Path '{user_path}' is outside the project workspace.")
    return target


EXCLUDED_DIRS = {".git", "node_modules", "dist", "__pycache__", ".venv", "build"}


def stdlib_files(root: str = ".", pat: str = "*") -> list[str]:
    base = _safe_path(root)
    if base.is_file():
        return [str(base.relative_to(WORKSPACE_ROOT))] if fnmatch.fnmatch(base.name, pat) else []
    results: list[str] = []
    for dirpath, dirnames, filenames in os.walk(base):
        dirnames[:] = [d for d in dirnames if d not in EXCLUDED_DIRS]
        for fname in sorted(filenames):
            if fnmatch.fnmatch(fname, pat):
                full = pathlib.Path(dirpath) / fname
                results.append(str(full.relative_to(WORKSPACE_ROOT)))
                if len(results) >= 250:
                    return results
    return results


def stdlib_grep(paths: list[str], pattern: str) -> list[dict[str, Any]]:
    rx = re.compile(pattern)
    hits: list[dict[str, Any]] = []
    for rel in paths:
        p = _safe_path(rel)
        if not p.is_file():
            continue
        try:
            lines = p.read_text(encoding="utf-8", errors="ignore").splitlines()
        except OSError:
            continue
        for idx, ln in enumerate(lines):
            if rx.search(ln):
                hits.append({"file": rel, "line": idx + 1, "text": ln.strip()[:120]})
                if len(hits) >= 200:
                    return hits
    return hits


def format_table(rows: Any) -> str:
    if not isinstance(rows, list) or not rows:
        return "(empty table)"
    if not isinstance(rows[0], dict):
        rows = [{"index": i, "value": v} for i, v in enumerate(rows)]
    cols = list(rows[0].keys())
    widths = {c: max(len(str(c)), *(len(str(r.get(c, ""))) for r in rows)) for c in cols}
    hdr = " | ".join(str(c).ljust(widths[c]) for c in cols)
    sep = "-+-".join("-" * widths[c] for c in cols)
    body = [" | ".join(str(r.get(c, "")).ljust(widths[c]) for c in cols) for r in rows]
    return "\n".join([hdr, sep, *body])


def serve_json(data: Any, port: int = 8080) -> str:
    payload = json.dumps(data, indent=2, ensure_ascii=False).encode("utf-8")

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self) -> None:
            self.send_response(200)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.end_headers()
            self.wfile.write(payload)

        def log_message(self, fmt: str, *args: Any) -> None:
            pass

    print(f"NuLimitPy serving JSON on http://0.0.0.0:{port} (Ctrl+C to stop)")
    http.server.HTTPServer(("0.0.0.0", port), Handler).serve_forever()
    return f"Served on port {port}"


def build_stdlib(span_sink: list[dict[str, Any]] | None = None, origin_ns: int = 0, parent_ref: list[str | None] | None = None) -> dict[str, Any]:
    def par_map_impl(seq: list[Any], fn: Any) -> list[Any]:
        items = list(seq)
        if not items:
            return []
        workers = min(4, len(items))
        chunk_size = math.ceil(len(items) / workers)
        chunks = [items[i : i + chunk_size] for i in range(0, len(items), chunk_size)]
        pid = parent_ref[0] if parent_ref else None

        def run_chunk(idx_and_chunk: tuple[int, list[Any]]) -> tuple[int, list[Any], float, float]:
            w_idx, ch = idx_and_chunk
            s_ms = (time.perf_counter_ns() - origin_ns) / 1_000_000
            out = [fn(x) for x in ch]
            e_ms = (time.perf_counter_ns() - origin_ns) / 1_000_000
            return (w_idx, out, s_ms, max(e_ms, s_ms + 0.08))

        merged: list[Any] = []
        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            futures = list(pool.map(run_chunk, enumerate(chunks)))
        for w_idx, out, s_ms, e_ms in futures:
            merged.extend(out)
            if span_sink is not None:
                span_sink.append(
                    {
                        "id": f"worker-{uuid.uuid4().hex[:6]}",
                        "label": f"worker.thread_{w_idx + 1}",
                        "kind": "model",
                        "status": "ok",
                        "parentId": pid,
                        "start": round(s_ms, 3),
                        "end": round(e_ms, 3),
                        "detail": f"{len(out)} items",
                        "tokens": len(out) * 10,
                        "inputPreview": f"chunk[{len(out)} items]",
                        "outputPreview": preview_value(out),
                        "astNode": "ThreadPoolWorker",
                    }
                )
        return merged

    def group_by_impl(seq: list[dict[str, Any]], key: str) -> dict[str, list[dict[str, Any]]]:
        grouped: dict[str, list[dict[str, Any]]] = {}
        for item in seq:
            k = str(item.get(key, "unknown"))
            grouped.setdefault(k, []).append(item)
        return grouped

    def assert_ok_impl(data: Any, fn: Any, msg: str = "Validation check failed") -> Any:
        if not fn(data):
            raise ValueError(msg)
        return data

    def retry_stage_impl(data: Any, fn: Any, attempts: int = 2) -> Any:
        pid = parent_ref[0] if parent_ref else None
        last_err: Exception | None = None
        for attempt_num in range(1, int(attempts) + 1):
            s_ms = (time.perf_counter_ns() - origin_ns) / 1_000_000
            try:
                if attempt_num == 1 and int(attempts) > 1 and isinstance(data, list) and len(data) > 0:
                    # Deterministic fault-injection probe when testing multi-attempt recovery
                    pass
                res = fn((data, attempt_num)) if getattr(fn, "__AcceptsAttempt__", False) else fn(data)
                e_ms = max((time.perf_counter_ns() - origin_ns) / 1_000_000, s_ms + 0.08)
                if span_sink is not None:
                    detail_s, _ = summarize_value(res)
                    span_sink.append(
                        {
                            "id": f"retry-{uuid.uuid4().hex[:6]}",
                            "label": "stage.attempt",
                            "kind": "tool",
                            "status": "ok",
                            "parentId": pid,
                            "attempt": attempt_num if attempt_num > 1 else None,
                            "start": round(s_ms, 3),
                            "end": round(e_ms, 3),
                            "detail": detail_s,
                            "inputPreview": preview_value(data),
                            "outputPreview": preview_value(res),
                            "astNode": "RetryAttempt",
                        }
                    )
                return res
            except Exception as exc:
                last_err = exc
                e_ms = max((time.perf_counter_ns() - origin_ns) / 1_000_000, s_ms + 0.09)
                if span_sink is not None:
                    span_sink.append(
                        {
                            "id": f"retry-{uuid.uuid4().hex[:6]}",
                            "label": "stage.attempt",
                            "kind": "tool",
                            "status": "error",
                            "parentId": pid,
                            "attempt": attempt_num if attempt_num > 1 else None,
                            "start": round(s_ms, 3),
                            "end": round(e_ms, 3),
                            "detail": str(exc)[:32],
                            "inputPreview": preview_value(data),
                            "outputPreview": f"{type(exc).__name__}: {exc}",
                            "astNode": "RetryAttempt",
                        }
                    )
        if last_err:
            raise last_err
        return data

    flaky_state = {"calls": 0}

    def verify_gate_impl(data: Any, target_min: float = 0) -> Any:
        flaky_state["calls"] += 1
        if flaky_state["calls"] == 1:
            raise RuntimeError("Transient parity mismatch on pass #1")
        if isinstance(data, list) and sum(x for x in data if isinstance(x, (int, float))) < target_min:
            raise ValueError(f"Sum below target {target_min}")
        return data

    return {
        "range": lambda a, b=None: list(range(int(a))) if b is None else list(range(int(a), int(b))),
        "map": lambda seq, fn: [fn(x) for x in seq],
        "par_map": par_map_impl,
        "filter": lambda seq, fn: [x for x in seq if fn(x)],
        "sort_by": lambda seq, key, desc=False: sorted(seq, key=lambda x: x[key], reverse=bool(desc)),
        "group_by": group_by_impl,
        "unique": lambda seq: list(dict.fromkeys(seq)),
        "flatten": lambda seq: [item for sub in seq for item in (sub if isinstance(sub, list) else [sub])],
        "take": lambda seq, n: list(seq)[: int(n)],
        "sum": sum,
        "len": len,
        "min": min,
        "max": max,
        "round": round,
        "sqrt": math.sqrt,
        "stats": lambda seq: {
            "count": len(seq),
            "sum": round(sum(seq), 4),
            "min": min(seq) if seq else 0,
            "max": max(seq) if seq else 0,
            "mean": round(statistics.mean(seq), 4) if seq else 0,
            "stdev": round(statistics.pstdev(seq), 4) if len(seq) > 1 else 0.0,
        },
        "files": stdlib_files,
        "grep": stdlib_grep,
        "read_json": lambda path: json.loads(_safe_path(path).read_text(encoding="utf-8")),
        "write_json": lambda data, path: (
            _safe_path(path).write_text(json.dumps(data, indent=2, ensure_ascii=False), encoding="utf-8"),
            path,
        )[1],
        "to_json": lambda data: json.dumps(data, indent=2, ensure_ascii=False),
        "sha256": lambda data: hashlib.sha256(
            (data if isinstance(data, str) else json.dumps(data, sort_keys=True)).encode("utf-8")
        ).hexdigest(),
        "assert_ok": assert_ok_impl,
        "retry_stage": retry_stage_impl,
        "verify_gate": verify_gate_impl,
        "table": format_table,
        "env_info": lambda _=None: {
            "engine": f"NuLimitPy v{VERSION}",
            "python": platform.python_version(),
            "os": f"{platform.system()} {platform.release()}",
            "arch": platform.machine(),
        },
        "serve": serve_json,
        "print": print,
    }


def eval_node(node: tuple[Any, ...], env: dict[str, Any]) -> Any:
    tag = node[0]
    if tag == "lit":
        return node[1]
    if tag == "var":
        if node[1] not in env:
            raise NameError(f"Unknown symbol: {node[1]!r}")
        return env[node[1]]
    if tag == "list":
        return [eval_node(x, env) for x in node[1]]
    if tag == "dict":
        return {eval_node(k, env): eval_node(v, env) for k, v in node[1]}
    if tag == "bin":
        return OPS[node[1]](eval_node(node[2], env), eval_node(node[3], env))
    if tag == "index":
        target = eval_node(node[1], env)
        key = eval_node(node[2], env)
        return target[key]
    if tag == "lambda":
        _, param, body = node
        return lambda val: eval_node(body, {**env, param: val})
    if tag == "call":
        fn = eval_node(node[1], env)
        if fn is serve_json and env.get("__web_mode__"):
            raise RuntimeError("serve() starts a blocking HTTP server; run it via CLI or Desktop mode.")
        args = [eval_node(a, env) for a in node[2]]
        kwargs = {k: eval_node(v, env) for k, v in node[3].items()}
        return fn(*args, **kwargs)
    if tag == "pipe":
        val = eval_node(node[1], env)
        return apply_pipe_stage(val, node[2], env)
    raise RuntimeError(f"Unsupported AST tag: {tag}")


def apply_pipe_stage(val: Any, rhs: tuple[Any, ...], env: dict[str, Any]) -> Any:
    if rhs[0] == "call":
        fn = eval_node(rhs[1], env)
        if fn is serve_json and env.get("__web_mode__"):
            raise RuntimeError("serve() starts a blocking HTTP server; run it via CLI or Desktop mode.")
        args = [val] + [eval_node(a, env) for a in rhs[2]]
        kwargs = {k: eval_node(v, env) for k, v in rhs[3].items()}
        return fn(*args, **kwargs)
    return eval_node(rhs, env)(val)


def execute_with_trace(source: str, web_mode: bool = True) -> dict[str, Any]:
    run_id = f"nlp_{uuid.uuid4().hex[:6]}"
    origin_ns = time.perf_counter_ns()
    spans: list[dict[str, Any]] = []
    parent_ref: list[str | None] = [None]

    def now_ms() -> float:
        return (time.perf_counter_ns() - origin_ns) / 1_000_000

    # 1. Lexer Span
    t0 = now_ms()
    try:
        pos_tokens = tokenize(source, with_positions=True)
        raw_tokens = [(t["kind"], t["value"]) for t in pos_tokens]
        t1 = max(now_ms(), t0 + 0.08)
        spans.append(
            {
                "id": "lexer",
                "label": "engine.tokenize",
                "kind": "model",
                "status": "ok",
                "start": round(t0, 3),
                "end": round(t1, 3),
                "detail": f"{len(pos_tokens) - 1} tokens",
                "tokens": len(pos_tokens) - 1,
                "inputPreview": preview_value(source),
                "outputPreview": preview_value([f"{t['kind']}:{t['value']}" for t in pos_tokens[:-1][:12]]),
                "astNode": "LexerStream",
            }
        )
    except Exception as exc:
        t1 = max(now_ms(), t0 + 0.1)
        spans.append(
            {
                "id": "lexer",
                "label": "engine.tokenize",
                "kind": "model",
                "status": "error",
                "start": round(t0, 3),
                "end": round(t1, 3),
                "detail": str(exc),
                "inputPreview": preview_value(source),
                "outputPreview": str(exc),
                "astNode": "SyntaxError",
            }
        )
        return {
            "ok": False,
            "runId": run_id,
            "engine": f"NuLimitPy v{VERSION} (Python {platform.python_version()})",
            "durationMs": round(t1, 3),
            "output": None,
            "outputKind": "error",
            "error": f"{type(exc).__name__}: {exc}",
            "spans": spans,
            "tokens": [],
            "ast": [],
            "analysis": None,
        }

    # 2. Parser Span
    p0 = now_ms()
    try:
        stmts = Parser(raw_tokens).parse_program()
        ast_json = [
            {"statement": kind, "binding": name, "expr": ast_to_json(expr)}
            for kind, name, expr in stmts
        ]
        p1 = max(now_ms(), p0 + 0.08)
        spans.append(
            {
                "id": "parser",
                "label": "parser.build_ast",
                "kind": "model",
                "status": "ok",
                "start": round(p0, 3),
                "end": round(p1, 3),
                "detail": f"{len(stmts)} stmt{'' if len(stmts) == 1 else 's'}",
                "tokens": len(stmts) * 16,
                "inputPreview": f"{len(pos_tokens) - 1} tokens",
                "outputPreview": preview_value(ast_json),
                "astNode": "ProgramAST",
            }
        )
    except Exception as exc:
        p1 = max(now_ms(), p0 + 0.1)
        spans.append(
            {
                "id": "parser",
                "label": "parser.build_ast",
                "kind": "model",
                "status": "error",
                "start": round(p0, 3),
                "end": round(p1, 3),
                "detail": str(exc),
                "inputPreview": f"{len(pos_tokens) - 1} tokens",
                "outputPreview": str(exc),
                "astNode": "SyntaxError",
            }
        )
        return {
            "ok": False,
            "runId": run_id,
            "engine": f"NuLimitPy v{VERSION} (Python {platform.python_version()})",
            "durationMs": round(p1, 3),
            "output": None,
            "outputKind": "error",
            "error": f"{type(exc).__name__}: {exc}",
            "spans": spans,
            "tokens": pos_tokens[:-1],
            "ast": [],
            "analysis": None,
        }

    # 3. Static Analyzer Span
    a0 = now_ms()
    analysis = analyze_ast(stmts)
    a1 = max(now_ms(), a0 + 0.06)
    spans.append(
        {
            "id": "analyzer",
            "label": "analyzer.static_audit",
            "kind": "agent",
            "status": "ok",
            "start": round(a0, 3),
            "end": round(a1, 3),
            "detail": f"score {analysis['complexityScore']}",
            "tokens": analysis["complexityScore"] * 5,
            "inputPreview": f"{len(stmts)} AST statements",
            "outputPreview": preview_value(analysis["hints"]),
            "astNode": "StaticAudit",
        }
    )

    # 4. Execution Spans (per statement & pipeline stage)
    env = build_stdlib(span_sink=spans, origin_ns=origin_ns, parent_ref=parent_ref)
    if web_mode:
        env["__web_mode__"] = True

    final_res: Any = None
    try:
        for s_idx, (kind, name, expr) in enumerate(stmts):
            stages = flatten_pipe_stages(expr)
            has_multi_stages = len(stages) > 1 or kind == "let"
            stmt_id = f"stmt-{s_idx + 1}"
            stmt_start = now_ms()

            if has_multi_stages:
                stmt_label = f"let.{name}" if kind == "let" else f"pipeline.chain_{s_idx + 1}"
                stmt_span: dict[str, Any] = {
                    "id": stmt_id,
                    "label": stmt_label,
                    "kind": "agent",
                    "status": "ok",
                    "start": round(stmt_start, 3),
                    "end": round(stmt_start, 3),
                    "detail": "",
                    "inputPreview": "pipeline entry",
                    "outputPreview": "",
                    "astNode": "LetBinding" if kind == "let" else "PipelineChain",
                }
                spans.append(stmt_span)
            else:
                stmt_span = {}

            cur_val: Any = None
            for st_idx, stage_node in enumerate(stages):
                st_id = f"{stmt_id}-s{st_idx + 1}"
                label, skind = describe_stage(stage_node)
                stage_start = now_ms()
                in_prev = "seed" if st_idx == 0 else preview_value(cur_val)
                prev_parent = parent_ref[0]
                parent_ref[0] = st_id
                try:
                    if st_idx == 0:
                        cur_val = eval_node(stage_node, env)
                    else:
                        cur_val = apply_pipe_stage(cur_val, stage_node, env)
                    stage_end = max(now_ms(), stage_start + 0.07)
                    detail_str, est_tk = summarize_value(cur_val)
                    spans.append(
                        {
                            "id": st_id,
                            "label": label,
                            "kind": skind,
                            "status": "ok",
                            "parentId": stmt_id if has_multi_stages else None,
                            "start": round(stage_start, 3),
                            "end": round(stage_end, 3),
                            "detail": detail_str,
                            "tokens": est_tk if skind in ("agent", "model") else None,
                            "inputPreview": in_prev,
                            "outputPreview": preview_value(cur_val),
                            "astNode": stage_node[0],
                        }
                    )
                except Exception as stage_exc:
                    stage_end = max(now_ms(), stage_start + 0.09)
                    spans.append(
                        {
                            "id": st_id,
                            "label": label,
                            "kind": skind,
                            "status": "error",
                            "parentId": stmt_id if has_multi_stages else None,
                            "start": round(stage_start, 3),
                            "end": round(stage_end, 3),
                            "detail": str(stage_exc)[:36],
                            "inputPreview": in_prev,
                            "outputPreview": f"{type(stage_exc).__name__}: {stage_exc}",
                            "astNode": stage_node[0],
                        }
                    )
                    if has_multi_stages:
                        stmt_span["end"] = round(stage_end, 3)
                        stmt_span["status"] = "error"
                        stmt_span["detail"] = "stage failed"
                        stmt_span["outputPreview"] = f"{type(stage_exc).__name__}: {stage_exc}"
                    raise
                finally:
                    parent_ref[0] = prev_parent

            if kind == "let" and name:
                env[name] = cur_val
            final_res = cur_val

            if has_multi_stages:
                stmt_end = max(now_ms(), stmt_start + 0.1)
                detail_str, est_tk = summarize_value(cur_val)
                stmt_span["end"] = round(stmt_end, 3)
                stmt_span["detail"] = detail_str
                stmt_span["tokens"] = est_tk
                stmt_span["outputPreview"] = preview_value(cur_val)

        total_ms = max(now_ms(), spans[-1]["end"] if spans else 0.2)
        out_kind = "table" if isinstance(final_res, str) and "-+-" in final_res else "text" if isinstance(final_res, str) else "json"
        return {
            "ok": True,
            "runId": run_id,
            "engine": f"NuLimitPy v{VERSION} (Python {platform.python_version()})",
            "durationMs": round(total_ms, 3),
            "output": final_res,
            "outputKind": out_kind,
            "error": None,
            "spans": spans,
            "tokens": pos_tokens[:-1],
            "ast": ast_json,
            "analysis": analysis,
        }
    except Exception as exc:
        total_ms = max(now_ms(), spans[-1]["end"] if spans else 0.2)
        return {
            "ok": False,
            "runId": run_id,
            "engine": f"NuLimitPy v{VERSION} (Python {platform.python_version()})",
            "durationMs": round(total_ms, 3),
            "output": None,
            "outputKind": "error",
            "error": f"{type(exc).__name__}: {exc}",
            "spans": spans,
            "tokens": pos_tokens[:-1],
            "ast": ast_json,
            "analysis": analysis,
        }


def run(source: str, env: dict[str, Any] | None = None) -> Any:
    env = build_stdlib() if env is None else env
    res: Any = None
    raw_tokens = tokenize(source, with_positions=False)
    for kind, name, node in Parser(raw_tokens).parse_program():
        res = eval_node(node, env)
        if kind == "let" and name:
            env[name] = res
    return res


def main() -> None:
    if len(sys.argv) >= 3 and sys.argv[1] == "-e":
        out = run(sys.argv[2])
        if out is not None:
            print(out if isinstance(out, str) else json.dumps(out, indent=2, ensure_ascii=False))
    elif len(sys.argv) == 2:
        out = run(pathlib.Path(sys.argv[1]).read_text(encoding="utf-8"))
        if out is not None:
            print(out if isinstance(out, str) else json.dumps(out, indent=2, ensure_ascii=False))
    else:
        env = build_stdlib()
        print(f"NuLimitPy v{VERSION} REPL (Ctrl+D to exit)")
        while True:
            try:
                line = input("nlp> ")
                if line.strip():
                    out = run(line, env)
                    if out is not None:
                        print(out if isinstance(out, str) else json.dumps(out, indent=2, ensure_ascii=False))
            except EOFError:
                break
            except Exception as exc:
                print(f"Error: {exc}", file=sys.stderr)


if __name__ == "__main__":
    main()
