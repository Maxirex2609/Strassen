#include <stddef.h>
#include <stdint.h>

static const char B64_TABLE[64] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

size_t strassen_base64_encode(
    const uint8_t * restrict src,
    size_t len,
    char * restrict dst
) {
    size_t i = 0;
    size_t o = 0;

    while (i + 3 <= len) {
        uint32_t v = ((uint32_t)src[i] << 16) |
                     ((uint32_t)src[i + 1] << 8) |
                     (uint32_t)src[i + 2];
        dst[o + 0] = B64_TABLE[(v >> 18) & 0x3Fu];
        dst[o + 1] = B64_TABLE[(v >> 12) & 0x3Fu];
        dst[o + 2] = B64_TABLE[(v >> 6) & 0x3Fu];
        dst[o + 3] = B64_TABLE[v & 0x3Fu];
        i += 3;
        o += 4;
    }

    size_t rem = len - i;
    if (rem == 1) {
        uint32_t v = (uint32_t)src[i] << 16;
        dst[o + 0] = B64_TABLE[(v >> 18) & 0x3Fu];
        dst[o + 1] = B64_TABLE[(v >> 12) & 0x3Fu];
        dst[o + 2] = '=';
        dst[o + 3] = '=';
        o += 4;
    } else if (rem == 2) {
        uint32_t v = ((uint32_t)src[i] << 16) | ((uint32_t)src[i + 1] << 8);
        dst[o + 0] = B64_TABLE[(v >> 18) & 0x3Fu];
        dst[o + 1] = B64_TABLE[(v >> 12) & 0x3Fu];
        dst[o + 2] = B64_TABLE[(v >> 6) & 0x3Fu];
        dst[o + 3] = '=';
        o += 4;
    }

    return o;
}
