#include <stddef.h>
#include <stdint.h>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#endif

static const uint64_t KECCAK_RC[24] = {
    0x0000000000000001ULL, 0x0000000000008082ULL,
    0x800000000000808aULL, 0x8000000080008000ULL,
    0x000000000000808bULL, 0x0000000080000001ULL,
    0x8000000080008081ULL, 0x8000000000008009ULL,
    0x000000000000008aULL, 0x0000000000000088ULL,
    0x0000000080008009ULL, 0x000000008000000aULL,
    0x000000008000808bULL, 0x800000000000008bULL,
    0x8000000000008089ULL, 0x8000000000008003ULL,
    0x8000000000008002ULL, 0x8000000000000080ULL,
    0x000000000000800aULL, 0x800000008000000aULL,
    0x8000000080008081ULL, 0x8000000000008080ULL,
    0x0000000080000001ULL, 0x8000000080008008ULL,
};

static inline uint64_t rotl64_scalar(uint64_t x, unsigned int r) {
    unsigned int s = r & 63u;
    return (x << s) | (x >> ((64u - s) & 63u));
}

static void keccak_f1600_scalar(uint64_t state[25]) {
    static const unsigned int rot[25] = {
         0,  1, 62, 28, 27,
        36, 44,  6, 55, 20,
         3, 10, 43, 25, 39,
        41, 45, 15, 21,  8,
        18,  2, 61, 56, 14,
    };
    uint64_t B[25], C[5], D[5];
    for (size_t round = 0; round < 24; ++round) {
        for (size_t x = 0; x < 5; ++x)
            C[x] = state[x] ^ state[x + 5] ^ state[x + 10] ^ state[x + 15] ^ state[x + 20];
        for (size_t x = 0; x < 5; ++x)
            D[x] = C[(x + 4) % 5] ^ rotl64_scalar(C[(x + 1) % 5], 1u);
        for (size_t y = 0; y < 5; ++y)
            for (size_t x = 0; x < 5; ++x)
                state[x + 5 * y] ^= D[x];
        for (size_t y = 0; y < 5; ++y)
            for (size_t x = 0; x < 5; ++x) {
                size_t src = x + 5 * y;
                B[y + 5 * ((2 * x + 3 * y) % 5)] = rotl64_scalar(state[src], rot[src]);
            }
        for (size_t y = 0; y < 5; ++y)
            for (size_t x = 0; x < 5; ++x) {
                size_t idx = x + 5 * y;
                state[idx] = B[idx] ^ ((~B[((x + 1) % 5) + 5 * y]) & B[((x + 2) % 5) + 5 * y]);
            }
        state[0] ^= KECCAK_RC[round];
    }
}

#if defined(__x86_64__) || defined(_M_X64)

static const uint64_t RL_TBL[6][4] __attribute__((aligned(32))) = {
    { 0,  1, 62, 28},
    {36, 44,  6, 55},
    { 3, 10, 43, 25},
    {41, 45, 15, 21},
    {18,  2, 61, 56},
    {27, 20, 39,  8},
};

static const uint64_t RR_TBL[6][4] __attribute__((aligned(32))) = {
    {64, 63,  2, 36},
    {28, 20, 58,  9},
    {61, 54, 21, 39},
    {23, 19, 49, 43},
    {46, 62,  3,  8},
    {37, 44, 25, 56},
};

#define AVX2_ROTL_IDX(v, idx)                                                                \
    _mm256_or_si256(                                                                         \
        _mm256_sllv_epi64((v), _mm256_load_si256((const __m256i *)RL_TBL[(idx)])),           \
        _mm256_srlv_epi64((v), _mm256_load_si256((const __m256i *)RR_TBL[(idx)]))            \
    )

__attribute__((target("avx2,bmi,bmi2")))
static void keccak_f1600_avx2(uint64_t state[25]) {
    __m256i r0 = _mm256_loadu_si256((const __m256i *)(state + 0));
    __m256i r1 = _mm256_loadu_si256((const __m256i *)(state + 5));
    __m256i r2 = _mm256_loadu_si256((const __m256i *)(state + 10));
    __m256i r3 = _mm256_loadu_si256((const __m256i *)(state + 15));
    __m256i r4 = _mm256_loadu_si256((const __m256i *)(state + 20));
    __m256i u03 = _mm256_setr_epi64x(
        (long long)state[4], (long long)state[9],
        (long long)state[14], (long long)state[19]
    );
    uint64_t u4 = state[24];

    for (size_t round = 0; round < 24; ++round) {
        /* Theta */
        __m256i c03 = _mm256_xor_si256(
            _mm256_xor_si256(_mm256_xor_si256(r0, r1), _mm256_xor_si256(r2, r3)),
            r4
        );
        __m256i ut = _mm256_xor_si256(u03, _mm256_permute2x128_si256(u03, u03, 0x01));
        __m128i ut128 = _mm256_castsi256_si128(ut);
        uint64_t c4 = (uint64_t)_mm_cvtsi128_si64(
            _mm_xor_si128(ut128, _mm_unpackhi_epi64(ut128, ut128))
        ) ^ u4;
        __m256i c4v = _mm256_set1_epi64x((long long)c4);

        __m256i c_rotR1 = _mm256_permute4x64_epi64(c03, 0x93);
        __m256i c_m1 = _mm256_blend_epi32(c_rotR1, c4v, 0x03);
        __m256i c_p1 = _mm256_blend_epi32(_mm256_permute4x64_epi64(c03, 0x39), c4v, 0xC0);
        __m256i d03 = _mm256_xor_si256(
            c_m1,
            _mm256_or_si256(_mm256_slli_epi64(c_p1, 1), _mm256_srli_epi64(c_p1, 63))
        );

        uint64_t c3 = (uint64_t)_mm_cvtsi128_si64(_mm256_castsi256_si128(c_rotR1));
        uint64_t c0 = (uint64_t)_mm_cvtsi128_si64(_mm256_castsi256_si128(c03));
        uint64_t d4 = c3 ^ ((c0 << 1) | (c0 >> 63));
        __m256i d4v = _mm256_set1_epi64x((long long)d4);

        r0 = _mm256_xor_si256(r0, d03);
        r1 = _mm256_xor_si256(r1, d03);
        r2 = _mm256_xor_si256(r2, d03);
        r3 = _mm256_xor_si256(r3, d03);
        r4 = _mm256_xor_si256(r4, d03);
        u03 = _mm256_xor_si256(u03, d4v);
        u4 ^= d4;

        /* Rho */
        r0 = AVX2_ROTL_IDX(r0, 0);
        r1 = AVX2_ROTL_IDX(r1, 1);
        r2 = AVX2_ROTL_IDX(r2, 2);
        r3 = AVX2_ROTL_IDX(r3, 3);
        r4 = AVX2_ROTL_IDX(r4, 4);
        u03 = AVX2_ROTL_IDX(u03, 5);
        u4 = (u4 << 14) | (u4 >> 50);

        /* Pi (build columns c0..c3, bu03 for rows 0..3 and row b4 + bu4 for row 4) */
        __m256i r4_p = _mm256_permute4x64_epi64(r4, 0xC9);
        uint64_t bu4 = (uint64_t)_mm_cvtsi128_si64(_mm256_castsi256_si128(r4_p));
        __m256i bu03 = _mm256_blend_epi32(r4_p, _mm256_set1_epi64x((long long)u4), 0x03);

        __m256i p0 = _mm256_permute4x64_epi64(r0, 0x9C);
        __m256i p1 = _mm256_permute4x64_epi64(r1, 0x2D);
        __m256i c2_col = _mm256_permute4x64_epi64(r2, 0x72);
        __m256i p3 = _mm256_permute4x64_epi64(r3, 0x87);

        __m256i u_30 = _mm256_permute4x64_epi64(u03, 0x34);
        __m256i c0_col = _mm256_blend_epi32(p0, u_30, 0xC0);
        __m256i c1_col = _mm256_blend_epi32(p1, u03, 0x0C);
        __m256i c3_col = _mm256_blend_epi32(p3, u_30, 0x30);

        __m256i b4_01 = _mm256_blend_epi32(_mm256_permute4x64_epi64(p0, 0x03), p1, 0x0C);
        __m256i b4_23 = _mm256_blend_epi32(u03, _mm256_permute4x64_epi64(p3, 0x80), 0xC0);
        __m256i b4 = _mm256_blend_epi32(b4_01, b4_23, 0xF0);

        /* Column-wise Chi for rows 0..3 (10 instructions total) + Iota on lane (0,0) */
        __m256i a0_col = _mm256_xor_si256(c0_col, _mm256_andnot_si256(c1_col, c2_col));
        __m256i a1_col = _mm256_xor_si256(c1_col, _mm256_andnot_si256(c2_col, c3_col));
        __m256i a2_col = _mm256_xor_si256(c2_col, _mm256_andnot_si256(c3_col, bu03));
        __m256i a3_col = _mm256_xor_si256(c3_col, _mm256_andnot_si256(bu03, c0_col));
        u03 = _mm256_xor_si256(bu03, _mm256_andnot_si256(c0_col, c1_col));

        a0_col = _mm256_xor_si256(a0_col, _mm256_set_epi64x(0, 0, 0, (long long)KECCAK_RC[round]));

        /* 4x4 transpose back to rows r0..r3 */
        __m256i t0 = _mm256_unpacklo_epi64(a0_col, a1_col);
        __m256i t1 = _mm256_unpackhi_epi64(a0_col, a1_col);
        __m256i t2 = _mm256_unpacklo_epi64(a2_col, a3_col);
        __m256i t3 = _mm256_unpackhi_epi64(a2_col, a3_col);

        r0 = _mm256_permute2x128_si256(t0, t2, 0x20);
        r1 = _mm256_permute2x128_si256(t1, t3, 0x20);
        r2 = _mm256_permute2x128_si256(t0, t2, 0x31);
        r3 = _mm256_permute2x128_si256(t1, t3, 0x31);

        /* Chi for row 4 (b4 + bu4) */
        __m256i b4_r1 = _mm256_permute4x64_epi64(b4, 0x39);
        __m256i b4_t1 = _mm256_blend_epi32(b4_r1, _mm256_set1_epi64x((long long)bu4), 0xC0);
        __m256i b4_t2 = _mm256_blend_epi32(_mm256_permute4x64_epi64(b4_t1, 0x39), b4_r1, 0xC0);
        r4 = _mm256_xor_si256(b4, _mm256_andnot_si256(b4_t1, b4_t2));

        uint64_t b4_0 = (uint64_t)_mm_cvtsi128_si64(_mm256_castsi256_si128(b4));
        uint64_t b4_1 = (uint64_t)_mm_cvtsi128_si64(_mm256_castsi256_si128(b4_r1));
        u4 = bu4 ^ ((~b4_0) & b4_1);
    }

    _mm256_storeu_si256((__m256i *)(state + 0), r0);
    _mm256_storeu_si256((__m256i *)(state + 5), r1);
    _mm256_storeu_si256((__m256i *)(state + 10), r2);
    _mm256_storeu_si256((__m256i *)(state + 15), r3);
    _mm256_storeu_si256((__m256i *)(state + 20), r4);

    uint64_t u_out[4];
    _mm256_storeu_si256((__m256i *)u_out, u03);
    state[4]  = u_out[0];
    state[9]  = u_out[1];
    state[14] = u_out[2];
    state[19] = u_out[3];
    state[24] = u4;
}
#endif

void strassen_keccak_f1600(uint64_t state[25]) {
#if defined(__x86_64__) || defined(_M_X64)
    if (__builtin_cpu_supports("avx2") && __builtin_cpu_supports("bmi")) {
        keccak_f1600_avx2(state);
        return;
    }
#endif
    keccak_f1600_scalar(state);
}
