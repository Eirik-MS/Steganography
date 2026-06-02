#include "stego.h"

#include <stddef.h>
#include <string.h>

static size_t lsb_per_byte(int k) {
    if (k <= 0) return 0;
    if (k == 8) return 1;
    return (size_t)((8 + k - 1) / k);
}

size_t stego_lsb_capacity_bytes(const BMPImage_t *image, int k) {
    if (image == NULL || image->pixel == NULL || k <= 0) return 0;
    return ((size_t)image->infoHeader.biSizeImage * (size_t)k) / 8U;
}

static void put_little_endian_u16(BMPFileHeader_t *header, size_t byte_offset, uint16_t value) {
    unsigned char *raw = (unsigned char *)header;
    raw[byte_offset + 0] = (unsigned char)(value & 0x00FFU);
    raw[byte_offset + 1] = (unsigned char)((value >> 8) & 0x00FFU);
}

int stego_embed_bytes(BMPImage_t *carrier, const uint8_t *payload, size_t payload_len, int k, uint16_t seed, uint16_t order) {
    if (carrier == NULL || carrier->pixel == NULL || payload == NULL) return -1;
    if (k != 8 && (k < 2 || k > 10)) return -1;

    size_t bits_per_byte = lsb_per_byte(k);
    if (bits_per_byte == 0) return -1;

    size_t needed_bits = payload_len * 8U;
    size_t available_bits = (size_t)carrier->infoHeader.biSizeImage * bits_per_byte;
    if (available_bits < needed_bits) return -1;

    size_t bit_idx = 0;
    for (size_t i = 0; i < payload_len; ++i) {
        for (int b = 7; b >= 0; --b) {
            uint8_t bit = (payload[i] >> b) & 1U;
            size_t carrier_byte = bit_idx / bits_per_byte;
            size_t bit_in_group = bit_idx % bits_per_byte;
            uint8_t mask = (uint8_t)(1U << bit_in_group);
            carrier->pixel[carrier_byte] = (uint8_t)((carrier->pixel[carrier_byte] & ~mask) | (bit ? mask : 0U));
            bit_idx++;
        }
    }

    put_little_endian_u16(&carrier->fileHeader, 6, seed);
    put_little_endian_u16(&carrier->fileHeader, 8, order);
    return 0;
}

int stego_extract_bytes(const BMPImage_t *carrier, uint8_t *payload, size_t payload_len, int k, uint16_t *seed, uint16_t *order) {
    if (carrier == NULL || carrier->pixel == NULL || payload == NULL) return -1;
    size_t bits_per_byte = lsb_per_byte(k);
    if (bits_per_byte == 0) return -1;

    size_t needed_bits = payload_len * 8U;
    size_t available_bits = (size_t)carrier->infoHeader.biSizeImage * bits_per_byte;
    if (available_bits < needed_bits) return -1;

    size_t bit_idx = 0;
    for (size_t i = 0; i < payload_len; ++i) {
        uint8_t value = 0;
        for (int b = 7; b >= 0; --b) {
            size_t carrier_byte = bit_idx / bits_per_byte;
            size_t bit_in_group = bit_idx % bits_per_byte;
            uint8_t bit = (carrier->pixel[carrier_byte] >> bit_in_group) & 1U;
            value |= (uint8_t)(bit << b);
            bit_idx++;
        }
        payload[i] = value;
    }

    if (seed != NULL) *seed = carrier->fileHeader.__bfReserved1;
    if (order != NULL) *order = carrier->fileHeader.__bfReserved2;
    return 0;
}

