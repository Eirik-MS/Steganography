#pragma once

#include <stddef.h>
#include <stdint.h>

#include "bmp.h"

size_t stego_lsb_capacity_bytes(const BMPImage_t *image, int k);
int stego_embed_bytes(BMPImage_t *carrier, const uint8_t *payload, size_t payload_len, int k, uint16_t seed, uint16_t order);
int stego_extract_bytes(const BMPImage_t *carrier, uint8_t *payload, size_t payload_len, int k, uint16_t *seed, uint16_t *order);

