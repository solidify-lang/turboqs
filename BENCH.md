# Benchmarks

Measured on Android arm64 (Termux, clang 21, `-O2`), best of several runs.
Reproduce with `make bench`, or per-program:

```sh
cc -O2 -o membench membench.c
./membench ./turboqs_vm bench.sld     # fib(27), stack VM
./membench ./rvm bench32.sld          # fib(32), register VM
```

## Throughput (ms, lower is better)

| program        | stack VM before | stack VM after | register VM before | register VM after |
|----------------|----------------:|---------------:|-------------------:|------------------:|
| fib(27)        |             263 |            225 |                111 |               111 |
| fib(32)        |            2628 |           2158 |                920 |               927 |
| sieve          |             176 |            142 |                102 |                96 |
| sorttest       |              32 |             26 |                 30 |                27 |
| systems        |              31 |             26 |                 32 |                28 |

"before" = commit `3f1e565` (type checker, pre-optimization).

## Peak RSS (KB, lower is better)

| program     | before | after |
|-------------|-------:|------:|
| hello_world |  ~3400 | ~3300 |
| systems     |   6108 |  3856 |
| sorttest    |   5804 |  3884 |
| sieve       |  11024 |  7040 |

## What changed

- **Static local slots** (stack VM): every `OP_LOAD`/`OP_STORE`/`OP_ADDR`
  now indexes a frame slot assigned at compile time. The old runtime did a
  linear scan of the local table per variable access (O(n) per access,
  O(n²) per function); it is O(1) now. fib −14…18%, statement-heavy code
  up to 3.8× faster.
- **Compact AST nodes**: `Node` dropped its fixed 512-pointer child array
  (4.4 KB/node) for a growable pointer (≈270 B/node, 16× smaller). This is
  the RSS win above, and it removed the 512-statements-per-block limit.
- **Register reuse** (register VM): a free list with per-statement sweeping
  replaces monotonic register allocation. Functions of 5000+ statements now
  compile (previously died at ~254 with "register pressure"); live-bound
  registers, loop/match control registers, and address-of operands are
  protected from reuse.
- **Dynamic checker scopes**: the type checker's 1 MB static scope table is
  now heap-allocated on demand (32 entries, doubling).
- **Dead stores removed**: per-call argument pre-zeroing in `OP_CALL` and a
  stray argument push in `runfunc` are gone.

## Floor

- Cold start (hello world): ~30 ms, ~3.3 MB peak RSS (process + libc +
  std expansion), identical for both engines.
- Binaries: `turboqs` 16 KB, `turboqs_vm` 85 KB, `pevm` 99 KB, `rvm` 130 KB
  (stripped, `-O2`, no external dependencies beyond libc; `rvm` adds
  pthreads for its task pool).

## Known limits

- Register VM: at most 255 *live* registers per function (operands are
  8-bit encoded). A function with more than ~255 simultaneously live
  variables needs spilling, which is not implemented; the stack VM supports
  up to 512 locals per frame.
- Register VM thread pool parallelizes calls whose first argument is ≥
  `RVM_PAR_MIN` (default tuned for recursion workloads); `RVM_THREADS=1`
  disables it.

## Superinstructions (stack VM)

A post-codegen peephole pass in `turboqs_vm` fuses opcode sequences:
compare-and-branch with constant or local operands (`LOAD, PUSH/LOAD,
CMP, JZ` -> one op), loop-iterator steps (`LOAD, ITNEXT, JZ`),
compound assigns (`LOAD, LOAD/PUSH, BIN, STORE` -> one op), and
constant stores. The pass is semantics-preserving by construction and
was verified on the full corpus: 111/111 tour/example programs
byte-identical on stdout and exit code, suite 19/19, typecheck 10/10.

5M-iteration accumulator loops (Android arm64, best of 3):

| benchmark  | before  | after   | speedup | register VM |
|------------|--------:|--------:|--------:|------------:|
| while sum  |  4.76 s |  1.93 s |   2.47x |       2.80 s |
| for sum    |  3.43 s |  1.79 s |   1.92x |       2.41 s |

The superinstruction stack VM now leads the register VM on loop-centric
code. Recursion-heavy workloads gain less (CALL/RET dominate): fib(32)
~15% (367 -> 312 ms), fib(27) ~5% (45.1 -> 43.1 ms), sieve unchanged.
