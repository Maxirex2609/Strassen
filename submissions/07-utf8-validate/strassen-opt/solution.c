#include <stddef.h>
#include <stdint.h>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#endif

static int utf8_scalar(const uint8_t *data, size_t len) {
    size_t i = 0;
    while (i < len) {
        uint8_t b0 = data[i];
        if (b0 <= 0x7Fu) {
            i += 1;
        } else if (b0 >= 0xC2u && b0 <= 0xDFu) {
            if (i + 1 >= len || (data[i + 1] & 0xC0u) != 0x80u) return 0;
            i += 2;
        } else if (b0 == 0xE0u) {
            if (i + 2 >= len || data[i + 1] < 0xA0u || data[i + 1] > 0xBFu ||
                (data[i + 2] & 0xC0u) != 0x80u) return 0;
            i += 3;
        } else if ((b0 >= 0xE1u && b0 <= 0xECu) || b0 == 0xEEu || b0 == 0xEFu) {
            if (i + 2 >= len || (data[i + 1] & 0xC0u) != 0x80u ||
                (data[i + 2] & 0xC0u) != 0x80u) return 0;
            i += 3;
        } else if (b0 == 0xEDu) {
            if (i + 2 >= len || data[i + 1] < 0x80u || data[i + 1] > 0x9Fu ||
                (data[i + 2] & 0xC0u) != 0x80u) return 0;
            i += 3;
        } else if (b0 == 0xF0u) {
            if (i + 3 >= len || data[i + 1] < 0x90u || data[i + 1] > 0xBFu ||
                (data[i + 2] & 0xC0u) != 0x80u || (data[i + 3] & 0xC0u) != 0x80u) return 0;
            i += 4;
        } else if (b0 >= 0xF1u && b0 <= 0xF3u) {
            if (i + 3 >= len || (data[i + 1] & 0xC0u) != 0x80u ||
                (data[i + 2] & 0xC0u) != 0x80u || (data[i + 3] & 0xC0u) != 0x80u) return 0;
            i += 4;
        } else if (b0 == 0xF4u) {
            if (i + 3 >= len || data[i + 1] < 0x80u || data[i + 1] > 0x8Fu ||
                (data[i + 2] & 0xC0u) != 0x80u || (data[i + 3] & 0xC0u) != 0x80u) return 0;
            i += 4;
        } else {
            return 0;
        }
    }
    return 1;
}

#if defined(__x86_64__) || defined(_M_X64)
__attribute__((target("avx2")))
static inline void utf8_check_block_avx2(
    __m256i input,
    __m256i *prev_input,
    __m256i *prev_incomplete,
    __m256i *error
) {
    if (_mm256_movemask_epi8(input) == 0) {
        *error = _mm256_or_si256(*error, *prev_incomplete);
        *prev_input = input;
        *prev_incomplete = _mm256_setzero_si256();
        return;
    }

    const __m256i prev = *prev_input;
    const __m256i cross = _mm256_permute2x128_si256(prev, input, 0x21);
    const __m256i prev1 = _mm256_alignr_epi8(input, cross, 15);
    const __m256i prev2 = _mm256_alignr_epi8(input, cross, 14);
    const __m256i prev3 = _mm256_alignr_epi8(input, cross, 13);

    const __m256i mask_0f = _mm256_set1_epi8(0x0F);
    const __m256i byte_1_high = _mm256_setr_epi8(
        0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02,
        (char)0x80, (char)0x80, (char)0x80, (char)0x80, 0x21, 0x01, 0x15, 0x49,
        0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02,
        (char)0x80, (char)0x80, (char)0x80, (char)0x80, 0x21, 0x01, 0x15, 0x49
    );
    const __m256i byte_1_low = _mm256_setr_epi8(
        (char)0xE7, (char)0xA3, (char)0x83, (char)0x83,
        (char)0x8B, (char)0xCB, (char)0xCB, (char)0xCB,
        (char)0xCB, (char)0xCB, (char)0xCB, (char)0xCB,
        (char)0xCB, (char)0xDB, (char)0xCB, (char)0xCB,
        (char)0xE7, (char)0xA3, (char)0x83, (char)0x83,
        (char)0x8B, (char)0xCB, (char)0xCB, (char)0xCB,
        (char)0xCB, (char)0xCB, (char)0xCB, (char)0xCB,
        (char)0xCB, (char)0xDB, (char)0xCB, (char)0xCB
    );
    const __m256i byte_2_high = _mm256_setr_epi8(
        0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21,
        (char)0xE6, (char)0xAE, (char)0xBA, (char)0xBA, 0x21, 0x21, 0x21, 0x21,
        0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21,
        (char)0xE6, (char)0xAE, (char)0xBA, (char)0xBA, 0x21, 0x21, 0x21, 0x21
    );

    const __m256i hi1 = _mm256_and_si256(_mm256_srli_epi16(prev1, 4), mask_0f);
    const __m256i lo1 = _mm256_and_si256(prev1, mask_0f);
    const __m256i hi2 = _mm256_and_si256(_mm256_srli_epi16(input, 4), mask_0f);

    __m256i sc = _mm256_and_si256(
        _mm256_and_si256(
            _mm256_shuffle_epi8(byte_1_high, hi1),
            _mm256_shuffle_epi8(byte_1_low, lo1)
        ),
        _mm256_shuffle_epi8(byte_2_high, hi2)
    );

    const __m256i is_3rd = _mm256_subs_epu8(prev2, _mm256_set1_epi8((char)0xDF));
    const __m256i is_4th = _mm256_subs_epu8(prev3, _mm256_set1_epi8((char)0xEF));
    const __m256i must23 = _mm256_or_si256(is_3rd, is_4th);
    const __m256i must23_80 = _mm256_and_si256(
        _mm256_cmpgt_epi8(must23, _mm256_setzero_si256()),
        _mm256_set1_epi8((char)0x80)
    );
    sc = _mm256_xor_si256(sc, must23_80);
    *error = _mm256_or_si256(*error, sc);

    const __m256i max_val = _mm256_setr_epi8(
        (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF,
        (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF,
        (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF,
        (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF,
        (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF,
        (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF,
        (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF,
        (char)0xFF, (char)0xEF, (char)0xDF, (char)0xBF
    );
    *prev_input = input;
    *prev_incomplete = _mm256_subs_epu8(input, max_val);
}

__attribute__((target("avx2")))
static int utf8_avx2(const uint8_t *data, size_t len) {
    __m256i prev_input = _mm256_setzero_si256();
    __m256i prev_incomplete = _mm256_setzero_si256();
    __m256i error = _mm256_setzero_si256();

    size_t i = 0;
    for (; i + 64 <= len; i += 64) {
        __m256i v0 = _mm256_loadu_si256((const __m256i *)(data + i));
        __m256i v1 = _mm256_loadu_si256((const __m256i *)(data + i + 32));
        if (_mm256_movemask_epi8(_mm256_or_si256(v0, v1)) == 0) {
            error = _mm256_or_si256(error, prev_incomplete);
            prev_input = v1;
            prev_incomplete = _mm256_setzero_si256();
        } else {
            utf8_check_block_avx2(v0, &prev_input, &prev_incomplete, &error);
            utf8_check_block_avx2(v1, &prev_input, &prev_incomplete, &error);
        }
    }
    for (; i + 32 <= len; i += 32) {
        __m256i v = _mm256_loadu_si256((const __m256i *)(data + i));
        utf8_check_block_avx2(v, &prev_input, &prev_incomplete, &error);
    }

    size_t rem = len - i;
    if (rem > 0) {
        uint8_t tail[32] = {0};
        for (size_t k = 0; k < rem; ++k) tail[k] = data[i + k];
        __m256i vt = _mm256_loadu_si256((const __m256i *)tail);
        utf8_check_block_avx2(vt, &prev_input, &prev_incomplete, &error);
    }

    error = _mm256_or_si256(error, prev_incomplete);
    return _mm256_testz_si256(error, error) ? 1 : 0;
}
#endif

int strassen_utf8_validate(const uint8_t *data, size_t len) {
#if defined(__x86_64__) || defined(_M_X64)
    if (__builtin_cpu_supports("avx2")) {
        return utf8_avx2(data, len);
    }
#endif
    return utf8_scalar(data, len);
}
