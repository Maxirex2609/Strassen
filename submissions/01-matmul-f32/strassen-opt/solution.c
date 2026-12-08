#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>

__attribute__((target("avx2,fma")))
static void matmul_avx2_fma(size_t n,
                            const float * restrict A,
                            const float * restrict B,
                            float * restrict C) {
    memset(C, 0, n * n * sizeof(float));

    const size_t BI = 64;
    const size_t BK = 64;
    const size_t BJ = 64;

    for (size_t ii = 0; ii < n; ii += BI) {
        size_t i_end = (ii + BI < n) ? (ii + BI) : n;
        for (size_t kk = 0; kk < n; kk += BK) {
            size_t k_end = (kk + BK < n) ? (kk + BK) : n;
            for (size_t jj = 0; jj < n; jj += BJ) {
                size_t j_end = (jj + BJ < n) ? (jj + BJ) : n;

                size_t i = ii;
                for (; i + 4 <= i_end; i += 4) {
                    const float *a0 = A + (i + 0) * n;
                    const float *a1 = A + (i + 1) * n;
                    const float *a2 = A + (i + 2) * n;
                    const float *a3 = A + (i + 3) * n;
                    float *c0 = C + (i + 0) * n;
                    float *c1 = C + (i + 1) * n;
                    float *c2 = C + (i + 2) * n;
                    float *c3 = C + (i + 3) * n;

                    size_t j = jj;
                    for (; j + 16 <= j_end; j += 16) {
                        __m256 r00 = _mm256_loadu_ps(c0 + j);
                        __m256 r01 = _mm256_loadu_ps(c0 + j + 8);
                        __m256 r10 = _mm256_loadu_ps(c1 + j);
                        __m256 r11 = _mm256_loadu_ps(c1 + j + 8);
                        __m256 r20 = _mm256_loadu_ps(c2 + j);
                        __m256 r21 = _mm256_loadu_ps(c2 + j + 8);
                        __m256 r30 = _mm256_loadu_ps(c3 + j);
                        __m256 r31 = _mm256_loadu_ps(c3 + j + 8);

                        for (size_t k = kk; k < k_end; ++k) {
                            const float *bk = B + k * n + j;
                            __m256 b0 = _mm256_loadu_ps(bk);
                            __m256 b1 = _mm256_loadu_ps(bk + 8);

                            __m256 av0 = _mm256_broadcast_ss(a0 + k);
                            r00 = _mm256_fmadd_ps(av0, b0, r00);
                            r01 = _mm256_fmadd_ps(av0, b1, r01);

                            __m256 av1 = _mm256_broadcast_ss(a1 + k);
                            r10 = _mm256_fmadd_ps(av1, b0, r10);
                            r11 = _mm256_fmadd_ps(av1, b1, r11);

                            __m256 av2 = _mm256_broadcast_ss(a2 + k);
                            r20 = _mm256_fmadd_ps(av2, b0, r20);
                            r21 = _mm256_fmadd_ps(av2, b1, r21);

                            __m256 av3 = _mm256_broadcast_ss(a3 + k);
                            r30 = _mm256_fmadd_ps(av3, b0, r30);
                            r31 = _mm256_fmadd_ps(av3, b1, r31);
                        }

                        _mm256_storeu_ps(c0 + j, r00);
                        _mm256_storeu_ps(c0 + j + 8, r01);
                        _mm256_storeu_ps(c1 + j, r10);
                        _mm256_storeu_ps(c1 + j + 8, r11);
                        _mm256_storeu_ps(c2 + j, r20);
                        _mm256_storeu_ps(c2 + j + 8, r21);
                        _mm256_storeu_ps(c3 + j, r30);
                        _mm256_storeu_ps(c3 + j + 8, r31);
                    }

                    for (; j < j_end; ++j) {
                        float s0 = c0[j], s1 = c1[j], s2 = c2[j], s3 = c3[j];
                        for (size_t k = kk; k < k_end; ++k) {
                            float bv = B[k * n + j];
                            s0 += a0[k] * bv;
                            s1 += a1[k] * bv;
                            s2 += a2[k] * bv;
                            s3 += a3[k] * bv;
                        }
                        c0[j] = s0;
                        c1[j] = s1;
                        c2[j] = s2;
                        c3[j] = s3;
                    }
                }

                for (; i < i_end; ++i) {
                    const float *ai = A + i * n;
                    float *ci = C + i * n;
                    for (size_t k = kk; k < k_end; ++k) {
                        float av = ai[k];
                        const float *bk = B + k * n;
                        for (size_t j = jj; j < j_end; ++j) {
                            ci[j] += av * bk[j];
                        }
                    }
                }
            }
        }
    }
}
#endif

void strassen_matmul_f32(size_t n,
                         const float * restrict A,
                         const float * restrict B,
                         float * restrict C) {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    matmul_avx2_fma(n, A, B, C);
#else
    memset(C, 0, n * n * sizeof(float));
    for (size_t i = 0; i < n; ++i) {
        for (size_t k = 0; k < n; ++k) {
            float av = A[i * n + k];
            for (size_t j = 0; j < n; ++j) {
                C[i * n + j] += av * B[k * n + j];
            }
        }
    }
#endif
}
