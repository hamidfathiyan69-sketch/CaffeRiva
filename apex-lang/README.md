# ⚡ APEX Lang v2.0

A complete, self-contained scripting language in ONE file (~1600 lines of pure
Python stdlib). Zero dependencies. Runs anywhere Python 3.8+ runs — Linux,
Windows, macOS — and builds to a **single .exe** with PyInstaller.

## Run

```bash
python3 apex.py script.apx [args...]      # run a script
python3 apex.py                           # interactive REPL
python3 apex.py -e 'print("hi ${1+1}")'   # one-liner
```

## Build a Windows EXE (one command, on your PC)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Build-Apex-EXE.ps1
```
The script: finds/installs Python (winget), installs PyInstaller, bundles
`modules/` into the exe, builds `dist\ApexLang.exe`, copies it to the Desktop
and smoke-tests it. (`build_exe.bat` is the cmd.exe equivalent.)
Verified locally: PyInstaller installs cleanly; apex.py is frozen-compatible
(uses only stdlib; module loader handles `sys._MEIPASS`).

## What's new in v2.0

### Classes — `init` constructor, fields, methods, inheritance, `super`, statics
```ruby
class Animal {
  let kind = "generic animal"          # static field -> Animal.kind
  func init(name, sound = "...") {     # default argument!
    this.name = name
    this.sound = sound
  }
  func speak() { return "${this.name} says ${this.sound}" }
}

class Dog : Animal {                   # single inheritance
  func init(name) {
    super.init(name, "woof")           # super calls
    this.trained = false
  }
  func speak() { return "${this.name} barks: ${this.sound}!" }  # override
}

d = Dog("Rex")
print(d.speak())        # Rex barks: woof!
print(Child.tag)        # generic animal - statics are inherited
```

### Default arguments + keyword arguments
```ruby
func serve(host, port = 8080, tls = false) {
  proto = "http"
  if tls { proto = "https" }
  return "${proto}://${host}:${port}"
}
print(serve("secure.io", port = 443, tls = true))   # https://secure.io:443
```
Defaults are evaluated at call time in the defining scope. Lambdas support
them too: `(name, punct = "!") => "hey " + name + punct`.

### Modules — cached, cycle-safe, isolated globals
```ruby
import mathx                 # searches script dir, ./modules, ./libs, cwd
import strx as s             # aliases
v = mathx.Vector(3, 4)       # classes defined in modules work
print(s.shout("modules"))
```
- `import "path/file.apx" as alias` — explicit relative path
- modules run once (cache), circular imports are detected with a chain trace
- each module gets an isolated globals env (module `version = "1.0"` stays in
  the module; host globals are untouched) with a private builtins copy

### Everything from v1.0 (all still verified)
types with `${}` interpolation · lists/maps · closures & lambdas ·
`if/while/for-in/break/continue` · operators incl `** // % in` and compound
assign · pipelines `x |> f(args)` · 60+ builtins (files, JSON, HTTP fetch,
fp helpers) · REPL with multi-line input · real line-numbered errors.

## Files
```
apex.py               the whole language (v2.0)
Build-Apex-EXE.ps1    one-command Windows exe builder (PowerShell)
build_exe.bat         same for cmd.exe
modules/mathx.apx     demo module (funcs + class)
modules/strx.apx      demo module importing another module
examples/01..07       runnable demos — ALL 7 PASS (output in chat log)
```

## Semantics notes (honest scope)
- single inheritance, no mixins; `super.method(args)` only inside methods
- instances use `.` field access (`obj[key]` is rejected with a clear error)
- no multiple dispatch, no operator overloading, no metaprogramming —
  deliberate: small core, zero surprises
- builtins are positional-only (kwargs are a user-function feature)

## Notes
- `fetch()` does real HTTP GETs (15s timeout) — respect the terms of the
  APIs/sites you call. File builtins use your normal OS user permissions.
- MIT-style: do whatever you want with this code.
