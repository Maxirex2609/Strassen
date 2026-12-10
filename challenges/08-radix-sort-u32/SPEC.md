# Challenge 08: 32-Bit Unsigned Radix Sort (`08-radix-sort-u32`)

**Priority:** P2 - Core Impact
**Domain:** Databases, Indexing & Cache-Aware Sorting
**Language:** C17 (single translation unit: `solution.c`)

## ABI Contract

```c
void strassen_radix_sort_u32(
    uint32_t * restrict data,
    size_t n,
    uint32_t * restrict scratch
);
```

Sorts `data[0..n-1]` in ascending unsigned order. `scratch` is a caller-provided non-overlapping buffer of length `n` (uninitialized on entry; may be clobbered). Must handle `n = 0` and `n = 1` safely without dereferencing `NULL`.

## Scoring & Verification
- **Primary Metric:** Cache-Weighted Callgrind Cost (`weighted_cost`, lower is better) on 65,536 uniform random `uint32_t` keys (256 KiB).
- **Correctness:** Exact match against reference sort across empty, singleton, min/max boundaries, all-equal, already-sorted, reverse-sorted, low-16-bit, high-8-bit, heavy duplicates, and 65,536 uniform random keys.
