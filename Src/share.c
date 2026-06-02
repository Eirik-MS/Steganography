#include "share.h"

#include <stdlib.h>
#include <string.h>

static int to_field(uint8_t v) {
    return (int)v;
}

static uint8_t from_field(int v) {
    v %= 257;
    if (v < 0) v += 257;
    return (uint8_t)v;
}

uint8_t mod257_add(uint8_t a, uint8_t b) {
    return from_field(to_field(a) + to_field(b));
}

uint8_t mod257_sub(uint8_t a, uint8_t b) {
    return from_field(to_field(a) - to_field(b));
}

uint8_t mod257_mul(uint8_t a, uint8_t b) {
    return from_field(to_field(a) * to_field(b));
}

uint8_t mod257_pow(uint8_t base, unsigned exp) {
    uint32_t result = 1;
    uint32_t b = to_field(base);
    while (exp > 0) {
        if (exp & 1U) result = (result * b) % 257U;
        b = (b * b) % 257U;
        exp >>= 1U;
    }
    return (uint8_t)result;
}

uint8_t mod257_inv(uint8_t value) {
    /* 257 is prime, so a^(257-2) gives the inverse for non-zero a */
    return mod257_pow(value, 255U);
}

void xor_with_table(uint8_t *data, const uint8_t *table, size_t len) {
    if (data == NULL || table == NULL) return;
    for (size_t i = 0; i < len; ++i) {
        data[i] ^= table[i];
    }
}

int matrix_solve_mod257(int n, int A[10][11], uint8_t *out) {
    for (int col = 0; col < n; ++col) {
        int pivot = col;
        while (pivot < n && A[pivot][col] % 257 == 0) pivot++;
        if (pivot == n) return -1;
        if (pivot != col) {
            for (int j = col; j <= n; ++j) {
                int tmp = A[col][j];
                A[col][j] = A[pivot][j];
                A[pivot][j] = tmp;
            }
        }

        int pivot_val = A[col][col] % 257;
        if (pivot_val < 0) pivot_val += 257;
        uint8_t inv = mod257_inv((uint8_t)pivot_val);
        for (int j = col; j <= n; ++j) {
            A[col][j] = (int)from_field(A[col][j] * inv);
        }
        for (int row = 0; row < n; ++row) {
            if (row == col) continue;
            int factor = A[row][col] % 257;
            if (factor < 0) factor += 257;
            if (factor == 0) continue;
            for (int j = col; j <= n; ++j) {
                int val = A[row][j] - factor * A[col][j];
                val %= 257;
                if (val < 0) val += 257;
                A[row][j] = val;
            }
        }
    }
    for (int i = 0; i < n; ++i) out[i] = (uint8_t)A[i][n];
    return 0;
}

int share_generate_block(const uint8_t *secret, size_t secret_len, int k, int n, uint8_t **shares, size_t *share_len) {
    if (secret == NULL || shares == NULL || share_len == NULL) return -1;
    if (k < 2 || k > 10 || n < k) return -1;
    if (secret_len == 0 || secret_len % (size_t)k != 0) return -1;

    size_t groups = secret_len / (size_t)k;
    *share_len = groups;

    for (int i = 0; i < n; ++i) {
        shares[i] = malloc(groups);
        if (shares[i] == NULL) {
            for (int j = 0; j < i; ++j) free(shares[j]);
            return -1;
        }
    }

    for (size_t g = 0; g < groups; ++g) {
        const uint8_t *block = secret + g * (size_t)k;
        int coeffs[10] = {0};
        for (int i = 0; i < k; ++i) coeffs[i] = (int)block[i];

        /* Ensure no generated share equals 256 by adjusting first non-zero coefficient (a1..a_{k-1}) */
        while (1) {
            int found256 = 0;
            for (int x = 1; x <= n; ++x) {
                int acc = 0;
                int xp = 1;
                for (int i = 0; i < k; ++i) {
                    acc = (acc + coeffs[i] * xp) % 257;
                    xp = (xp * x) % 257;
                }
                if (acc == 256) { found256 = 1; break; }
            }
            if (!found256) break;
            /* find first non-zero coefficient among a1..a_{k-1} and decrement it by 1 modulo 257 */
            int idx = -1;
            for (int i = 1; i < k; ++i) {
                if (coeffs[i] != 0) { idx = i; break; }
            }
            if (idx == -1) {
                /* cannot adjust, fail */
                for (int j = 0; j < n; ++j) free(shares[j]);
                return -1;
            }
            coeffs[idx] = (coeffs[idx] + 257 - 1) % 257;
        }

        for (int x = 1; x <= n; ++x) {
            /* evaluate polynomial with final coeffs */
            int acc = 0;
            int xp = 1;
            for (int i = 0; i < k; ++i) {
                acc = (acc + coeffs[i] * xp) % 257;
                xp = (xp * x) % 257;
            }
            if (acc < 0) acc += 257;
            shares[x - 1][g] = (uint8_t)acc; /* acc guaranteed != 256 */
        }
    }

    return 0;
}

int share_recover_block(const uint8_t **shares, const int *share_ids, int k, size_t share_len, uint8_t *out_secret) {
    if (shares == NULL || share_ids == NULL || out_secret == NULL) return -1;
    if (k < 2 || k > 10 || share_len == 0) return -1;

    for (size_t g = 0; g < share_len; ++g) {
        int A[10][11] = {0};
        for (int row = 0; row < k; ++row) {
            int x = share_ids[row];
            int power = 1;
            for (int col = 0; col < k; ++col) {
                A[row][col] = power;
                power = (power * x) % 257;
            }
            A[row][k] = shares[row][g];
        }
        uint8_t coeffs[10] = {0};
        if (matrix_solve_mod257(k, A, coeffs) != 0) return -1;
        memcpy(out_secret + g * (size_t)k, coeffs, (size_t)k);
    }

    return 0;
}
