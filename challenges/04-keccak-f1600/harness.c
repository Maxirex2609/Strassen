#define _POSIX_C_SOURCE 200809L

#include <inttypes.h>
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

extern void strassen_keccak_f1600(uint64_t state[25]);

enum {
    BATCH_SIZE = 1000,
    WARMUP_RUNS = 10,
    BENCH_RUNS = 50
};

static const uint64_t REF_RC[24] = {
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

static const unsigned int REF_ROT[25] = {
     0,  1, 62, 28, 27,
    36, 44,  6, 55, 20,
     3, 10, 43, 25, 39,
    41, 45, 15, 21,  8,
    18,  2, 61, 56, 14,
};

static inline uint64_t ref_rotl64(uint64_t x, unsigned int r) {
    unsigned int s = r & 63u;
    return (x << s) | (x >> ((64u - s) & 63u));
}

static void ref_keccak_f1600(uint64_t state[25]) {
    uint64_t B[25];
    uint64_t C[5];
    uint64_t D[5];

    for (size_t round = 0; round < 24; ++round) {
        for (size_t x = 0; x < 5; ++x) {
            C[x] = state[x] ^ state[x + 5] ^ state[x + 10] ^ state[x + 15] ^ state[x + 20];
        }
        for (size_t x = 0; x < 5; ++x) {
            D[x] = C[(x + 4) % 5] ^ ref_rotl64(C[(x + 1) % 5], 1u);
        }
        for (size_t y = 0; y < 5; ++y) {
            for (size_t x = 0; x < 5; ++x) {
                state[x + 5 * y] ^= D[x];
            }
        }
        for (size_t y = 0; y < 5; ++y) {
            for (size_t x = 0; x < 5; ++x) {
                size_t src = x + 5 * y;
                size_t dst_x = y;
                size_t dst_y = (2 * x + 3 * y) % 5;
                B[dst_x + 5 * dst_y] = ref_rotl64(state[src], REF_ROT[src]);
            }
        }
        for (size_t y = 0; y < 5; ++y) {
            for (size_t x = 0; x < 5; ++x) {
                size_t idx = x + 5 * y;
                state[idx] = B[idx] ^ ((~B[((x + 1) % 5) + 5 * y]) & B[((x + 2) % 5) + 5 * y]);
            }
        }
        state[0] ^= REF_RC[round];
    }
}

static int self_check_reference(void) {
    uint64_t st[25];

    /* 1. All-zero state after 1 permutation (lane 0 KAT) */
    memset(st, 0, sizeof(st));
    ref_keccak_f1600(st);
    if (st[0] != 0xf1258f7940e1dde7ULL) {
        fprintf(stderr, "REF SELF-CHECK FAILED: zero-state lane 0 mismatch: %016" PRIx64 "\n", st[0]);
        return 1;
    }

    /* 2. NIST FIPS 202 SHA3-256("") */
    memset(st, 0, sizeof(st));
    st[0] = 0x0000000000000006ULL;
    st[16] = 0x8000000000000000ULL;
    ref_keccak_f1600(st);
    if (st[0] != 0x66d71ebff8c6ffa7ULL ||
        st[1] != 0x62d661a05647c151ULL ||
        st[2] != 0xfa493be44dff80f5ULL ||
        st[3] != 0x4a43f8804b0ad882ULL) {
        fprintf(stderr, "REF SELF-CHECK FAILED: SHA3-256(\"\") mismatch\n");
        return 1;
    }

    /* 3. NIST FIPS 202 SHA3-256("abc") */
    memset(st, 0, sizeof(st));
    st[0] = 0x0000000006636261ULL;
    st[16] = 0x8000000000000000ULL;
    ref_keccak_f1600(st);
    if (st[0] != 0xb225e24fa75d983aULL ||
        st[1] != 0xbd90d36b2d175c04ULL ||
        st[2] != 0x5b529d3e6e085f85ULL ||
        st[3] != 0x3215431145e2bf46ULL) {
        fprintf(stderr, "REF SELF-CHECK FAILED: SHA3-256(\"abc\") mismatch\n");
        return 1;
    }

    /* 4. NIST FIPS 202 SHA3-256(0xA3 x 200) — chained 2-permutation sponge */
    memset(st, 0, sizeof(st));
    for (size_t i = 0; i < 17; ++i) {
        st[i] ^= 0xa3a3a3a3a3a3a3a3ULL;
    }
    ref_keccak_f1600(st);
    for (size_t i = 0; i < 8; ++i) {
        st[i] ^= 0xa3a3a3a3a3a3a3a3ULL;
    }
    st[8] ^= 0x0000000000000006ULL;
    st[16] ^= 0x8000000000000000ULL;
    ref_keccak_f1600(st);
    if (st[0] != 0x0703c2c5de8af379ULL ||
        st[1] != 0xbfaf24836ef78ea9ULL ||
        st[2] != 0x73392eb281fd6cd4ULL ||
        st[3] != 0x8717e39dbda15fc6ULL) {
        fprintf(stderr, "REF SELF-CHECK FAILED: SHA3-256(0xA3 x 200) mismatch\n");
        return 1;
    }

    return 0;
}

static uint64_t splitmix64(uint64_t *x) {
    uint64_t z = (*x += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static void generate_batch(uint64_t (*states)[25], size_t count, uint64_t seed) {
    uint64_t rng = seed;
    for (size_t i = 0; i < count; ++i) {
        for (size_t lane = 0; lane < 25; ++lane) {
            states[i][lane] = splitmix64(&rng);
        }
    }
}

static uint64_t fnv1a_states(const uint64_t (*states)[25], size_t count) {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < count; ++i) {
        for (size_t lane = 0; lane < 25; ++lane) {
            uint64_t v = states[i][lane];
            for (int b = 0; b < 8; ++b) {
                h ^= (v >> (b * 8)) & 0xffULL;
                h *= 0x100000001b3ULL;
            }
        }
    }
    return h;
}

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static long peak_rss_kb(void) {
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) {
        return 0;
    }
    return ru.ru_maxrss;
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t va = *(const uint64_t *)a;
    uint64_t vb = *(const uint64_t *)b;
    return (va > vb) - (va < vb);
}

static int compare_state(const char *label, const uint64_t got[25], const uint64_t exp[25]) {
    for (size_t i = 0; i < 25; ++i) {
        if (got[i] != exp[i]) {
            fprintf(stderr, "MISMATCH (%s) lane %zu: got=%016" PRIx64 " exp=%016" PRIx64 "\n",
                    label, i, got[i], exp[i]);
            return 1;
        }
    }
    return 0;
}

static int mode_verify(void) {
    if (self_check_reference() != 0) {
        return 1;
    }

    /* Edge cases: all-zero, all-ones, single-bit, and 8-step chained permutation */
    uint64_t got[25];
    uint64_t exp[25];

    memset(got, 0, sizeof(got));
    memset(exp, 0, sizeof(exp));
    strassen_keccak_f1600(got);
    ref_keccak_f1600(exp);
    if (compare_state("all-zero", got, exp) != 0) return 1;

    for (size_t i = 0; i < 25; ++i) {
        got[i] = ~0ULL;
        exp[i] = ~0ULL;
    }
    strassen_keccak_f1600(got);
    ref_keccak_f1600(exp);
    if (compare_state("all-ones", got, exp) != 0) return 1;

    memset(got, 0, sizeof(got));
    memset(exp, 0, sizeof(exp));
    got[0] = 1ULL;
    exp[0] = 1ULL;
    for (size_t step = 0; step < 8; ++step) {
        strassen_keccak_f1600(got);
        ref_keccak_f1600(exp);
        if (compare_state("chained-8", got, exp) != 0) return 1;
    }

    /* 1,000 deterministic seeded 1600-bit states */
    uint64_t (*inputs)[25] = malloc((size_t)BATCH_SIZE * sizeof(*inputs));
    uint64_t (*work)[25] = malloc((size_t)BATCH_SIZE * sizeof(*work));
    if (!inputs || !work) {
        fprintf(stderr, "OOM in verify\n");
        free(inputs);
        free(work);
        return 1;
    }

    generate_batch(inputs, BATCH_SIZE, 0x20260404c0decafeULL);
    memcpy(work, inputs, (size_t)BATCH_SIZE * sizeof(*work));

    for (size_t i = 0; i < BATCH_SIZE; ++i) {
        uint64_t ref_st[25];
        memcpy(ref_st, inputs[i], sizeof(ref_st));
        ref_keccak_f1600(ref_st);
        strassen_keccak_f1600(work[i]);
        if (compare_state("seeded-batch", work[i], ref_st) != 0) {
            free(inputs);
            free(work);
            return 1;
        }
    }

    uint64_t checksum = fnv1a_states(work, BATCH_SIZE);
    free(inputs);
    free(work);

    printf("{\"mode\":\"verify\",\"status\":\"PASS\",\"tests\":%d,\"checksum\":\"%016" PRIx64 "\"}\n",
           BATCH_SIZE + 10, checksum);
    return 0;
}

static int mode_bench(void) {
    uint64_t (*inputs)[25] = malloc((size_t)BATCH_SIZE * sizeof(*inputs));
    uint64_t (*work)[25] = malloc((size_t)BATCH_SIZE * sizeof(*work));
    if (!inputs || !work) {
        fprintf(stderr, "OOM in bench\n");
        free(inputs);
        free(work);
        return 1;
    }

    generate_batch(inputs, BATCH_SIZE, 0x20260404c0decafeULL);

    for (int w = 0; w < WARMUP_RUNS; ++w) {
        memcpy(work, inputs, (size_t)BATCH_SIZE * sizeof(*work));
        for (size_t i = 0; i < BATCH_SIZE; ++i) {
            strassen_keccak_f1600(work[i]);
        }
    }

    uint64_t times[BENCH_RUNS];
    for (int r = 0; r < BENCH_RUNS; ++r) {
        memcpy(work, inputs, (size_t)BATCH_SIZE * sizeof(*work));
        uint64_t t0 = now_ns();
        for (size_t i = 0; i < BATCH_SIZE; ++i) {
            strassen_keccak_f1600(work[i]);
        }
        uint64_t t1 = now_ns();
        times[r] = t1 - t0;
    }

    uint64_t checksum = fnv1a_states(work, BATCH_SIZE);
    qsort(times, BENCH_RUNS, sizeof(times[0]), cmp_u64);
    uint64_t median_ns = times[BENCH_RUNS / 2];
    uint64_t min_ns = times[0];
    uint64_t max_ns = times[BENCH_RUNS - 1];
    double ns_per_perm = (double)median_ns / (double)BATCH_SIZE;

    free(inputs);
    free(work);

    printf("{\"mode\":\"bench\",\"status\":\"PASS\",\"batch\":%d,\"median_ns\":%" PRIu64
           ",\"min_ns\":%" PRIu64 ",\"max_ns\":%" PRIu64 ",\"ns_per_perm\":%.2f"
           ",\"peak_rss_kb\":%ld,\"checksum\":\"%016" PRIx64 "\"}\n",
           BATCH_SIZE, median_ns, min_ns, max_ns, ns_per_perm, peak_rss_kb(), checksum);
    return 0;
}

static int mode_callgrind(void) {
    uint64_t (*work)[25] = malloc((size_t)BATCH_SIZE * sizeof(*work));
    if (!work) {
        fprintf(stderr, "OOM in callgrind\n");
        return 1;
    }

    generate_batch(work, BATCH_SIZE, 0x20260404c0decafeULL);
    for (size_t i = 0; i < BATCH_SIZE; ++i) {
        strassen_keccak_f1600(work[i]);
    }

    uint64_t checksum = fnv1a_states(work, BATCH_SIZE);
    free(work);

    printf("{\"mode\":\"callgrind\",\"status\":\"PASS\",\"batch\":%d,\"checksum\":\"%016" PRIx64 "\"}\n",
           BATCH_SIZE, checksum);
    return 0;
}

static int mode_ct(void) {
#ifndef STRASSEN_HAS_MEMCHECK
    fprintf(stderr, "ERROR: built without <valgrind/memcheck.h>\n");
    return 2;
#else
    enum { CT_CASES = 16 };
    uint64_t (*work)[25] = malloc((size_t)CT_CASES * sizeof(*work));
    if (!work) {
        fprintf(stderr, "OOM in ct\n");
        return 1;
    }

    generate_batch(work, CT_CASES, 0xC7C7C7C720260404ULL);
    for (size_t i = 0; i < CT_CASES; ++i) {
        VALGRIND_MAKE_MEM_UNDEFINED(work[i], sizeof(work[i]));
        strassen_keccak_f1600(work[i]);
        VALGRIND_MAKE_MEM_DEFINED(work[i], sizeof(work[i]));
    }

    uint64_t checksum = fnv1a_states(work, CT_CASES);
    free(work);
    printf("{\"mode\":\"ct\",\"status\":\"PASS\",\"cases\":%d,\"checksum\":\"%016" PRIx64 "\"}\n",
           CT_CASES, checksum);
    return 0;
#endif
}

int main(int argc, char **argv) {
    const char *mode = "--mode=verify";
    if (argc >= 2) {
        mode = argv[1];
    }
    if (strcmp(mode, "--mode=verify") == 0) {
        return mode_verify();
    }
    if (strcmp(mode, "--mode=bench") == 0) {
        return mode_bench();
    }
    if (strcmp(mode, "--mode=callgrind") == 0) {
        return mode_callgrind();
    }
    if (strcmp(mode, "--mode=ct") == 0) {
        return mode_ct();
    }
    fprintf(stderr, "Usage: %s --mode=verify|--mode=bench|--mode=callgrind\n", argv[0]);
    return 2;
}
