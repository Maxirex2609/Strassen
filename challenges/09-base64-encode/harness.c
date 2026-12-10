#define _POSIX_C_SOURCE 200809L
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

extern size_t strassen_base64_encode(
    const uint8_t * restrict src,
    size_t len,
    char * restrict dst
);

enum {
    BENCH_LEN = 393216, /* 384 KiB input -> 512 KiB Base64 output */
    WARMUP_ITERS = 5,
    BENCH_ITERS = 21
};

static const char REF_B64[64] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static size_t ref_base64_encode(const uint8_t *src, size_t len, char *dst) {
    size_t i = 0, o = 0;
    while (i + 3 <= len) {
        uint32_t v = ((uint32_t)src[i] << 16) |
                     ((uint32_t)src[i + 1] << 8) |
                     (uint32_t)src[i + 2];
        dst[o + 0] = REF_B64[(v >> 18) & 0x3Fu];
        dst[o + 1] = REF_B64[(v >> 12) & 0x3Fu];
        dst[o + 2] = REF_B64[(v >> 6) & 0x3Fu];
        dst[o + 3] = REF_B64[v & 0x3Fu];
        i += 3;
        o += 4;
    }
    size_t rem = len - i;
    if (rem == 1) {
        uint32_t v = (uint32_t)src[i] << 16;
        dst[o + 0] = REF_B64[(v >> 18) & 0x3Fu];
        dst[o + 1] = REF_B64[(v >> 12) & 0x3Fu];
        dst[o + 2] = '=';
        dst[o + 3] = '=';
        o += 4;
    } else if (rem == 2) {
        uint32_t v = ((uint32_t)src[i] << 16) | ((uint32_t)src[i + 1] << 8);
        dst[o + 0] = REF_B64[(v >> 18) & 0x3Fu];
        dst[o + 1] = REF_B64[(v >> 12) & 0x3Fu];
        dst[o + 2] = REF_B64[(v >> 6) & 0x3Fu];
        dst[o + 3] = '=';
        o += 4;
    }
    return o;
}

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static uint64_t fnv1a_bytes(const void *p, size_t n) {
    const uint8_t *b = (const uint8_t *)p;
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < n; ++i) {
        h ^= (uint64_t)b[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static void fill_bytes(uint8_t *buf, size_t len, uint64_t *seed) {
    for (size_t i = 0; i < len; ++i) {
        buf[i] = (uint8_t)(splitmix64(seed) & 0xFFu);
    }
}

static int verify_buf(const char *label, const uint8_t *in, size_t len, uint64_t *acc_hash) {
    size_t out_len = ((len + 2) / 3) * 4;
    if (len == 0) {
        size_t got_len = strassen_base64_encode(NULL, 0, NULL);
        if (got_len != 0) {
            fprintf(stderr, "FAIL (%s): expected 0, got %zu\n", label, got_len);
            return 1;
        }
        *acc_hash = (*acc_hash ^ 1ULL) * 1099511628211ULL;
        return 0;
    }

    /* Exact-sized heap buffers so ASan catches any 1-byte overread or overwrite */
    uint8_t *src = malloc(len);
    char *got = malloc(out_len);
    char *exp = malloc(out_len);
    if (!src || !got || !exp) {
        free(src); free(got); free(exp);
        return 2;
    }

    memcpy(src, in, len);
    memset(got, 0x5A, out_len);

    size_t exp_len = ref_base64_encode(src, len, exp);
    size_t got_len = strassen_base64_encode(src, len, got);

    int fail = 0;
    if (got_len != exp_len || memcmp(got, exp, exp_len) != 0) {
        fprintf(stderr, "FAIL (%s, len=%zu): got_len=%zu exp_len=%zu\n",
                label, len, got_len, exp_len);
        fail = 1;
    }

    *acc_hash ^= fnv1a_bytes(got, exp_len) + 0x9e3779b97f4a7c15ULL;
    free(src); free(got); free(exp);
    return fail;
}

static int run_verify(void) {
    uint64_t hash = 14695981039346656037ULL;
    size_t tests = 0;

    /* RFC 4648 Section 10 official test vectors */
    static const struct { const char *in; const char *out; } rfc[] = {
        {"", ""},
        {"f", "Zg=="},
        {"fo", "Zm8="},
        {"foo", "Zm9v"},
        {"foob", "Zm9vYg=="},
        {"fooba", "Zm9vYmE="},
        {"foobar", "Zm9vYmFy"},
    };
    for (size_t i = 0; i < sizeof(rfc) / sizeof(rfc[0]); ++i) {
        size_t len = strlen(rfc[i].in);
        size_t out_len = strlen(rfc[i].out);
        char buf[16];
        size_t got_len = strassen_base64_encode(
            len ? (const uint8_t *)rfc[i].in : NULL,
            len,
            out_len ? buf : NULL
        );
        if (got_len != out_len || (out_len && memcmp(buf, rfc[i].out, out_len) != 0)) {
            fprintf(stderr, "FAIL (RFC4648 #%zu): len=%zu got_len=%zu\n", i, len, got_len);
            return 1;
        }
        hash ^= fnv1a_bytes(rfc[i].out, out_len) + 0x9e3779b97f4a7c15ULL;
        tests++;
    }

    /* All lengths 0..96 (exact-sized allocations test SIMD loop boundaries under ASan) */
    uint64_t seed = 0x4241534536340909ULL;
    uint8_t small[96];
    for (size_t len = 0; len <= 96; ++len) {
        fill_bytes(small, len, &seed);
        if (verify_buf("sweep", small, len, &hash) != 0) return 1;
        tests++;
    }

    /* All 256 byte values, all-zero, all-0xFF */
    uint8_t all256[257];
    for (size_t i = 0; i < 256; ++i) all256[i] = (uint8_t)i;
    if (verify_buf("all-256", all256, 256, &hash) != 0) return 1;
    tests++;
    memset(all256, 0x00, sizeof(all256));
    if (verify_buf("all-zero", all256, 255, &hash) != 0) return 1;
    tests++;
    memset(all256, 0xFF, sizeof(all256));
    if (verify_buf("all-ff", all256, 257, &hash) != 0) return 1;
    tests++;

    /* Full benchmark-sized payload */
    uint8_t *big = malloc(BENCH_LEN);
    if (!big) return 2;
    fill_bytes(big, BENCH_LEN, &seed);
    if (verify_buf("full-384k", big, BENCH_LEN, &hash) != 0) {
        free(big);
        return 1;
    }
    tests++;
    free(big);

    printf("{\"mode\":\"verify\",\"status\":\"PASS\",\"tests\":%zu,\"checksum\":\"%016" PRIx64 "\"}\n",
           tests, hash);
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
    size_t out_len = ((size_t)BENCH_LEN + 2) / 3 * 4;
    uint8_t *src = malloc(BENCH_LEN);
    char *dst = malloc(out_len);
    if (!src || !dst) {
        free(src); free(dst);
        return 2;
    }

    uint64_t seed = 0xB34C409000000001ULL;
    fill_bytes(src, BENCH_LEN, &seed);

    size_t written = 0;
    for (int w = 0; w < WARMUP_ITERS; ++w) {
        written = strassen_base64_encode(src, BENCH_LEN, dst);
    }

    uint64_t times[BENCH_ITERS];
    for (int it = 0; it < BENCH_ITERS; ++it) {
        uint64_t t0 = now_ns();
        written = strassen_base64_encode(src, BENCH_LEN, dst);
        times[it] = now_ns() - t0;
    }
    if (written != out_len) {
        fprintf(stderr, "ERROR: unexpected encoded length %zu != %zu\n", written, out_len);
        free(src); free(dst);
        return 1;
    }

    qsort(times, BENCH_ITERS, sizeof(uint64_t), cmp_u64);
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    uint64_t checksum = fnv1a_bytes(dst, out_len);

    printf("{\"mode\":\"bench\",\"status\":\"PASS\",\"bytes\":%d,"
           "\"median_ns\":%llu,\"min_ns\":%llu,\"max_ns\":%llu,\"peak_rss_kb\":%ld,\"checksum\":\"%016" PRIx64 "\"}\n",
           BENCH_LEN,
           (unsigned long long)times[BENCH_ITERS / 2],
           (unsigned long long)times[0],
           (unsigned long long)times[BENCH_ITERS - 1],
           ru.ru_maxrss,
           checksum);

    free(src); free(dst);
    return 0;
}

static int run_callgrind(void) {
    size_t out_len = ((size_t)BENCH_LEN + 2) / 3 * 4;
    uint8_t *src = malloc(BENCH_LEN);
    char *dst = malloc(out_len);
    if (!src || !dst) {
        free(src); free(dst);
        return 2;
    }

    uint64_t seed = 0xB34C409000000001ULL;
    fill_bytes(src, BENCH_LEN, &seed);
    size_t written = strassen_base64_encode(src, BENCH_LEN, dst);

    uint64_t checksum = fnv1a_bytes(dst, written);
    printf("{\"mode\":\"callgrind\",\"bytes\":%d,\"checksum\":\"%016" PRIx64 "\"}\n",
           BENCH_LEN, checksum);

    free(src); free(dst);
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
