#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__has_include)
#if __has_include(<valgrind/memcheck.h>)
#include <valgrind/memcheck.h>
#define STRASSEN_HAS_MEMCHECK 1
#endif
#endif
#include <sys/resource.h>
#include <time.h>

#define MLKEM_N 256
#define MLKEM_Q 3329
#define BATCH_VECTORS 1000

extern void strassen_mlkem_ntt(int16_t a[256]);

static int16_t REF_ZETAS[128];

static uint8_t bitrev7(uint8_t x) {
    uint8_t r = 0;
    for (int i = 0; i < 7; ++i) {
        r = (uint8_t)((r << 1) | ((x >> i) & 1U));
    }
    return r;
}

static int16_t pow_mod_q(int32_t base, int32_t exp) {
    int32_t res = 1;
    base %= MLKEM_Q;
    while (exp > 0) {
        if (exp & 1) {
            res = (res * base) % MLKEM_Q;
        }
        base = (base * base) % MLKEM_Q;
        exp >>= 1;
    }
    return (int16_t)res;
}

static void init_ref_zetas(void) {
    for (int k = 0; k < 128; ++k) {
        REF_ZETAS[k] = pow_mod_q(17, (int32_t)bitrev7((uint8_t)k));
    }
    if (REF_ZETAS[0] != 1 || REF_ZETAS[1] != 1729 || REF_ZETAS[127] != 2154) {
        fprintf(stderr, "INTERNAL ERROR: FIPS 203 zeta table generation mismatch\n");
        exit(2);
    }
}

static inline int16_t canonical_mod_q(int32_t x) {
    int32_t r = x % MLKEM_Q;
    if (r < 0) {
        r += MLKEM_Q;
    }
    return (int16_t)r;
}

static void ref_mlkem_ntt(int16_t a[MLKEM_N]) {
    size_t k = 1;
    for (size_t len = 128; len >= 2; len >>= 1) {
        for (size_t start = 0; start < MLKEM_N; start += 2 * len) {
            int32_t zeta = (int32_t)REF_ZETAS[k++];
            for (size_t j = start; j < start + len; ++j) {
                int32_t t = canonical_mod_q(zeta * (int32_t)a[j + len]);
                int32_t u = (int32_t)a[j];
                a[j] = canonical_mod_q(u + t);
                a[j + len] = canonical_mod_q(u - t);
            }
        }
    }
}

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static void fill_poly_random(int16_t p[MLKEM_N], uint64_t *state) {
    for (size_t i = 0; i < MLKEM_N; ++i) {
        p[i] = (int16_t)(splitmix64(state) % (uint64_t)MLKEM_Q);
    }
}

static uint64_t hash_polys(const int16_t (*buf)[MLKEM_N], size_t count) {
    uint64_t h = 14695981039346656037ULL;
    const uint8_t *bytes = (const uint8_t *)buf;
    size_t nbytes = count * MLKEM_N * sizeof(int16_t);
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

static bool check_vector(const char *label, const int16_t input[MLKEM_N]) {
    int16_t got[MLKEM_N];
    int16_t exp[MLKEM_N];
    memcpy(got, input, sizeof(got));
    memcpy(exp, input, sizeof(exp));

    strassen_mlkem_ntt(got);
    ref_mlkem_ntt(exp);

    for (size_t i = 0; i < MLKEM_N; ++i) {
        if (got[i] < 0 || got[i] >= MLKEM_Q) {
            fprintf(stderr, "FAIL [%s]: Out-of-range coeff at [%zu]: got=%d (must be in [0, 3328])\n",
                    label, i, (int)got[i]);
            return false;
        }
        if (got[i] != exp[i]) {
            fprintf(stderr, "FAIL [%s]: Mismatch at [%zu]: got=%d expected=%d (in=%d)\n",
                    label, i, (int)got[i], (int)exp[i], (int)input[i]);
            return false;
        }
    }
    return true;
}

static int run_verify(void) {
    int16_t vec[MLKEM_N];
    size_t vectors_checked = 0;

    /* Edge 1: All zeros */
    memset(vec, 0, sizeof(vec));
    if (!check_vector("all_zero", vec)) return 1;
    vectors_checked++;

    /* Edge 2: Unit impulse [1, 0, ..., 0] -> all ones */
    memset(vec, 0, sizeof(vec));
    vec[0] = 1;
    if (!check_vector("unit_impulse", vec)) return 1;
    vectors_checked++;

    /* Edge 3: Max canonical value q - 1 = 3328 */
    for (size_t i = 0; i < MLKEM_N; ++i) vec[i] = MLKEM_Q - 1;
    if (!check_vector("all_max_q_minus_1", vec)) return 1;
    vectors_checked++;

    /* Edge 4: Alternating [0, 3328, 0, 3328, ...] */
    for (size_t i = 0; i < MLKEM_N; ++i) vec[i] = (i & 1U) ? (MLKEM_Q - 1) : 0;
    if (!check_vector("alternating_extremes", vec)) return 1;
    vectors_checked++;

    /* 1,000 deterministic uniform vectors in [0, 3328] */
    uint64_t seed = 0x4D4C4B454D323033ULL;
    for (size_t v = 0; v < BATCH_VECTORS; ++v) {
        fill_poly_random(vec, &seed);
        if (!check_vector("random_1000", vec)) return 1;
        vectors_checked++;
    }

    printf("{\"mode\":\"verify\",\"status\":\"PASS\",\"vectors_checked\":%zu,\"n\":%d,\"q\":%d}\n",
           vectors_checked, MLKEM_N, MLKEM_Q);
    return 0;
}

static int run_bench(void) {
    const int warmup_batches = 10;
    const int bench_batches = 50;

    int16_t (*orig)[MLKEM_N] = malloc(sizeof(int16_t[BATCH_VECTORS][MLKEM_N]));
    int16_t (*work)[MLKEM_N] = malloc(sizeof(int16_t[BATCH_VECTORS][MLKEM_N]));
    if (!orig || !work) {
        fprintf(stderr, "ERROR: malloc failed\n");
        free(orig);
        free(work);
        return 2;
    }

    uint64_t seed = 0xF1B5203A9E3779B9ULL;
    for (size_t v = 0; v < BATCH_VECTORS; ++v) {
        fill_poly_random(orig[v], &seed);
    }

    for (int b = 0; b < warmup_batches; ++b) {
        memcpy(work, orig, sizeof(int16_t[BATCH_VECTORS][MLKEM_N]));
        for (size_t v = 0; v < BATCH_VECTORS; ++v) {
            strassen_mlkem_ntt(work[v]);
        }
    }

    uint64_t timings[50];
    volatile int16_t sink = 0;

    for (int b = 0; b < bench_batches; ++b) {
        memcpy(work, orig, sizeof(int16_t[BATCH_VECTORS][MLKEM_N]));
        uint64_t t0 = now_ns();
        for (size_t v = 0; v < BATCH_VECTORS; ++v) {
            strassen_mlkem_ntt(work[v]);
        }
        uint64_t t1 = now_ns();
        timings[b] = t1 - t0;
        sink = (int16_t)(sink + work[(size_t)b % BATCH_VECTORS][b & 255]);
    }

    qsort(timings, (size_t)bench_batches, sizeof(uint64_t), cmp_u64);
    uint64_t min_ns = timings[0];
    uint64_t median_ns = timings[bench_batches / 2];
    uint64_t max_ns = timings[bench_batches - 1];
    double ns_per_ntt = (double)median_ns / (double)BATCH_VECTORS;
    long peak_rss_kb = get_peak_rss_kb();
    uint64_t checksum = hash_polys((const int16_t (*)[MLKEM_N])work, BATCH_VECTORS);

    (void)sink;
    printf("{\"mode\":\"bench\",\"vectors\":%d,\"batches\":%d,\"min_ns\":%llu,\"median_ns\":%llu,\"max_ns\":%llu,\"ns_per_ntt\":%.2f,\"peak_rss_kb\":%ld,\"checksum\":\"%016llx\"}\n",
           BATCH_VECTORS,
           bench_batches,
           (unsigned long long)min_ns,
           (unsigned long long)median_ns,
           (unsigned long long)max_ns,
           ns_per_ntt,
           peak_rss_kb,
           (unsigned long long)checksum);

    free(orig);
    free(work);
    return 0;
}

static int run_callgrind(void) {
    int16_t (*work)[MLKEM_N] = malloc(sizeof(int16_t[BATCH_VECTORS][MLKEM_N]));
    if (!work) {
        fprintf(stderr, "ERROR: malloc failed\n");
        return 2;
    }

    uint64_t seed = 0xF1B5203A9E3779B9ULL;
    for (size_t v = 0; v < BATCH_VECTORS; ++v) {
        fill_poly_random(work[v], &seed);
    }

    for (size_t v = 0; v < BATCH_VECTORS; ++v) {
        strassen_mlkem_ntt(work[v]);
    }

    uint64_t checksum = hash_polys((const int16_t (*)[MLKEM_N])work, BATCH_VECTORS);
    printf("{\"mode\":\"callgrind\",\"vectors\":%d,\"checksum\":\"%016llx\"}\n",
           BATCH_VECTORS, (unsigned long long)checksum);

    free(work);
    return 0;
}

static int run_ct(void) {
#ifndef STRASSEN_HAS_MEMCHECK
    fprintf(stderr, "ERROR: built without <valgrind/memcheck.h>\n");
    return 2;
#else
    enum { CT_CASES = 16 };
    int16_t (*work)[MLKEM_N] = malloc(sizeof(int16_t[CT_CASES][MLKEM_N]));
    if (!work) {
        fprintf(stderr, "ERROR: malloc failed\n");
        return 2;
    }

    uint64_t seed = 0xC7C7C7C79E3779B9ULL;
    for (size_t v = 0; v < CT_CASES; ++v) {
        fill_poly_random(work[v], &seed);
        VALGRIND_MAKE_MEM_UNDEFINED(work[v], sizeof(work[v]));
        strassen_mlkem_ntt(work[v]);
        VALGRIND_MAKE_MEM_DEFINED(work[v], sizeof(work[v]));
    }

    uint64_t checksum = hash_polys((const int16_t (*)[MLKEM_N])work, CT_CASES);
    printf("{\"mode\":\"ct\",\"status\":\"PASS\",\"cases\":%d,\"checksum\":\"%016llx\"}\n",
           CT_CASES, (unsigned long long)checksum);
    free(work);
    return 0;
#endif
}

int main(int argc, char **argv) {
    init_ref_zetas();

    const char *mode = "verify";
    if (argc >= 2) {
        if (strcmp(argv[1], "--mode=verify") == 0) {
            mode = "verify";
        } else if (strcmp(argv[1], "--mode=bench") == 0) {
            mode = "bench";
        } else if (strcmp(argv[1], "--mode=callgrind") == 0) {
            mode = "callgrind";
        } else if (strcmp(argv[1], "--mode=ct") == 0) {
            mode = "ct";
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
    if (strcmp(mode, "ct") == 0) {
        return run_ct();
    }
    return run_callgrind();
}
