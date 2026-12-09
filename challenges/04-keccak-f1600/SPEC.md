# Challenge 04: NIST FIPS 202 Keccak-f[1600] Permutation (`04-keccak-f1600`)

## Problem Statement

Implement the in-place 24-round **Keccak-f[1600]** cryptographic permutation specified in **NIST FIPS 202 (Section 3.3)** over a 5x5 array of 64-bit lanes (`1600` bits total), executing the five step mappings (`theta`, `rho`, `pi`, `chi`, `iota`) per round.

## Required C17 ABI

```c
#include <stdint.h>

void strassen_keccak_f1600(uint64_t state[25]);
```

## Contracts & Guarantees

1. **State Layout:** `state[x + 5 * y]` holds the 64-bit lane at coordinates `(x, y)` for `0 <= x, y < 5`.
2. **Bit-Exact Output:** Upon return, all 25 lanes MUST match the NIST FIPS 202 reference bit-for-bit across edge cases (all-zero, all-ones, 8-step chained permutation) and 1,000 deterministic seeded states.
3. **Constant-Time Requirement:** Implementations MUST NOT perform secret-dependent branches or secret-dependent memory indexing (verified via Valgrind Memcheck taint analysis under `--mode=ct`).
4. **No Heap Allocation:** Must execute purely in registers/stack without leaking memory.

## Compilation & Scoring

- **Flags:** `-std=c17 -O3 -Wall -Wextra -Werror -fno-fast-math`
- **Primary:** `weighted_cost` — Valgrind Callgrind cache-weighted cost (`--cache-sim=yes --I1=32768,8,64 --D1=32768,8,64 --LL=8388608,16,64`) across 1,000 back-to-back permutations (lower is better): `weighted_cost = Ir + 10 * (I1mr + D1mr + D1mw) + 100 * (ILmr + DLmr + DLmw)`.
- **Secondary:** `median_ns` — Median wall-clock time for 1,000 permutations across 50 timed batches after 10 warmups (lower is better).
- **Tertiary:** `peak_rss_kb` — Peak resident set size in KiB (lower is better).
