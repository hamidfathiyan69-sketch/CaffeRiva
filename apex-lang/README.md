# ⚡ APEX Lang v1.0

A complete, self-contained scripting language in ONE file (~1500 lines of pure
Python stdlib). Zero dependencies. Zero install. Runs anywhere Python 3.8+
runs — Linux, Windows, macOS.

## Run

```bash
python3 apex.py script.apx [args...]   # run a script
python3 apex.py                        # interactive REPL
python3 apex.py -e 'print("hi ${1+1}")'  # one-liner
```

## The language in 30 seconds

```ruby
name = "World"
print("Hello, ${name}!  6*7 = ${6 * 7}")   # ${expr} interpolation anywhere

func fib(n) {                               # functions + recursion
  if n < 2 { return n }
  return fib(n - 1) + fib(n - 2)
}

xs = range(1, 21)
total = xs |> filter(x => x % 2 == 0)       # pipelines
          |> map(x => x * x)
          |> reduce((a, b) => a + b, 0)

data = json_parse(fetch("https://api.github.com/zen"))  # HTTP + JSON built in
write("out.txt", "saved!")                  # files built in
safe = try(() => 10 / 0, "error caught")    # error handling
```

## Feature list
- types: num, str (with `${}` interpolation), bool, nil, list, map, func
- control flow: if/else, while, for-in (lists/maps/strings), break, continue
- first-class functions, closures, lambdas `x => expr`, `(a,b) => expr`
- operators: `+ - * / // % ** == != < <= > >= in and or not !` and `+= -= *= /=`
- the pipe operator `x |> f(args)` calls `f(x, args)`
- 60+ builtins: print, len, range, push/pop, keys/values/items, map/filter/
  reduce/each/sort/reverse/uniq/slice, str/num/type, upper/lower/trim/split/
  join/replace/find/substr, abs/min/max/sum/round/floor/ceil/sqrt/pow, rand,
  time/clock/sleep, read/write/append/exists/listdir/mkdir/remove,
  json_parse/json_stringify, fetch, try/error, input, exit, args
- REPL with multi-line input, expression echo and persistent state
- real error messages with line numbers

## Files
- `apex.py` - the whole language
- `examples/01_hello.apx` ... `examples/05_fetch.apx` - runnable demos
  (all five verified: output included in the chat log)

## Notes
- `fetch()` does real HTTP GETs (15s timeout); use it responsibly and respect
  the terms of whatever API/site you call.
- File builtins operate with your normal OS user permissions.
- MIT-style: do whatever you want with this code.
