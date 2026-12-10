# Challenge 10: Castagnoli CRC-32C (`10-crc32c`)

**Priority:** P2 - Core Impact
**Domain:** Storage, Networking & Hardware Checksums
**Language:** C17 (single translation unit: `solution.c`)

## ABI Contract

```c
uint32_t strassen_crc32c(uint32_t init_crc, const uint8_t *data, size_t len);
```

Computes the Castagnoli CRC-32C checksum (reflected polynomial `0x82F63B78`) with standard pre- and post-inversion (`~init_crc` on entry, `~crc` on return) so streaming calls chain cleanly (`crc = strassen_crc32c(crc, chunk, chunk_len)`). Must handle `len == 0` without dereferencing `data`.

## Scoring & Verification
- **Primary Metric:** Cache-Weighted Callgrind Cost (`weighted_cost`, lower is better) over a 512 KiB payload.
- **Correctness:** RFC 3720 Section B.4 official test vectors (`123456789` -> `0xE3069283`), unaligned exact-sized ASan length sweep (`1..128`), multi-chunk streaming equivalence, and full 512 KiB verification.
