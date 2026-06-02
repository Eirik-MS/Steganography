#include "prng.h"

static int64_t g_seed;

void prng_set_seed(int64_t s) {
    g_seed = (s ^ 0x5DEECE66DL) & ((1LL << 48) - 1);
}

uint8_t prng_next_char(void) {
    g_seed = (g_seed * 0x5DEECE66DL + 0xBL) & ((1LL << 48) - 1);
    return (uint8_t)(g_seed >> 40);
}

void prng_fill_bytes(uint8_t *out, size_t len) {
    if (out == NULL) return;
    for (size_t i = 0; i < len; ++i) {
        out[i] = prng_next_char();
    }
}

