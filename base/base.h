#pragma once
#include <cstdint>

int encode64(char *outData, uint32_t *outSize, const uint8_t *inData, uint32_t inSize);

int decode64(uint8_t *outData, uint32_t *outSize, const char *inData, uint32_t inSize);
