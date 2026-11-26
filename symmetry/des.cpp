#include "des.h"

// IP置换表
constexpr uint8_t IP[64] = {
    58, 50, 42, 34, 26, 18, 10, 2,
    60, 52, 44, 36, 28, 20, 12, 4,
    62, 54, 46, 38, 30, 22, 14, 6,
    64, 56, 48, 40, 32, 24, 16, 8,
    57, 49, 41, 33, 25, 17, 9, 1,
    59, 51, 43, 35, 27, 19, 11, 3,
    61, 53, 45, 37, 29, 21, 13, 5,
    63, 55, 47, 39, 31, 23, 15, 7
};

// R0扩展表
constexpr uint8_t RE[48] = {
    32, 1, 2, 3, 4, 5,
    4, 5, 6, 7, 8, 9,
    8, 9, 10, 11, 12, 13,
    12, 13, 14, 15, 16, 17,
    16, 17, 18, 19, 20, 21,
    20, 21, 22, 23, 24, 25,
    24, 25, 26, 27, 28, 29,
    28, 29, 30, 31, 32, 1
};

// PC1置换表 密钥初始化置换
constexpr uint8_t PC1[56] = {
    57, 49, 41, 33, 25, 17, 9, 1,
    58, 50, 42, 34, 26, 18, 10, 2,
    59, 51, 43, 35, 27, 19, 11, 3,
    60, 52, 44, 36, 63, 55, 47, 39,
    31, 23, 15, 7, 62, 54, 46, 38,
    30, 22, 14, 6, 61, 53, 45, 37,
    29, 21, 13, 5, 28, 20, 12, 4
};

// PC2置换表 密钥压缩置换
constexpr uint8_t PC2[48] = {
    14, 17, 11, 24, 1, 5,
    3, 28, 15, 6, 21, 10,
    23, 19, 12, 4, 26, 8,
    16, 7, 27, 20, 13, 2,
    41, 52, 31, 37, 47, 55,
    30, 40, 51, 45, 33, 48,
    44, 49, 39, 56, 34, 53,
    46, 42, 50, 36, 29, 32
};

// P盒置换表
constexpr uint8_t PBOX[32] = {
    16, 7, 20, 21, 29, 12, 28, 17,
    1, 15, 23, 26, 5, 18, 31, 10,
    2, 8, 24, 14, 32, 27, 3, 9,
    19, 13, 30, 6, 22, 11, 4, 25
};

// S盒映射
constexpr uint8_t SBOX[8][4][16] = {
    {
        {14, 4, 13, 1, 2, 15, 11, 8, 3, 10, 6, 12, 5, 9, 0, 7},
        {0, 15, 7, 4, 14, 2, 13, 1, 10, 6, 12, 11, 9, 5, 3, 8},
        {4, 1, 14, 8, 13, 6, 2, 11, 15, 12, 9, 7, 3, 10, 5, 0},
        {15, 12, 8, 2, 4, 9, 1, 7, 5, 11, 3, 14, 10, 0, 6, 13}
    },
    {
        {15, 1, 8, 14, 6, 11, 3, 4, 9, 7, 2, 13, 12, 0, 5, 10},
        {3, 13, 4, 7, 15, 2, 8, 14, 12, 0, 1, 10, 6, 9, 11, 5},
        {0, 14, 7, 11, 10, 4, 13, 1, 5, 8, 12, 6, 9, 3, 2, 15},
        {13, 8, 10, 1, 3, 15, 4, 2, 11, 6, 7, 12, 0, 5, 14, 9}
    },
    {
        {10, 0, 9, 14, 6, 3, 15, 5, 1, 13, 12, 7, 11, 4, 2, 8},
        {13, 7, 0, 9, 3, 4, 6, 10, 2, 8, 5, 14, 12, 11, 15, 1},
        {13, 6, 4, 9, 8, 15, 3, 0, 11, 1, 2, 12, 5, 10, 14, 7},
        {1, 10, 13, 0, 6, 9, 8, 7, 4, 15, 14, 3, 11, 5, 2, 12}
    },
    {
        {7, 13, 14, 3, 0, 6, 9, 10, 1, 2, 8, 5, 11, 12, 4, 15},
        {13, 8, 11, 5, 6, 15, 0, 3, 4, 7, 2, 12, 1, 10, 14, 9},
        {10, 6, 9, 0, 12, 11, 7, 13, 15, 1, 3, 14, 5, 2, 8, 4},
        {3, 15, 0, 6, 10, 1, 13, 8, 9, 4, 5, 11, 12, 7, 2, 14}
    },
    {
        {2, 12, 4, 1, 7, 10, 11, 6, 8, 5, 3, 15, 13, 0, 14, 9},
        {14, 11, 2, 12, 4, 7, 13, 1, 5, 0, 15, 10, 3, 9, 8, 6},
        {4, 2, 1, 11, 10, 13, 7, 8, 15, 9, 12, 5, 6, 3, 0, 14},
        {11, 8, 12, 7, 1, 14, 2, 13, 6, 15, 0, 9, 10, 4, 5, 3}
    },
    {
        {12, 1, 10, 15, 9, 2, 6, 8, 0, 13, 3, 4, 14, 7, 5, 11},
        {10, 15, 4, 2, 7, 12, 9, 5, 6, 1, 13, 14, 0, 11, 3, 8},
        {9, 14, 15, 5, 2, 8, 12, 3, 7, 0, 4, 10, 1, 13, 11, 6},
        {4, 3, 2, 12, 9, 5, 15, 10, 11, 14, 1, 7, 6, 0, 8, 13}
    },
    {
        {4, 11, 2, 14, 15, 0, 8, 13, 3, 12, 9, 7, 5, 10, 6, 1},
        {13, 0, 11, 7, 4, 9, 1, 10, 14, 3, 5, 12, 2, 15, 8, 6},
        {1, 4, 11, 13, 12, 3, 7, 14, 10, 15, 6, 8, 0, 5, 9, 2},
        {6, 11, 13, 8, 1, 4, 10, 7, 9, 5, 0, 15, 14, 2, 3, 12}
    },
    {
        {13, 2, 8, 4, 6, 15, 11, 1, 10, 9, 3, 14, 5, 0, 12, 7},
        {1, 15, 13, 8, 10, 3, 7, 4, 12, 5, 6, 11, 0, 14, 9, 2},
        {7, 11, 4, 1, 9, 12, 14, 2, 0, 6, 10, 13, 15, 3, 5, 8},
        {2, 1, 14, 7, 4, 10, 8, 13, 15, 12, 9, 0, 3, 5, 6, 11}
    }
};

// FP逆置换
constexpr uint8_t FP[64] = {
    40, 8, 48, 16, 56, 24, 64, 32,
    39, 7, 47, 15, 55, 23, 63, 31,
    38, 6, 46, 14, 54, 22, 62, 30,
    37, 5, 45, 13, 53, 21, 61, 29,
    36, 4, 44, 12, 52, 20, 60, 28,
    35, 3, 43, 11, 51, 19, 59, 27,
    34, 2, 42, 10, 50, 18, 58, 26,
    33, 1, 41, 9, 49, 17, 57, 25
};

//循环左移位次数
constexpr uint8_t SHIFT_SCHEDULE[16] = {
    1, 1, 2, 2, 2, 2, 2, 2,
    1, 2, 2, 2, 2, 2, 2, 1,
};

/*
 *获取第k个bit的值,k从1开始
 *1,2,3,4,5,6,7,8   9,10,11,12,13,14,15,16
 */
static uint8_t getBit(const uint8_t *data, uint32_t k) {
    // uint32_t row = (k - 1) / 8, col = (k - 1) % 8;
    return (data[(k - 1) / 8] >> (7 - (k - 1) % 8)) & 0x01;
}

static void bytesXOR(uint8_t *C, const uint8_t *A, const uint8_t *B, uint32_t size) {
    for (uint32_t i = 0; i < size; ++i) {
        C[i] = A[i] ^ B[i];
    }
}

static void bytesCopy(uint8_t *dst, const uint8_t *src, uint32_t size) {
    for (uint32_t i = 0; i < size; ++i) {
        dst[i] = src[i];
    }
}

static void bytesSwap(uint8_t *A, uint8_t *B, uint32_t size) {
    for (uint32_t i = 0; i < size; ++i) {
        uint8_t tmp = A[i];
        A[i] = B[i];
        B[i] = tmp;
    }
}

/*
 *通用全局置换 因为最大tSize = 64，故可以放心使用u64
 *
 */
static void globalPermutate(uint8_t *dst, const uint8_t *src, const uint8_t *t, uint32_t tSize) {
    //1次性读取所有bit
    uint64_t u64 = 0;
    for (uint32_t i = 0; i < tSize; ++i) {
        u64 = (u64 << 1) | getBit(src, t[i]);
    }
    // 写入 ===> 不会污染旧数据 可以选择原地或者非原地写入
    int k = 0;
    for (int b = static_cast<int>(tSize) - 8; b >= 0; b -= 8) {
        dst[k++] = static_cast<uint8_t>(u64 >> b);
    }
}

/*
 *IP置换 输入inData64bit 打乱输出新64bit
 */
static void IPPermutate(uint8_t dst[8], const uint8_t inData[8]) {
    globalPermutate(dst, inData, IP, 64);
}

/*
 *PC1置换 输入MK64bit 去掉校验位输出56bit
 */
static void PC1Permutate(uint8_t dst[7], const uint8_t MK[8]) {
    globalPermutate(dst, MK, PC1, 56);
}

/*
 *PC2置换 输入rot28_56的结果56bit 压缩成48bit的轮密钥
 */
static void PC2Permutate(uint8_t dst[6], const uint8_t src[7]) {
    globalPermutate(dst, src, PC2, 48);
}

/*
 *RE置换 输入IP置换 ===>lx,rx中的rx32bit 输出rx48bit
 */
static void REPermutate(uint8_t rx48[6], const uint8_t rx32[4]) {
    globalPermutate(rx48, rx32, RE, 48);
}

/*
 *SBOX置换 输入48bit 压缩成32bit
 */
static void SBOXPermutate(uint8_t dst[4], const uint8_t src[6]) {
    // 先收齐 48bit 再写回，允许 dst 与 src 重叠
    uint64_t u48 = 0;
    for (int i = 0; i < 6; ++i) {
        u48 = (u48 << 8) | src[i];
    }

    int k = 0;
    uint32_t u32 = 0;

    for (int b = 42; b >= 0; b -= 6) {
        //取6bit
        uint8_t val = static_cast<uint8_t>((u48 >> b) & 0x3F);
        // 6bit: b1 b2 b3 b4 b5 b6 → row = b1||b6，col = b2b3b4b5
        uint8_t row = static_cast<uint8_t>(((val >> 4) & 0x02) | (val & 0x01));
        uint8_t col = static_cast<uint8_t>((val >> 1) & 0x0F);
        u32 = (u32 << 4) | SBOX[k++][row][col];
    }

    k = 0;
    for (int b = 24; b >= 0; b -= 8) {
        dst[k++] = static_cast<uint8_t>(u32 >> b);
    }
}

/*
 *PBOX置换 输入SBOX的结果
 */
static void PBOXPermutate(uint8_t dst[4], const uint8_t src[4]) {
    globalPermutate(dst, src, PBOX, 32);
}

/*
 *F函数
 */
static void F(uint8_t dst[4], const uint8_t rx32[4], const uint8_t rkx[6]) {
    // buf[8]：RE 写 6，SBOX 读 6 写 4，PBOX 读 4；允许 dst 与 rx32 重叠
    uint8_t buf[8]{};
    //rx32扩展成rx48
    REPermutate(buf, rx32);
    //rx48 ^ rkx
    bytesXOR(buf, buf, rkx, 6);
    //S盒置换
    SBOXPermutate(buf, buf);
    //P盒置换写入dst
    PBOXPermutate(dst, buf);
}

/*
 *FP置换 输入64bit 整合输出最终的操作结果64bit
 */
static void FPPermutate(uint8_t dst[8], const uint8_t src[8]) {
    globalPermutate(dst, src, FP, 64);
}

/*
 * 原地：56 bit 拆成左右各 28 bit，分别循环左移 n 位后再拼回。
 */
static void rotl28_56(uint8_t dst[7], const uint8_t src[7], uint8_t n) {
    // 逐字节拼进 uint32_t，避免 uint8_t<<24 进入符号位
    uint32_t hi = 0, lo = 0;
    for (int i = 0; i < 4; ++i) {
        hi = (hi << 8) | src[i];
        lo = (lo << 8) | src[i + 3];
    }

    // C 占 hi 的高 28 bit，>> 4 丢掉 D 的高 4 bit。
    // D 占 lo 的低 28 bit，& MASK28 丢掉 C 的低 4 bit。
    uint32_t u28l = hi >> 4;
    uint32_t u28r = lo & 0x0FFFFFFF;

    //分别循环左移位
    u28l = ((u28l << n) | (u28l >> (28 - n))) & 0x0FFFFFFF;
    u28r = ((u28r << n) | (u28r >> (28 - n))) & 0x0FFFFFFF;

    //简化版本写法
    for (int i = 0; i < 3; ++i) {
        dst[i] = static_cast<uint8_t>(u28l >> (20 - 8 * i));
        dst[i + 4] = static_cast<uint8_t>(u28r >> (16 - 8 * i));
    }
    dst[3] = static_cast<uint8_t>((u28l << 4) | (u28r >> 24));
}

//----------------------------------------------------------------------------------------------------------//
void DES_GenRK(uint8_t RK[16][6], const uint8_t MK[8]) {
    //1.MK先经过PC1置换 从64bit 压缩成 56bit
    uint8_t buf[7]{};
    PC1Permutate(buf, MK);

    //2.16轮次迭代 每迭代1次获得1个轮密钥
    for (int i = 0; i < 16; ++i) {
        //循环左移
        rotl28_56(buf, buf, SHIFT_SCHEDULE[i]);
        //PC2置换
        PC2Permutate(RK[i], buf);
    }
}

void DES_RKBlockCrypt(uint8_t outData[8], uint8_t type, const uint8_t inData[8], const uint8_t RK[16][6]) {
    //---------------保证全正确的情况下再去写入outData-----------------

    //最大缓冲区buf 8字节 可重复利用 rx_tmp用来存储临时rx内容
    uint8_t buf[8]{}, rx_tmp[4]{};

    //IP置换打乱 输入64bit 输出64bit
    IPPermutate(buf, inData);
    //取左右各自一半 lx,rx
    uint8_t *lx = buf, *rx = buf + 4;

    //16轮次迭代
    for (int i = 0; i < 16; ++i) {
        //暂存rx
        bytesCopy(rx_tmp, rx, 4);

        //加密正向使用密钥 解密逆向使用密钥
        const uint8_t *rkx = type == 0x00 ? RK[i] : RK[15 - i];

        //F(rx-1)
        F(rx, rx, rkx);
        //rx = F(rx-1) ^ lx
        bytesXOR(rx, lx, rx, 4);
        //lx = rx-1
        bytesCopy(lx, rx_tmp, 4);
    }

    //16轮结束后交换左右各自4B的内容
    bytesSwap(lx, rx, 4);

    //进行FP置换
    FPPermutate(outData, buf);
}

void DES_MKBlockCrypt(uint8_t outData[8], uint8_t type, const uint8_t inData[8], const uint8_t MK[8]) {
    //生成RK
    uint8_t RK[16][6]{};
    DES_GenRK(RK, MK);

    //调用RK操作
    DES_RKBlockCrypt(outData, type, inData, RK);
}

void TripeDES_GenRK(uint8_t RK[3][16][6], const uint8_t *MK, uint32_t mkSize) {
    DES_GenRK(RK[0], MK);
    DES_GenRK(RK[1], MK + 8 * (mkSize >= 16));
    DES_GenRK(RK[2], MK + 16 * (mkSize >= 24));
}

void TripeDES_RKBlockCrypt(uint8_t outData[8], uint8_t type, const uint8_t inData[8], const uint8_t RK[3][16][6]) {
    //比较轮密钥
    auto rkcmp = [](const uint8_t rkl[16][6], const uint8_t rkr[16][6])-> bool {
        for (int i = 0; i < 16; ++i) {
            for (int j = 0; j < 6; ++j) {
                if (rkl[i][j] != rkr[i][j]) {
                    return false;
                }
            }
        }
        return true;
    };


    // k1==k2==k3 退化为des
    if (rkcmp(RK[0], RK[1]) && rkcmp(RK[1], RK[2])) {
        DES_RKBlockCrypt(outData, type, inData, RK[0]);
        return;
    }

    // k1!=k2!=k3 或 k1==k3、k2 不同：EDE 必须串接，后一级吃前一级输出
    if (type == 0x00) {
        DES_RKBlockCrypt(outData, 0x00, inData, RK[0]);
        DES_RKBlockCrypt(outData, 0x01, outData, RK[1]);
        DES_RKBlockCrypt(outData, 0x00, outData, RK[2]);
    } else {
        DES_RKBlockCrypt(outData, 0x01, inData, RK[2]);
        DES_RKBlockCrypt(outData, 0x00, outData, RK[1]);
        DES_RKBlockCrypt(outData, 0x01, outData, RK[0]);
    }
}

void TripeDES_MKBlockCrypt(uint8_t outData[8], uint8_t type, const uint8_t inData[8],
                           const uint8_t *MK, uint32_t mkSize) {
    //生成RK
    uint8_t RK[3][16][6]{};
    TripeDES_GenRK(RK, MK, mkSize);

    TripeDES_RKBlockCrypt(outData, type, inData, RK);
}
