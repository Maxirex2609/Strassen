#include <stddef.h>
#include <stdint.h>

void strassen_radix_sort_u32(
    uint32_t * restrict data,
    size_t n,
    uint32_t * restrict scratch
) {
    if (n <= 1) return;

    uint32_t h0[256] = {0};
    uint32_t h1[256] = {0};
    uint32_t h2[256] = {0};
    uint32_t h3[256] = {0};

    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        uint32_t v0 = data[i];
        uint32_t v1 = data[i + 1];
        uint32_t v2 = data[i + 2];
        uint32_t v3 = data[i + 3];
        h0[v0 & 0xFFu]++; h1[(v0 >> 8) & 0xFFu]++; h2[(v0 >> 16) & 0xFFu]++; h3[v0 >> 24]++;
        h0[v1 & 0xFFu]++; h1[(v1 >> 8) & 0xFFu]++; h2[(v1 >> 16) & 0xFFu]++; h3[v1 >> 24]++;
        h0[v2 & 0xFFu]++; h1[(v2 >> 8) & 0xFFu]++; h2[(v2 >> 16) & 0xFFu]++; h3[v2 >> 24]++;
        h0[v3 & 0xFFu]++; h1[(v3 >> 8) & 0xFFu]++; h2[(v3 >> 16) & 0xFFu]++; h3[v3 >> 24]++;
    }
    for (; i < n; ++i) {
        uint32_t v = data[i];
        h0[v & 0xFFu]++;
        h1[(v >> 8) & 0xFFu]++;
        h2[(v >> 16) & 0xFFu]++;
        h3[v >> 24]++;
    }

    uint32_t *hists[4] = {h0, h1, h2, h3};
    uint32_t *src = data;
    uint32_t *dst = scratch;

    for (unsigned int pass = 0; pass < 4u; ++pass) {
        uint32_t *h = hists[pass];
        int skip = 0;
        uint32_t sum = 0;
        for (size_t b = 0; b < 256; ++b) {
            uint32_t c = h[b];
            if ((size_t)c == n) {
                skip = 1;
                break;
            }
            h[b] = sum;
            sum += c;
        }
        if (skip) continue;

        unsigned int shift = pass * 8u;
        size_t j = 0;
        for (; j + 4 <= n; j += 4) {
            uint32_t v0 = src[j];
            uint32_t v1 = src[j + 1];
            uint32_t v2 = src[j + 2];
            uint32_t v3 = src[j + 3];
            dst[h[(v0 >> shift) & 0xFFu]++] = v0;
            dst[h[(v1 >> shift) & 0xFFu]++] = v1;
            dst[h[(v2 >> shift) & 0xFFu]++] = v2;
            dst[h[(v3 >> shift) & 0xFFu]++] = v3;
        }
        for (; j < n; ++j) {
            uint32_t v = src[j];
            dst[h[(v >> shift) & 0xFFu]++] = v;
        }

        uint32_t *tmp = src;
        src = dst;
        dst = tmp;
    }

    if (src != data) {
        for (size_t k = 0; k < n; ++k) {
            data[k] = src[k];
        }
    }
}
