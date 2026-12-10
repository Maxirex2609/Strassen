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

extern void strassen_chacha20_block(
    const uint32_t key[8],
    uint32_t counter,
    const uint32_t nonce[3],
    uint8_t out[64]
);

enum {
    VERIFY_RANDOM = 1000,
    BATCH_BLOCKS = 2000,
    WARMUP_ITERS = 5,
    BENCH_ITERS = 21
};

static inline uint32_t ref_rotl32(uint32_t x, unsigned int r) {
    return (x << r) | (x >> (32u - r));
}

static inline void ref_qr(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    *a += *b; *d ^= *a; *d = ref_rotl32(*d, 16u);
    *c += *d; *b ^= *c; *b = ref_rotl32(*b, 12u);
    *a += *b; *d ^= *a; *d = ref_rotl32(*d, 8u);
    *c += *d; *b ^= *c; *b = ref_rotl32(*b, 7u);
}

static void ref_chacha20_block(
    const uint32_t key[8],
    uint32_t counter,
    const uint32_t nonce[3],
    uint8_t out[64]
) {
    uint32_t init[16] = {
        0x61707865u, 0x3320646eu, 0x79622d32u, 0x6b206574u,
        key[0], key[1], key[2], key[3], key[4], key[5], key[6], key[7],
        counter, nonce[0], nonce[1], nonce[2]
    };
    uint32_t s[16];
    memcpy(s, init, sizeof(s));
    for (int r = 0; r < 10; ++r) {
        ref_qr(&s[0], &s[4], &s[8],  &s[12]);
        ref_qr(&s[1], &s[5], &s[9],  &s[13]);
        ref_qr(&s[2], &s[6], &s[10], &s[14]);
        ref_qr(&s[3], &s[7], &s[11], &s[15]);
        ref_qr(&s[0], &s[5], &s[10], &s[15]);
        ref_qr(&s[1], &s[6], &s[11], &s[12]);
        ref_qr(&s[2], &s[7], &s[8],  &s[13]);
        ref_qr(&s[3], &s[4], &s[9],  &s[14]);
    }
    for (int i = 0; i < 16; ++i) {
        uint32_t w = s[i] + init[i];
        out[4 * i + 0] = (uint8_t)(w & 0xffu);
        out[4 * i + 1] = (uint8_t)((w >> 8) & 0xffu);
        out[4 * i + 2] = (uint8_t)((w >> 16) & 0xffu);
        out[4 * i + 3] = (uint8_t)((w >> 24) & 0xffu);
    }
}

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static uint64_t fnv1a_bytes(const uint8_t *p, size_t n) {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < n; ++i) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static int run_verify(void) {
    const uint32_t rfc_key[8] = {
        0x03020100u, 0x07060504u, 0x0b0a0908u, 0x0f0e0d0cu,
        0x13121110u, 0x17161514u, 0x1b1a1918u, 0x1f1e1d1cu
    };
    const uint32_t rfc_nonce[3] = {0x09000000u, 0x4a000000u, 0x00000000u};
    const uint8_t rfc_exp[64] = {
        0x10, 0xf1, 0xe7, 0xe4, 0xd1, 0x3b, 0x59, 0x15,
        0x50, 0x0f, 0xdd, 0x1f, 0xa3, 0x20, 0x71, 0xc4,
        0xc7, 0xd1, 0xf4, 0xc7, 0x33, 0xc0, 0x68, 0x03,
        0x04, 0x22, 0xaa, 0x9a, 0xc3, 0xd4, 0x6c, 0x4e,
        0xd2, 0x82, 0x64, 0x46, 0x07, 0x9f, 0xaa, 0x09,
        0x14, 0xc2, 0xd7, 0x05, 0xd9, 0x8b, 0x02, 0xa2,
        0xb5, 0x12, 0x9c, 0xd1, 0xde, 0x16, 0x4e, 0xb9,
        0xcb, 0xd0, 0x83, 0xe8, 0xa2, 0x50, 0x3c, 0x4e
    };

    uint8_t got[64], exp[64];
    strassen_chacha20_block(rfc_key, 1u, rfc_nonce, got);
    if (memcmp(got, rfc_exp, 64) != 0) {
        fprintf(stderr, "MISMATCH on RFC 8439 Section 2.3.2 KAT\n");
        return 1;
    }

    uint64_t hash = fnv1a_bytes(got, 64);
    uint64_t seed = 0x4348414348413230ULL;
    for (int t = 0; t < VERIFY_RANDOM; ++t) {
        uint32_t key[8], nonce[3];
        for (int i = 0; i < 8; ++i) key[i] = (uint32_t)splitmix64(&seed);
        for (int i = 0; i < 3; ++i) nonce[i] = (uint32_t)splitmix64(&seed);
        uint32_t ctr = (uint32_t)splitmix64(&seed);

        ref_chacha20_block(key, ctr, nonce, exp);
        strassen_chacha20_block(key, ctr, nonce, got);
        if (memcmp(got, exp, 64) != 0) {
            fprintf(stderr, "MISMATCH on seeded test %d\n", t);
            return 1;
        }
        hash ^= fnv1a_bytes(got, 64) + 0x9e3779b97f4a7c15ULL;
    }

    printf("{\"mode\":\"verify\",\"status\":\"PASS\",\"tests\":%d,\"checksum\":\"%016" PRIx64 "\"}\n",
           1 + VERIFY_RANDOM, hash);
    return 0;
}

static int run_ct(void) {
#ifndef STRASSEN_HAS_MEMCHECK
    fprintf(stderr, "ERROR: built without <valgrind/memcheck.h>\n");
    return 2;
#else
    enum { CT_CASES = 16 };
    uint64_t seed = 0xC7C7C7C706060606ULL;
    uint64_t hash = 0;

    for (int i = 0; i < CT_CASES; ++i) {
        uint32_t key[8], nonce[3];
        uint8_t out[64];
        for (int k = 0; k < 8; ++k) key[k] = (uint32_t)splitmix64(&seed);
        for (int n = 0; n < 3; ++n) nonce[n] = (uint32_t)splitmix64(&seed);
        uint32_t ctr = (uint32_t)i;

        VALGRIND_MAKE_MEM_UNDEFINED(key, sizeof(key));
        VALGRIND_MAKE_MEM_UNDEFINED(&ctr, sizeof(ctr));
        VALGRIND_MAKE_MEM_UNDEFINED(nonce, sizeof(nonce));
        strassen_chacha20_block(key, ctr, nonce, out);
        VALGRIND_MAKE_MEM_DEFINED(out, sizeof(out));
        VALGRIND_MAKE_MEM_DEFINED(key, sizeof(key));
        VALGRIND_MAKE_MEM_DEFINED(&ctr, sizeof(ctr));
        VALGRIND_MAKE_MEM_DEFINED(nonce, sizeof(nonce));

        hash ^= fnv1a_bytes(out, 64) + 0x9e3779b97f4a7c15ULL;
    }

    printf("{\"mode\":\"ct\",\"status\":\"PASS\",\"cases\":%d,\"checksum\":\"%016" PRIx64 "\"}\n",
           CT_CASES, hash);
    return 0;
#endif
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
    const uint32_t key[8] = {
        0x03020100u, 0x07060504u, 0x0b0a0908u, 0x0f0e0d0cu,
        0x13121110u, 0x17161514u, 0x1b1a1918u, 0x1f1e1d1cu
    };
    const uint32_t nonce[3] = {0x09000000u, 0x4a000000u, 0x00000000u};
    uint8_t (*out)[64] = malloc(sizeof(uint8_t[BATCH_BLOCKS][64]));
    if (!out) return 2;

    for (int w = 0; w < WARMUP_ITERS; ++w) {
        for (uint32_t b = 0; b < BATCH_BLOCKS; ++b) {
            strassen_chacha20_block(key, b, nonce, out[b]);
        }
    }

    uint64_t times[BENCH_ITERS];
    for (int it = 0; it < BENCH_ITERS; ++it) {
        uint64_t t0 = now_ns();
        for (uint32_t b = 0; b < BATCH_BLOCKS; ++b) {
            strassen_chacha20_block(key, b, nonce, out[b]);
        }
        times[it] = now_ns() - t0;
    }

    qsort(times, BENCH_ITERS, sizeof(uint64_t), cmp_u64);
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    uint64_t checksum = fnv1a_bytes(&out[0][0], (size_t)BATCH_BLOCKS * 64);

    printf("{\"mode\":\"bench\",\"status\":\"PASS\",\"blocks\":%d,"
           "\"median_ns\":%llu,\"min_ns\":%llu,\"max_ns\":%llu,\"peak_rss_kb\":%ld,\"checksum\":\"%016" PRIx64 "\"}\n",
           BATCH_BLOCKS,
           (unsigned long long)times[BENCH_ITERS / 2],
           (unsigned long long)times[0],
           (unsigned long long)times[BENCH_ITERS - 1],
           ru.ru_maxrss,
           checksum);
    free(out);
    return 0;
}

static int run_callgrind(void) {
    const uint32_t key[8] = {
        0x03020100u, 0x07060504u, 0x0b0a0908u, 0x0f0e0d0cu,
        0x13121110u, 0x17161514u, 0x1b1a1918u, 0x1f1e1d1cu
    };
    const uint32_t nonce[3] = {0x09000000u, 0x4a000000u, 0x00000000u};
    uint8_t (*out)[64] = malloc(sizeof(uint8_t[BATCH_BLOCKS][64]));
    if (!out) return 2;

    for (uint32_t b = 0; b < BATCH_BLOCKS; ++b) {
        strassen_chacha20_block(key, b, nonce, out[b]);
    }
    uint64_t checksum = fnv1a_bytes(&out[0][0], (size_t)BATCH_BLOCKS * 64);
    printf("{\"mode\":\"callgrind\",\"blocks\":%d,\"checksum\":\"%016" PRIx64 "\"}\n",
           BATCH_BLOCKS, checksum);
    free(out);
    return 0;
}

int main(int argc, char **argv) {
    const char *mode = (argc >= 2) ? argv[1] : "--mode=verify";
    if (strcmp(mode, "--mode=verify") == 0) return run_verify();
    if (strcmp(mode, "--mode=bench") == 0) return run_bench();
    if (strcmp(mode, "--mode=callgrind") == 0) return run_callgrind();
    if (strcmp(mode, "--mode=ct") == 0) return run_ct();
    fprintf(stderr, "Usage: %s [--mode=verify|--mode=bench|--mode=callgrind|--mode=ct]\n", argv[0]);
    return 2;
}
