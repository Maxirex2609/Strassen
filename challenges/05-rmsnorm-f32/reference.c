#include <math.h>
#include <stddef.h>

void strassen_rmsnorm_f32(
    size_t rows,
    size_t cols,
    const float * restrict x,
    const float * restrict weight,
    float * restrict out,
    float eps
) {
    for (size_t r = 0; r < rows; ++r) {
        const float *xr = x + r * cols;
        float *yr = out + r * cols;
        float sum = 0.0f;
        for (size_t c = 0; c < cols; ++c) {
            float v = xr[c];
            sum += v * v;
        }
        float inv = 1.0f / sqrtf(sum / (float)cols + eps);
        for (size_t c = 0; c < cols; ++c) {
            yr[c] = xr[c] * inv * weight[c];
        }
    }
}
