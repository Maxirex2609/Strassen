#define _POSIX_C_SOURCE 200809L

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

extern void strassen_matmul_f32(size_t n,
                                const float * restrict A,
                                const float * restrict B,
                                float * restrict C);

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static float rand_f32_range(uint64_t *state) {
    uint32_t r = (uint32_t)(splitmix64(state) >> 40);
    float u = (float)r / (float)(1U << 24);
    return 2.0f * u - 1.0f;
}

static float *alloc_aligned_f32(size_t count) {
    size_t raw_bytes = count * sizeof(float);
    size_t aligned_bytes = ((raw_bytes + 63U) / 64U) * 64U;
    if (aligned_bytes == 0U) {
        aligned_bytes = 64U;
    }
    void *ptr = NULL;
    if (posix_memalign(&ptr, 64U, aligned_bytes) != 0 || !ptr) {
        fprintf(stderr, "ERROR: posix_memalign failed for %zu bytes\n", aligned_bytes);
        exit(2);
    }
    return (float *)ptr;
}

static uint64_t hash_buffer(const float *buf, size_t count) {
    uint64_t h = 14695981039346656037ULL;
    const uint8_t *bytes = (const uint8_t *)buf;
    size_t nbytes = count * sizeof(float);
    for (size_t i = 0; i < nbytes; ++i) {
        h ^= (uint64_t)bytes[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static uint64_t now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        perror("clock_gettime");
        exit(2);
    }
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static long get_peak_rss_kb(void) {
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) {
        return -1L;
    }
#ifdef __APPLE__
    return ru.ru_maxrss / 1024L;
#else
    return ru.ru_maxrss;
#endif
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t va = *(const uint64_t *)a;
    uint64_t vb = *(const uint64_t *)b;
    if (va < vb) return -1;
    if (va > vb) return 1;
    return 0;
}

static void fill_matrix_random(float *M, size_t n, uint64_t *seed) {
    size_t total = n * n;
    for (size_t i = 0; i < total; ++i) {
        M[i] = rand_f32_range(seed);
    }
}

static void fill_matrix_int(float *M, size_t n, uint64_t *seed) {
    size_t total = n * n;
    for (size_t i = 0; i < total; ++i) {
        int v = (int)(splitmix64(seed) % 7ULL) - 3;
        M[i] = (float)v;
    }
}

static bool verify_case(size_t n, bool integer_pattern, uint64_t seed_val,
                        double *out_max_abs, double *out_max_rel) {
    size_t total = n * n;
    float *A = alloc_aligned_f32(total);
    float *B = alloc_aligned_f32(total);
    float *C = alloc_aligned_f32(total);

    uint64_t state = seed_val;
    if (integer_pattern) {
        fill_matrix_int(A, n, &state);
        fill_matrix_int(B, n, &state);
    } else {
        fill_matrix_random(A, n, &state);
        fill_matrix_random(B, n, &state);
    }

    for (size_t i = 0; i < total; ++i) {
        C[i] = 77777.5f;
    }

    uint64_t hash_a_before = hash_buffer(A, total);
    uint64_t hash_b_before = hash_buffer(B, total);

    strassen_matmul_f32(n, A, B, C);

    uint64_t hash_a_after = hash_buffer(A, total);
    uint64_t hash_b_after = hash_buffer(B, total);

    if (hash_a_before != hash_a_after || hash_b_before != hash_b_after) {
        fprintf(stderr, "FAIL [n=%zu]: Input matrix A or B was mutated.\n", n);
        free(A);
        free(B);
        free(C);
        return false;
    }

    const double atol = 1e-4;
    const double rtol = 1e-4;
    double max_abs = 0.0;
    double max_rel = 0.0;
    bool ok = true;

    for (size_t i = 0; i < n && ok; ++i) {
        for (size_t j = 0; j < n; ++j) {
            double ref = 0.0;
            for (size_t k = 0; k < n; ++k) {
                ref += (double)A[i * n + k] * (double)B[k * n + j];
            }
            float got_f = C[i * n + j];
            if (!isfinite(got_f)) {
                fprintf(stderr, "FAIL [n=%zu]: Non-finite output at (%zu, %zu)\n", n, i, j);
                ok = false;
                break;
            }
            double abs_err = fabs((double)got_f - ref);
            double denom = fabs(ref) > 1.0 ? fabs(ref) : 1.0;
            double rel_err = abs_err / denom;
            if (abs_err > max_abs) max_abs = abs_err;
            if (rel_err > max_rel) max_rel = rel_err;

            double tol = atol + rtol * fabs(ref);
            if (abs_err > tol) {
                fprintf(stderr,
                        "FAIL [n=%zu, int=%d]: Mismatch at (%zu, %zu): got=%.8f ref=%.8f abs_err=%.8e tol=%.8e\n",
                        n, (int)integer_pattern, i, j, (double)got_f, ref, abs_err, tol);
                ok = false;
                break;
            }
        }
    }

    free(A);
    free(B);
    free(C);

    *out_max_abs = max_abs;
    *out_max_rel = max_rel;
    return ok;
}

static int run_verify(void) {
    const size_t sizes[] = {1, 2, 7, 16, 31, 64, 128, 129, 256};
    const size_t num_sizes = sizeof(sizes) / sizeof(sizes[0]);

    double worst_abs = 0.0;
    double worst_rel = 0.0;
    size_t cases_passed = 0;

    for (size_t idx = 0; idx < num_sizes; ++idx) {
        size_t n = sizes[idx];
        double ma = 0.0, mr = 0.0;

        if (!verify_case(n, false, 0x535452415353454EULL + idx * 17ULL, &ma, &mr)) {
            return 1;
        }
        if (ma > worst_abs) worst_abs = ma;
        if (mr > worst_rel) worst_rel = mr;
        cases_passed++;

        if (!verify_case(n, true, 0x123456789ABCDEF0ULL + idx * 31ULL, &ma, &mr)) {
            return 1;
        }
        if (ma > worst_abs) worst_abs = ma;
        if (mr > worst_rel) worst_rel = mr;
        cases_passed++;
    }

    printf("{\"mode\":\"verify\",\"status\":\"PASS\",\"cases_passed\":%zu,\"max_abs_err\":%.6e,\"max_rel_err\":%.6e}\n",
           cases_passed, worst_abs, worst_rel);
    return 0;
}

static int run_bench(void) {
    const size_t n = 256;
    const size_t total = n * n;
    const int warmup_iters = 5;
    const int bench_iters = 25;

    float *A = alloc_aligned_f32(total);
    float *B = alloc_aligned_f32(total);
    float *C = alloc_aligned_f32(total);

    uint64_t seed = 0xCAFEBABE1337BEEFULL;
    fill_matrix_random(A, n, &seed);
    fill_matrix_random(B, n, &seed);
    memset(C, 0, total * sizeof(float));

    for (int i = 0; i < warmup_iters; ++i) {
        strassen_matmul_f32(n, A, B, C);
    }

    uint64_t timings[25];
    volatile float sink = 0.0f;

    for (int i = 0; i < bench_iters; ++i) {
        uint64_t t0 = now_ns();
        strassen_matmul_f32(n, A, B, C);
        uint64_t t1 = now_ns();
        timings[i] = t1 - t0;
        sink += C[(size_t)i % total];
    }

    qsort(timings, (size_t)bench_iters, sizeof(uint64_t), cmp_u64);
    uint64_t min_ns = timings[0];
    uint64_t median_ns = timings[bench_iters / 2];
    uint64_t max_ns = timings[bench_iters - 1];

    double flops = 2.0 * (double)n * (double)n * (double)n;
    double gflops = median_ns > 0 ? (flops / (double)median_ns) : 0.0;
    long peak_rss_kb = get_peak_rss_kb();
    uint64_t checksum = hash_buffer(C, total);

    (void)sink;
    printf("{\"mode\":\"bench\",\"n\":%zu,\"iters\":%d,\"min_ns\":%llu,\"median_ns\":%llu,\"max_ns\":%llu,\"gflops\":%.4f,\"peak_rss_kb\":%ld,\"checksum\":\"%016llx\"}\n",
           n,
           bench_iters,
           (unsigned long long)min_ns,
           (unsigned long long)median_ns,
           (unsigned long long)max_ns,
           gflops,
           peak_rss_kb,
           (unsigned long long)checksum);

    free(A);
    free(B);
    free(C);
    return 0;
}

static int run_callgrind(void) {
    const size_t n = 256;
    const size_t total = n * n;

    float *A = alloc_aligned_f32(total);
    float *B = alloc_aligned_f32(total);
    float *C = alloc_aligned_f32(total);

    uint64_t seed = 0xCAFEBABE1337BEEFULL;
    fill_matrix_random(A, n, &seed);
    fill_matrix_random(B, n, &seed);
    memset(C, 0, total * sizeof(float));

    strassen_matmul_f32(n, A, B, C);

    uint64_t checksum = hash_buffer(C, total);
    printf("{\"mode\":\"callgrind\",\"n\":%zu,\"checksum\":\"%016llx\"}\n",
           n, (unsigned long long)checksum);

    free(A);
    free(B);
    free(C);
    return 0;
}

int main(int argc, char **argv) {
    const char *mode = "verify";
    if (argc >= 2) {
        if (strcmp(argv[1], "--mode=verify") == 0) {
            mode = "verify";
        } else if (strcmp(argv[1], "--mode=bench") == 0) {
            mode = "bench";
        } else if (strcmp(argv[1], "--mode=callgrind") == 0) {
            mode = "callgrind";
        } else {
            fprintf(stderr, "Usage: %s [--mode=verify|--mode=bench|--mode=callgrind]\n", argv[0]);
            return 2;
        }
    }

    if (strcmp(mode, "verify") == 0) {
        return run_verify();
    }
    if (strcmp(mode, "bench") == 0) {
        return run_bench();
    }
    return run_callgrind();
}
