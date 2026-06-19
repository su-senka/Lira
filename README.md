# Lira

Lira is a dynamically-typed, expression-oriented programming language implemented from scratch in C++20. It compiles to bytecode and runs on a custom stack-based virtual machine. The project is a deliberate learning vehicle: the source is clean, layered, and designed to be extended one feature at a time.

## Architecture

The pipeline is strictly separated into four stages:

```
Source text
  └─ Lexer          → tokens  (src/lexer.hpp / .cpp)
       └─ Parser    → AST     (src/parser.hpp / .cpp)
            └─ Compiler → bytecode chunks  (src/compiler.hpp / .cpp)
                 └─ VM  → Value            (src/vm.hpp / .cpp)
```

Supporting types live in `src/token.hpp`, `src/ast.hpp`, `src/value.hpp`, `src/opcode.hpp`, and `src/chunk.hpp`.

## What the language supports today

### Types
| Type | Example |
|---|---|
| Number (double) | `42`, `3.14` |
| Boolean | `true`, `false` |
| String | `"hello"` |
| Function (closure) | `fn(x) { return x + 1; }` |
| Nil | implicit on empty `return` |

### Variables
```lira
let x = 10;
let name = "Lira";
x = x + 1;   // reassignment
```

### Functions
Named and anonymous forms are both supported. Functions are first-class values.

```lira
fn square(n) {
    return n * n;
}

let double = fn(n) { return n * 2; };
```

### Closures
Full lexical closure with upvalues that survive the enclosing frame:

```lira
let makeAdder = fn(x) {
    return fn(y) { return x + y; };
};

let add10 = makeAdder(10);
add10(32);   // evaluates to 42
```

### Control flow
```lira
if (x > 0) {
    // ...
} else if (x == 0) {
    // ...
} else {
    // ...
}

let i = 0;
while (i < 10) {
    i = i + 1;
}
```

### Operators
| Category | Operators |
|---|---|
| Arithmetic | `+` `-` `*` `/` |
| Comparison | `==` `!=` `<` `<=` `>` `>=` |
| Logical | `&&` `\|\|` `!` |
| Unary | `-` (negate) `!` (not) |

Short-circuit evaluation is implemented for `&&` and `||`.

### Comments
```lira
// single-line comment only
```

## Running a script

The VM executes a file and prints the value of the last top-level expression.

```bash
./lira script.li
```

No `print` built-in exists yet — output is the final evaluated value.

## Building

Requires CMake ≥ 3.20 and a C++20 compiler (Clang or GCC).

```bash
mkdir build && cd build
cmake ..
make
```

## Tests

The test suite uses Google Test (fetched automatically by CMake).

```bash
cd build
./lira_tests
```

Test files in `tests/`:
- `test_lexer.cpp` — tokenisation
- `test_parser.cpp` — AST construction
- `test_compiler.cpp` — bytecode emission
- `test_vm_closures.cpp` — closures, upvalues, recursion
- `test_control_flow.cpp` — if/else, while, assignment
- `test_logic.cpp` — short-circuit `&&` / `||`

## VM internals

- **Bytecode**: 1-byte opcodes with 1- or 2-byte operands. Instruction set is in `src/opcode.hpp`.
- **Stack**: `std::vector<Value>` with a base-pointer per call frame.
- **Closures**: each closure is a `FunctionObject` (heap-allocated via `shared_ptr`) holding captured `Upvalue` objects. Open upvalues point into the live stack; they are "closed" (value copied to the heap) when the enclosing scope exits.
- **Constants**: up to 256 per function (1-byte index operand). Jump offsets are 16-bit.

## License

MIT
