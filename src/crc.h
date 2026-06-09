#pragma once
#include <Arduino.h>

// 16-bit CRC functions (For the Header)
uint16_t dji_crc16_init(void);
uint16_t dji_crc16_update(uint16_t crc, const void *data, size_t data_len);
uint16_t dji_crc16_finalize(uint16_t crc);

// 32-bit CRC functions (For the Entire Frame)
uint32_t dji_crc32_init(void);
uint32_t dji_crc32_update(uint32_t crc, const void *data, size_t data_len);
uint32_t dji_crc32_finalize(uint32_t crc);