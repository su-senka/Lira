# Lira

[![ci](https://github.com/su-senka/Lira/actions/workflows/ci.yml/badge.svg)](https://github.com/su-senka/Lira/actions/workflows/ci.yml)

Small dynamically typed, expression-oriented language. Written from scratch in C++20: lexer → parser → bytecode compiler → stack VM. No dependencies besides the standard library (and googletest for tests).

It's a hobby/learning project, so expect rough edges. Roadmap is in [#28](https://github.com/su-senka/Lira/issues/28), everything else in [issues](https://github.com/su-senka/Lira/issues).

```lira
fn makeCounter() {
    var count = 0;
    return fn() { count = count + 1; return count; };
}

let next = makeCounter();
next();
next();

let grade = if (next() > 2) { "big" } else { "small" };
print(grade);   // big
```

## Build & run

Needs CMake 3.20+ and a C++20 compiler (clang or gcc).

```sh
cmake -S . -B build
cmake --build build
./build/lira run examples/fibonacci.li
```

```
lira run <file>     run a script
lira check <file>   parse + compile only
lira repl           interactive mode (each line runs on its own for now, #4)
```

## Tests

```sh
ctest --test-dir build --output-on-failure
```

googletest suites are in `tests/`, and every file in `examples/` runs as a test too (the `// Expected output:` line is checked). For memory bugs build with sanitizers:

```sh
cmake -S . -B build-asan -DLIRA_SANITIZE=ON
cmake --build build-asan && ctest --test-dir build-asan
```

CI runs both the sanitizer and the release build on Linux and macOS.

## The language

**Values:** numbers (double), `true`/`false`, strings, `nil`, functions/closures, arrays, records.

**Bindings:** `let` is immutable, `var` can be reassigned. Function params are immutable. Immutability is about the binding, not the value: `let xs = [1]; xs[0] = 2;` is fine, `xs = [2];` is a compile error.

**Everything is an expression.** Blocks evaluate to their last expression (no trailing `;`), otherwise `nil`. `if` is an expression too.

```lira
let y = { let t = 3; t * t };          // 9
let sign = if (y > 0) { 1 } else { -1 };
```

**Functions** are first class, named or anonymous, with full lexical closures.

```lira
fn add(a, b) { return a + b; }
let twice = fn(f, x) { return f(f(x)); };
```

**Loops:** `while`, C-style `for` (loop var must be `var`), `break`, `continue`. Loop/if bodies must be braced.

```lira
for (var i = 0; i < 10; i = i + 1) {
    if (i % 2 == 0) { continue; }
    print(i);
}
```

**Arrays and records** are reference values (shared, mutable contents).

```lira
let xs = [1, 2, 3];
xs[0] = 10;
let p = { x: 1, y: 2 };
p.x = p.x + p.y;
p["y"];                                 // index access works on records too
```

**Operators:** `+ - * / %`, `== != < <= > >=`, `&& || !` (short-circuit). `+` also concatenates two strings. `==` on arrays/records compares identity.

**Built-ins:** `print(...)`, `type_of(v)`, `to_string(v)`, `assert(cond, msg?)`, `len(v)`, `push(arr, v)`, `pop(arr)`.

**Comments:** `// line comments` only.

### Known limitations

- top-level functions can't reference names declared later, so no mutual recursion at top level ([#3](https://github.com/su-senka/Lira/issues/3))
- runtime errors don't report line numbers yet ([#1](https://github.com/su-senka/Lira/issues/1))
- reference cycles leak, values are refcounted with `shared_ptr` ([#2](https://github.com/su-senka/Lira/issues/2))
- no string escapes, no string interpolation ([#11](https://github.com/su-senka/Lira/issues/11))
- limits: 256 locals and 256 captured vars per function, 65536 constants

## How it works

```
src/lexer     source → tokens
src/parser    tokens → AST (recursive descent)
src/compiler  AST → bytecode, one chunk per function
src/vm        stack VM, call frames, upvalues
```

- 1-byte opcodes with u8/u16 big-endian operands, see `src/opcode.hpp`
- `Value` is a `std::variant`; heap objects are `shared_ptr`
- the compiler tracks exact stack height, so locals declared inside a block in the middle of an expression get the right slot
- closures capture upvalues the clox way: open upvalues point into the live stack, and get closed (moved to the heap) when the scope ends or the function returns

## License

MIT
