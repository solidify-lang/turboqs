# turboQS

Compiler for the Solidify language with a built-in quantum simulator.

This repository contains two compilers that share the name:

- `turboqs.c` — C compiler. Lexer and parser for the Solidify subset, linear SSA-style IR, x86-64 machine-code emitter, and binary writers for macOS Mach-O (`.out`) and Windows PE32+ (`.exe`).
- `turboqs.js` — JavaScript compiler using the turbo JIT backend, with quantum intrinsics and standalone executable output.

## Build the C compiler

```sh
cc -O2 -o turboqs turboqs.c
./turboqs hello.sld -o hello.out
./turboqs hello.sld -o hello.exe
```

`file hello.out` reports `Mach-O 64-bit x86-64 executable`; `file hello.exe` reports `MS PE32+ executable (console) x86-64`.

Supported source subset: `export func main() -> int`, integer and string literals, `let` bindings, unary minus, `+ - *`, `$write(fd, string, length)`, and `return`.

## JavaScript compiler and quantum intrinsics

```sh
node turboqs.js run bell.sld
node turboqs.js compile bell.sld -o bell.js
./bell.js
```

Quantum intrinsics:

| Intrinsic | Meaning |
| --- | --- |
| `$qalloc(n)` | allocate an n-qubit register, returns base index |
| `$h(q)` | Hadamard gate |
| `$x(q)`, `$y(q)`, `$z(q)` | Pauli gates |
| `$cnot(a, b)` | controlled NOT |
| `$measure(q)` | measure and collapse, returns 0 or 1 |
| `$reset(q)` | reset a qubit |
| `$qstate()` | formatted state vector |

The simulator keeps a complex-amplitude state vector of size 2^n and applies gates in place. `bell.sld` prepares a Bell pair and measures both qubits; results are always correlated.

## C engine and bytecode VM

`vm.c` is a C-only engine: lexer, parser, bytecode compiler, and stack VM.

```sh
cc -O2 -o turboqs_vm vm.c
./turboqs_vm hello.sld
./turboqs_vm fizz.sld
./turboqs_vm fib.sld
```

It executes integer and string literals, `let`, unary minus, `+ - * / %`, comparisons, `&&`, `||`, `if`/`else`, `while`, `for i in lo..hi`, user functions with recursion, `$print`, `$println`, and `print_int`. Source is compiled to a flat bytecode image with fixed-width instructions; the VM runs it with a value stack and one frame per call.
