#include <stddef.h>
#include <stdint.h>

static inline uint32_t rotl32(uint32_t x, unsigned int r) {
    return (x << r) | (x >> (32u - r));
}

static inline void quarter_round(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    *a += *b; *d ^= *a; *d = rotl32(*d, 16u);
    *c += *d; *b ^= *c; *b = rotl32(*b, 12u);
    *a += *b; *d ^= *a; *d = rotl32(*d, 8u);
    *c += *d; *b ^= *c; *b = rotl32(*b, 7u);
}

void strassen_chacha20_block(
    const uint32_t key[8],
    uint32_t counter,
    const uint32_t nonce[3],
    uint8_t out[64]
) {
    uint32_t init[16];
    init[0]  = 0x61707865u;
    init[1]  = 0x3320646eu;
    init[2]  = 0x79622d32u;
    init[3]  = 0x6b206574u;
    for (size_t i = 0; i < 8; ++i) init[4 + i] = key[i];
    init[12] = counter;
    init[13] = nonce[0];
    init[14] = nonce[1];
    init[15] = nonce[2];

    uint32_t s[16];
    for (size_t i = 0; i < 16; ++i) s[i] = init[i];

    for (size_t r = 0; r < 10; ++r) {
        quarter_round(&s[0], &s[4], &s[8],  &s[12]);
        quarter_round(&s[1], &s[5], &s[9],  &s[13]);
        quarter_round(&s[2], &s[6], &s[10], &s[14]);
        quarter_round(&s[3], &s[7], &s[11], &s[15]);
        quarter_round(&s[0], &s[5], &s[10], &s[15]);
        quarter_round(&s[1], &s[6], &s[11], &s[12]);
        quarter_round(&s[2], &s[7], &s[8],  &s[13]);
        quarter_round(&s[3], &s[4], &s[9],  &s[14]);
    }

    for (size_t i = 0; i < 16; ++i) {
        uint32_t w = s[i] + init[i];
        out[4 * i + 0] = (uint8_t)(w & 0xffu);
        out[4 * i + 1] = (uint8_t)((w >> 8) & 0xffu);
        out[4 * i + 2] = (uint8_t)((w >> 16) & 0xffu);
        out[4 * i + 3] = (uint8_t)((w >> 24) & 0xffu);
    }
}
