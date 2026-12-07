#include <stddef.h>
#include <stdint.h>

#define MLKEM_N 256
#define MLKEM_Q 3329

/* NIST FIPS 203 Algorithm 9 twiddle table: zeta^BitRev7(k) mod 3329, zeta = 17 */
static const int16_t MLKEM_ZETAS[128] = {
       1, 1729, 2580, 3289, 2642,  630, 1897,  848,
    1062, 1919,  193,  797, 2786, 3260,  569, 1746,
     296, 2447, 1339, 1476, 3046,   56, 2240, 1333,
    1426, 2094,  535, 2882, 2393, 2879, 1974,  821,
     289,  331, 3253, 1756, 1197, 2304, 2277, 2055,
     650, 1977, 2513,  632, 2865,   33, 1320, 1915,
    2319, 1435,  807,  452, 1438, 2868, 1534, 2402,
    2647, 2617, 1481,  648, 2474, 3110, 1227,  910,
      17, 2761,  583, 2649, 1637,  723, 2288, 1100,
    1409, 2662, 3281,  233,  756, 2156, 3015, 3050,
    1703, 1651, 2789, 1789, 1847,  952, 1461, 2687,
     939, 2308, 2437, 2388,  733, 2337,  268,  641,
    1584, 2298, 2037, 3220,  375, 2549, 2090, 1645,
    1063,  319, 2773,  757, 2099,  561, 2466, 2594,
    2804, 1092,  403, 1026, 1143, 2150, 2775,  886,
    1722, 1212, 1874, 1029, 2110, 2935,  885, 2154
};

static inline int16_t mod_q(int32_t x) {
    int32_t r = x % MLKEM_Q;
    if (r < 0) {
        r += MLKEM_Q;
    }
    return (int16_t)r;
}

void strassen_mlkem_ntt(int16_t a[256]) {
    size_t k = 1;
    for (size_t len = 128; len >= 2; len >>= 1) {
        for (size_t start = 0; start < MLKEM_N; start += 2 * len) {
            int32_t zeta = (int32_t)MLKEM_ZETAS[k++];
            for (size_t j = start; j < start + len; ++j) {
                int32_t t = (zeta * (int32_t)a[j + len]) % MLKEM_Q;
                if (t < 0) {
                    t += MLKEM_Q;
                }
                int32_t u = (int32_t)a[j];
                a[j] = mod_q(u + t);
                a[j + len] = mod_q(u - t);
            }
        }
    }
}
