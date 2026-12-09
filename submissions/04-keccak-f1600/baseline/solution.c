#include <stddef.h>
#include <stdint.h>

static const uint64_t KECCAK_RC[24] = {
    0x0000000000000001ULL, 0x0000000000008082ULL,
    0x800000000000808aULL, 0x8000000080008000ULL,
    0x000000000000808bULL, 0x0000000080000001ULL,
    0x8000000080008081ULL, 0x8000000000008009ULL,
    0x000000000000008aULL, 0x0000000000000088ULL,
    0x0000000080008009ULL, 0x000000008000000aULL,
    0x000000008000808bULL, 0x800000000000008bULL,
    0x8000000000008089ULL, 0x8000000000008003ULL,
    0x8000000000008002ULL, 0x8000000000000080ULL,
    0x000000000000800aULL, 0x800000008000000aULL,
    0x8000000080008081ULL, 0x8000000000008080ULL,
    0x0000000080000001ULL, 0x8000000080008008ULL,
};

static const unsigned int KECCAK_ROT[25] = {
     0,  1, 62, 28, 27,
    36, 44,  6, 55, 20,
     3, 10, 43, 25, 39,
    41, 45, 15, 21,  8,
    18,  2, 61, 56, 14,
};

static inline uint64_t rotl64(uint64_t x, unsigned int r) {
    unsigned int s = r & 63u;
    return (x << s) | (x >> ((64u - s) & 63u));
}

void strassen_keccak_f1600(uint64_t state[25]) {
    uint64_t B[25];
    uint64_t C[5];
    uint64_t D[5];

    for (size_t round = 0; round < 24; ++round) {
        /* Theta */
        for (size_t x = 0; x < 5; ++x) {
            C[x] = state[x] ^ state[x + 5] ^ state[x + 10] ^ state[x + 15] ^ state[x + 20];
        }
        for (size_t x = 0; x < 5; ++x) {
            D[x] = C[(x + 4) % 5] ^ rotl64(C[(x + 1) % 5], 1u);
        }
        for (size_t y = 0; y < 5; ++y) {
            for (size_t x = 0; x < 5; ++x) {
                state[x + 5 * y] ^= D[x];
            }
        }

        /* Rho and Pi */
        for (size_t y = 0; y < 5; ++y) {
            for (size_t x = 0; x < 5; ++x) {
                size_t src = x + 5 * y;
                size_t dst_x = y;
                size_t dst_y = (2 * x + 3 * y) % 5;
                B[dst_x + 5 * dst_y] = rotl64(state[src], KECCAK_ROT[src]);
            }
        }

        /* Chi */
        for (size_t y = 0; y < 5; ++y) {
            for (size_t x = 0; x < 5; ++x) {
                size_t idx = x + 5 * y;
                state[idx] = B[idx] ^ ((~B[((x + 1) % 5) + 5 * y]) & B[((x + 2) % 5) + 5 * y]);
            }
        }

        /* Iota */
        state[0] ^= KECCAK_RC[round];
    }
}
