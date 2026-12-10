#include <stddef.h>
#include <stdint.h>

void strassen_radix_sort_u32(
    uint32_t * restrict data,
    size_t n,
    uint32_t * restrict scratch
) {
    if (n <= 1) return;

    uint32_t *src = data;
    uint32_t *dst = scratch;

    for (size_t width = 1; width < n; width <<= 1) {
        for (size_t left = 0; left < n; left += 2 * width) {
            size_t rem = n - left;
            size_t mid = left + (rem < width ? rem : width);
            size_t right = left + (rem < 2 * width ? rem : 2 * width);

            size_t i = left;
            size_t j = mid;
            size_t k = left;
            while (i < mid && j < right) {
                if (src[i] <= src[j]) {
                    dst[k++] = src[i++];
                } else {
                    dst[k++] = src[j++];
                }
            }
            while (i < mid) dst[k++] = src[i++];
            while (j < right) dst[k++] = src[j++];
        }
        uint32_t *tmp = src;
        src = dst;
        dst = tmp;
    }

    if (src != data) {
        for (size_t i = 0; i < n; ++i) {
            data[i] = src[i];
        }
    }
}
