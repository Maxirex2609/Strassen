#include <stddef.h>
#include <stdint.h>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#endif

static inline uint32_t rotl32_s(uint32_t x, unsigned int r) {
    return (x << r) | (x >> (32u - r));
}

static inline void qr_s(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    *a += *b; *d ^= *a; *d = rotl32_s(*d, 16u);
    *c += *d; *b ^= *c; *b = rotl32_s(*b, 12u);
    *a += *b; *d ^= *a; *d = rotl32_s(*d, 8u);
    *c += *d; *b ^= *c; *b = rotl32_s(*b, 7u);
}

static void chacha20_scalar(
    const uint32_t key[8],
    uint32_t counter,
    const uint32_t nonce[3],
    uint8_t out[64]
) {
    uint32_t init[16] = {
        0x61707865u, 0x3320646eu, 0x79622d32u, 0x6b206574u,
        key[0], key[1], key[2], key[3], key[4], key[5], key[6], key[7],
        counter, nonce[0], nonce[1], nonce[2]
    };
    uint32_t s[16];
    for (size_t i = 0; i < 16; ++i) s[i] = init[i];
    for (int r = 0; r < 10; ++r) {
        qr_s(&s[0], &s[4], &s[8],  &s[12]);
        qr_s(&s[1], &s[5], &s[9],  &s[13]);
        qr_s(&s[2], &s[6], &s[10], &s[14]);
        qr_s(&s[3], &s[7], &s[11], &s[15]);
        qr_s(&s[0], &s[5], &s[10], &s[15]);
        qr_s(&s[1], &s[6], &s[11], &s[12]);
        qr_s(&s[2], &s[7], &s[8],  &s[13]);
        qr_s(&s[3], &s[4], &s[9],  &s[14]);
    }
    for (size_t i = 0; i < 16; ++i) {
        uint32_t w = s[i] + init[i];
        out[4 * i + 0] = (uint8_t)(w & 0xffu);
        out[4 * i + 1] = (uint8_t)((w >> 8) & 0xffu);
        out[4 * i + 2] = (uint8_t)((w >> 16) & 0xffu);
        out[4 * i + 3] = (uint8_t)((w >> 24) & 0xffu);
    }
}

#if defined(__x86_64__) || defined(_M_X64)
#define CHACHA_SSE_ROUND(r0, r1, r2, r3, rot16, rot8)                           \
    do {                                                                        \
        (r0) = _mm_add_epi32((r0), (r1));                                       \
        (r3) = _mm_shuffle_epi8(_mm_xor_si128((r3), (r0)), (rot16));            \
        (r2) = _mm_add_epi32((r2), (r3));                                       \
        (r1) = _mm_xor_si128((r1), (r2));                                       \
        (r1) = _mm_or_si128(_mm_slli_epi32((r1), 12), _mm_srli_epi32((r1), 20));\
        (r0) = _mm_add_epi32((r0), (r1));                                       \
        (r3) = _mm_shuffle_epi8(_mm_xor_si128((r3), (r0)), (rot8));             \
        (r2) = _mm_add_epi32((r2), (r3));                                       \
        (r1) = _mm_xor_si128((r1), (r2));                                       \
        (r1) = _mm_or_si128(_mm_slli_epi32((r1), 7), _mm_srli_epi32((r1), 25)); \
    } while (0)

__attribute__((target("sse2,ssse3")))
static void chacha20_ssse3(
    const uint32_t key[8],
    uint32_t counter,
    const uint32_t nonce[3],
    uint8_t out[64]
) {
    const __m128i rot16 = _mm_setr_epi8(2, 3, 0, 1, 6, 7, 4, 5, 10, 11, 8, 9, 14, 15, 12, 13);
    const __m128i rot8  = _mm_setr_epi8(3, 0, 1, 2, 7, 4, 5, 6, 11, 8, 9, 10, 15, 12, 13, 14);

    const __m128i i0 = _mm_setr_epi32(0x61707865, 0x3320646e, 0x79622d32, 0x6b206574);
    const __m128i i1 = _mm_loadu_si128((const __m128i *)(key + 0));
    const __m128i i2 = _mm_loadu_si128((const __m128i *)(key + 4));
    const __m128i i3 = _mm_setr_epi32(
        (int)counter, (int)nonce[0], (int)nonce[1], (int)nonce[2]
    );

    __m128i r0 = i0, r1 = i1, r2 = i2, r3 = i3;

    for (int r = 0; r < 10; ++r) {
        CHACHA_SSE_ROUND(r0, r1, r2, r3, rot16, rot8);
        r1 = _mm_shuffle_epi32(r1, 0x39);
        r2 = _mm_shuffle_epi32(r2, 0x4E);
        r3 = _mm_shuffle_epi32(r3, 0x93);

        CHACHA_SSE_ROUND(r0, r1, r2, r3, rot16, rot8);
        r1 = _mm_shuffle_epi32(r1, 0x93);
        r2 = _mm_shuffle_epi32(r2, 0x4E);
        r3 = _mm_shuffle_epi32(r3, 0x39);
    }

    _mm_storeu_si128((__m128i *)(out + 0),  _mm_add_epi32(r0, i0));
    _mm_storeu_si128((__m128i *)(out + 16), _mm_add_epi32(r1, i1));
    _mm_storeu_si128((__m128i *)(out + 32), _mm_add_epi32(r2, i2));
    _mm_storeu_si128((__m128i *)(out + 48), _mm_add_epi32(r3, i3));
}
#endif

void strassen_chacha20_block(
    const uint32_t key[8],
    uint32_t counter,
    const uint32_t nonce[3],
    uint8_t out[64]
) {
#if defined(__x86_64__) || defined(_M_X64)
    if (__builtin_cpu_supports("ssse3")) {
        chacha20_ssse3(key, counter, nonce, out);
        return;
    }
#endif
    chacha20_scalar(key, counter, nonce, out);
}
