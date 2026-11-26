#include "base.h"


//b64转化
static char b64_verse(uint8_t b) {
    //方法一 直接映射 更通用
    constexpr char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    return b64[b];

    // //方法二 计算偏移
    // if (b < 26) {
    //     return static_cast<char>('A' + b);
    // }
    // if (b < 52) {
    //     return static_cast<char>('a' + b - 26);
    // }
    // if (b < 62) {
    //     return static_cast<char>('0' + b - 52);
    // }
    // if (b == 62) {
    //     return '+';
    // }
    // if (b == 63) {
    //     return '/';
    // }
    // return '#';
}

//b64逆转换
static uint8_t b64_inverse(char c) {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    if (c == '+') {
        return 62;
    }
    if (c == '/') {
        return 63;
    }
    if (c == '=') {
        return 64;
    }
    return UINT8_MAX;
}

int encode64(char *outData, uint32_t *outSize, const uint8_t *inData, uint32_t inSize) {
    if (!outData || !outSize || !inData) {
        return 1;
    }

    uint32_t needSize = (inSize + 2) / 3 * 4;
    if (*outSize < needSize) {
        return 2;
    }

    *outSize = 0;
    uint32_t i = 0;

    //先按6B
    for (; i + 6 <= inSize; i += 6) {
        //6B转uint64_t 只利用到后48bit
        uint64_t u48 = 0;
        for (uint32_t j = 0; j < 6; ++j) {
            u48 = (u48 << 8) | inData[i + j];
        }
        //起始b = 64 - 16 - 6
        //每次取6bit 可获得8个值
        for (int b = 42; b >= 0; b -= 6) {
            outData[(*outSize)++] = b64_verse((u48 >> b) & 0x3F);
        }
    }

    //再按3B 余块 也包含在里面
    for (; i < inSize; i += 3) {
        uint32_t u24 = 0;
        for (uint32_t j = 0; j < 3; ++j) {
            u24 <<= 8;
            if (i + j < inSize) {
                u24 |= inData[i + j];
            }
        }
        //起始b = 32 - 8 - 6
        //每次取6bit 可获得4个值
        for (int b = 18; b >= 0; b -= 6) {
            outData[(*outSize)++] = b64_verse((u24 >> b) & 0x3F);
        }
    }

    //'='替换
    uint32_t eqCount = (3 - inSize % 3) % 3;
    for (uint32_t j = *outSize - eqCount; j < *outSize; ++j) {
        outData[j] = '=';
    }

    return 0;
}

int decode64(uint8_t *outData, uint32_t *outSize, const char *inData, uint32_t inSize) {
    if (!outData || !outSize || !inData) {
        return 1;
    }
    if (inSize % 4 != 0) {
        return 2;
    }

    //只看末尾 0/1/2 个 '='
    uint32_t eqPad = 0;
    if (inSize >= 1 && inData[inSize - 1] == '=') {
        ++eqPad;
        if (inSize >= 2 && inData[inSize - 2] == '=') {
            ++eqPad;
        }
    }

    //最小输出 末组少写 pad 个字节 不能按 inSize/4*3 写满再丢
    uint32_t needSize = inSize / 4 * 3 - eqPad;
    if (*outSize < needSize) {
        return 2;
    }

    //编码 3B -> 24bit -> 4×6bit
    //解码 4×6bit -> 24bit -> 3B
    *outSize = 0;
    for (uint32_t i = 0; i < inSize; i += 4) {
        uint32_t u24 = 0;
        for (uint32_t j = 0; j < 4; ++j) {
            uint8_t inv = b64_inverse(inData[i + j]);
            if (inv > 63) {
                //'=' 只允许落在已统计的尾部 并当作 0 参与移位
                //如果c == 非法字符  或者 c == '=' 但是索引不在尾巴处
                if (inv != 64 || i + j < inSize - eqPad) {
                    return 3;
                }
                //遇到'='字符 且在尾处 赋值为0
                inv = 0;
            }
            u24 = (u24 << 6) | inv;
        }
        //写到 need 为止 末组自然少写 不碰最小缓冲区后面
        //*outSize < need 也就是超出缓冲区范围不写 等价于 特殊处理了最后一块
        for (int b = 16; b >= 0 && *outSize < needSize; b -= 8) {
            outData[(*outSize)++] = static_cast<uint8_t>(u24 >> b);
        }
    }
    return 0;
}
