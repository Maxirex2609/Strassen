#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

extern void strassen_rmsnorm_f32(
    size_t rows,
    size_t cols,
    const float * restrict x,
    const float * restrict weight,
    float * restrict out,
    float eps
);

enum {
    BENCH_ROWS = 64,
    BENCH_COLS = 4096,
    WARMUP_ITERS = 3,
    BENCH_ITERS = 15
};

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static float rand_f32(uint64_t *seed, float lo, float hi) {
    uint32_t u = (uint32_t)(splitmix64(seed) >> 40);
    return lo + ((float)u * (1.0f / 16777216.0f)) * (hi - lo);
}

static void ref_rmsnorm_f64(
    size_t rows, size_t cols, const float *x, const float *w, float *out, float eps
) {
    for (size_t r = 0; r < rows; ++r) {
        const float *xr = x + r * cols;
        float *yr = out + r * cols;
        double sum = 0.0;
        for (size_t c = 0; c < cols; ++c) {
            double v = (double)xr[c];
            sum += v * v;
        }
        double inv = 1.0 / sqrt(sum / (double)cols + (double)eps);
        for (size_t c = 0; c < cols; ++c) {
            yr[c] = (float)((double)xr[c] * inv * (double)w[c]);
        }
    }
}

static uint64_t fnv1a_floats(const float *p, size_t n) {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < n; ++i) {
        uint32_t u = (uint32_t)(int32_t)lrintf(p[i] * 1024.0f);
        h ^= (uint64_t)u;
        h *= 1099511628211ULL;
    }
    return h;
}

static int verify_case(
    const char *label, size_t rows, size_t cols, float eps,
    float lo, float hi, int all_zero, uint64_t *seed, uint64_t *acc_hash
) {
    size_t n = rows * cols;
    float *x = malloc(n * sizeof(float));
    float *w = malloc(cols * sizeof(float));
    float *got = malloc(n * sizeof(float));
    float *exp = malloc(n * sizeof(float));
    if (!x || !w || !got || !exp) {
        free(x); free(w); free(got); free(exp);
        return 1;
    }
    for (size_t i = 0; i < n; ++i) {
        x[i] = all_zero ? 0.0f : rand_f32(seed, lo, hi);
        got[i] = -9999.0f;
    }
    for (size_t c = 0; c < cols; ++c) {
        w[c] = rand_f32(seed, 0.5f, 1.5f);
    }

    ref_rmsnorm_f64(rows, cols, x, w, exp, eps);
    strassen_rmsnorm_f32(rows, cols, x, w, got, eps);

    int fail = 0;
    for (size_t i = 0; i < n; ++i) {
        if (!isfinite(got[i])) {
            fprintf(stderr, "FAIL (%s): non-finite at idx %zu\n", label, i);
            fail = 1;
            break;
        }
        float diff = fabsf(got[i] - exp[i]);
        float tol = 1e-4f * fmaxf(1.0f, fabsf(exp[i]));
        if (diff > tol) {
            fprintf(stderr, "FAIL (%s): idx=%zu got=%.7f exp=%.7f\n", label, i, got[i], exp[i]);
            fail = 1;
            break;
        }
    }
    *acc_hash ^= fnv1a_floats(exp, n) + 0x9e3779b97f4a7c15ULL;
    free(x); free(w); free(got); free(exp);
    return fail;
}

static int run_verify(void) {
    uint64_t seed = 0x524D534E4F524D35ULL;
    uint64_t hash = 0;
    const struct {
        const char *name; size_t r; size_t c; float eps; float lo; float hi; int zero;
    } cases[] = {
        {"1x1",         1,    1, 1e-5f,   -2.0f,   2.0f, 0},
        {"1x7",         1,    7, 1e-5f,   -3.0f,   3.0f, 0},
        {"3x15",        3,   15, 1e-6f,   -5.0f,   5.0f, 0},
        {"2x16",        2,   16, 1e-5f,   -1.0f,   1.0f, 0},
        {"4x33",        4,   33, 1e-5f,   -4.0f,   4.0f, 0},
        {"all-zero",    4,   64, 1e-5f,    0.0f,   0.0f, 1},
        {"small-mag",   8,  128, 1e-5f,  -1e-3f,  1e-3f, 0},
        {"large-mag",   8,  128, 1e-5f, -500.0f, 500.0f, 0},
        {"llm-64x4096", BENCH_ROWS, BENCH_COLS, 1e-5f, -3.0f, 3.0f, 0},
    };
    size_t ncases = sizeof(cases) / sizeof(cases[0]);
    for (size_t i = 0; i < ncases; ++i) {
        if (verify_case(cases[i].name, cases[i].r, cases[i].c, cases[i].eps,
                        cases[i].lo, cases[i].hi, cases[i].zero, &seed, &hash) != 0) {
            return 1;
        }
    }
    printf("{\"mode\":\"verify\",\"status\":\"PASS\",\"tests\":%zu,\"checksum\":\"%016llx\"}\n",
           ncases, (unsigned long long)hash);
    return 0;
}

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t va = *(const uint64_t *)a;
    uint64_t vb = *(const uint64_t *)b;
    return (va > vb) - (va < vb);
}

static int run_bench(void) {
    size_t n = (size_t)BENCH_ROWS * (size_t)BENCH_COLS;
    float *x = malloc(n * sizeof(float));
    float *w = malloc(BENCH_COLS * sizeof(float));
    float *out = malloc(n * sizeof(float));
    if (!x || !w || !out) {
        free(x); free(w); free(out);
        return 2;
    }

    uint64_t seed = 0xB34C405000000001ULL;
    for (size_t i = 0; i < n; ++i) x[i] = rand_f32(&seed, -3.0f, 3.0f);
    for (size_t c = 0; c < BENCH_COLS; ++c) w[c] = rand_f32(&seed, 0.5f, 1.5f);

    for (int i = 0; i < WARMUP_ITERS; ++i) {
        strassen_rmsnorm_f32(BENCH_ROWS, BENCH_COLS, x, w, out, 1e-5f);
    }
    uint64_t times[BENCH_ITERS];
    for (int i = 0; i < BENCH_ITERS; ++i) {
        uint64_t t0 = now_ns();
        strassen_rmsnorm_f32(BENCH_ROWS, BENCH_COLS, x, w, out, 1e-5f);
        times[i] = now_ns() - t0;
    }
    qsort(times, BENCH_ITERS, sizeof(uint64_t), cmp_u64);
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    uint64_t checksum = fnv1a_floats(out, n);

    printf("{\"mode\":\"bench\",\"status\":\"PASS\",\"rows\":%d,\"cols\":%d,"
           "\"median_ns\":%llu,\"min_ns\":%llu,\"max_ns\":%llu,\"peak_rss_kb\":%ld,\"checksum\":\"%016llx\"}\n",
           BENCH_ROWS, BENCH_COLS,
           (unsigned long long)times[BENCH_ITERS / 2],
           (unsigned long long)times[0],
           (unsigned long long)times[BENCH_ITERS - 1],
           ru.ru_maxrss,
           (unsigned long long)checksum);
    free(x); free(w); free(out);
    return 0;
}

static int run_callgrind(void) {
    size_t n = (size_t)BENCH_ROWS * (size_t)BENCH_COLS;
    float *x = malloc(n * sizeof(float));
    float *w = malloc(BENCH_COLS * sizeof(float));
    float *out = malloc(n * sizeof(float));
    if (!x || !w || !out) {
        free(x); free(w); free(out);
        return 2;
    }

    uint64_t seed = 0xB34C405000000001ULL;
    for (size_t i = 0; i < n; ++i) x[i] = rand_f32(&seed, -3.0f, 3.0f);
    for (size_t c = 0; c < BENCH_COLS; ++c) w[c] = rand_f32(&seed, 0.5f, 1.5f);

    strassen_rmsnorm_f32(BENCH_ROWS, BENCH_COLS, x, w, out, 1e-5f);
    uint64_t checksum = fnv1a_floats(out, n);
    printf("{\"mode\":\"callgrind\",\"rows\":%d,\"cols\":%d,\"checksum\":\"%016llx\"}\n",
           BENCH_ROWS, BENCH_COLS, (unsigned long long)checksum);
    free(x); free(w); free(out);
    return 0;
}

int main(int argc, char **argv) {
    const char *mode = (argc >= 2) ? argv[1] : "--mode=verify";
    if (strcmp(mode, "--mode=verify") == 0) return run_verify();
    if (strcmp(mode, "--mode=bench") == 0) return run_bench();
    if (strcmp(mode, "--mode=callgrind") == 0) return run_callgrind();
    fprintf(stderr, "Usage: %s [--mode=verify|--mode=bench|--mode=callgrind]\n", argv[0]);
    return 2;
}
