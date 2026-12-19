# turboQS

Compiler for the Solidify language with a built-in quantum simulator.

This repository contains two compilers that share the name:

- `turboqs.c` — C compiler. Lexer and parser for the Solidify subset, linear SSA-style IR, x86-64 machine-code emitter, and binary writers for macOS Mach-O (`.out`) and Windows PE32+ (`.exe`).
- `turboqs.js` — JavaScript compiler using the turbo JIT backend, with quantum intrinsics and standalone executable output.

## Build the C compiler

```sh
gcc -std=c11 -O2 -o turboqs turboqs.c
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
gcc -std=c11 -O2 -o turboqs_vm vm.c
./turboqs_vm hello.sld
./turboqs_vm fizz.sld
./turboqs_vm fib.sld
```

It executes integer and string literals, `let`, unary minus, `+ - * / %`, comparisons, `&&`, `||`, `if`/`else`, `while`, `for i in lo..hi`, user functions with recursion, `$print`, `$println`, and `print_int`. Source is compiled to a flat bytecode image with fixed-width instructions; the VM runs it with a value stack and one frame per call.

## VM-to-PE backend (`pevm.c`)

`pevm` is a C-only pipeline that compiles Solidify through our own bytecode VM and links a Windows PE32+ executable directly. No assembly and no EVM are involved: instructions are emitted as raw x86-64 machine-code bytes.

```sh
gcc -std=c11 -O2 -o pevm pevm.c
./pevm hello2.sld -o hello2.exe
```

The pipeline is:

1. Lexer and parser build an AST.
2. The bytecode compiler lowers the AST to the VM instruction stream.
3. The native backend translates each VM opcode to x86-64 machine code, using the Windows x64 ABI (RCX/RDX/R8/R9, 32-byte shadow space, 16-byte stack alignment).
4. The PE linker writes DOS/PE/COFF headers, three sections (`.text`, `.rdata`, `.data`), and a real import directory for `kernel32.dll` (`ExitProcess`, `GetStdHandle`, `WriteFile`, `lstrlenA`).

Validated with `pefile` and `llvm-objdump`: the output is `MS PE32+ executable (console) x86-64` with correctly parsed imports, entry point, and section table.

Currently supported: integer and string literals, `let`, arithmetic and comparisons, `if`/`else`, `while`, recursion and function calls, `$print`, `$println`, and `print_int`. `for i in lo..hi` is rejected with a clear diagnostic in this backend.

## Register-based VM (`rvm.c`)

`rvm` is a register-machine version of the bytecode VM. Instead of pushing and popping a value stack, every instruction works directly on 32 virtual registers with three-address operands (`dst = src1 op src2`), a dedicated return register, and argument registers packed into the call instruction so calls never clobber live caller registers.

```sh
gcc -std=c11 -O2 -pthread -o rvm rvm.c
./rvm fib.sld
./rvm fizz.sld
```

Measured on `bench.sld` (recursive `fib(27)`), minimum wall time over 30 interleaved runs:

| Engine | Time |
| --- | --- |
| C (`gcc -O3`, for reference) | 6.9 ms |
| Stack VM (`turboqs_vm`) | 31.9 ms |
| Register VM (`rvm`) | 17.3 ms |

The stack VM runs a superinstruction pass after codegen: it fuses
compare-and-branch sequences (constant or local operands), loop
iterator steps (`LOAD, ITNEXT, JZ`), compound assigns (`x += y`,
`x += 1`), and constant stores into single instructions. On
loop-centric code (tight `while`/`for` accumulators) this makes the
stack VM up to 2.5x faster than before and now beats the register VM;
on call-heavy recursion the register VM still leads.

Optimizations in the register backend: immediate operands for `x + lit` / `x - lit` / `x * lit`, fused compare-and-branch superinstructions for `if`/`while` conditions, fused adjusted-argument calls, and fused return operations.

The register VM is about 1.8x faster than our stack VM on call-heavy
recursion. It is not faster than optimized C: C compiles the same
recursion to native register code with no instruction dispatch at all,
which remains the ceiling for any interpreter. Beating C would require
compiling to native code (see the `pevm` backend and the browser turbo
JIT), not interpreting bytecode faster.

## Parallel execution (`rvm` thread pool)

The register VM can execute large recursive calls across cores. Frames and iterator state are thread-local, globals are atomic, and a lock-free task stack feeds worker threads sized from the CPU affinity mask. A waiting thread helps execute other pending tasks instead of idling. Only calls whose first argument is at least 28 are spawned by default, which keeps small programs on the sequential path; tune with `RVM_PAR_MIN` and force sequential execution with `RVM_THREADS=1`.

On this development device the process affinity is limited to four little cores, where fine-grained fib parallelism measured neutral (about 0.65 s sequential vs about 0.65-0.68 s parallel for `fib(32)`) because condvar wake-up latency and the shared power budget erase the gain. On unrestricted multicore hardware the same pool scales with core count. Set `RVM_DEBUG_POOL=1` to print spawned/helped task counts.

## Static type checker

Both C VMs run a type checker (`checkProgram` in `vm.c`) after parsing
and before execution. Annotated code is checked strictly — `let`
initializers, return values, call arguments (including method receivers
and enum payloads), struct-literal fields, assignments, `match`
subjects and variants — and rejections are reported as
`file:line:col: type error: ...` with a nonzero exit status, so neither
engine will run an ill-typed program. Checking is deliberately lenient
where Solidify's model is dynamic: unannotated values are wildcards,
`str`/`[]byte`/byte pointers interoperate, pointers support integer
arithmetic, the literal `0` assigns to any pointer, records
auto-reference to `*Record` parameters, class methods resolve with or
without an explicit `self`, and `$`-prefixed intrinsic calls are
unchecked. `typecheck/bad_*.sld` are ten ill-typed programs both VMs
must reject; `make typecheck` (part of `make test`) verifies them.

## External modules

Besides the embedded `std/` modules, `use` accepts file paths:

```sh
# extmain.sld
use "std/io";
use "extlib.sld";        # relative to the entry file's directory
```

External modules are expanded at load time, may themselves `use` other
modules (relative paths resolve against the entry file's directory or
absolute paths are used as-is), and are deduplicated by resolved path.
Missing modules fail with `module not found or too large: <path>`.
See `extmain.sld` / `extlib.sld` / `extsub.sld`.

## Performance and memory

See `BENCH.md` for current measurements (`make bench` reproduces them
with the bundled `membench` RSS/time harness). Recent wins: compile-time
local slots replaced per-access linear scans in the stack VM (−14…18%
on fib, up to 3.8× on statement-heavy code), AST nodes shrank 16×
(4.4 KB → ~270 B), the register VM reuses dead registers per statement
(functions of 5000+ statements now compile; previously ~254), and the
type checker's 1 MB static table became on-demand heap allocation.

## Native compiler (`solid.c`)

`solid` is our own cc-style compiler. It reuses the exact VM front end
(lexer, parser, type checker, stdlib expansion) and lowers the AST
straight to native machine code — no interpreter, no libc, raw syscalls,
static executables.

```sh
gcc -std=c11 -O2 -o solid solid.c
./solid prog.sld -o prog
./prog
```

Current output target: **static AArch64 ELF (Android / Linux arm64)**.
Verified on-device: 111 tour/example programs match both VMs
byte-for-byte on stdout and exit code — control flow, functions and
recursion, strings, char/hex literals, structs and classes (literals,
fields, methods, `*T` pointer receivers), arrays (literals, bounds-
checked indexing, `lo..hi` slices, for-each, `$push`), pointers
(`&`/`*`), `$alloc`/`$peek8`/`$poke8`/`$copy`, file I/O
(`$open`/`$read`/`$write`/`$close`), `std/io`, `std/str`, `std/math`.
The entry stub mmaps its own 16 MB bump arena plus a 2 MB stack, so
generated binaries need nothing from the loader beyond the kernel.
Unsupported constructs fail with clear `solid: ... not supported natively
yet` diagnostics; static globals, enums/`match` and the x86-64 backends
(Linux ELF, macOS Mach-O, Windows PE) are the next increment.

Output binaries are extremely lightweight: a hello-world compiles to a
**9 KB static ELF with no libc, no loader relocations and raw
syscalls** — the entire runtime is a 20-instruction entry stub. On this
Android device the measured peak RSS of a native binary (~2.8 MB under
the Termux shell, ~1.0 MB in a clean environment) is entirely the
platform's: Android routes every native executable through `linker64`
(interpreter-less statics and `ET_EXEC` are rejected by this device's
loader), and the Termux shell `LD_PRELOAD`s `libtermux-exec.so` plus
its dependency chain (~1.8 MB) into every dynamically linked process.
The x86-64 static backends will produce interpreter-less binaries in
the ~100 KB RSS class on desktop Linux and macOS.

## Memory-safety tooling (Nim)

`tools/leakwatch.nim` — built with `sh tools/build-leakwatch.sh` or
`make leakcheck` — is a memory-safety gate written in Nim. It
canary-tests the host's sanitizer runtime, builds both VM engines with
ASan/UBSan, runs the suite and the typecheck rejects through them,
parses every report, and gates the run against `lsan-baseline.txt`: a
reviewed list of intentional process-lifetime allocation sites. Any
sanitizer bug or new leak site fails the run. Hosts with an inert
sanitizer runtime (Termux/Android) automatically fall back to
UBSan-only mode; the full ASan+LSan leak gate runs in CI.

## Language coverage (both C VMs)

The complete 100-program tour from the Solidify repository
(`examples/tour/`) runs byte-identical on `turboqs_vm` and `rvm`:
`not`/`and`/`or`, `~` complement, character and hexadecimal literals,
`loop` with `break`/`continue`, `$push`, `$alloc`/`$peek`/`$poke`/
`$copy`, records, classes with constructors and static methods
(`Pair.new(...)`, `Math.triple(...)`), enums with payloads and
exhaustive `match`, pointers, statics, functions returning
structs/enums/strings, forward and mutual recursion, and external
modules. `feats.sld` is the in-repo regression test for the newer
surface area.

## VM adoption of Solidify stdlib

Both C VMs now expand `use "std/..."` from embedded sources generated from
the main Solidify repository's `std/` directory (`stdlib_data.h`), and
implement the intrinsics those modules need (`$peek8/$poke8`, `$alloc`,
`$copy`, `$len`, wrapping arithmetic, stepped `while`, assignments,
`do ... while`, and `break`/`continue`). Verified with `hello_std.sld`,
`hello_world.sld`, and `fizzbuzz.sld` from the Solidify examples, plus
`stdtest.sld` (gcd, parse_int, control flow) on both engines. The same
`vm.c`/`rvm.c` sources are adopted in `solidify-lang/solidify` under `vm/`
with a `tools/run-vm.sh` helper.

## Setup scripts (no downloads)

`sh setup.sh` on macOS/Linux and `powershell -NoProfile -File setup.ps1`
on Windows build all four tools with gcc/clang (`-std=c11`) and run smoke
tests. No Foundry, solc, or Unicorn is used: the VMs execute Solidify
source directly, `turboqs` emits Mach-O, and `pevm` emits Windows PE.

## Footprint

The whole toolchain is four small C binaries built from source with
`make` or the setup scripts — nothing is downloaded. Measured on the
development device (arm64 Linux, gcc -std=c11 -O2 -s):

| Tool | Disk size | BSS (virtual) |
| --- | --- | --- |
| turboqs (Mach-O/PE compiler) | 17 KB | 224 KB |
| turboqs_vm (stack VM) | 93 KB | 421 KB |
| rvm (register VM) | 139 KB | 851 KB |
| pevm (VM-to-PE linker) | 106 KB | 3.2 MB |
| solid (native AArch64 compiler) | 154 KB | — |
| **Total** | **509 KB** | — |

Buffers (source text, token stream, per-function code) are allocated
sized to the actual input instead of multi-megabyte static arrays, and
the type checker's scope table is heap-allocated on demand. The stack
VM's value stack starts at 512 entries (12 KB) and doubles on demand
instead of pre-allocating 1.57 MB, and the register VM's worker pool is
spawned on the first parallel-eligible call instead of at startup, so
hello-world runs with zero worker threads and a 12 KB initial stack.
Peak resident memory for a hello-world run is ~3.3 MB including libc on
this device (the tools themselves touch only a few hundred KB). AST
nodes are ~270 bytes each with growable child lists. A full clean build
of all tools takes a few seconds. By comparison, a minimal Rust
installation is hundreds of megabytes before the first program
compiles — this toolchain is orders of magnitude lighter, while still
emitting native Mach-O and PE binaries.

## Compile speed

One-command native compiles (no downloads, no EVM):

```sh
sh setup.sh                       # build all tools (parallel make)
sh compile.sh prog.sld            # -> prog.out  (macOS Mach-O)
sh compile.sh --pe prog.sld       # -> prog.exe  (Windows PE)
./rvm prog.sld                    # run directly in the register VM
```

End-to-end latency on the development device (minimum of 30 runs,
process-startup dominated): compiling `hello_world.sld` to Mach-O or
PE takes about 20 ms, and running `hello_std.sld` through the register
VM takes about 24 ms. The toolchain itself is 509 KB of stripped
binaries built from source in seconds; by comparison the Rust package
on this platform installs 565 MB before the first compile. Incremental
rebuilds are no-ops when nothing changed.

## Optimizer

Both C VMs share an AST-level optimizer in the parser (`foldExpr`):
constant folding for literal arithmetic/comparison/bitwise expressions,
and algebraic identities that keep the non-literal operand (`x + 0`,
`x * 1`, `x & -1`, `0 + x`, and similar). The register backend adds
immediate operands (including commutative left-literal forms) and
strength reduction (`x * 8` and `x << 2` become single shift-immediate
instructions). Division by a literal zero is left unfolded so it still
traps at runtime with a diagnostic.

Measured interleaved on the development device (minimum wall time,
`fib(27)`): register VM about 2.5x faster than the stack VM. It remains
slower than optimized C (about 4x on this noisy device), which is
expected for an interpreter: C emits native register code with no
dispatch, while the VM still fetches and dispatches each instruction.
The optimizing paths that match native speed are the browser turbo JIT
and the `pevm` native backend on Windows.

## Comparison with C

Same algorithms, same results, interleaved minimum wall time over 15
runs on the development device (arm64 Linux, gcc -O2 for C):

| Benchmark | C | Register VM | Stack VM |
| --- | --- | --- | --- |
| fib(27) recursion | 8.4 ms | 22.4 ms (2.7x) | 40.8 ms (4.8x) |
| LCG loop, 2M iterations | 9.2 ms | 65.2 ms (7.1x) | 138.4 ms (15.1x) |
| Sieve x200 runs | 6.2 ms | 21.2 ms (3.4x) | 28.7 ms (4.6x) |

C wins on raw speed because it compiles to native register code with
no instruction dispatch; the VMs pay fetch/decode per instruction.
Where the Solidify toolchain wins is footprint and portability: the
whole toolchain is 509 KB of stripped binaries built from source with
nothing downloaded, a program compiles to Mach-O/PE in about 20 ms
end-to-end, and the same source runs unchanged on any OS through the
VMs. The browser turbo JIT (Solidify compiled to JavaScript for the
host JIT) narrows the gap further in that environment.

## Vim / Neovim support

A full editor plugin lives in `vim/`: `ftdetect` (`.sld` -> `sld`,
overriding Scheme), a complete `syntax` file (keywords, types,
intrinsics, calls, numbers/floats with correct hex-int vs float
distinction, strings, nested block comments, operators), an `ftplugin`
(# comments, 4-space indent), and a `compiler` plugin so `:make`
compiles the current file via `compile.sh` with `file:line:col`
diagnostics in the quickfix list. Add this repo's `vim/` directory to
your runtimepath (for example `set rtp+=~/turboqs/vim`) or use the
solidify-lang/solidify copy under `contrib/vim/`.

## Systems features (VM backends)

Both C VMs now parse and run the systems subset of Solidify: record
and class declarations with fields, `impl` blocks for static method
dispatch, enums with tagged payloads and exhaustive `match`, pointer
dereference/address-of (`&var`, `&arr[i]`, `&rec.field`), and static
globals with an initializer pass. `systems.sld` exercises all of these;
the stack and register VMs produce identical output. Local addresses in
the register VM are frame-and-register tagged pointers rather than
addresses into the slot array, since a `Value` does not fit in one
8-byte slot.

All four tools (`turboqs`, `turboqs_vm`, `rvm`, `pevm`) compile
warning-free with `gcc -std=c11 -O2 -Wall -Wextra -Werror` on Linux and
with MinGW-w64 GCC for Windows x86-64.
