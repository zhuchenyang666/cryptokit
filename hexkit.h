#pragma once
#include <cstdint>

int hexToBytes(uint8_t *bytes, uint32_t *bSize, const char *hexStr, uint32_t hSize);

int bytesToHex(char *hexStr, uint32_t *hSize, const uint8_t *bytes, uint32_t bSize);
