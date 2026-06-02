#pragma once

#include <stddef.h>
#include <stdint.h>

uint8_t mod257_add(uint8_t a, uint8_t b);
uint8_t mod257_sub(uint8_t a, uint8_t b);
uint8_t mod257_mul(uint8_t a, uint8_t b);
uint8_t mod257_pow(uint8_t base, unsigned exp);
uint8_t mod257_inv(uint8_t value);

void xor_with_table(uint8_t *data, const uint8_t *table, size_t len);

int share_generate_block(const uint8_t *secret, size_t secret_len, int k, int n, uint8_t **shares, size_t *share_len);
int share_recover_block(const uint8_t **shares, const int *share_ids, int k, size_t share_len, uint8_t *out_secret);

