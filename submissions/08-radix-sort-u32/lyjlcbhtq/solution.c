#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { DIGITS = 4, BINS = 256, BLOCK = 8 };

/* Character accesses let little-endian targets load just the byte needed. */
static inline unsigned digit(const uint32_t *key, unsigned d)
{
#if CHAR_BIT == 8 && (defined(_WIN32) || \
    (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__))
    return ((const unsigned char *)key)[d];
#else
    return (*key >> (8 * d)) & 255u;
#endif
}

static void histogram(const uint32_t *restrict src, size_t n,
                      uint16_t h[restrict DIGITS][BINS])
{
    memset(h, 0, DIGITS * sizeof *h);
    size_t i = 0;
    for (; i < n - n % BLOCK; i += BLOCK) {
        for (unsigned j = 0; j < BLOCK; ++j) {
            const uint32_t *p = src + i + j;
            ++h[0][digit(p, 0)];
            ++h[1][digit(p, 1)];
            ++h[2][digit(p, 2)];
            ++h[3][digit(p, 3)];
        }
    }
    for (; i < n; ++i)
        for (unsigned d = 0; d < DIGITS; ++d)
            ++h[d][digit(src + i, d)];
}

static void distribute(const uint32_t *restrict src, uint32_t *restrict dst,
                       size_t n, unsigned d, uint16_t *restrict pos)
{
    size_t i = 0;
    for (; i < n - n % BLOCK; i += BLOCK) {
        for (unsigned j = 0; j < BLOCK; ++j) {
            const uint32_t *p = src + i + j;
            dst[pos[digit(p, d)]++] = *p;
        }
    }
    for (; i < n; ++i)
        dst[pos[digit(src + i, d)]++] = src[i];
}

void strassen_radix_sort_u32(uint32_t *restrict data, size_t n,
                             uint32_t *restrict scratch)
{
    if (n < 2)
        return;
    if (n < 32) {
        for (size_t i = 1; i < n; ++i) {
            uint32_t x = data[i];
            size_t j = i;
            while (j && data[j - 1] > x) {
                data[j] = data[j - 1];
                --j;
            }
            data[j] = x;
        }
        return;
    }

    /* Only valid destination indices, 0 through n - 1, need to fit.
       Use one full-width row at a time when they no longer fit in 16 bits. */
    union {
        uint16_t small[DIGITS][BINS];
        size_t large[BINS];
    } bins;
    const int compact = n - 1 <= UINT16_MAX;
    if (compact)
        histogram(data, n, bins.small);

    uint32_t *src = data, *dst = scratch;
    for (unsigned d = 0; d < DIGITS; ++d) {
        size_t total = 0;
        if (compact) {
            uint16_t *pos = bins.small[d];
            /* This bin is nonempty. Its count matches n modulo 2^16
               only if every key belongs to it, even when n wraps to 0. */
            if (pos[digit(src, d)] == (uint16_t)n)
                continue;
            for (unsigned b = 0; b < BINS; ++b) {
                uint16_t count = pos[b];
                pos[b] = (uint16_t)total;
                total += count;
            }
            distribute(src, dst, n, d, pos);
        } else {
            size_t *pos = bins.large;
            memset(pos, 0, sizeof bins.large);
            for (size_t i = 0; i < n; ++i)
                ++pos[digit(src + i, d)];
            if (pos[digit(src, d)] == n)
                continue;
            for (unsigned b = 0; b < BINS; ++b) {
                size_t count = pos[b];
                pos[b] = total;
                total += count;
            }
            for (size_t i = 0; i < n; ++i)
                dst[pos[digit(src + i, d)]++] = src[i];
        }
        uint32_t *tmp = src;
        src = dst;
        dst = tmp;
    }
    if (src != data)
        memcpy(data, src, n * sizeof *data);
}
