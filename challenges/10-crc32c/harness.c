#define _POSIX_C_SOURCE 200809L
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

extern uint32_t strassen_crc32c(uint32_t init_crc, const uint8_t *data, size_t len);

enum {
    BENCH_LEN = 524288, /* 512 KiB */
    WARMUP_ITERS = 5,
    BENCH_ITERS = 21
};

static uint32_t ref_crc32c(uint32_t init_crc, const uint8_t *data, size_t len) {
    uint32_t crc = ~init_crc;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0x82F63B78u & mask);
        }
    }
    return ~crc;
}

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static void fill_bytes(uint8_t *buf, size_t len, uint64_t *seed) {
    for (size_t i = 0; i < len; ++i) {
        buf[i] = (uint8_t)(splitmix64(seed) & 0xFFu);
    }
}

static int check_case(
    const char *label, uint32_t init_crc, const uint8_t *data, size_t len,
    uint32_t expected, uint64_t *hash
) {
    uint32_t got = strassen_crc32c(init_crc, data, len);
    if (got != expected) {
        fprintf(stderr, "FAIL (%s, len=%zu): got=0x%08" PRIx32 " exp=0x%08" PRIx32 "\n",
                label, len, got, expected);
        return 1;
    }
    *hash = (*hash ^ (uint64_t)got) * 1099511628211ULL;
    return 0;
}

static int run_verify(void) {
    uint64_t hash = 14695981039346656037ULL;
    size_t tests = 0;

    /* Empty inputs (must not dereference NULL) */
    if (check_case("empty-0", 0u, NULL, 0, 0u, &hash) != 0) return 1;
    tests++;
    if (check_case("empty-init", 0x12345678u, NULL, 0, 0x12345678u, &hash) != 0) return 1;
    tests++;

    /* RFC 3720 Section B.4 official Castagnoli test vectors */
    const uint8_t kat_123[9] = {'1','2','3','4','5','6','7','8','9'};
    if (check_case("kat-123456789", 0u, kat_123, 9, 0xE3069283u, &hash) != 0) return 1;
    tests++;

    uint8_t kat32[32];
    memset(kat32, 0x00, 32);
    if (check_case("kat-32x00", 0u, kat32, 32, 0x8A9136AAu, &hash) != 0) return 1;
    tests++;

    memset(kat32, 0xFF, 32);
    if (check_case("kat-32xFF", 0u, kat32, 32, 0x62A8AB43u, &hash) != 0) return 1;
    tests++;

    for (size_t i = 0; i < 32; ++i) kat32[i] = (uint8_t)i;
    if (check_case("kat-asc32", 0u, kat32, 32, 0x46DD794Eu, &hash) != 0) return 1;
    tests++;

    for (size_t i = 0; i < 32; ++i) kat32[i] = (uint8_t)(31u - i);
    if (check_case("kat-desc32", 0u, kat32, 32, 0x113FDB5Cu, &hash) != 0) return 1;
    tests++;

    /* Exact-sized heap buffers across lengths 1..128 and unaligned offsets 0..7 */
    uint64_t seed = 0x4352433332431010ULL;
    for (size_t len = 1; len <= 128; ++len) {
        size_t off = len & 7u;
        uint8_t *raw = malloc(len + off);
        if (!raw) return 2;
        uint8_t *buf = raw + off;
        fill_bytes(buf, len, &seed);
        uint32_t init = (uint32_t)splitmix64(&seed);
        uint32_t exp = ref_crc32c(init, buf, len);
        int rc = check_case("sweep", init, buf, len, exp, &hash);
        free(raw);
        if (rc != 0) return 1;
        tests++;
    }

    /* Streaming / incremental composition check */
    uint8_t stream_buf[1024];
    fill_bytes(stream_buf, sizeof(stream_buf), &seed);
    uint32_t oneshot = ref_crc32c(0u, stream_buf, sizeof(stream_buf));
    uint32_t running = 0u;
    size_t pos = 0;
    const size_t chunks[] = {1, 3, 7, 8, 15, 31, 32, 63, 64, 127, 255, 418};
    for (size_t c = 0; c < sizeof(chunks) / sizeof(chunks[0]); ++c) {
        running = strassen_crc32c(running, stream_buf + pos, chunks[c]);
        pos += chunks[c];
    }
    if (pos != sizeof(stream_buf) || running != oneshot) {
        fprintf(stderr, "FAIL (streaming): pos=%zu got=0x%08" PRIx32 " exp=0x%08" PRIx32 "\n",
                pos, running, oneshot);
        return 1;
    }
    hash = (hash ^ (uint64_t)running) * 1099511628211ULL;
    tests++;

    /* Full 512 KiB verification */
    uint8_t *big = malloc(BENCH_LEN);
    if (!big) return 2;
    fill_bytes(big, BENCH_LEN, &seed);
    uint32_t big_exp = ref_crc32c(0u, big, BENCH_LEN);
    int big_rc = check_case("full-512k", 0u, big, BENCH_LEN, big_exp, &hash);
    free(big);
    if (big_rc != 0) return 1;
    tests++;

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
    uint8_t *buf = malloc(BENCH_LEN);
    if (!buf) return 2;
    uint64_t seed = 0xB34C410000000001ULL;
    fill_bytes(buf, BENCH_LEN, &seed);

    uint32_t crc = 0u;
    for (int w = 0; w < WARMUP_ITERS; ++w) {
        crc = strassen_crc32c(0u, buf, BENCH_LEN);
    }

    uint64_t times[BENCH_ITERS];
    for (int it = 0; it < BENCH_ITERS; ++it) {
        uint64_t t0 = now_ns();
        crc = strassen_crc32c(0u, buf, BENCH_LEN);
        times[it] = now_ns() - t0;
    }

    qsort(times, BENCH_ITERS, sizeof(uint64_t), cmp_u64);
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);

    printf("{\"mode\":\"bench\",\"status\":\"PASS\",\"bytes\":%d,"
           "\"median_ns\":%llu,\"min_ns\":%llu,\"max_ns\":%llu,\"peak_rss_kb\":%ld,\"checksum\":\"%08" PRIx32 "\"}\n",
           BENCH_LEN,
           (unsigned long long)times[BENCH_ITERS / 2],
           (unsigned long long)times[0],
           (unsigned long long)times[BENCH_ITERS - 1],
           ru.ru_maxrss,
           crc);
    free(buf);
    return 0;
}

static int run_callgrind(void) {
    uint8_t *buf = malloc(BENCH_LEN);
    if (!buf) return 2;
    uint64_t seed = 0xB34C410000000001ULL;
    fill_bytes(buf, BENCH_LEN, &seed);

    uint32_t crc = strassen_crc32c(0u, buf, BENCH_LEN);
    printf("{\"mode\":\"callgrind\",\"bytes\":%d,\"checksum\":\"%08" PRIx32 "\"}\n",
           BENCH_LEN, crc);
    free(buf);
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
