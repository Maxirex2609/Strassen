# Challenge 09: RFC 4648 Base64 Encode (`09-base64-encode`)

**Priority:** P2 - Core Impact
**Domain:** Serialization, APIs & SIMD Bit-Packing
**Language:** C17 (single translation unit: `solution.c`)

## ABI Contract

```c
size_t strassen_base64_encode(
    const uint8_t * restrict src,
    size_t len,
    char * restrict dst
);
```

Encodes `src[0..len-1]` using the standard RFC 4648 Base64 alphabet (`A-Z`, `a-z`, `0-9`, `+`, `/`, `=` padding) into `dst` (without writing a NUL terminator) and returns the exact number of bytes written (`((len + 2) / 3) * 4`). Must handle `len == 0` without dereferencing `src` or `dst`.

## Scoring & Verification
- **Primary Metric:** Cache-Weighted Callgrind Cost (`weighted_cost`, lower is better) encoding a 384 KiB payload into 512 KiB of Base64.
- **Correctness:** RFC 4648 Section 10 test vectors, exact-sized ASan length sweep (`0..96`), all 256 byte values, all-zero/all-0xFF, and full 384 KiB payload.
