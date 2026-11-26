#pragma once
#include <cstdint>
constexpr uint32_t SHA1_DIGEST_SIZE = 20;
constexpr uint32_t SHA256_DIGEST_SIZE = 32;
constexpr uint32_t SHA384_DIGEST_SIZE = 48;
constexpr uint32_t SHA512_DIGEST_SIZE = 64;
constexpr uint32_t SM3_DIGEST_SIZE = 32;

void SHA1_Digest(uint8_t outData[SHA1_DIGEST_SIZE], const uint8_t *inData, size_t inSize);

void SHA256_Digest(uint8_t outData[SHA256_DIGEST_SIZE], const uint8_t *inData, size_t inSize);

void SHA384_Digest(uint8_t outData[SHA384_DIGEST_SIZE], const uint8_t *inData, size_t inSize);

void SHA512_Digest(uint8_t outData[SHA512_DIGEST_SIZE], const uint8_t *inData, size_t inSize);

void SM3_Digest(uint8_t outData[SM3_DIGEST_SIZE], const uint8_t *inData, size_t inSize);
