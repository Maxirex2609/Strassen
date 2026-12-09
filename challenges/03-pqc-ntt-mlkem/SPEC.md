# Challenge 03: NIST FIPS 203 ML-KEM Forward NTT (`03-pqc-ntt-mlkem`)

## Problem Statement

Implement the in-place forward Number Theoretic Transform (NTT) specified in **NIST FIPS 203 (ML-KEM), Algorithm 9** over the ring $\mathbb{Z}_{3329}[X]/(X^{256} + 1)$ with $n = 256$, $q = 3329$, and primitive 256th root of unity $\zeta = 17 \pmod{3329}$.

## Required C17 ABI

```c
#include <stdint.h>

void strassen_mlkem_ntt(int16_t a[256]);
```

## Contracts & Guarantees

1. **Input Domain:** Input coefficients `a[0..255]` are signed 16-bit integers in `[0, 3328]` (standard canonical representation).
2. **Bit-Exact Output:** Upon return, every `a[i]` MUST be the exact canonical representative in `[0, 3328]` matching FIPS 203 Algorithm 9 (`a[i] == ref[i]` for all `0 <= i < 256`).
3. **Internal Arithmetic Freedom:** Competitors may use Montgomery reduction, Barrett reduction, lazy reduction, loop unrolling, or SIMD intrinsics (`<immintrin.h>` / `<arm_neon.h>`) internally, provided final outputs are reduced into `[0, 3328]`.
4. **No Heap Allocation:** Must execute purely in registers/stack without leaking memory.
5. **Constant-Time Requirement:** Implementations MUST NOT perform secret-dependent branches or secret-dependent memory indexing (enforced via Valgrind Memcheck taint analysis under `--mode=ct`).

## Compilation & Scoring

- **Flags:** `-std=c17 -O3 -Wall -Wextra -Werror -fno-fast-math`
- **Primary:** `weighted_cost` — Valgrind Callgrind cache-weighted cost (`--cache-sim=yes --I1=32768,8,64 --D1=32768,8,64 --LL=8388608,16,64`) across 1,000 back-to-back NTT calls (lower is better): `weighted_cost = Ir + 10 * (I1mr + D1mr + D1mw) + 100 * (ILmr + DLmr + DLmw)`.
- **Secondary:** `median_ns` — Median wall-clock time for 1,000 NTT calls across 50 timed batches (lower is better).
- **Tertiary:** `peak_rss_kb` — Peak resident set size in KiB (lower is better).
