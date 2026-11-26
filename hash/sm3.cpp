#include <cstring>
#include "hash.h"
#include <stdexcept>
#include "../CryptoUtils.h"

// ---------------------------------------------------------------------------
// 初始值 IV：8 个 32 bit 字
// ---------------------------------------------------------------------------
constexpr uint32_t H[8] = {
    0x7380166F,
    0x4914B2B9,
    0x172442D7,
    0xDA8A0600,
    0xA96F30BC,
    0x163138AA,
    0xE38DEE4D,
    0xB0FB0E4E,
};

// ---------------------------------------------------------------------------
// 常量 T_j：前 16 轮与后 48 轮各用一个值
// T_j = 0x79CC4519  (0 <= j <= 15)
// T_j = 0x7A879D8A  (16 <= j <= 63)
// ---------------------------------------------------------------------------
constexpr uint32_t T_0_15 = 0x79CC4519;
constexpr uint32_t T_16_63 = 0x7A879D8A;

static uint32_t rotl32(uint32_t x, uint32_t n) {
    if (n == 0) {
        return x;
    }
    return (x << n) | (x >> (32 - n));
}

// ---------------------------------------------------------------------------
// 布尔函数 FF_j / GG_j
// FF_j(X,Y,Z) = X ⊕ Y ⊕ Z                      (0 <= j <= 15)
// FF_j(X,Y,Z) = (X ∧ Y) ∨ (X ∧ Z) ∨ (Y ∧ Z)    (16 <= j <= 63)
// GG_j(X,Y,Z) = X ⊕ Y ⊕ Z                      (0 <= j <= 15)
// GG_j(X,Y,Z) = (X ∧ Y) ∨ (¬X ∧ Z)             (16 <= j <= 63)
// ---------------------------------------------------------------------------

static uint32_t FF(uint32_t j, uint32_t x, uint32_t y, uint32_t z) {
    return j <= 15 ? x ^ y ^ z : (x & y) | (x & z) | (y & z);
}

static uint32_t GG(uint32_t j, uint32_t x, uint32_t y, uint32_t z) {
    return j <= 15 ? x ^ y ^ z : (x & y) | (~x & z);
}

// ---------------------------------------------------------------------------
// 置换函数
// P0(X) = X ⊕ (X <<< 9) ⊕ (X <<< 17)   压缩函数用
// P1(X) = X ⊕ (X <<< 15) ⊕ (X <<< 23)  消息扩展用
// ---------------------------------------------------------------------------

static uint32_t P0(uint32_t x) {
    return x ^ rotl32(x, 9) ^ rotl32(x, 17);
}

static uint32_t P1(uint32_t x) {
    return x ^ rotl32(x, 15) ^ rotl32(x, 23);
}


//单轮消息处理
static void messageSchedule(uint32_t W[68], uint32_t WP[64], const uint8_t block[64]) {
    //W0 ~W15
    bytes_to_uint(W, block, 64);

    //W16~W67
    for (size_t j = 16; j < 68; ++j) {
        uint32_t x = W[j - 16] ^ W[j - 9] ^ rotl32(W[j - 3], 15);
        W[j] = P1(x) ^ rotl32(W[j - 13], 7) ^ W[j - 6];
    }

    //生成WP
    uintx_xor(WP, W, W + 4, 64);
}

//单轮压缩
static void compress(uint32_t HDst[8], const uint32_t HSrc[8], const uint8_t block[64]) {
    //初始化a,b,c,d,e,f,g,h
    uint32_t a = HSrc[0];
    uint32_t b = HSrc[1];
    uint32_t c = HSrc[2];
    uint32_t d = HSrc[3];
    uint32_t e = HSrc[4];
    uint32_t f = HSrc[5];
    uint32_t g = HSrc[6];
    uint32_t h = HSrc[7];

    //消息扩展 获取W和WP
    uint32_t W[68]{}, WP[64]{};
    messageSchedule(W, WP, block);

    //64轮次迭代
    for (size_t j = 0; j < 64; ++j) {
        uint32_t tj = j <= 15 ? T_0_15 : T_16_63;

        uint32_t ss1 = rotl32(rotl32(a, 12) + e + rotl32(tj, j), 7);
        uint32_t ss2 = ss1 ^ rotl32(a, 12);
        uint32_t tt1 = FF(j, a, b, c) + d + ss2 + WP[j];
        uint32_t tt2 = GG(j, e, f, g) + h + ss1 + W[j];
        h = g;
        g = rotl32(f, 19);
        f = e;
        e = P0(tt2);
        d = c;
        c = rotl32(b, 9);
        b = a;
        a = tt1;
    }

    //原地跟新Hi
    HDst[0] = HSrc[0] ^ a;
    HDst[1] = HSrc[1] ^ b;
    HDst[2] = HSrc[2] ^ c;
    HDst[3] = HSrc[3] ^ d;
    HDst[4] = HSrc[4] ^ e;
    HDst[5] = HSrc[5] ^ f;
    HDst[6] = HSrc[6] ^ g;
    HDst[7] = HSrc[7] ^ h;
}

//sm3哈希函数
void SM3_Digest(uint8_t outData[SM3_DIGEST_SIZE], const uint8_t *inData, size_t inSize) {
    //空指针
    if (!outData || !inData) return;

    //填充
    size_t zeroSize = (56 - (inSize + 1) % 64) % 64;
    uint64_t lenBitSize = inSize * 8;
    size_t paddedSize = inSize + 1 + zeroSize + sizeof(uint64_t);
    //inSize + 1 + 若干个0x00  + 8
    uint8_t *paddedData = new uint8_t[paddedSize];

    //inData
    memcpy(paddedData, inData, inSize);
    //0x80
    paddedData[inSize] = 0x80;
    //zeroSize 个 0x00
    memset(paddedData + inSize + 1, 0x00, zeroSize);
    //原比特长度 转大端字节
    uint_to_bytes(paddedData + paddedSize - 8, &lenBitSize, 1);

    uint32_t Hi[8]{};
    memcpy(Hi, H, 32);
    //压缩处理512bit为1组
    for (size_t i = 0; i < paddedSize; i += 64) {
        compress(Hi, Hi, paddedData + i);
    }

    //填充回结果集 256bit 需要按大端拼接
    uint_to_bytes(outData, Hi, 8);

    //释放堆区
    delete[] paddedData;
}
