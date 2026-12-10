#define _POSIX_C_SOURCE 200809L
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

extern void strassen_radix_sort_u32(
    uint32_t * restrict data,
    size_t n,
    uint32_t * restrict scratch
);

enum {
    BENCH_N = 65536,
    WARMUP_ITERS = 3,
    BENCH_ITERS = 15
};

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static int cmp_u32(const void *a, const void *b) {
    uint32_t va = *(const uint32_t *)a;
    uint32_t vb = *(const uint32_t *)b;
    return (va > vb) - (va < vb);
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t va = *(const uint64_t *)a;
    uint64_t vb = *(const uint64_t *)b;
    return (va > vb) - (va < vb);
}

static uint64_t fnv1a_u32(const uint32_t *p, size_t n) {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < n; ++i) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static void fill_uniform_u32(uint32_t *p, size_t n, uint64_t *seed) {
    for (size_t i = 0; i < n; ++i) {
        p[i] = (uint32_t)splitmix64(seed);
    }
}

static int verify_case(const char *label, const uint32_t *input, size_t n, uint64_t *acc_hash) {
    if (n == 0) {
        strassen_radix_sort_u32(NULL, 0, NULL);
        *acc_hash = (*acc_hash ^ 1ULL) * 1099511628211ULL;
        return 0;
    }

    uint32_t *got = malloc(n * sizeof(uint32_t));
    uint32_t *exp = malloc(n * sizeof(uint32_t));
    uint32_t *scratch = malloc(n * sizeof(uint32_t));
    if (!got || !exp || !scratch) {
        free(got); free(exp); free(scratch);
        return 2;
    }

    memcpy(got, input, n * sizeof(uint32_t));
    memcpy(exp, input, n * sizeof(uint32_t));
    memset(scratch, 0xA5, n * sizeof(uint32_t));

    qsort(exp, n, sizeof(uint32_t), cmp_u32);
    strassen_radix_sort_u32(got, n, scratch);

    int fail = 0;
    for (size_t i = 0; i < n; ++i) {
        if (got[i] != exp[i]) {
            fprintf(stderr, "FAIL (%s): idx=%zu got=0x%08" PRIx32 " exp=0x%08" PRIx32 "\n",
                    label, i, got[i], exp[i]);
            fail = 1;
            break;
        }
    }

    *acc_hash ^= fnv1a_u32(got, n) + 0x9e3779b97f4a7c15ULL;
    free(got); free(exp); free(scratch);
    return fail;
}

static int run_verify(void) {
    uint64_t seed = 0x5241444958333208ULL;
    uint64_t hash = 14695981039346656037ULL;
    size_t tests = 0;

    if (verify_case("empty", NULL, 0, &hash) != 0) return 1;
    tests++;

    const uint32_t c1[] = {42u};
    if (verify_case("n1", c1, 1, &hash) != 0) return 1;
    tests++;

    const uint32_t c2[] = {0xFFFFFFFFu, 0u};
    if (verify_case("n2-minmax", c2, 2, &hash) != 0) return 1;
    tests++;

    const uint32_t c7[] = {0xFFFFFFFFu, 0u, 7u, 0x80000000u, 7u, 1u, 0x7FFFFFFFu};
    if (verify_case("n7-boundaries", c7, 7, &hash) != 0) return 1;
    tests++;

    uint32_t *buf = malloc((size_t)BENCH_N * sizeof(uint32_t));
    if (!buf) return 2;

    /* All equal */
    for (size_t i = 0; i < 257; ++i) buf[i] = 0xDEADBEEFu;
    if (verify_case("all-equal-257", buf, 257, &hash) != 0) { free(buf); return 1; }
    tests++;

    /* Already sorted */
    for (size_t i = 0; i < 513; ++i) buf[i] = (uint32_t)(i * 17u);
    if (verify_case("sorted-513", buf, 513, &hash) != 0) { free(buf); return 1; }
    tests++;

    /* Reverse sorted */
    for (size_t i = 0; i < 513; ++i) buf[i] = (uint32_t)(100000u - i * 19u);
    if (verify_case("reverse-513", buf, 513, &hash) != 0) { free(buf); return 1; }
    tests++;

    /* Low 16-bit only (upper bytes identical -> exercises pass skipping) */
    for (size_t i = 0; i < 1023; ++i) buf[i] = 0xAB000000u | (uint32_t)(splitmix64(&seed) & 0xFFFFu);
    if (verify_case("low16-1023", buf, 1023, &hash) != 0) { free(buf); return 1; }
    tests++;

    /* High byte only (lower 3 bytes zero -> odd number of non-trivial passes) */
    for (size_t i = 0; i < 1023; ++i) buf[i] = (uint32_t)(splitmix64(&seed) & 0xFF000000u);
    if (verify_case("high8-1023", buf, 1023, &hash) != 0) { free(buf); return 1; }
    tests++;

    /* Skewed small domain (heavy duplicates) */
    for (size_t i = 0; i < 4096; ++i) buf[i] = (uint32_t)(splitmix64(&seed) % 13u);
    if (verify_case("dups-4096", buf, 4096, &hash) != 0) { free(buf); return 1; }
    tests++;

    /* Full 65536 uniform random */
    fill_uniform_u32(buf, BENCH_N, &seed);
    if (verify_case("uniform-65536", buf, BENCH_N, &hash) != 0) { free(buf); return 1; }
    tests++;

    free(buf);
    printf("{\"mode\":\"verify\",\"status\":\"PASS\",\"tests\":%zu,\"checksum\":\"%016" PRIx64 "\"}\n",
           tests, hash);
    return 0;
}

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static int run_bench(void) {
    uint32_t *orig = malloc((size_t)BENCH_N * sizeof(uint32_t));
    uint32_t *work = malloc((size_t)BENCH_N * sizeof(uint32_t));
    uint32_t *scratch = malloc((size_t)BENCH_N * sizeof(uint32_t));
    if (!orig || !work || !scratch) {
        free(orig); free(work); free(scratch);
        return 2;
    }

    uint64_t seed = 0xB34C408000000001ULL;
    fill_uniform_u32(orig, BENCH_N, &seed);

    for (int w = 0; w < WARMUP_ITERS; ++w) {
        memcpy(work, orig, (size_t)BENCH_N * sizeof(uint32_t));
        strassen_radix_sort_u32(work, BENCH_N, scratch);
    }

    uint64_t times[BENCH_ITERS];
    for (int it = 0; it < BENCH_ITERS; ++it) {
        memcpy(work, orig, (size_t)BENCH_N * sizeof(uint32_t));
        uint64_t t0 = now_ns();
        strassen_radix_sort_u32(work, BENCH_N, scratch);
        times[it] = now_ns() - t0;
    }

    for (size_t i = 1; i < BENCH_N; ++i) {
        if (work[i - 1] > work[i]) {
            fprintf(stderr, "ERROR: output not sorted at idx %zu\n", i);
            free(orig); free(work); free(scratch);
            return 1;
        }
    }

    qsort(times, BENCH_ITERS, sizeof(uint64_t), cmp_u64);
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    uint64_t checksum = fnv1a_u32(work, BENCH_N);

    printf("{\"mode\":\"bench\",\"status\":\"PASS\",\"elements\":%d,"
           "\"median_ns\":%llu,\"min_ns\":%llu,\"max_ns\":%llu,\"peak_rss_kb\":%ld,\"checksum\":\"%016" PRIx64 "\"}\n",
           BENCH_N,
           (unsigned long long)times[BENCH_ITERS / 2],
           (unsigned long long)times[0],
           (unsigned long long)times[BENCH_ITERS - 1],
           ru.ru_maxrss,
           checksum);

    free(orig); free(work); free(scratch);
    return 0;
}

static int run_callgrind(void) {
    uint32_t *work = malloc((size_t)BENCH_N * sizeof(uint32_t));
    uint32_t *scratch = malloc((size_t)BENCH_N * sizeof(uint32_t));
    if (!work || !scratch) {
        free(work); free(scratch);
        return 2;
    }

    uint64_t seed = 0xB34C408000000001ULL;
    fill_uniform_u32(work, BENCH_N, &seed);
    strassen_radix_sort_u32(work, BENCH_N, scratch);

    uint64_t checksum = fnv1a_u32(work, BENCH_N);
    printf("{\"mode\":\"callgrind\",\"elements\":%d,\"checksum\":\"%016" PRIx64 "\"}\n",
           BENCH_N, checksum);

    free(work); free(scratch);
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
