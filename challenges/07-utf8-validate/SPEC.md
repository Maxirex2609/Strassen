# Challenge 07: RFC 3629 UTF-8 Validation (`07-utf8-validate`)

**Priority:** P1 - High Impact
**Domain:** Parsing, Text Processing & SIMD
**Language:** C17 (single translation unit: `solution.c`)

## ABI Contract

```c
int strassen_utf8_validate(const uint8_t *data, size_t len);
```

Returns `1` if `data[0..len-1]` is strictly valid RFC 3629 UTF-8 (rejecting overlong encodings, UTF-16 surrogates `U+D800..U+DFFF`, code points above `U+10FFFF`, lone/extra continuations, and truncated sequences), and `0` otherwise.

## Scoring & Verification
- **Primary Metric:** Cache-Weighted Callgrind Cost (`weighted_cost`, lower is better) over a 512 KiB mixed ASCII + multi-byte UTF-8 corpus.
- **Correctness:** RFC 3629 boundary vectors tested both standalone and across 32-byte SIMD boundaries, randomized valid/corrupted buffers, and full corpus checks.
