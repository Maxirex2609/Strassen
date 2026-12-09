# Challenge 01: Dense FP32 Matrix Multiplication (`01-matmul-f32`)

## Problem Statement

Compute the dense single-precision floating-point matrix product `C = A * B` for `n x n` row-major matrices (`element(i, j)` at `i * n + j`).

## Required C17 ABI

```c
#include <stddef.h>

void strassen_matmul_f32(size_t n,
                         const float * restrict A,
                         const float * restrict B,
                         float * restrict C);
```

## Contracts & Guarantees

1. **Arbitrary `n >= 1`:** Must pass on `n in {1, 2, 7, 16, 31, 64, 128, 129, 256}` (both random FP32 and exact integer patterns).
2. **Overwrite Semantics:** `C` is pre-filled with non-zero sentinels before each call.
3. **Input Immutability:** `A` and `B` are checksummed before and after the call and must remain bit-exact.
4. **Alignment:** Base pointers `A`, `B`, `C` are 64-byte aligned.
5. **Memory Hygiene:** Any heap scratch memory allocated must be freed before return.

## Numerical Accuracy

Compared against IEEE-754 double-precision reference `R[i, j]`:
- Every `C[i, j]` must be finite (`isfinite`).
- `|C[i, j] - R[i, j]| <= 1e-4 + 1e-4 * |R[i, j]|`.

## Compilation & Scoring

- **Flags:** `-std=c17 -O3 -Wall -Wextra -Werror -fno-fast-math`
- **Primary:** `weighted_cost` — Valgrind Callgrind cache-weighted cost (`--cache-sim=yes --I1=32768,8,64 --D1=32768,8,64 --LL=8388608,16,64`) on a single `n = 256` call (lower is better): `weighted_cost = Ir + 10 * (I1mr + D1mr + D1mw) + 100 * (ILmr + DLmr + DLmw)`.
- **Secondary:** `median_ns` — Median latency across 25 runs after 5 warmups (lower is better).
- **Tertiary:** `peak_rss_kb` — Peak resident set size in KiB (lower is better).
