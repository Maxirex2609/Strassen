#include <stddef.h>

void strassen_matmul_f32(size_t n,
                         const float * restrict A,
                         const float * restrict B,
                         float * restrict C) {
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = 0; j < n; ++j) {
            float sum = 0.0f;
            for (size_t k = 0; k < n; ++k) {
                sum += A[i * n + k] * B[k * n + j];
            }
            C[i * n + j] = sum;
        }
    }
}
