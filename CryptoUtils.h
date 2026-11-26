#pragma once
#include <cstdint>
#include <type_traits>

//将uint 转化为uint8 默认大端方式
template<typename UINTX>
void uint_to_bytes(uint8_t *dst, const UINTX *src, size_t srcSize, bool big = true) {
    static_assert(std::is_unsigned<UINTX>::value, "UINTX must be unsigned");
    if (!dst || !src) return;
    size_t dPos = 0;
    size_t tSize = sizeof(UINTX);
    //遍历所有的UINTX
    for (size_t i = 0; i < srcSize; ++i) {
        for (size_t j = 0; j < tSize; ++j) {
            //不依赖机器的大小端
            size_t shift = 8 * (big ? tSize - 1 - j : j);
            dst[dPos++] = static_cast<uint8_t>(src[i] >> shift);
        }
    }
}

//uint8 转uint 默认大端方式
template<typename UINTX>
void bytes_to_uint(UINTX *dst, const uint8_t *src, size_t srcSize, bool big = true) {
    static_assert(std::is_unsigned<UINTX>::value, "UINTX must be unsigned");
    if (!dst || !src) return;
    size_t dPos = 0;
    size_t tSize = sizeof(UINTX);
    //遍历所有的uint8_t
    for (size_t i = 0; i < srcSize; i += tSize) {
        const uint8_t *p = src + i;
        //每tSize个uint_t 组成一个 UINTX
        UINTX x = 0;
        for (size_t j = 0; j < tSize; ++j) {
            //必须不依赖机器的大小端
            size_t shift = 8 * (big ? tSize - 1 - j : j);
            x |= static_cast<UINTX>(p[j]) << shift;
        }
        dst[dPos++] = x;
    }
}

//异或操作
template<typename UINTX>
static void uintx_xor(UINTX *C, const UINTX *A, const UINTX *B, uint32_t size) {
    static_assert(std::is_unsigned<UINTX>::value, "UINTX must be unsigned");
    for (size_t i = 0; i < size; ++i) {
        C[i] = A[i] ^ B[i];
    }
}
