#include <stddef.h>
#include <stdint.h>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#endif

static const char B64_TABLE[64] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static size_t base64_tail(const uint8_t * restrict src, size_t len, size_t i, char * restrict dst, size_t o) {
    while (i + 3 <= len) {
        uint32_t v = ((uint32_t)src[i] << 16) |
                     ((uint32_t)src[i + 1] << 8) |
                     (uint32_t)src[i + 2];
        dst[o + 0] = B64_TABLE[(v >> 18) & 0x3Fu];
        dst[o + 1] = B64_TABLE[(v >> 12) & 0x3Fu];
        dst[o + 2] = B64_TABLE[(v >> 6) & 0x3Fu];
        dst[o + 3] = B64_TABLE[v & 0x3Fu];
        i += 3;
        o += 4;
    }

    size_t rem = len - i;
    if (rem == 1) {
        uint32_t v = (uint32_t)src[i] << 16;
        dst[o + 0] = B64_TABLE[(v >> 18) & 0x3Fu];
        dst[o + 1] = B64_TABLE[(v >> 12) & 0x3Fu];
        dst[o + 2] = '=';
        dst[o + 3] = '=';
        o += 4;
    } else if (rem == 2) {
        uint32_t v = ((uint32_t)src[i] << 16) | ((uint32_t)src[i + 1] << 8);
        dst[o + 0] = B64_TABLE[(v >> 18) & 0x3Fu];
        dst[o + 1] = B64_TABLE[(v >> 12) & 0x3Fu];
        dst[o + 2] = B64_TABLE[(v >> 6) & 0x3Fu];
        dst[o + 3] = '=';
        o += 4;
    }
    return o;
}

#if defined(__x86_64__) || defined(_M_X64)
__attribute__((target("avx2")))
static size_t base64_avx2(const uint8_t * restrict src, size_t len, char * restrict dst) {
    const __m256i shuf = _mm256_setr_epi8(
        1, 0, 2, 1, 4, 3, 5, 4, 7, 6, 8, 7, 10, 9, 11, 10,
        1, 0, 2, 1, 4, 3, 5, 4, 7, 6, 8, 7, 10, 9, 11, 10
    );
    const __m256i mask_t0 = _mm256_set1_epi32(0x0FC0FC00);
    const __m256i mul_t0  = _mm256_set1_epi32(0x04000040);
    const __m256i mask_t2 = _mm256_set1_epi32(0x003F03F0);
    const __m256i mul_t2  = _mm256_set1_epi32(0x01000010);
    const __m256i c51     = _mm256_set1_epi8(51);
    const __m256i c26     = _mm256_set1_epi8(26);
    const __m256i c13     = _mm256_set1_epi8(13);
    const __m256i lut     = _mm256_setr_epi8(
        71, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -19, -16, 65, 0, 0,
        71, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -19, -16, 65, 0, 0
    );

    size_t i = 0;
    size_t o = 0;

    while (i + 28 <= len) {
        __m128i lo = _mm_loadu_si128((const __m128i *)(src + i));
        __m128i hi = _mm_loadu_si128((const __m128i *)(src + i + 12));
        __m256i in = _mm256_inserti128_si256(_mm256_castsi128_si256(lo), hi, 1);
        __m256i w = _mm256_shuffle_epi8(in, shuf);

        __m256i t0 = _mm256_and_si256(w, mask_t0);
        __m256i t1 = _mm256_mulhi_epu16(t0, mul_t0);
        __m256i t2 = _mm256_and_si256(w, mask_t2);
        __m256i t3 = _mm256_mullo_epi16(t2, mul_t2);
        __m256i idx = _mm256_or_si256(t1, t3);

        __m256i res = _mm256_subs_epu8(idx, c51);
        __m256i less = _mm256_cmpgt_epi8(c26, idx);
        __m256i lut_idx = _mm256_or_si256(res, _mm256_and_si256(less, c13));
        __m256i out = _mm256_add_epi8(idx, _mm256_shuffle_epi8(lut, lut_idx));

        _mm256_storeu_si256((__m256i *)(dst + o), out);
        i += 24;
        o += 32;
    }

    return base64_tail(src, len, i, dst, o);
}
#endif

size_t strassen_base64_encode(
    const uint8_t * restrict src,
    size_t len,
    char * restrict dst
) {
    if (len == 0) return 0;
#if defined(__x86_64__) || defined(_M_X64)
    if (__builtin_cpu_supports("avx2")) {
        return base64_avx2(src, len, dst);
    }
#endif
    return base64_tail(src, len, 0, dst, 0);
}
