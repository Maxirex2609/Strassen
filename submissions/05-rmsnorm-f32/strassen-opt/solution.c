#include <math.h>
#include <stddef.h>
#include <stdint.h>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#endif

static void rmsnorm_scalar(
    size_t rows, size_t cols,
    const float * restrict x, const float * restrict weight,
    float * restrict out, float eps
) {
    float inv_cols = 1.0f / (float)cols;
    for (size_t r = 0; r < rows; ++r) {
        const float *xr = x + r * cols;
        float *yr = out + r * cols;
        float sum = 0.0f;
        for (size_t c = 0; c < cols; ++c) {
            sum += xr[c] * xr[c];
        }
        float inv = 1.0f / sqrtf(sum * inv_cols + eps);
        for (size_t c = 0; c < cols; ++c) {
            yr[c] = xr[c] * inv * weight[c];
        }
    }
}

#if defined(__x86_64__) || defined(_M_X64)
__attribute__((target("avx2,fma")))
static void rmsnorm_avx2(
    size_t rows, size_t cols,
    const float * restrict x, const float * restrict weight,
    float * restrict out, float eps
) {
    float inv_cols = 1.0f / (float)cols;
    for (size_t r = 0; r < rows; ++r) {
        const float *xr = x + r * cols;
        float *yr = out + r * cols;
        __m256 a0 = _mm256_setzero_ps();
        __m256 a1 = _mm256_setzero_ps();
        __m256 a2 = _mm256_setzero_ps();
        __m256 a3 = _mm256_setzero_ps();
        size_t c = 0;
        for (; c + 32 <= cols; c += 32) {
            __m256 v0 = _mm256_loadu_ps(xr + c);
            __m256 v1 = _mm256_loadu_ps(xr + c + 8);
            __m256 v2 = _mm256_loadu_ps(xr + c + 16);
            __m256 v3 = _mm256_loadu_ps(xr + c + 24);
            a0 = _mm256_fmadd_ps(v0, v0, a0);
            a1 = _mm256_fmadd_ps(v1, v1, a1);
            a2 = _mm256_fmadd_ps(v2, v2, a2);
            a3 = _mm256_fmadd_ps(v3, v3, a3);
        }
        for (; c + 8 <= cols; c += 8) {
            __m256 v = _mm256_loadu_ps(xr + c);
            a0 = _mm256_fmadd_ps(v, v, a0);
        }
        a0 = _mm256_add_ps(_mm256_add_ps(a0, a1), _mm256_add_ps(a2, a3));
        __m128 s = _mm_add_ps(_mm256_castps256_ps128(a0), _mm256_extractf128_ps(a0, 1));
        s = _mm_add_ps(s, _mm_movehl_ps(s, s));
        s = _mm_add_ss(s, _mm_shuffle_ps(s, s, 0x55));
        float sum = _mm_cvtss_f32(s);
        for (; c < cols; ++c) {
            sum += xr[c] * xr[c];
        }

        float inv = 1.0f / sqrtf(sum * inv_cols + eps);
        __m256 vinv = _mm256_set1_ps(inv);
        c = 0;
        for (; c + 32 <= cols; c += 32) {
            _mm256_storeu_ps(yr + c,      _mm256_mul_ps(_mm256_mul_ps(_mm256_loadu_ps(xr + c),      vinv), _mm256_loadu_ps(weight + c)));
            _mm256_storeu_ps(yr + c + 8,  _mm256_mul_ps(_mm256_mul_ps(_mm256_loadu_ps(xr + c + 8),  vinv), _mm256_loadu_ps(weight + c + 8)));
            _mm256_storeu_ps(yr + c + 16, _mm256_mul_ps(_mm256_mul_ps(_mm256_loadu_ps(xr + c + 16), vinv), _mm256_loadu_ps(weight + c + 16)));
            _mm256_storeu_ps(yr + c + 24, _mm256_mul_ps(_mm256_mul_ps(_mm256_loadu_ps(xr + c + 24), vinv), _mm256_loadu_ps(weight + c + 24)));
        }
        for (; c + 8 <= cols; c += 8) {
            _mm256_storeu_ps(yr + c, _mm256_mul_ps(_mm256_mul_ps(_mm256_loadu_ps(xr + c), vinv), _mm256_loadu_ps(weight + c)));
        }
        for (; c < cols; ++c) {
            yr[c] = xr[c] * inv * weight[c];
        }
    }
}
#endif

void strassen_rmsnorm_f32(
    size_t rows, size_t cols,
    const float * restrict x, const float * restrict weight,
    float * restrict out, float eps
) {
#if defined(__x86_64__) || defined(_M_X64)
    if (__builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma")) {
        rmsnorm_avx2(rows, cols, x, weight, out, eps);
        return;
    }
#endif
    rmsnorm_scalar(rows, cols, x, weight, out, eps);
}
