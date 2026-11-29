#!/usr/bin/env python3
# =============================================================================
#  APEX Lang v1.0 - a complete, self-contained scripting language
#  Pure Python stdlib. Zero dependencies. One file.
#
#  Run:     python3 apex.py script.apx [args...]
#  REPL:    python3 apex.py
#  One-lin: python3 apex.py -e 'print("6*7 = ${6*7}")'
#
#  Features (v2.0):
#    - numbers, strings (with ${expr} interpolation), bools, nil
#    - lists, maps (dicts), lambdas `x => expr`, closures
#    - CLASSES: constructor init, fields, methods, inheritance,
#      super calls, static fields (class Dog : Animal {...})
#    - DEFAULT ARGUMENTS: func f(a, b = 10) {...}
#    - KEYWORD ARGS at call sites: f(host, port = 443, tls = true)
#    - MODULES: import "path.apx" | import modname | import x as y
#      (cached, cycle detection, isolated module globals)
#    - if/else, while, for-in, func, return, break, continue
#    - operators: + - * / // % ** == != < <= > >= in and or not ! -
#    - pipe operator:      xs |> map(f) |> filter(g)
#    - compound assign:    += -= *= /=
#    - 60+ builtins: files, JSON, HTTP fetch, math, strings, fp helpers
#    - REPL with multi-line input + expression echo
#    - PyInstaller-ready: builds to a single self-contained exe
# =============================================================================

import sys, os, json, math, random, time
import urllib.request
from functools import cmp_to_key

sys.setrecursionlimit(20000)

VERSION = "2.0.0"

# ---------------------------------------------------------------------------
# errors
# ---------------------------------------------------------------------------
class ApexError(Exception):
    def __init__(self, msg, line=None):
        super().__init__(msg)
        self.msg = msg
        self.line = line
    def __str__(self):
        if self.line:
            return "line %s: %s" % (self.line, self.msg)
        return self.msg

class ReturnEx(Exception):
    def __init__(self, val):
        self.val = val

class BreakEx(Exception):
    pass

class ContinueEx(Exception):
    pass

# ---------------------------------------------------------------------------
# lexer
# ---------------------------------------------------------------------------
KEYWORDS = {"let", "func", "if", "else", "while", "for", "in", "return",
            "true", "false", "nil", "and", "or", "not", "class", "super",
            "as", "import"}
OPS2 = ("**", "==", "!=", "<=", ">=", "|>", "=>", "+=", "-=", "*=", "/=",
        "//", "||", "&&")
OPS1 = "+-*/%<>=!()[]{},:.;"

class Tok:
    __slots__ = ("t", "v", "line")
    def __init__(self, t, v, line):
        self.t = t
        self.v = v
        self.line = line
    def __repr__(self):
        return "%s(%r)" % (self.t, self.v)

def lex(src):
    toks = []
    i, n, line = 0, len(src), 1
    while i < n:
        c = src[i]
        if c == "\n":
            toks.append(Tok("NL", None, line))
            line += 1
            i += 1
            continue
        if c in " \t\r":
            i += 1
            continue
        if c == "#":
            while i < n and src[i] != "\n":
                i += 1
            continue
        if c in "\"'":
            q = c
            i += 1
            out = []
            while True:
                if i >= n or src[i] == "\n":
                    raise ApexError("unterminated string", line)
                ch = src[i]
                if ch == "\\":
                    if i + 1 >= n:
                        raise ApexError("bad escape at end of string", line)
                    e = src[i + 1]
                    if e in "ntr0\"'\\":
                        out.append({"n": "\n", "t": "\t", "r": "\r",
                                    "0": "\0"}.get(e, e))
                    else:
                        out.append("\\" + e)
                    i += 2
                    continue
                if ch == q:
                    i += 1
                    break
                out.append(ch)
                i += 1
            toks.append(Tok("STR", "".join(out), line))
            continue
        if c.isdigit():
            j = i
            while j < n and (src[j].isdigit() or src[j] == "."):
                j += 1
            txt = src[i:j]
            while txt.endswith("."):
                txt = txt[:-1]
                j -= 1
            if "." in txt:
                val = float(txt)
            else:
                val = int(txt)
            toks.append(Tok("NUM", val, line))
            i = j
            continue
        if c.isalpha() or c == "_":
            j = i
            while j < n and (src[j].isalnum() or src[j] == "_"):
                j += 1
            w = src[i:j]
            toks.append(Tok("KW" if w in KEYWORDS else "ID", w, line))
            i = j
            continue
        two = src[i:i + 2]
        if two in OPS2:
            toks.append(Tok("OP", two, line))
            i += 2
            continue
        if c in OPS1:
            toks.append(Tok("OP", c, line))
            i += 1
            continue
        raise ApexError("unexpected character %r" % c, line)
    toks.append(Tok("EOF", None, line))
    return toks

# ---------------------------------------------------------------------------
# parser (nodes are tuples: (kind, line, ...))
# ---------------------------------------------------------------------------
class Parser:
    def __init__(self, toks):
        self.toks = toks
        self.i = 0

    def peek(self, k=0):
        j = self.i + k
        if j < len(self.toks):
            return self.toks[j]
        return Tok("EOF", None, self.toks[-1].line if self.toks else 0)

    def next(self):
        t = self.peek()
        if t.t != "EOF":
            self.i += 1
        return t

    def at(self, t, v=None):
        tok = self.peek()
        return tok.t == t and (v is None or tok.v == v)

    def expect(self, t, v=None, what=None):
        if not self.at(t, v):
            tok = self.peek()
            shown = tok.v if tok.v is not None else tok.t
            raise ApexError("expected %s, got %r" % (what or (v or t), shown),
                            tok.line)
        return self.next()

    def skip_nl(self):
        while self.at("NL") or self.at("OP", ";"):
            self.next()

    # ---- statements ----
    def parse_program(self):
        stmts = []
        self.skip_nl()
        while not self.at("EOF"):
            stmts.append(self.parse_stmt())
            if not (self.at("NL") or self.at("OP", ";") or self.at("OP", "}")
                    or self.at("EOF")):
                tok = self.peek()
                shown = tok.v if tok.v is not None else tok.t
                raise ApexError("unexpected %r after statement" % shown,
                                tok.line)
            self.skip_nl()
        return stmts

    def parse_block(self):
        self.expect("OP", "{", what="'{'")
        stmts = []
        self.skip_nl()
        while not self.at("OP", "}"):
            if self.at("EOF"):
                raise ApexError("unexpected EOF inside block",
                                self.peek().line)
            stmts.append(self.parse_stmt())
            if not (self.at("NL") or self.at("OP", ";") or self.at("OP", "}")
                    or self.at("EOF")):
                tok = self.peek()
                raise ApexError("unexpected token after statement", tok.line)
            self.skip_nl()
        self.expect("OP", "}", what="'}'")
        return stmts

    def parse_stmt(self):
        tok = self.peek()
        if tok.t == "KW":
            if tok.v == "let":
                self.next()
                name = self.expect("ID", what="identifier").v
                self.expect("OP", "=")
                return ("let", tok.line, name, self.parse_expr())
            if tok.v == "func":
                self.next()
                name = self.expect("ID", what="function name").v
                params = self.parse_params()
                body = self.parse_block()
                return ("func", tok.line, name, params, body)
            if tok.v == "if":
                return self.parse_if()
            if tok.v == "while":
                self.next()
                cond = self.parse_expr()
                body = self.parse_block()
                return ("while", tok.line, cond, body)
            if tok.v == "for":
                self.next()
                var = self.expect("ID", what="loop variable").v
                self.expect("KW", "in")
                it = self.parse_expr()
                body = self.parse_block()
                return ("for", tok.line, var, it, body)
            if tok.v == "return":
                self.next()
                if self.at("NL") or self.at("OP", ";") or self.at("OP", "}") \
                        or self.at("EOF"):
                    return ("return", tok.line, None)
                return ("return", tok.line, self.parse_expr())
            if tok.v == "import":
                self.next()
                if self.at("STR"):
                    spec = ("path", self.next().v)
                else:
                    spec = ("name", self.expect("ID", what="module name").v)
                alias = None
                if self.at("KW", "as"):
                    self.next()
                    alias = self.expect("ID", what="alias name").v
                return ("import", tok.line, spec, alias)
            if tok.v == "class":
                return self.parse_class()
        e = self.parse_expr()
        t = self.peek()
        if t.t == "OP" and t.v in ("=", "+=", "-=", "*=", "/="):
            if e[0] not in ("var", "idx", "mem"):
                raise ApexError("invalid assignment target", t.line)
            self.next()
            rhs = self.parse_expr()
            return ("assign", t.line, e, t.v, rhs)
        return ("expr", tok.line, e)

    def parse_class(self):
        tok = self.expect("KW", "class")
        name = self.expect("ID", what="class name").v
        super_name = None
        if self.at("OP", ":"):
            self.next()
            super_name = self.expect("ID", what="parent class name").v
        self.expect("OP", "{", what="'{'")
        methods = []
        statics = []
        self.skip_nl()
        while not self.at("OP", "}"):
            if self.at("KW", "func"):
                ln = self.next().line
                nm = self.expect("ID", what="method name").v
                params = self.parse_params()
                body = self.parse_block()
                methods.append((nm, params, body))
            elif self.at("KW", "let"):
                ln = self.next().line
                nm = self.expect("ID", what="static field name").v
                self.expect("OP", "=")
                statics.append((nm, self.parse_expr()))
            else:
                t = self.peek()
                shown = t.v if t.v is not None else t.t
                raise ApexError("class body expects func or let, got %r" %
                                shown, t.line)
            self.skip_nl()
        self.expect("OP", "}", what="'}'")
        return ("class", tok.line, name, super_name, methods, statics)

    def parse_if(self):
        tok = self.expect("KW", "if")
        cond = self.parse_expr()
        then = self.parse_block()
        save = self.i
        self.skip_nl()
        if self.at("KW", "else"):
            self.next()
            if self.at("KW", "if"):
                els = [self.parse_if()]
            else:
                els = self.parse_block()
            return ("if", tok.line, cond, then, els)
        self.i = save
        return ("if", tok.line, cond, then, None)

    def parse_params(self):
        self.expect("OP", "(")
        ps = []
        self.skip_nl()
        while not self.at("OP", ")"):
            nm = self.expect("ID", what="parameter name").v
            d = None
            if self.at("OP", "="):
                self.next()
                d = self.parse_expr()
            ps.append((nm, d))
            self.skip_nl()
            if self.at("OP", ","):
                self.next()
                self.skip_nl()
        self.expect("OP", ")")
        return ps

    # ---- expressions ----
    def parse_expr(self):
        return self.parse_pipe()

    def parse_pipe(self):
        l = self.parse_or()
        while True:
            if self.at("OP", "|>"):
                line = self.next().line
                r = self.parse_or()
                l = ("pipe", line, l, r)
                continue
            save = self.i
            self.skip_nl()
            if self.at("OP", "|>"):
                continue  # newline continuation before a pipe
            self.i = save
            break
        return l

    def _bin(self, sub, ops):
        l = sub()
        while True:
            tok = self.peek()
            if tok.t in ("OP", "KW") and tok.v in ops:
                self.next()
                r = sub()
                l = ("bin", tok.line, tok.v, l, r)
            else:
                return l

    def parse_or(self):
        return self._bin(self.parse_and, ("or", "||"))

    def parse_and(self):
        return self._bin(self.parse_not, ("and", "&&"))

    def parse_not(self):
        tok = self.peek()
        if (tok.t == "KW" and tok.v == "not") or \
           (tok.t == "OP" and tok.v == "!"):
            self.next()
            return ("un", tok.line, "not", self.parse_not())
        return self.parse_cmp()

    def parse_cmp(self):
        return self._bin(self.parse_add,
                         ("==", "!=", "<", "<=", ">", ">=", "in"))

    def parse_add(self):
        return self._bin(self.parse_mul, ("+", "-"))

    def parse_mul(self):
        return self._bin(self.parse_unary, ("*", "/", "//", "%"))

    def parse_unary(self):
        tok = self.peek()
        if tok.t == "OP" and tok.v == "-":
            self.next()
            return ("un", tok.line, "-", self.parse_unary())
        if tok.t == "OP" and tok.v == "+":
            self.next()
            return self.parse_unary()
        base = self.parse_postfix()
        if self.at("OP", "**"):
            line = self.next().line
            return ("bin", line, "**", base, self.parse_unary())
        return base

    def parse_postfix(self):
        e = self.parse_primary()
        while True:
            tok = self.peek()
            if tok.t == "OP" and tok.v == "(":
                self.next()
                args = []
                kwargs = []
                self.skip_nl()
                while not self.at("OP", ")"):
                    a = self.parse_expr()
                    if self.at("OP", "="):
                        if a[0] != "var":
                            raise ApexError(
                                "keyword arguments must be name = value",
                                tok.line)
                        self.next()
                        kwargs.append((a[2], self.parse_expr()))
                    else:
                        args.append(a)
                    self.skip_nl()
                    if self.at("OP", ","):
                        self.next()
                        self.skip_nl()
                self.expect("OP", ")")
                e = ("call", tok.line, e, args, kwargs)
            elif tok.t == "OP" and tok.v == "[":
                self.next()
                idx = self.parse_expr()
                self.skip_nl()
                self.expect("OP", "]")
                e = ("idx", tok.line, e, idx)
            elif tok.t == "OP" and tok.v == ".":
                self.next()
                name = self.expect("ID", what="property name").v
                e = ("mem", tok.line, e, name)
            else:
                return e

    def parse_primary(self):
        tok = self.peek()
        if tok.t == "NUM":
            self.next()
            return ("num", tok.line, tok.v)
        if tok.t == "STR":
            self.next()
            return ("str", tok.line, tok.v)
        if tok.t == "KW":
            if tok.v == "func":
                # anonymous function in expression position
                self.next()
                params = self.parse_params()
                body = self.parse_block()
                return ("lam", tok.line, params, body)
            if tok.v == "super":
                self.next()
                return ("super", tok.line)
            if tok.v == "true":
                self.next()
                return ("bool", tok.line, True)
            if tok.v == "false":
                self.next()
                return ("bool", tok.line, False)
            if tok.v == "nil":
                self.next()
                return ("nil", tok.line)
        if tok.t == "ID":
            if self.peek(1).t == "OP" and self.peek(1).v == "=>":
                name = self.next().v
                self.next()  # =>
                body = [("return", tok.line, self.parse_expr())]
                return ("lam", tok.line, [(name, None)], body)
            self.next()
            return ("var", tok.line, tok.v)
        if tok.t == "OP" and tok.v == "(":
            # lambda lookahead: ( ... ) =>
            j = self.i
            depth = 0
            while j < len(self.toks):
                t = self.toks[j]
                if t.t == "OP" and t.v == "(":
                    depth += 1
                elif t.t == "OP" and t.v == ")":
                    depth -= 1
                    if depth == 0:
                        break
                j += 1
            nxt = self.toks[j + 1] if j + 1 < len(self.toks) else \
                Tok("EOF", None, 0)
            if nxt.t == "OP" and nxt.v == "=>":
                ps = self.parse_params()
                self.expect("OP", "=>")
                body = [("return", tok.line, self.parse_expr())]
                return ("lam", tok.line, ps, body)
            self.next()
            self.skip_nl()
            e = self.parse_expr()
            self.skip_nl()
            self.expect("OP", ")")
            return e
        if tok.t == "OP" and tok.v == "[":
            self.next()
            items = []
            self.skip_nl()
            while not self.at("OP", "]"):
                items.append(self.parse_expr())
                self.skip_nl()
                if self.at("OP", ","):
                    self.next()
                    self.skip_nl()
            self.expect("OP", "]")
            return ("list", tok.line, items)
        if tok.t == "OP" and tok.v == "{":
            self.next()
            pairs = []
            self.skip_nl()
            while not self.at("OP", "}"):
                kt = self.peek()
                if kt.t in ("ID", "KW"):
                    self.next()
                    key = ("str", kt.line, kt.v)
                elif kt.t == "STR":
                    self.next()
                    key = ("str", kt.line, kt.v)
                elif kt.t == "OP" and kt.v == "[":
                    self.next()
                    key = self.parse_expr()
                    self.expect("OP", "]")
                else:
                    raise ApexError("bad map key", kt.line)
                self.expect("OP", ":", what="':'")
                val = self.parse_expr()
                pairs.append((key, val))
                self.skip_nl()
                if self.at("OP", ","):
                    self.next()
                    self.skip_nl()
            self.expect("OP", "}")
            return ("map", tok.line, pairs)
        shown = tok.v if tok.v is not None else tok.t
        raise ApexError("unexpected token %r" % shown, tok.line)

# ---------------------------------------------------------------------------
# runtime values
# ---------------------------------------------------------------------------
class Env:
    __slots__ = ("vars", "parent")
    def __init__(self, parent=None):
        self.vars = {}
        self.parent = parent
    def get(self, name, line):
        e = self
        while e:
            if name in e.vars:
                return e.vars[name]
            e = e.parent
        raise ApexError("undefined variable '%s'" % name, line)
    def set(self, name, val):
        e = self
        while e:
            if name in e.vars:
                e.vars[name] = val
                return
            e = e.parent
        self.vars[name] = val
    def define(self, name, val):
        self.vars[name] = val

class Closure:
    __slots__ = ("params", "body", "env", "name")
    def __init__(self, params, body, env, name="<lambda>"):
        # params: list of (name, default_node_or_None)
        self.params = params
        self.body = body
        self.env = env
        self.name = name

def bind_params(params, args, kwargs, def_env, fname, line):
    """Bind positional + keyword args against (name, default) params.
    Defaults are evaluated at call time in the defining env."""
    env = Env(def_env)
    n = len(params)
    if len(args) > n:
        raise ApexError("%s() expects at most %d arg(s), got %d" %
                        (fname, n, len(args)), line)
    used = set()
    for i in range(len(args)):
        env.define(params[i][0], args[i])
        used.add(i)
    for k, v in kwargs:
        idx = None
        for i, pn in enumerate(params):
            if pn[0] == k:
                idx = i
                break
        if idx is None:
            raise ApexError("%s() has no parameter '%s'" % (fname, k), line)
        if idx in used:
            raise ApexError("%s() got duplicate value for '%s'" %
                            (fname, k), line)
        env.define(k, v)
        used.add(idx)
    for i, pn in enumerate(params):
        if i not in used:
            if pn[1] is None:
                raise ApexError("%s() missing required argument '%s'" %
                                (fname, pn[0]), line)
            # evaluate in the half-bound env: defaults may reference
            # earlier parameters (c = a * 2) - nicer than Python!
            env.define(pn[0], ev(pn[1], env))
    return env

def invoke_method(inst, cls, fn, args, kwargs, line):
    env = bind_params(fn.params, args, kwargs, fn.env, fn.name, line)
    env.define("this", inst)
    env.define("__super__", cls.super if cls else None)
    try:
        for st in fn.body:
            ev(st, env)
    except ReturnEx as r:
        return r.val
    return None

class Builtin:
    __slots__ = ("name", "fn")
    def __init__(self, name, fn):
        self.name = name
        self.fn = fn

class ApexClass:
    __slots__ = ("name", "methods", "statics", "super")
    def __init__(self, name, methods, statics, super_cls):
        self.name = name
        self.methods = methods
        self.statics = statics
        self.super = super_cls

class Instance:
    __slots__ = ("cls", "fields")
    def __init__(self, cls):
        self.cls = cls
        self.fields = {}

class BoundMethod:
    __slots__ = ("inst", "fn", "cls")
    def __init__(self, inst, fn, cls):
        self.inst = inst
        self.fn = fn
        self.cls = cls

def find_method(cls, name):
    c = cls
    while c:
        if name in c.methods:
            return c, c.methods[name]
        c = c.super
    return None, None

def apex_type(v):
    if v is None:
        return "nil"
    if isinstance(v, bool):
        return "bool"
    if isinstance(v, (int, float)):
        return "num"
    if isinstance(v, str):
        return "str"
    if isinstance(v, list):
        return "list"
    if isinstance(v, dict):
        return "map"
    if isinstance(v, (Closure, Builtin, BoundMethod)):
        return "func"
    if isinstance(v, ApexClass):
        return "class"
    if isinstance(v, Instance):
        return "instance"
    return type(v).__name__

def apex_str(v):
    if v is None:
        return "nil"
    if v is True:
        return "true"
    if v is False:
        return "false"
    if isinstance(v, int):
        return str(v)
    if isinstance(v, float):
        if v == int(v) and abs(v) < 1e16:
            return str(int(v))
        return repr(v)
    if isinstance(v, str):
        return v
    if isinstance(v, list):
        return "[" + ", ".join(apex_str(x) for x in v) + "]"
    if isinstance(v, dict):
        return "{" + ", ".join("%s: %s" % (k, apex_str(x))
                               for k, x in v.items()) + "}"
    if isinstance(v, Closure):
        return "<func %s>" % v.name
    if isinstance(v, Builtin):
        return "<builtin %s>" % v.name
    if isinstance(v, BoundMethod):
        return "<method %s.%s>" % (v.cls.name, v.fn.name)
    if isinstance(v, ApexClass):
        return "<class %s>" % v.name
    if isinstance(v, Instance):
        return "<%s instance>" % v.cls.name
    return str(v)

def truthy(v):
    return bool(v)

def _num(v, op, line):
    if isinstance(v, bool) or not isinstance(v, (int, float)):
        raise ApexError("%s expects numbers, got %s" % (op, apex_type(v)),
                        line)
    return v

def binop(op, a, b, line):
    if op == "+":
        if isinstance(a, bool) or isinstance(b, bool):
            raise ApexError("cannot add bools", line)
        if isinstance(a, (int, float)) and isinstance(b, (int, float)):
            return a + b
        if isinstance(a, str) and isinstance(b, str):
            return a + b
        if isinstance(a, list) and isinstance(b, list):
            return a + b
        raise ApexError("cannot add %s and %s" % (apex_type(a),
                                                  apex_type(b)), line)
    if op == "-":
        _num(a, "-", line)
        _num(b, "-", line)
        return a - b
    if op == "*":
        if isinstance(a, bool) or isinstance(b, bool):
            raise ApexError("cannot multiply bools", line)
        if isinstance(a, (int, float)) and isinstance(b, (int, float)):
            return a * b
        if isinstance(a, str) and isinstance(b, int):
            return a * b
        if isinstance(a, int) and isinstance(b, str):
            return a * b
        if isinstance(a, list) and isinstance(b, int):
            return a * b
        raise ApexError("cannot multiply %s and %s" % (apex_type(a),
                                                       apex_type(b)), line)
    if op in ("/", "//"):
        _num(a, op, line)
        _num(b, op, line)
        if b == 0:
            raise ApexError("division by zero", line)
        if op == "/":
            return a / b
        return a // b
    if op == "%":
        _num(a, "%", line)
        _num(b, "%", line)
        if b == 0:
            raise ApexError("modulo by zero", line)
        return a % b
    if op == "**":
        _num(a, "**", line)
        _num(b, "**", line)
        return a ** b
    if op == "==":
        return a == b
    if op == "!=":
        return a != b
    if op in ("<", "<=", ">", ">="):
        ok = (isinstance(a, (int, float)) and isinstance(b, (int, float))) \
             or (isinstance(a, str) and isinstance(b, str))
        if not ok:
            raise ApexError("cannot compare %s with %s" % (apex_type(a),
                                                           apex_type(b)), line)
        if op == "<":
            return a < b
        if op == "<=":
            return a <= b
        if op == ">":
            return a > b
        return a >= b
    if op == "in":
        if isinstance(b, list):
            return a in b
        if isinstance(b, dict):
            return (a if isinstance(a, str) else apex_str(a)) in b
        if isinstance(b, str):
            if not isinstance(a, str):
                raise ApexError("'in' on strings needs a string left side",
                                line)
            return a in b
        raise ApexError("'in' expects list, map or string", line)
    raise ApexError("unknown operator %s" % op, line)

# ---------------------------------------------------------------------------
# evaluator
# ---------------------------------------------------------------------------
def call_value(f, args, line, kwargs=None):
    if kwargs is None:
        kwargs = []
    if isinstance(f, Closure):
        env = bind_params(f.params, args, kwargs, f.env, f.name, line)
        try:
            for st in f.body:
                ev(st, env)
        except ReturnEx as r:
            return r.val
        return None
    if isinstance(f, BoundMethod):
        env = bind_params(f.fn.params, args, kwargs, f.fn.env,
                          f.fn.name, line)
        env.define("this", f.inst)
        env.define("__super__", f.cls.super if f.cls else None)
        try:
            for st in f.fn.body:
                ev(st, env)
        except ReturnEx as r:
            return r.val
        return None
    if isinstance(f, Builtin):
        if kwargs:
            raise ApexError("%s() does not accept keyword arguments" %
                            f.name, line)
        return f.fn(args, line)
    if isinstance(f, ApexClass):
        inst = Instance(f)
        c, fn = find_method(f, "init")
        if fn is not None:
            invoke_method(inst, c, fn, args, kwargs, line)
        return inst
    raise ApexError("%s is not callable" % apex_type(f), line)

def exec_block(stmts, env):
    for st in stmts:
        ev(st, env)

def ev(nd, env):
    k, line = nd[0], nd[1]
    if k == "num" or k == "bool":
        return nd[2]
    if k == "str":
        return interp_str(nd[2], env, line)
    if k == "nil":
        return None
    if k == "var":
        return env.get(nd[2], line)
    if k == "list":
        return [ev(x, env) for x in nd[2]]
    if k == "map":
        m = {}
        for ke, ve in nd[2]:
            key = ev(ke, env)
            if not isinstance(key, str):
                key = apex_str(key)
            m[key] = ev(ve, env)
        return m
    if k == "lam":
        return Closure(nd[2], nd[3], env)
    if k == "bin":
        op = nd[2]
        a = ev(nd[3], env)
        if op == "and":
            return ev(nd[4], env) if truthy(a) else a
        if op == "or":
            return a if truthy(a) else ev(nd[4], env)
        b = ev(nd[4], env)
        return binop(op, a, b, line)
    if k == "and":
        l = ev(nd[2], env)
        return ev(nd[3], env) if truthy(l) else l
    if k == "or":
        l = ev(nd[2], env)
        return l if truthy(l) else ev(nd[3], env)
    if k == "super":
        try:
            return env.get("__super__", line)
        except ApexError:
            raise ApexError("super is only available inside class methods",
                            line)
    if k == "un":
        if nd[2] == "not":
            return not truthy(ev(nd[3], env))
        v = ev(nd[3], env)
        if isinstance(v, bool) or not isinstance(v, (int, float)):
            raise ApexError("unary '-' needs a number, got %s" %
                            apex_type(v), line)
        return -v
    if k == "idx":
        o = ev(nd[2], env)
        ix = ev(nd[3], env)
        if isinstance(o, list):
            if isinstance(ix, bool) or not isinstance(ix, int):
                raise ApexError("list index must be an integer", line)
            try:
                return o[ix]
            except IndexError:
                raise ApexError("list index %d out of range (len %d)" %
                                (ix, len(o)), line)
        if isinstance(o, str):
            if isinstance(ix, bool) or not isinstance(ix, int):
                raise ApexError("string index must be an integer", line)
            try:
                return o[ix]
            except IndexError:
                raise ApexError("string index %d out of range" % ix, line)
        if isinstance(o, dict):
            key = ix if isinstance(ix, str) else apex_str(ix)
            if key in o:
                return o[key]
            raise ApexError("map has no key '%s'" % key, line)
        if isinstance(o, Instance):
            raise ApexError("use dot access on instances: obj.%s" %
                            apex_str(ix), line)
        raise ApexError("cannot index %s" % apex_type(o), line)
    if k == "mem":
        o = ev(nd[2], env)
        if isinstance(o, dict):
            if nd[3] in o:
                return o[nd[3]]
            raise ApexError("map has no key '%s'" % nd[3], line)
        if isinstance(o, Instance):
            if nd[3] in o.fields:
                return o.fields[nd[3]]
            c, fn = find_method(o.cls, nd[3])
            if fn is not None:
                return BoundMethod(o, fn, c)
            raise ApexError("%s instance has no field or method '%s'" %
                            (o.cls.name, nd[3]), line)
        if isinstance(o, ApexClass):
            cls = o
            while cls:
                if nd[3] in cls.statics:
                    return cls.statics[nd[3]]
                cls = cls.super
            c, fn = find_method(o, nd[3])
            if fn is not None:
                return fn
            raise ApexError("class %s has no static or method '%s'" %
                            (o.name, nd[3]), line)
        raise ApexError("cannot access .%s on %s" % (nd[3], apex_type(o)),
                        line)
    if k == "call":
        callee = nd[2]
        # super.method(...) - resolve parent class method with this
        if callee[0] == "mem" and callee[2][0] == "super":
            sc = ev(callee[2], env)
            if not isinstance(sc, ApexClass):
                raise ApexError("super has no parent class here", line)
            c, fn = find_method(sc, callee[3])
            if fn is None:
                raise ApexError("class %s has no method '%s'" %
                                (sc.name, callee[3]), line)
            this = env.get("this", line)
            if not isinstance(this, Instance):
                raise ApexError("super requires an instance (this)",
                                line)
            args = [ev(a, env) for a in nd[3]]
            kwargs = [(kn, ev(kv, env)) for kn, kv in nd[4]]
            return invoke_method(this, c, fn, args, kwargs, line)
        f = ev(callee, env)
        args = [ev(a, env) for a in nd[3]]
        kwargs = [(kn, ev(kv, env)) for kn, kv in nd[4]]
        return call_value(f, args, line, kwargs)
    if k == "pipe":
        x = ev(nd[2], env)
        r = nd[3]
        if r[0] == "call":
            f = ev(r[2], env)
            args = [x] + [ev(a, env) for a in r[3]]
            kwargs = [(kn, ev(kv, env)) for kn, kv in r[4]]
            if isinstance(f, Builtin) and kwargs:
                raise ApexError("%s() does not accept keyword arguments" %
                                f.name, line)
            return call_value(f, args, line, kwargs)
        f = ev(r, env)
        return call_value(f, [x], line)
    if k == "let":
        env.define(nd[2], ev(nd[3], env))
        return None
    if k == "assign":
        target, op = nd[2], nd[3]
        val = ev(nd[4], env)
        if op != "=":
            cur = ev(target, env)
            val = binop(op[0], cur, val, line)
        if target[0] == "var":
            env.set(target[2], val)
            return None
        if target[0] == "idx":
            o = ev(target[2], env)
            ix = ev(target[3], env)
            if isinstance(o, list):
                if isinstance(ix, bool) or not isinstance(ix, int):
                    raise ApexError("list index must be an integer", line)
                try:
                    o[ix] = val
                except IndexError:
                    raise ApexError("list index %d out of range" % ix, line)
                return None
            if isinstance(o, dict):
                key = ix if isinstance(ix, str) else apex_str(ix)
                o[key] = val
                return None
            raise ApexError("cannot assign into %s" % apex_type(o), line)
        if target[0] == "mem":
            o = ev(target[2], env)
            if isinstance(o, Instance):
                o.fields[target[3]] = val
                return None
            if not isinstance(o, dict):
                raise ApexError("cannot set .%s on %s" % (target[3],
                                 apex_type(o)), line)
            o[target[3]] = val
            return None
        raise ApexError("invalid assignment target", line)
    if k == "func":
        env.define(nd[2], Closure(nd[3], nd[4], env, nd[2]))
        return None
    if k == "class":
        name, super_name = nd[2], nd[3]
        sc = None
        if super_name is not None:
            sc = env.get(super_name, line)
            if not isinstance(sc, ApexClass):
                raise ApexError("parent '%s' is not a class (%s)" %
                                (super_name, apex_type(sc)), line)
        methods = {}
        for nm, params, body in nd[4]:
            methods[nm] = Closure(params, body, env,
                                  "%s.%s" % (name, nm))
        statics = {}
        for nm, vexpr in nd[5]:
            statics[nm] = ev(vexpr, env)
        env.define(name, ApexClass(name, methods, statics, sc))
        return None
    if k == "import":
        exports = load_module(nd[2], line)
        alias = nd[3]
        if alias is None:
            alias = nd[2][1]
            if alias.endswith(".apx"):
                alias = alias[:-4]
            if "/" in alias or "\\" in alias:
                alias = alias.replace("\\", "/").split("/")[-1]
        env.define(alias, exports)
        return None
    if k == "if":
        if truthy(ev(nd[2], env)):
            exec_block(nd[3], env)
        elif nd[4] is not None:
            exec_block(nd[4], env)
        return None
    if k == "while":
        while truthy(ev(nd[2], env)):
            try:
                exec_block(nd[3], env)
            except BreakEx:
                break
            except ContinueEx:
                continue
        return None
    if k == "for":
        it = ev(nd[3], env)
        if isinstance(it, list):
            seq = list(it)
        elif isinstance(it, dict):
            seq = list(it.keys())
        elif isinstance(it, str):
            seq = list(it)
        else:
            raise ApexError("for-in expects list, map or string, got %s" %
                            apex_type(it), line)
        for item in seq:
            env.define(nd[2], item)
            try:
                exec_block(nd[4], env)
            except BreakEx:
                break
            except ContinueEx:
                continue
        return None
    if k == "return":
        v = nd[2]
        raise ReturnEx(ev(v, env) if v is not None else None)
    if k == "expr":
        return ev(nd[2], env)
    if k == "block":
        exec_block(nd[2], env)
        return None
    raise ApexError("unknown node %s" % k, line)

# ---------------------------------------------------------------------------
# string interpolation: "total: ${a + b}"
# ---------------------------------------------------------------------------
def run_snippet(src, env, line):
    toks = lex(src)
    p = Parser(toks)
    e = p.parse_expr()
    p.skip_nl()
    if not p.at("EOF"):
        raise ApexError("bad expression inside ${...}", line)
    return ev(e, env)

def interp_str(s, env, line):
    if "${" not in s:
        return s
    out = []
    i, n = 0, len(s)
    while i < n:
        c = s[i]
        if c == "$" and i + 1 < n and s[i + 1] == "{":
            j = i + 2
            depth = 1
            while j < n and depth > 0:
                if s[j] == "{":
                    depth += 1
                elif s[j] == "}":
                    depth -= 1
                j += 1
            if depth != 0:
                raise ApexError("unterminated ${...} in string", line)
            out.append(apex_str(run_snippet(s[i + 2:j - 1], env, line)))
            i = j
            continue
        out.append(c)
        i += 1
    return "".join(out)

# ---------------------------------------------------------------------------
# builtins
# ---------------------------------------------------------------------------
def _err(msg, line):
    raise ApexError(msg, line)

def _want(args, n, name, line):
    if len(args) != n:
        _err("%s() expects %d arg(s), got %d" % (name, n, len(args)), line)

def _str_arg(v, name, line=None):
    if not isinstance(v, str):
        _err("%s() expects a string, got %s" % (name, apex_type(v)), line)
    return v

def _list_arg(v, name, line=None):
    if not isinstance(v, list):
        _err("%s() expects a list, got %s" % (name, apex_type(v)), line)
    return v

def _map_arg(v, name, line=None):
    if not isinstance(v, dict):
        _err("%s() expects a map, got %s" % (name, apex_type(v)), line)
    return v

def _callable(v, name, line=None):
    if not isinstance(v, (Closure, Builtin)):
        _err("%s() expects a function, got %s" % (name, apex_type(v)), line)
    return v

def _read_text(path, name, line):
    try:
        with open(path, "r", encoding="utf-8") as f:
            return f.read()
    except OSError as e:
        _err("%s(): %s" % (name, e), line)

def _write_text(path, text, mode, name, line):
    try:
        d = os.path.dirname(path)
        if d:
            os.makedirs(d, exist_ok=True)
        with open(path, mode, encoding="utf-8") as f:
            f.write(text)
    except OSError as e:
        _err("%s(): %s" % (name, e), line)

def _http_get(url, line):
    req = urllib.request.Request(url, headers={"User-Agent": "ApexLang/1.0"})
    try:
        with urllib.request.urlopen(req, timeout=15) as r:
            return r.read().decode("utf-8", errors="replace")
    except Exception as e:
        _err("fetch(): %s" % e, line)

BUILTINS = {}

def B(name):
    def deco(fn):
        BUILTINS[name] = Builtin(name, fn)
        return fn
    return deco

@B("print")
def _b_print(a, line):
    sys.stdout.write(" ".join(apex_str(x) for x in a) + "\n")
    sys.stdout.flush()
    return None

@B("len")
def _b_len(a, line):
    _want(a, 1, "len", line)
    v = a[0]
    if isinstance(v, (str, list, dict)):
        return len(v)
    _err("len() expects string/list/map, got %s" % apex_type(v), line)

@B("range")
def _b_range(a, line):
    if not 1 <= len(a) <= 3:
        _err("range() expects 1..3 args", line)
    vals = []
    for x in a:
        if isinstance(x, bool) or not isinstance(x, (int, float)):
            _err("range() expects numbers", line)
        vals.append(int(x))
    if len(vals) == 1:
        return list(range(vals[0]))
    if len(vals) == 2:
        return list(range(vals[0], vals[1]))
    if vals[2] == 0:
        _err("range() step cannot be 0", line)
    return list(range(vals[0], vals[1], vals[2]))

@B("push")
def _b_push(a, line):
    _want(a, 2, "push", line)
    _list_arg(a[0], "push").append(a[1])
    return a[0]

@B("pop")
def _b_pop(a, line):
    _want(a, 1, "pop", line)
    l = _list_arg(a[0], "pop")
    if not l:
        _err("pop() from empty list", line)
    return l.pop()

@B("contains")
def _b_contains(a, line):
    _want(a, 2, "contains", line)
    c, v = a[0], a[1]
    if isinstance(c, list):
        return v in c
    if isinstance(c, dict):
        return (v if isinstance(v, str) else apex_str(v)) in c
    if isinstance(c, str):
        return _str_arg(v, "contains") in c
    _err("contains() expects list/map/string", line)

@B("keys")
def _b_keys(a, line):
    _want(a, 1, "keys", line)
    return list(_map_arg(a[0], "keys").keys())

@B("values")
def _b_values(a, line):
    _want(a, 1, "values", line)
    return list(_map_arg(a[0], "values").values())

@B("items")
def _b_items(a, line):
    _want(a, 1, "items", line)
    return [[k, v] for k, v in _map_arg(a[0], "items").items()]

@B("has")
def _b_has(a, line):
    _want(a, 2, "has", line)
    m = _map_arg(a[0], "has")
    return (a[1] if isinstance(a[1], str) else apex_str(a[1])) in m

@B("del")
def _b_del(a, line):
    _want(a, 2, "del", line)
    m = _map_arg(a[0], "del")
    k = a[1] if isinstance(a[1], str) else apex_str(a[1])
    return m.pop(k, None)

@B("str")
def _b_str(a, line):
    _want(a, 1, "str", line)
    return apex_str(a[0])

@B("num")
def _b_num(a, line):
    _want(a, 1, "num", line)
    v = a[0]
    if isinstance(v, bool):
        _err("num() cannot convert bool", line)
    if isinstance(v, (int, float)):
        return v
    if isinstance(v, str):
        try:
            return int(v)
        except ValueError:
            try:
                return float(v)
            except ValueError:
                _err("num() cannot parse %r" % v, line)
    _err("num() cannot convert %s" % apex_type(v), line)

@B("type")
def _b_type(a, line):
    _want(a, 1, "type", line)
    return apex_type(a[0])

@B("upper")
def _b_upper(a, line):
    _want(a, 1, "upper", line)
    return _str_arg(a[0], "upper").upper()

@B("lower")
def _b_lower(a, line):
    _want(a, 1, "lower", line)
    return _str_arg(a[0], "lower").lower()

@B("trim")
def _b_trim(a, line):
    _want(a, 1, "trim", line)
    return _str_arg(a[0], "trim").strip()

@B("split")
def _b_split(a, line):
    _want(a, 2, "split", line)
    s = _str_arg(a[0], "split")
    sep = _str_arg(a[1], "split")
    if sep == "":
        _err("split() separator cannot be empty", line)
    return s.split(sep)

@B("join")
def _b_join(a, line):
    _want(a, 2, "join", line)
    xs = _list_arg(a[0], "join")
    sep = _str_arg(a[1], "join")
    return sep.join(apex_str(x) for x in xs)

@B("replace")
def _b_replace(a, line):
    _want(a, 3, "replace", line)
    return _str_arg(a[0], "replace").replace(_str_arg(a[1], "replace"),
                                             _str_arg(a[2], "replace"))

@B("find")
def _b_find(a, line):
    _want(a, 2, "find", line)
    return _str_arg(a[0], "find").find(_str_arg(a[1], "find"))

@B("substr")
def _b_substr(a, line):
    if not 2 <= len(a) <= 3:
        _err("substr() expects 2..3 args", line)
    s = _str_arg(a[0], "substr")
    st = a[1]
    if isinstance(st, bool) or not isinstance(st, int):
        _err("substr() start must be an integer", line)
    if len(a) == 3:
        ln = a[2]
        if isinstance(ln, bool) or not isinstance(ln, int):
            _err("substr() length must be an integer", line)
        return s[st:st + ln]
    return s[st:]

@B("abs")
def _b_abs(a, line):
    _want(a, 1, "abs", line)
    return abs(_num(a[0], "abs", line))

@B("min")
def _b_min(a, line):
    xs = _list_arg(a[0], "min") if len(a) == 1 and isinstance(a[0], list) \
        else a
    if not xs:
        _err("min() of empty", line)
    return min(xs)

@B("max")
def _b_max(a, line):
    xs = _list_arg(a[0], "max") if len(a) == 1 and isinstance(a[0], list) \
        else a
    if not xs:
        _err("max() of empty", line)
    return max(xs)

@B("sum")
def _b_sum(a, line):
    _want(a, 1, "sum", line)
    xs = _list_arg(a[0], "sum")
    total = 0
    for x in xs:
        total = binop("+", total, x, line)
    return total

@B("round")
def _b_round(a, line):
    if len(a) == 1:
        return round(_num(a[0], "round", line))
    _want(a, 2, "round", line)
    return round(_num(a[0], "round", line), int(a[1]))

@B("floor")
def _b_floor(a, line):
    _want(a, 1, "floor", line)
    return math.floor(_num(a[0], "floor", line))

@B("ceil")
def _b_ceil(a, line):
    _want(a, 1, "ceil", line)
    return math.ceil(_num(a[0], "ceil", line))

@B("sqrt")
def _b_sqrt(a, line):
    _want(a, 1, "sqrt", line)
    v = _num(a[0], "sqrt", line)
    if v < 0:
        _err("sqrt() of negative number", line)
    return math.sqrt(v)

@B("pow")
def _b_pow(a, line):
    _want(a, 2, "pow", line)
    return _num(a[0], "pow", line) ** _num(a[1], "pow", line)

@B("rand")
def _b_rand(a, line):
    _want(a, 1, "rand", line)
    n = a[0]
    if isinstance(n, bool) or not isinstance(n, int) or n <= 0:
        _err("rand() expects a positive integer", line)
    return random.randrange(n)

@B("randf")
def _b_randf(a, line):
    return random.random()

@B("time")
def _b_time(a, line):
    return time.time()

@B("clock")
def _b_clock(a, line):
    return time.monotonic() * 1000.0

@B("sleep")
def _b_sleep(a, line):
    _want(a, 1, "sleep", line)
    s = _num(a[0], "sleep", line)
    if s < 0 or s > 60:
        _err("sleep() accepts 0..60 seconds", line)
    time.sleep(s)
    return None

@B("read")
def _b_read(a, line):
    _want(a, 1, "read", line)
    return _read_text(_str_arg(a[0], "read"), "read", line)

@B("write")
def _b_write(a, line):
    _want(a, 2, "write", line)
    _write_text(_str_arg(a[0], "write"), _str_arg(a[1], "write"), "w",
                "write", line)
    return None

@B("append")
def _b_append(a, line):
    _want(a, 2, "append", line)
    _write_text(_str_arg(a[0], "append"), _str_arg(a[1], "append"), "a",
                "append", line)
    return None

@B("exists")
def _b_exists(a, line):
    _want(a, 1, "exists", line)
    return os.path.exists(_str_arg(a[0], "exists"))

@B("listdir")
def _b_listdir(a, line):
    _want(a, 1, "listdir", line)
    p = _str_arg(a[0], "listdir")
    try:
        return sorted(os.listdir(p))
    except OSError as e:
        _err("listdir(): %s" % e, line)

@B("mkdir")
def _b_mkdir(a, line):
    _want(a, 1, "mkdir", line)
    try:
        os.makedirs(_str_arg(a[0], "mkdir"), exist_ok=True)
    except OSError as e:
        _err("mkdir(): %s" % e, line)
    return None

@B("remove")
def _b_remove(a, line):
    _want(a, 1, "remove", line)
    try:
        os.remove(_str_arg(a[0], "remove"))
    except OSError as e:
        _err("remove(): %s" % e, line)
    return None

@B("json_parse")
def _b_json_parse(a, line):
    _want(a, 1, "json_parse", line)
    try:
        return json.loads(_str_arg(a[0], "json_parse"))
    except ValueError as e:
        _err("json_parse(): %s" % e, line)

@B("json_stringify")
def _b_json_stringify(a, line):
    _want(a, 1, "json_stringify", line)
    return json.dumps(a[0], ensure_ascii=False, indent=2)

@B("fetch")
def _b_fetch(a, line):
    _want(a, 1, "fetch", line)
    return _http_get(_str_arg(a[0], "fetch"), line)

@B("map")
def _b_map(a, line):
    _want(a, 2, "map", line)
    _callable(a[1], "map", line)
    return [call_value(a[1], [x], line) for x in _list_arg(a[0], "map")]

@B("filter")
def _b_filter(a, line):
    _want(a, 2, "filter", line)
    _callable(a[1], "filter", line)
    return [x for x in _list_arg(a[0], "filter")
            if truthy(call_value(a[1], [x], line))]

@B("reduce")
def _b_reduce(a, line):
    _want(a, 3, "reduce", line)
    _callable(a[1], "reduce", line)
    acc = a[2]
    for x in _list_arg(a[0], "reduce"):
        acc = call_value(a[1], [acc, x], line)
    return acc

@B("each")
def _b_each(a, line):
    _want(a, 2, "each", line)
    _callable(a[1], "each", line)
    xs = _list_arg(a[0], "each")
    for x in xs:
        call_value(a[1], [x], line)
    return xs

@B("sort")
def _b_sort(a, line):
    if not 1 <= len(a) <= 2:
        _err("sort() expects 1..2 args", line)
    xs = list(_list_arg(a[0], "sort"))
    if len(a) == 2 and isinstance(a[1], (Closure, Builtin)):
        _callable(a[1], "sort", line)
        def cmp(x, y):
            r = call_value(a[1], [x, y], line)
            if not isinstance(r, (int, float)) or isinstance(r, bool):
                _err("sort() comparator must return a number", line)
            return -1 if r < 0 else (1 if r > 0 else 0)
        xs.sort(key=cmp_to_key(cmp))
        return xs
    try:
        return sorted(xs)
    except TypeError:
        _err("sort() cannot order mixed types (use a comparator)", line)

@B("reverse")
def _b_reverse(a, line):
    _want(a, 1, "reverse", line)
    if isinstance(a[0], str):
        return a[0][::-1]
    return list(_list_arg(a[0], "reverse"))[::-1]

@B("slice")
def _b_slice(a, line):
    if not 2 <= len(a) <= 3:
        _err("slice() expects 2..3 args", line)
    v = a[0]
    if not isinstance(v, (list, str)):
        _err("slice() expects a list or string, got %s" % apex_type(v), line)
    st = a[1]
    if isinstance(st, bool) or not isinstance(st, int):
        _err("slice() start must be an integer", line)
    if len(a) == 3:
        en = a[2]
        if isinstance(en, bool) or not isinstance(en, int):
            _err("slice() end must be an integer", line)
        return v[st:en]
    return v[st:]

@B("uniq")
def _b_uniq(a, line):
    _want(a, 1, "uniq", line)
    out = []
    for x in _list_arg(a[0], "uniq"):
        if x not in out:
            out.append(x)
    return out

@B("try")
def _b_try(a, line):
    _want(a, 2, "try", line)
    f = _callable(a[0], "try", line)
    try:
        return call_value(f, [], line)
    except ApexError:
        fb = a[1]
        if isinstance(fb, (Closure, Builtin)):
            return call_value(fb, [], line)
        return fb

@B("error")
def _b_error(a, line):
    _err(apex_str(a[0]) if a else "error", line)

@B("input")
def _b_input(a, line):
    if len(a) > 1:
        _err("input() expects 0..1 args", line)
    prompt = apex_str(a[0]) if a else ""
    sys.stdout.write(prompt)
    sys.stdout.flush()
    l = sys.stdin.readline()
    if l == "":
        return nil_value()
    return l.rstrip("\n")

def nil_value():
    return None

@B("exit")
def _b_exit(a, line):
    code = 0
    if a:
        code = int(_num(a[0], "exit", line))
    raise SystemExit(code)

def make_global_env(cli_args):
    g_builtin_env = Env()
    for name, b in BUILTINS.items():
        g_builtin_env.define(name, b)
    env = Env(g_builtin_env)
    env.define("args", list(cli_args))
    env.define("version", VERSION)
    return env

# ---------------------------------------------------------------------------
# module system
# ---------------------------------------------------------------------------
g_global_env = None
g_module_cache = {}      # abspath -> exports dict
g_import_stack = []      # abspath list (cycle detection)
g_dir_stack = []         # dir of the file currently executing

def _apex_install_dir():
    if getattr(sys, "frozen", False):
        return os.path.dirname(os.path.abspath(sys.executable))
    return os.path.dirname(os.path.abspath(__file__))

def _module_candidates(kind, spec):
    cands = []
    dirs = []
    if g_dir_stack:
        dirs.append(g_dir_stack[-1])
        dirs.append(os.path.join(g_dir_stack[-1], "modules"))
    idir = _apex_install_dir()
    dirs += [idir, os.path.join(idir, "libs"), os.path.join(idir, "modules")]
    if getattr(sys, "frozen", False):
        meipass = getattr(sys, "_MEIPASS", None)
        if meipass:
            dirs += [meipass, os.path.join(meipass, "modules")]
    dirs += [os.getcwd(), os.path.join(os.getcwd(), "libs")]
    seen = set()
    uniq = []
    for d in dirs:
        if d and d not in seen:
            seen.add(d)
            uniq.append(d)
    if kind == "path":
        rel = spec if spec.endswith(".apx") else spec + ".apx"
        base = g_dir_stack[-1] if g_dir_stack else os.getcwd()
        cands.append(rel if os.path.isabs(rel) else os.path.join(base, rel))
        cands.append(os.path.join(idir, rel))
    else:
        name = spec if spec.endswith(".apx") else spec + ".apx"
        for d in uniq:
            cands.append(os.path.join(d, name))
    out = []
    seenp = set()
    for c in cands:
        ac = os.path.abspath(c)
        if ac not in seenp:
            seenp.add(ac)
            out.append(ac)
    return out

def load_module(spec, line):
    kind, val = spec
    cands = _module_candidates(kind, val)
    path = None
    for c in cands:
        if os.path.isfile(c):
            path = c
            break
    if path is None:
        raise ApexError("cannot find module '%s' (searched: %s)" %
                        (val, ", ".join(os.path.dirname(c) or c
                                        for c in cands)), line)
    abspath = os.path.abspath(path)
    if abspath in g_module_cache:
        return g_module_cache[abspath]
    if abspath in g_import_stack:
        chain = " -> ".join(os.path.basename(x) for x in g_import_stack)
        raise ApexError("circular import: %s -> %s" %
                        (chain, os.path.basename(abspath)), line)
    try:
        with open(abspath, "r", encoding="utf-8") as f:
            src = f.read()
    except OSError as e:
        raise ApexError("cannot read module '%s': %s" % (val, e), line)
    g_import_stack.append(abspath)
    g_dir_stack.append(os.path.dirname(abspath))
    try:
        # isolated parent: a fresh copy of the builtins so a module
        # assigning "print = x" cannot clobber the host globals, and
        # module globals (version = ...) stay inside the module
        menv_parent = Env()
        for name, b in BUILTINS.items():
            menv_parent.define(name, b)
        menv = Env(menv_parent)
        run_source(src, menv)
        exports = dict(menv.vars)
    finally:
        g_import_stack.pop()
        g_dir_stack.pop()
    g_module_cache[abspath] = exports
    return exports

# ---------------------------------------------------------------------------
# driver
# ---------------------------------------------------------------------------
def run_source(src, env):
    toks = lex(src)
    stmts = Parser(toks).parse_program()
    last = None
    for st in stmts:
        if st[0] == "expr":
            last = ev(st, env)
        else:
            ev(st, env)
    return last

def balanced(s):
    depth = 0
    i, n = 0, len(s)
    q = None
    while i < n:
        c = s[i]
        if q:
            if c == "\\":
                i += 2
                continue
            if c == q:
                q = None
            i += 1
            continue
        if c in "\"'":
            q = c
            i += 1
            continue
        if c == "#":
            while i < n and s[i] != "\n":
                i += 1
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        i += 1
    return depth <= 0

def repl(env):
    print("APEX Lang v%s - REPL  (exit / Ctrl+D to quit)" % VERSION)
    buf = ""
    while True:
        try:
            line = input("apex> " if not buf else "  ... ")
        except EOFError:
            print()
            break
        except KeyboardInterrupt:
            print("\n(interrupted)")
            buf = ""
            continue
        stripped = line.strip()
        if not buf and stripped in ("exit", "quit", ".q"):
            break
        buf += line + "\n"
        if not balanced(buf):
            continue
        src, buf = buf, ""
        try:
            val = run_source(src, env)
            if val is not None:
                print(apex_str(val))
        except ApexError as e:
            print("error: %s" % e)
        except ReturnEx:
            print("error: return outside function")
        except KeyboardInterrupt:
            print("\n(interrupted)")

def main():
    argv = sys.argv[1:]
    if argv and argv[0] in ("-h", "--help"):
        print(__doc__)
        return
    global g_global_env
    env = make_global_env([])
    g_global_env = env
    if argv and argv[0] == "-e":
        if len(argv) < 2:
            print("usage: apex.py -e 'code'", file=sys.stderr)
            sys.exit(2)
        try:
            run_source(argv[1], env)
        except ApexError as e:
            print("uncaught error - %s" % e, file=sys.stderr)
            sys.exit(1)
        return
    if argv:
        path = argv[0]
        if not os.path.exists(path):
            print("apex: script not found: %s" % path, file=sys.stderr)
            sys.exit(1)
        env.vars["args"] = list(argv[1:])
        g_dir_stack.append(os.path.dirname(os.path.abspath(path)) or ".")
        with open(path, "r", encoding="utf-8") as f:
            src = f.read()
        try:
            run_source(src, env)
        except ApexError as e:
            print("uncaught error - %s" % e, file=sys.stderr)
            sys.exit(1)
        except ReturnEx:
            print("uncaught error - return outside function", file=sys.stderr)
            sys.exit(1)
        except KeyboardInterrupt:
            print("\ninterrupted", file=sys.stderr)
            sys.exit(130)
        return
    repl(env)

if __name__ == "__main__":
    main()
