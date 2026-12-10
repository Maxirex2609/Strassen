#include <stddef.h>
#include <stdint.h>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#endif

static uint32_t crc32c_scalar(uint32_t init_crc, const uint8_t *data, size_t len) {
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

#if defined(__x86_64__) || defined(_M_X64)
typedef uint64_t __attribute__((__may_alias__, __aligned__(1))) u64_ua;
typedef uint32_t __attribute__((__may_alias__, __aligned__(1))) u32_ua;

__attribute__((target("sse4.2")))
static uint32_t crc32c_sse42(uint32_t init_crc, const uint8_t *data, size_t len) {
    uint64_t crc = (uint64_t)(~init_crc);
    while (len > 0 && (((uintptr_t)data & 7u) != 0u)) {
        crc = (uint64_t)_mm_crc32_u8((uint32_t)crc, *data++);
        --len;
    }
    while (len >= 64) {
        const u64_ua *p = (const u64_ua *)data;
        crc = _mm_crc32_u64(crc, p[0]);
        crc = _mm_crc32_u64(crc, p[1]);
        crc = _mm_crc32_u64(crc, p[2]);
        crc = _mm_crc32_u64(crc, p[3]);
        crc = _mm_crc32_u64(crc, p[4]);
        crc = _mm_crc32_u64(crc, p[5]);
        crc = _mm_crc32_u64(crc, p[6]);
        crc = _mm_crc32_u64(crc, p[7]);
        data += 64;
        len -= 64;
    }
    while (len >= 8) {
        crc = _mm_crc32_u64(crc, *(const u64_ua *)data);
        data += 8;
        len -= 8;
    }
    if (len >= 4) {
        crc = (uint64_t)_mm_crc32_u32((uint32_t)crc, *(const u32_ua *)data);
        data += 4;
        len -= 4;
    }
    while (len > 0) {
        crc = (uint64_t)_mm_crc32_u8((uint32_t)crc, *data++);
        --len;
    }
    return ~(uint32_t)crc;
}
#endif

uint32_t strassen_crc32c(uint32_t init_crc, const uint8_t *data, size_t len) {
    if (len == 0) return init_crc;
#if defined(__x86_64__) || defined(_M_X64)
    if (__builtin_cpu_supports("sse4.2")) {
        return crc32c_sse42(init_crc, data, len);
    }
#endif
    return crc32c_scalar(init_crc, data, len);
}
