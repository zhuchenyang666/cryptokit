#include "rc6.h"
#include "../CryptoUtils.h"

constexpr uint32_t P32 = 0xB7E15163; // Odd((e - 2) * 2^32)，与 RC5 相同
constexpr uint32_t Q32 = 0x9E3779B9; // Odd((φ - 1) * 2^32)

//循环左移
static uint32_t rotl32(uint32_t x, uint32_t n) {
    n %= 32;
    if (n == 0) {
        return x;
    }
    return (x << n) | (x >> (32 - n));
}

//循环右移
static uint32_t rotr32(uint32_t x, uint32_t n) {
    n %= 32;
    if (n == 0) {
        return x;
    }
    return (x >> n) | (x << (32 - n));
}

static uint32_t F(uint32_t x) {
    //f(x) = (x * (2x + 1)) <<< lg w
    return rotl32(x * (2 * x + 1), 5);
}

//核心：生成轮密钥
void RC6_GenRK(uint32_t RK[44], const uint8_t MK[16]) {
    //密钥按小端装入L0~L3
    uint32_t L[4]{};
    bytes_to_uint(L, MK, 16, false);

    //魔数初始化
    RK[0] = P32;
    for (size_t i = 1; i < 44; ++i) {
        RK[i] = RK[i - 1] + Q32;
    }

    //混洗
    uint32_t A = 0, B = 0;
    uint32_t i = 0, j = 0;
    for (size_t k = 0; k < 132; ++k) {
        A = RK[i] = rotl32(RK[i] + A + B, 3);
        B = L[j] = rotl32(L[j] + A + B, A + B);
        i = (i + 1) % 44;
        j = (j + 1) % 4;
    }
}


void RC6_RKBlockCrypt(uint8_t outData[16], uint8_t type, const uint8_t inData[16],
                      const uint32_t RK[44]) {
    if (!outData || !inData || !RK) return;

    uint32_t buf[4]{};
    bytes_to_uint(buf, inData, 16, false);

    uint32_t &A = buf[0], &B = buf[1], &C = buf[2], &D = buf[3];

    //加密
    if (type == 0x00) {
        B += RK[0];
        D += RK[1];

        for (size_t i = 1; i < 21; ++i) {
            uint32_t t = F(B), u = F(D);

            A = rotl32(A ^ t, u) + RK[2 * i];
            C = rotl32(C ^ u, t) + RK[2 * i + 1];

            // //不易出错
            // uint32_t a2 = B;
            // uint32_t b2 = C;
            // uint32_t c2 = D;
            // uint32_t d2 = A;
            // A = a2, B = b2, C = c2, D = d2;

            //快捷方法
            uint32_t temp = A;
            A = B;
            B = C;
            C = D;
            D = temp;
        }

        A += RK[42];
        C += RK[43];
    }
    //解密
    else {
        C -= RK[43];
        A -= RK[42];

        for (size_t i = 20; i >= 1; --i) {
            // //不易出错
            // uint32_t a2 = D;
            // uint32_t b2 = A;
            // uint32_t c2 = B;
            // uint32_t d2 = C;
            // A = a2, B = b2, C = c2, D = d2;

            //快捷方法
            uint32_t temp = D;
            D = C;
            C = B;
            B = A;
            A = temp;

            uint32_t t = F(B), u = F(D);

            C = rotr32(C - RK[2 * i + 1], t) ^ u;
            A = rotr32(A - RK[2 * i], u) ^ t;
        }

        D -= RK[1];
        B -= RK[0];
    }
    // buf[0] = A, buf[1] = B, buf[2] = C, buf[4] = D;
    uint_to_bytes(outData, buf, 4, false);
}

void RC6_MKBlockCrypt(uint8_t outData[16], uint8_t type, const uint8_t inData[16],
                      const uint8_t MK[16]) {
    uint32_t RK[44]{};

    RC6_GenRK(RK, MK);
    RC6_RKBlockCrypt(outData, type, inData, RK);
}
