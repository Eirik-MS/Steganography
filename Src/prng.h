#pragma once

#include <stddef.h>
#include <stdint.h>

void prng_set_seed(int64_t s);
uint8_t prng_next_char(void);
void prng_fill_bytes(uint8_t *out, size_t len);

