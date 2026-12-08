#include <stddef.h>
#include <stdint.h>

#define MLKEM_Q 3329
#define MLKEM_QINV (-3327) /* q^-1 mod 2^16 = -3327 (mod 65536) */

static const int16_t ZETAS_MONT[128] = {
    -1044,  -758,  -359, -1517,  1493,  1422,   287,   202,
     -171,   622,  1577,   182,   962, -1202, -1474,  1468,
      573, -1325,   264,   383,  -829,  1458, -1602,  -130,
     -681,  1017,   732,   608, -1542,   411,  -205, -1571,
     1223,   652,  -552,  1015, -1293,  1491,  -282, -1544,
      516,    -8,  -320,  -666, -1618, -1162,   126,  1469,
     -853,   -90,  -271,   830,   107, -1421,  -247,  -951,
     -398,   961, -1508,  -725,   448, -1065,   677, -1275,
    -1103,   430,   555,   843, -1251,   871,  1550,   105,
      422,   587,   177,  -235,  -291,  -460,  1574,  1653,
     -246,   778,  1159,  -147,  -777,  1483,  -602,  1119,
    -1590,   644,  -872,   349,   418,   329,  -156,   -75,
      817,  1097,   603,   610,  1322, -1285, -1465,   384,
    -1215,  -136,  1218, -1335,  -874,   220, -1187, -1659,
    -1185, -1530, -1278,   794, -1510,  -854,  -870,   478,
     -108,  -308,   996,   991,   958, -1460,  1522,  1628
};

static inline int16_t montgomery_reduce(int32_t a) {
    int16_t t = (int16_t)((int16_t)a * MLKEM_QINV);
    return (int16_t)((a - (int32_t)t * MLKEM_Q) >> 16);
}

static inline int16_t fqmul(int16_t a, int16_t b) {
    return montgomery_reduce((int32_t)a * (int32_t)b);
}

static inline int16_t barrett_canonical(int16_t a) {
    const int32_t v = 20159; /* round(2^26 / 3329) */
    int32_t t = ((v * (int32_t)a + (1 << 25)) >> 26);
    int32_t r = (int32_t)a - t * MLKEM_Q;
    r += MLKEM_Q & (r >> 31);
    int32_t d = r - MLKEM_Q;
    r = d + (MLKEM_Q & (d >> 31));
    return (int16_t)r;
}

void strassen_mlkem_ntt(int16_t a[256]) {
    size_t k = 1;
    for (size_t len = 128; len >= 2; len >>= 1) {
        for (size_t start = 0; start < 256; start += 2 * len) {
            int16_t zeta = ZETAS_MONT[k++];
            for (size_t j = start; j < start + len; ++j) {
                int16_t t = fqmul(zeta, a[j + len]);
                int16_t u = a[j];
                a[j] = (int16_t)(u + t);
                a[j + len] = (int16_t)(u - t);
            }
        }
    }
    for (size_t i = 0; i < 256; ++i) {
        a[i] = barrett_canonical(a[i]);
    }
}
