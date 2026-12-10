# Challenge 06: RFC 8439 ChaCha20 Block (`06-chacha20-block`)

**Priority:** P1 - High Impact
**Domain:** Symmetric Cryptography / SIMD ARX
**Language:** C17 (single translation unit: `solution.c`)

## ABI Contract

```c
void strassen_chacha20_block(
    const uint32_t key[8],
    uint32_t counter,
    const uint32_t nonce[3],
    uint8_t out[64]
);
```

Implements the 20-round ChaCha20 block function specified in RFC 8439 Section 2.3 and serializes the 16 resulting 32-bit words in little-endian order into `out[64]`.

## Scoring & Verification
- **Primary Metric:** Cache-Weighted Callgrind Cost (`weighted_cost`, lower is better) over a 2,000-block batch.
- **Correctness:** RFC 8439 Section 2.3.2 official test vector plus 1,000 deterministic seeded cases.
- **Constant-Time Gate:** Enforced via Valgrind Memcheck taint analysis (`--mode=ct`). Implementations MUST NOT execute secret-dependent branches or secret-dependent memory indexing.
