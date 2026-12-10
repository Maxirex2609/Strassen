#define _POSIX_C_SOURCE 200809L
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

extern int strassen_utf8_validate(const uint8_t *data, size_t len);

enum {
    CORPUS_BYTES = 524288, /* 512 KiB mixed UTF-8 payload */
    WARMUP_ITERS = 5,
    BENCH_ITERS = 21
};

static int ref_utf8_validate(const uint8_t *data, size_t len) {
    size_t i = 0;
    while (i < len) {
        uint8_t b0 = data[i];
        if (b0 <= 0x7Fu) {
            i += 1;
        } else if (b0 >= 0xC2u && b0 <= 0xDFu) {
            if (i + 1 >= len || (data[i + 1] & 0xC0u) != 0x80u) return 0;
            i += 2;
        } else if (b0 == 0xE0u) {
            if (i + 2 >= len || data[i + 1] < 0xA0u || data[i + 1] > 0xBFu ||
                (data[i + 2] & 0xC0u) != 0x80u) return 0;
            i += 3;
        } else if ((b0 >= 0xE1u && b0 <= 0xECu) || b0 == 0xEEu || b0 == 0xEFu) {
            if (i + 2 >= len || (data[i + 1] & 0xC0u) != 0x80u ||
                (data[i + 2] & 0xC0u) != 0x80u) return 0;
            i += 3;
        } else if (b0 == 0xEDu) {
            if (i + 2 >= len || data[i + 1] < 0x80u || data[i + 1] > 0x9Fu ||
                (data[i + 2] & 0xC0u) != 0x80u) return 0;
            i += 3;
        } else if (b0 == 0xF0u) {
            if (i + 3 >= len || data[i + 1] < 0x90u || data[i + 1] > 0xBFu ||
                (data[i + 2] & 0xC0u) != 0x80u || (data[i + 3] & 0xC0u) != 0x80u) return 0;
            i += 4;
        } else if (b0 >= 0xF1u && b0 <= 0xF3u) {
            if (i + 3 >= len || (data[i + 1] & 0xC0u) != 0x80u ||
                (data[i + 2] & 0xC0u) != 0x80u || (data[i + 3] & 0xC0u) != 0x80u) return 0;
            i += 4;
        } else if (b0 == 0xF4u) {
            if (i + 3 >= len || data[i + 1] < 0x80u || data[i + 1] > 0x8Fu ||
                (data[i + 2] & 0xC0u) != 0x80u || (data[i + 3] & 0xC0u) != 0x80u) return 0;
            i += 4;
        } else {
            return 0;
        }
    }
    return 1;
}

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static void fill_valid_utf8(uint8_t *buf, size_t cap, uint64_t *seed, int dense_mb) {
    size_t i = 0;
    while (i < cap) {
        uint64_t r = splitmix64(seed);
        uint32_t pct = (uint32_t)(r % 100u);
        size_t rem = cap - i;
        if (!dense_mb && pct < 85u) {
            buf[i++] = (uint8_t)(0x20u + (r >> 8) % 95u);
        } else if ((dense_mb && pct < 30u) || (!dense_mb && pct < 92u)) {
            if (rem < 2) { buf[i++] = 'A'; continue; }
            uint32_t cp = 0x80u + (uint32_t)((r >> 16) % (0x7FFu - 0x80u + 1u));
            buf[i++] = (uint8_t)(0xC0u | (cp >> 6));
            buf[i++] = (uint8_t)(0x80u | (cp & 0x3Fu));
        } else if ((dense_mb && pct < 65u) || (!dense_mb && pct < 97u)) {
            if (rem < 3) { buf[i++] = 'B'; continue; }
            uint32_t cp = 0x800u + (uint32_t)((r >> 16) % (0xFFFFu - 0x800u + 1u));
            if (cp >= 0xD800u && cp <= 0xDFFFu) cp = 0x4E2Du;
            buf[i++] = (uint8_t)(0xE0u | (cp >> 12));
            buf[i++] = (uint8_t)(0x80u | ((cp >> 6) & 0x3Fu));
            buf[i++] = (uint8_t)(0x80u | (cp & 0x3Fu));
        } else {
            if (rem < 4) { buf[i++] = 'C'; continue; }
            uint32_t cp = 0x10000u + (uint32_t)((r >> 16) % (0x10FFFFu - 0x10000u + 1u));
            buf[i++] = (uint8_t)(0xF0u | (cp >> 18));
            buf[i++] = (uint8_t)(0x80u | ((cp >> 12) & 0x3Fu));
            buf[i++] = (uint8_t)(0x80u | ((cp >> 6) & 0x3Fu));
            buf[i++] = (uint8_t)(0x80u | (cp & 0x3Fu));
        }
    }
}

static int check_vec(const char *name, const uint8_t *buf, size_t len, uint64_t *hash) {
    int exp = ref_utf8_validate(buf, len);
    int got = strassen_utf8_validate(buf, len) ? 1 : 0;
    if (got != exp) {
        fprintf(stderr, "MISMATCH (%s, len=%zu): got=%d exp=%d\n", name, len, got, exp);
        return 1;
    }
    *hash = (*hash ^ (uint64_t)(got + 1)) * 1099511628211ULL;
    return 0;
}

static int run_verify(void) {
    uint64_t hash = 14695981039346656037ULL;
    size_t tests = 0;

    static const struct { const char *name; uint8_t bytes[8]; size_t len; } kvecs[] = {
        {"empty",        {0}, 0},
        {"ascii-1",      {'A'}, 1},
        {"nul-byte",     {0x00}, 1},
        {"u0080",        {0xC2, 0x80}, 2},
        {"u07ff",        {0xDF, 0xBF}, 2},
        {"u0800",        {0xE0, 0xA0, 0x80}, 3},
        {"ud7ff",        {0xED, 0x9F, 0xBF}, 3},
        {"ue000",        {0xEE, 0x80, 0x80}, 3},
        {"uffff",        {0xEF, 0xBF, 0xBF}, 3},
        {"u10000",       {0xF0, 0x90, 0x80, 0x80}, 4},
        {"u10ffff",      {0xF4, 0x8F, 0xBF, 0xBF}, 4},
        {"lone-cont-80", {0x80}, 1},
        {"lone-cont-bf", {0xBF}, 1},
        {"overlong-c0",  {0xC0, 0xAF}, 2},
        {"overlong-c1",  {0xC1, 0xBF}, 2},
        {"overlong-e0",  {0xE0, 0x9F, 0xBF}, 3},
        {"surrogate-lo", {0xED, 0xA0, 0x80}, 3},
        {"surrogate-hi", {0xED, 0xBF, 0xBF}, 3},
        {"overlong-f0",  {0xF0, 0x8F, 0xBF, 0xBF}, 4},
        {"too-large-f4", {0xF4, 0x90, 0x80, 0x80}, 4},
        {"invalid-f5",   {0xF5, 0x80, 0x80, 0x80}, 4},
        {"invalid-ff",   {0xFF}, 1},
        {"trunc-2",      {0xC2}, 1},
        {"trunc-3",      {0xE2, 0x82}, 2},
        {"trunc-4",      {0xF0, 0x9F, 0x98}, 3},
        {"extra-cont",   {0xC2, 0x80, 0x80}, 3},
    };

    for (size_t i = 0; i < sizeof(kvecs) / sizeof(kvecs[0]); ++i) {
        if (check_vec(kvecs[i].name, kvecs[i].bytes, kvecs[i].len, &hash) != 0) return 1;
        tests++;
        uint8_t padded[96];
        for (size_t pos = 29; pos <= 33; ++pos) {
            memset(padded, 'x', sizeof(padded));
            memcpy(padded + pos, kvecs[i].bytes, kvecs[i].len);
            if (check_vec(kvecs[i].name, padded, pos + kvecs[i].len + 32, &hash) != 0) return 1;
            tests++;
            if (check_vec(kvecs[i].name, padded, pos + kvecs[i].len, &hash) != 0) return 1;
            tests++;
        }
    }

    uint64_t seed = 0x5554463807070707ULL;
    uint8_t scratch[516];
    for (int t = 0; t < 64; ++t) {
        size_t len = (size_t)(splitmix64(&seed) % 513u);
        fill_valid_utf8(scratch, len, &seed, t & 1);
        if (check_vec("rand-valid", scratch, len, &hash) != 0) return 1;
        tests++;
        if (len > 0) {
            size_t pos = (size_t)(splitmix64(&seed) % len);
            scratch[pos] = (uint8_t)(0x80u + (splitmix64(&seed) % 128u));
            if (check_vec("rand-mut", scratch, len, &hash) != 0) return 1;
            tests++;
        }
    }

    uint8_t *corpus = malloc(CORPUS_BYTES);
    if (!corpus) return 2;
    fill_valid_utf8(corpus, CORPUS_BYTES, &seed, 0);
    if (check_vec("corpus-valid", corpus, CORPUS_BYTES, &hash) != 0) {
        free(corpus);
        return 1;
    }
    tests++;
    corpus[CORPUS_BYTES - 7] = 0xFFu;
    if (check_vec("corpus-corrupt-tail", corpus, CORPUS_BYTES, &hash) != 0) {
        free(corpus);
        return 1;
    }
    tests++;
    free(corpus);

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

static uint64_t bench_checksum(int res, size_t len) {
    uint64_t h = 14695981039346656037ULL;
    h ^= (uint64_t)(res ? 1u : 0u);
    h *= 1099511628211ULL;
    h ^= (uint64_t)len;
    h *= 1099511628211ULL;
    return h;
}

static int run_bench(void) {
    uint8_t *corpus = malloc(CORPUS_BYTES);
    if (!corpus) return 2;
    uint64_t seed = 0xB34C407000000001ULL;
    fill_valid_utf8(corpus, CORPUS_BYTES, &seed, 0);

    int res = 0;
    for (int w = 0; w < WARMUP_ITERS; ++w) {
        res = strassen_utf8_validate(corpus, CORPUS_BYTES);
    }

    uint64_t times[BENCH_ITERS];
    for (int it = 0; it < BENCH_ITERS; ++it) {
        uint64_t t0 = now_ns();
        res = strassen_utf8_validate(corpus, CORPUS_BYTES);
        times[it] = now_ns() - t0;
    }
    if (res != 1) {
        fprintf(stderr, "ERROR: expected valid UTF-8 corpus in bench\n");
        free(corpus);
        return 1;
    }

    qsort(times, BENCH_ITERS, sizeof(uint64_t), cmp_u64);
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    uint64_t checksum = bench_checksum(res, CORPUS_BYTES);

    printf("{\"mode\":\"bench\",\"status\":\"PASS\",\"bytes\":%d,"
           "\"median_ns\":%llu,\"min_ns\":%llu,\"max_ns\":%llu,\"peak_rss_kb\":%ld,\"checksum\":\"%016" PRIx64 "\"}\n",
           CORPUS_BYTES,
           (unsigned long long)times[BENCH_ITERS / 2],
           (unsigned long long)times[0],
           (unsigned long long)times[BENCH_ITERS - 1],
           ru.ru_maxrss,
           checksum);
    free(corpus);
    return 0;
}

static int run_callgrind(void) {
    uint8_t *corpus = malloc(CORPUS_BYTES);
    if (!corpus) return 2;
    uint64_t seed = 0xB34C407000000001ULL;
    fill_valid_utf8(corpus, CORPUS_BYTES, &seed, 0);

    int res = strassen_utf8_validate(corpus, CORPUS_BYTES);
    uint64_t checksum = bench_checksum(res, CORPUS_BYTES);
    printf("{\"mode\":\"callgrind\",\"bytes\":%d,\"checksum\":\"%016" PRIx64 "\"}\n",
           CORPUS_BYTES, checksum);
    free(corpus);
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
