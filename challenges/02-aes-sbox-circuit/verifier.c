#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_WIRES 4200
#define MAX_GATES 4096
#define MAX_NAME  48

typedef struct {
    char name[MAX_NAME];
    uint64_t val[4]; /* 256-bit truth table across inputs 0..255 */
    int depth;
    int and_depth;
    bool is_gate;
} Wire;

static Wire wires[MAX_WIRES];
static int num_wires = 0;
static int out_wire_idx[8] = {-1, -1, -1, -1, -1, -1, -1, -1};

static uint8_t gf_mul(uint8_t a, uint8_t b) {
    uint8_t p = 0;
    for (int i = 0; i < 8; ++i) {
        if (b & 1U) p ^= a;
        bool hi = (a & 0x80U) != 0;
        a <<= 1;
        if (hi) a ^= 0x1bU;
        b >>= 1;
    }
    return p;
}

static uint8_t gf_inv(uint8_t a) {
    if (a == 0) return 0;
    uint8_t r = 1, base = a;
    uint8_t exp = 254; /* a^254 = a^-1 in GF(2^8) */
    while (exp) {
        if (exp & 1U) r = gf_mul(r, base);
        base = gf_mul(base, base);
        exp >>= 1;
    }
    return r;
}

static uint8_t aes_sbox_ref(uint8_t x) {
    uint8_t s = gf_inv(x);
    uint8_t y = s ^ (uint8_t)((s << 1) | (s >> 7))
                  ^ (uint8_t)((s << 2) | (s >> 6))
                  ^ (uint8_t)((s << 3) | (s >> 5))
                  ^ (uint8_t)((s << 4) | (s >> 4))
                  ^ 0x63U;
    return y;
}

static int find_wire(const char *name) {
    for (int i = 0; i < num_wires; ++i) {
        if (strcmp(wires[i].name, name) == 0) return i;
    }
    return -1;
}

static bool valid_ident(const char *s) {
    if (!s || !s[0] || strlen(s) >= MAX_NAME) return false;
    if (strcmp(s, "0") == 0 || strcmp(s, "1") == 0) return true;
    if (!isalpha((unsigned char)s[0]) && s[0] != '_') return false;
    for (size_t i = 1; s[i]; ++i) {
        if (!isalnum((unsigned char)s[i]) && s[i] != '_') return false;
    }
    return true;
}

static void init_base_wires(void) {
    num_wires = 0;
    /* Constant 0 and 1 */
    strcpy(wires[num_wires].name, "0");
    memset(wires[num_wires].val, 0, sizeof(wires[num_wires].val));
    wires[num_wires].depth = 0;
    wires[num_wires].and_depth = 0;
    wires[num_wires].is_gate = false;
    num_wires++;

    strcpy(wires[num_wires].name, "1");
    memset(wires[num_wires].val, 0xFF, sizeof(wires[num_wires].val));
    wires[num_wires].depth = 0;
    wires[num_wires].and_depth = 0;
    wires[num_wires].is_gate = false;
    num_wires++;

    /* Primary inputs x0..x7 */
    for (int b = 0; b < 8; ++b) {
        snprintf(wires[num_wires].name, MAX_NAME, "x%d", b);
        memset(wires[num_wires].val, 0, sizeof(wires[num_wires].val));
        for (int i = 0; i < 256; ++i) {
            if ((i >> b) & 1) {
                wires[num_wires].val[i >> 6] |= (1ULL << (i & 63));
            }
        }
        wires[num_wires].depth = 0;
        wires[num_wires].and_depth = 0;
        wires[num_wires].is_gate = false;
        num_wires++;
    }
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <solution.circuit>\n", argv[0]);
        return 2;
    }

    /* Sanity check S-box math against FIPS 197 known test vectors */
    if (aes_sbox_ref(0x00) != 0x63 || aes_sbox_ref(0x01) != 0x7c ||
        aes_sbox_ref(0x53) != 0xed || aes_sbox_ref(0xff) != 0x16) {
        fprintf(stderr, "INTERNAL ERROR: FIPS 197 S-Box self-check failed\n");
        return 2;
    }

    FILE *fp = fopen(argv[1], "rb");
    if (!fp) {
        perror("fopen");
        return 2;
    }

    init_base_wires();

    char line[512];
    int line_no = 0;
    int gate_count = 0, and_count = 0, xor_count = 0, not_count = 0;
    uint64_t hash = 14695981039346656037ULL;

    while (fgets(line, sizeof(line), fp)) {
        line_no++;
        char *comment = strchr(line, '#');
        if (comment) *comment = '\0';

        char *tok[6] = {0};
        int ntok = 0;
        char *p = strtok(line, " \t\r\n");
        while (p && ntok < 6) {
            tok[ntok++] = p;
            p = strtok(NULL, " \t\r\n");
        }
        if (ntok == 0) continue;

        /* Hash canonical tokens */
        for (int t = 0; t < ntok; ++t) {
            for (const char *c = tok[t]; *c; ++c) {
                hash ^= (uint8_t)(*c);
                hash *= 1099511628211ULL;
            }
            hash ^= 0xFFU;
            hash *= 1099511628211ULL;
        }

        if (strcmp(tok[0], "OUT") == 0) {
            if (ntok != 3 || tok[1][0] != 'y' || tok[1][1] < '0' || tok[1][1] > '7' || tok[1][2] != '\0') {
                fprintf(stderr, "Line %d: Invalid OUT directive (expected: OUT y0..y7 <wire>)\n", line_no);
                fclose(fp);
                return 1;
            }
            int out_bit = tok[1][1] - '0';
            int widx = find_wire(tok[2]);
            if (widx < 0) {
                fprintf(stderr, "Line %d: Undefined wire '%s' in OUT\n", line_no, tok[2]);
                fclose(fp);
                return 1;
            }
            if (out_wire_idx[out_bit] != -1) {
                fprintf(stderr, "Line %d: Output y%d assigned more than once\n", line_no, out_bit);
                fclose(fp);
                return 1;
            }
            out_wire_idx[out_bit] = widx;
            continue;
        }

        if (ntok < 4 || strcmp(tok[1], "=") != 0) {
            fprintf(stderr, "Line %d: Syntax error (expected '<dst> = <OP> <in1> [in2]')\n", line_no);
            fclose(fp);
            return 1;
        }

        const char *dst = tok[0];
        const char *op = tok[2];

        if (!valid_ident(dst) || strcmp(dst, "0") == 0 || strcmp(dst, "1") == 0) {
            fprintf(stderr, "Line %d: Invalid destination wire name '%s'\n", line_no, dst);
            fclose(fp);
            return 1;
        }
        if (find_wire(dst) >= 0) {
            fprintf(stderr, "Line %d: Wire '%s' already defined (SSA single-assignment required)\n", line_no, dst);
            fclose(fp);
            return 1;
        }
        if (gate_count >= MAX_GATES || num_wires >= MAX_WIRES) {
            fprintf(stderr, "Line %d: Exceeded MAX_GATES (%d)\n", line_no, MAX_GATES);
            fclose(fp);
            return 1;
        }

        int a = find_wire(tok[3]);
        if (a < 0) {
            fprintf(stderr, "Line %d: Undefined input wire '%s'\n", line_no, tok[3]);
            fclose(fp);
            return 1;
        }

        Wire *w = &wires[num_wires++];
        strcpy(w->name, dst);
        w->is_gate = true;
        gate_count++;

        if (strcmp(op, "NOT") == 0) {
            if (ntok != 4) {
                fprintf(stderr, "Line %d: NOT takes 1 operand\n", line_no);
                fclose(fp);
                return 1;
            }
            for (int k = 0; k < 4; ++k) w->val[k] = ~wires[a].val[k];
            w->depth = wires[a].depth + 1;
            w->and_depth = wires[a].and_depth;
            not_count++;
        } else {
            if (ntok != 5) {
                fprintf(stderr, "Line %d: Binary gate '%s' takes 2 operands\n", line_no, op);
                fclose(fp);
                return 1;
            }
            int b = find_wire(tok[4]);
            if (b < 0) {
                fprintf(stderr, "Line %d: Undefined input wire '%s'\n", line_no, tok[4]);
                fclose(fp);
                return 1;
            }
            int d_max = wires[a].depth > wires[b].depth ? wires[a].depth : wires[b].depth;
            int ad_max = wires[a].and_depth > wires[b].and_depth ? wires[a].and_depth : wires[b].and_depth;
            w->depth = d_max + 1;

            if (strcmp(op, "XOR") == 0) {
                for (int k = 0; k < 4; ++k) w->val[k] = wires[a].val[k] ^ wires[b].val[k];
                w->and_depth = ad_max;
                xor_count++;
            } else if (strcmp(op, "XNOR") == 0) {
                for (int k = 0; k < 4; ++k) w->val[k] = ~(wires[a].val[k] ^ wires[b].val[k]);
                w->and_depth = ad_max;
                xor_count++;
            } else if (strcmp(op, "AND") == 0) {
                for (int k = 0; k < 4; ++k) w->val[k] = wires[a].val[k] & wires[b].val[k];
                w->and_depth = ad_max + 1;
                and_count++;
            } else if (strcmp(op, "OR") == 0) {
                for (int k = 0; k < 4; ++k) w->val[k] = wires[a].val[k] | wires[b].val[k];
                w->and_depth = ad_max + 1;
                and_count++;
            } else {
                fprintf(stderr, "Line %d: Unknown gate op '%s'\n", line_no, op);
                fclose(fp);
                return 1;
            }
        }
    }
    fclose(fp);

    int max_depth = 0, max_and_depth = 0;
    for (int b = 0; b < 8; ++b) {
        if (out_wire_idx[b] < 0) {
            fprintf(stderr, "FAIL: Missing OUT directive for y%d\n", b);
            return 1;
        }
        Wire *ow = &wires[out_wire_idx[b]];
        if (ow->depth > max_depth) max_depth = ow->depth;
        if (ow->and_depth > max_and_depth) max_and_depth = ow->and_depth;
    }

    for (int i = 0; i < 256; ++i) {
        uint8_t got = 0;
        for (int b = 0; b < 8; ++b) {
            int widx = out_wire_idx[b];
            uint64_t bit = (wires[widx].val[i >> 6] >> (i & 63)) & 1ULL;
            got |= (uint8_t)(bit << b);
        }
        uint8_t expected = aes_sbox_ref((uint8_t)i);
        if (got != expected) {
            fprintf(stderr, "FAIL: SBox(0x%02x) = 0x%02x, expected 0x%02x\n", i, got, expected);
            return 1;
        }
    }

    printf("{\"mode\":\"verify\",\"status\":\"PASS\",\"inputs_checked\":256,\"gate_count\":%d,\"and_count\":%d,\"xor_count\":%d,\"not_count\":%d,\"circuit_depth\":%d,\"and_depth\":%d,\"checksum\":\"%016llx\"}\n",
           gate_count, and_count, xor_count, not_count, max_depth, max_and_depth, (unsigned long long)hash);
    return 0;
}
