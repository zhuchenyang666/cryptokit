#pragma once
#include <cstdint>
static constexpr size_t RC6_BLOCK_SIZE = 16;
static constexpr uint32_t RC6_MK_SIZE = 16;
static constexpr uint32_t RC6_RK_SIZE = 44;

void RC6_GenRK(uint32_t RK[RC6_RK_SIZE], const uint8_t MK[RC6_MK_SIZE]);


void RC6_RKBlockCrypt(uint8_t outData[RC6_BLOCK_SIZE], uint8_t type, const uint8_t inData[RC6_BLOCK_SIZE],
                      const uint32_t RK[RC6_RK_SIZE]);

void RC6_MKBlockCrypt(uint8_t outData[RC6_BLOCK_SIZE], uint8_t type, const uint8_t inData[RC6_BLOCK_SIZE],
                      const uint8_t MK[RC6_MK_SIZE]);
