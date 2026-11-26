#include "BigNum.h"
#include "mathematics.h"
#if !defined(_MSC_VER)
#include <immintrin.h>
#endif
#include <algorithm>
#include <cstring>

BigNum::BigNum(const uint8_t *bytes, size_t bSize, bool bigOrder) {
    if (bytes == nullptr || bSize == 0) {
        wordArray.assign(1, 0);
        return;
    }

    //大端处理 从前往后跳过前方无效0
    if (bigOrder) {
        size_t begin = 0;
        while (begin < bSize && bytes[begin] == 0) {
            ++begin;
        }
        if (begin == bSize) {
            wordArray.assign(1, 0);
            return;
        }

        bytes += begin;
        bSize -= begin;

        //余块
        size_t r = bSize % WORD_BYTES;
        size_t i = 0;
        wordArray.reserve((bSize + WORD_BYTES - 1) / WORD_BYTES);
        if (r != 0) {
            Word w = 0;
            for (size_t j = 0; j < r; ++j) {
                w = (w << 8) | bytes[j];
            }
            wordArray.push_back(w);
            i = r;
        }
        for (; i < bSize; i += WORD_BYTES) {
            Word w = 0;
            for (size_t j = 0; j < WORD_BYTES; ++j) {
                w = (w << 8) | bytes[i + j];
            }
            wordArray.push_back(w);
        }
        return;
    }

    //小端处理 从后往前跳过后方无效0
    while (bSize > 0 && bytes[bSize - 1] == 0) {
        --bSize;
    }
    if (bSize == 0) {
        wordArray.assign(1, 0);
        return;
    }

    // 暴力法则是 直接逆转 按大端处理
    // 算法互相参考 二进制商模 binTrialDivMod
    size_t wordCount = (bSize + WORD_BYTES - 1) / WORD_BYTES;
    wordArray.assign(wordCount, 0);
    for (size_t i = 0; i < bSize; ++i) {
        wordArray[wordCount - 1 - i / WORD_BYTES] |= static_cast<Word>(bytes[i]) << (i % WORD_BYTES * 8);
    }
}

bool BigNum::beforeConvertHandle(const char *cStr, int (*baseValue)(char), const char *&digits, size_t &validLen) {
    if (cStr == nullptr) {
        return false;
    }
    size_t totalSize = strlen(cStr);
    if (cStr == nullptr || totalSize == 0) {
        return false;
    }

    // 先校验整串：非法字符一律失败（不能只在跳前导 0 时检查）
    for (size_t i = 0; i < totalSize; ++i) {
        if (baseValue(cStr[i]) == -1) {
            return false;
        }
    }

    //beg指向第一个有效字符
    size_t beg = 0;

    // 遍历跳过前方所有 '0'
    while (beg < totalSize) {
        // 获取其对应的整型数值
        int val = baseValue(cStr[beg]);
        // 不为0
        if (val != 0) {
            break;
        }
        // 为0 继续遍历
        ++beg;
    }

    // 全0 返回0
    if (beg == totalSize) {
        return false;
    }

    //第一个非'0'位置 --->跳过前方所有0
    digits = cStr + beg;
    //剩余有效数据长度
    validLen = totalSize - beg;
    return true;
}

void BigNum::fromBinSkipPrefixSelf(WordArray &selfArray, const char *binCStr) {
    //清空
    selfArray.resize(0);

    const char *digits = nullptr;
    size_t validLen = 0;
    if (!beforeConvertHandle(binCStr, binValue, digits, validLen)) {
        selfArray.push_back(0);
        return;
    }

    //默认64个字符 对应1个uint64_t
    auto binToWord = [](const char *ptr, size_t n = 64) -> uint64_t {
        uint64_t w = 0;
        for (size_t i = 0; i < n; ++i) {
            //等价于w = w * 2 + static_cast<uint64_t>(octValue(digits[i]));
            w = (w << 1) | static_cast<uint64_t>(binValue(ptr[i]));
        }
        return w;
    };

    //余块 范围0 ~ word_base_digits-1
    size_t r = validLen % WORD_BIN_DIGITS;
    size_t i = 0;

    //预留块 向上取整
    selfArray.reserve((validLen + WORD_BIN_DIGITS - 1) / WORD_BIN_DIGITS);
    //有余块
    if (r != 0) {
        selfArray.push_back(binToWord(digits, r));
        i = r;
    }
    //每WORD_BIN_DIGITS组成1个WORD
    for (; i < validLen; i += WORD_BIN_DIGITS) {
        selfArray.push_back(binToWord(digits + i, WORD_BIN_DIGITS));
    }
}

void BigNum::fromOctSkipPrefixSelf(WordArray &selfArray, const char *octCStr) {
    //清空
    selfArray.resize(0);

    const char *digits = nullptr;
    size_t validLen = 0;
    if (!beforeConvertHandle(octCStr, octValue, digits, validLen)) {
        selfArray.push_back(0);
        return;
    }

    //默认22个字符 对应1个uint64_t 可能会溢出
    auto octToWord = [](const char *ptr, size_t n = 22)-> uint64_t {
        uint64_t w = 0;
        for (size_t i = 0; i < n; ++i) {
            //w = w * 8 + static_cast<uint64_t>(octValue(digits[i]));
            w = (w << 3) | static_cast<uint64_t>(octValue(ptr[i]));
        }
        return w;
    };

    size_t word_base_digits = WORD_OCT_DIGITS - 1;
    //余块 范围0 ~ word_base_digits-1
    size_t r = validLen % word_base_digits;
    size_t i = 0;

    //预留块 向上取整
    selfArray.reserve((validLen + word_base_digits - 1) / word_base_digits);
    //有余块
    if (r != 0) {
        selfArray.push_back(octToWord(digits, r));
        i = r;
    }
    //每WORD_HEX_DIGITS组成1个WORD
    for (; i < validLen; i += word_base_digits) {
        // x = x * 8^21 + chunk 即 x = x << 63 +chunk
        simdLeftShiftSelf(selfArray, 63);
        skAddSelf(selfArray, octToWord(digits + i, word_base_digits));
    }
}

void BigNum::fromDecSkipPrefixSelf(WordArray &selfArray, const char *decCStr) {
    //清空
    selfArray.resize(0);

    const char *digits = nullptr;
    size_t validLen = 0;
    if (!beforeConvertHandle(decCStr, decValue, digits, validLen)) {
        selfArray.push_back(0);
        return;
    }

    //默认20个字符 对应1个uint64_t 可能会溢出
    auto decToWord = [](const char *ptr, size_t n = 20)-> uint64_t {
        //等价于 return std::stoull(std::string(digits, n), nullptr, 10)
        uint64_t w = 0;
        for (size_t i = 0; i < n; ++i) {
            w = w * 10 + static_cast<uint64_t>(decValue(ptr[i]));
        }
        return w;
    };

    size_t word_base_digits = WORD_DEC_DIGITS - 1;

    //余块 范围0 ~ word_base_digits-1
    size_t r = validLen % word_base_digits;
    size_t i = 0;

    //预留块 向上取整
    selfArray.reserve((validLen + word_base_digits - 1) / word_base_digits);
    //有余块
    if (r != 0) {
        selfArray.push_back(decToWord(digits, r));
        i = r;
    }
    for (; i < validLen; i += word_base_digits) {
        //x = x*10^19 + chuck === 因为20个字符串可能会超出uint64_t范围
        skMulSelf(selfArray, 10000000000000000000ull);
        skAddSelf(selfArray, decToWord(digits + i, word_base_digits));
    }
}

void BigNum::fromHexSkipPrefixSelf(WordArray &selfArray, const char *hexCStr) {
    //清空
    selfArray.resize(0);

    const char *digits = nullptr;
    size_t validLen = 0;
    if (!beforeConvertHandle(hexCStr, hexValue, digits, validLen)) {
        //totalSize = 0 时 validLen = 0 会push_back(0)
        selfArray.push_back(0);
        return;
    }

    //"ABCD"  ->0xABCD 默认16个字符 对应1个uint64_t
    auto hexToWord = [](const char *ptr, size_t n = 16)-> uint64_t {
        //等价于 return std::stoull(std::string(digits, n), nullptr, 16)
        uint64_t w = 0;
        for (size_t i = 0; i < n; ++i) {
            //等价于 w = w*16 + hexValue(digits[i]) 参考10进制
            w = (w << 4) | static_cast<uint64_t>(hexValue(ptr[i]));
        }
        return w;
    };

    //走到这里validLen >= 1
    //余块 范围0 ~ word_base_digits-1
    size_t r = validLen % WORD_HEX_DIGITS;
    size_t i = 0;
    //预留块 向上取整
    selfArray.reserve((validLen + WORD_HEX_DIGITS - 1) / WORD_HEX_DIGITS);
    //有余块
    if (r != 0) {
        selfArray.push_back(hexToWord(digits, r));
        i = r;
    }
    //每WORD_HEX_DIGITS组成1个WORD
    for (; i < validLen; i += WORD_HEX_DIGITS) {
        selfArray.push_back(hexToWord(digits + i, WORD_HEX_DIGITS));
    }
}

int BigNum::toBytes(uint8_t *bytes, uint32_t *bSize, bool bigOrder) const {
    if (!bytes || !bSize) {
        return 1;
    }

    if (*bSize < byteSize()) {
        return 2;
    }

    if (equalZero()) {
        bytes[0] = 0;
        *bSize = 1;
        return 0;
    }

    //索引添加结果集
    size_t i = 0;
    // 先按大端写出: 高块在前, 块内高字节在前
    for (Word x: wordArray) {
        for (size_t j = 0; j < WORD_BYTES; ++j) {
            size_t shift = 8 * (WORD_BYTES - 1 - j);
            uint8_t val = static_cast<uint8_t>((x >> shift) & UINT8_MAX);
            //跳过前方0
            if (val != 0 || i != 0) {
                bytes[i++] = val;
            }
        }
    }

    // 小端 = 大端字节序列整体反转
    if (i > 1 && !bigOrder) {
        size_t lo = 0, hi = i - 1;
        while (lo < hi) {
            uint8_t tmp = bytes[lo];
            bytes[lo] = bytes[hi];
            bytes[hi] = tmp;
            ++lo;
            --hi;
        }
    }

    *bSize = i;

    return 0;
}

std::string BigNum::toHex() const {
    // //方法一 直接用std::ostringstream
    // std::ostringstream oss;
    // oss << std::hex << std::uppercase;
    //
    // // 最高块不补前导 0，后续每块固定 WORD_HEX_DIGITS 个 hex
    // oss << wordArray[0];
    // for (size_t i = 1; i < wordArray.size(); ++i) {
    //     oss << std::setw(WORD_HEX_DIGITS)
    //             << std::setfill('0')
    //             << wordArray[i];
    // }
    //
    // return oss.str();

    //方法二 参考AI给的toBin方法 很好用
    //以4bit 半字作为1个块
    uint64_t w0 = wordArray.front();
    if (w0 == 0) {
        return "0";
    }

    std::string result{};
    result.reserve(wordArray.size() * WORD_HEX_DIGITS);
    const char *hexCharMap = "0123456789ABCDEF";

    //跳过前方的 0 半字节
    int start = 60;
    while (((w0 >> start) & 0x0F) == 0) {
        start -= 4;
    }
    //从非0半字节开始
    for (int b = start; b >= 0; b -= 4) {
        result.push_back(hexCharMap[(w0 >> b) & 0x0F]);
    }

    //非0块 无需跳0
    for (size_t i = 1; i < wordArray.size(); ++i) {
        uint64_t w = wordArray[i];
        for (int b = 60; b >= 0; b -= 4) {
            result.push_back(hexCharMap[(w >> b) & 0x0F]);
        }
    }

    return result;
}

std::string BigNum::toDec() const {
    //直接对10^19求模
    //对10^19求模 跟新商 每次获得19位 结果逆转

    std::string result{};
    result.reserve(wordArray.size() * WORD_DEC_DIGITS);
    //dividend 可以空间重复利用
    WordArray dividend(wordArray);
    size_t nextBeg = 0;
    while (!afterAllZero(dividend, nextBeg)) {
        //需要重置r = 0
        uint64_t r = 0;
        //滚动余数 跳过前方若干0 减少运算次数
        for (size_t i = nextBeg; i < dividend.size(); ++i) {
            uint64_t &low = dividend[i];
            //原地覆盖dividend的前方
            low = div_u128(r, low, 10000000000000000000ULL, &r);
        }
        //1次性最大截取19个10进制
        size_t charCount = 0;
        while (r) {
            //追加结果
            result.push_back(static_cast<char>(r % 10 + '0'));
            ++charCount;
            r /= 10;
        }

        //跳过前方的0 1次除法可能商1个0
        if (dividend[nextBeg] == 0) {
            ++nextBeg;
        }

        //非最后一块补其19位
        if (nextBeg < dividend.size()) {
            result.insert(result.end(), WORD_DEC_DIGITS - 1 - charCount, '0');
        }
    }
    std::reverse(result.begin(), result.end());

    if (result.empty()) {
        result.push_back('0');
    }

    return result;
}

std::string BigNum::toOct() const {
    if (afterAllZero(wordArray)) {
        return "0";
    }
    std::string result{};
    result.reserve(WORD_OCT_DIGITS * wordArray.size());

    //第一个难点 分3块处理 怎么合并处理 并且够简洁
    //格式(borrow , curWord , transform) <===> (借了前方的bit,当前处理的字,传递给后者的bit)
    //transform = (64 - borrow) % 3
    //!!!!!!非常非常非常难处理明白!!!!!!
    auto threeWordsHandle = [&result](int borrow, const uint64_t *curWord)-> void {
        //向后一块的传递位数
        int transform = (64 - borrow) % 3;

        for (int b = 61 - borrow; b >= transform; b -= 3) {
            uint8_t val = (curWord[0] >> b) & 0x07;
            result.push_back(static_cast<char>('0' + val));
        }

        //如果有传递 当前块尾部 拼接 下一块头部
        if (transform) {
            //满足3 - transform + 61 + transform == 64
            uint8_t val = ((curWord[0] << (3 - transform)) | (curWord[1] >> (61 + transform))) & 0x07;
            result.push_back(static_cast<char>('0' + val));
        }
    };

    //第二个难点 跳0 前方余3块处理
    size_t i = 0;
    size_t r = wordArray.size() % 3;

    //r只会是0,1,2
    if (r != 0) {
        uint64_t buf[3]{};
        //对齐的万能公式 buf跳过3 - r 个槽 再与 wordArray对齐
        //余1块 即作为第3块处理 前两块全0
        //余2块 即作为第2块，第3块处理
        for (int j = 0; j < r; ++j) {
            buf[3 - r + j] = wordArray[j];
        }

        //方法一 极致优化版本
        //r == 1
        //完整处理第3块
        if (r == 1) {
            //第1块跳过
            //处理第2块低2bit 拼接 第3块高1bit
            uint8_t val = (buf[2] >> 63) & 0x07;
            if (val) {
                result.push_back(static_cast<char>(val + '0'));
            }
            //完整处理第3块
            threeWordsHandle(1, buf + 2);
        }
        //r == 2
        else if (r == 2) {
            //处理第1块低1bit 拼接 第2块高2bit
            uint8_t val = (buf[1] >> 62) & 0x07;
            if (val) {
                result.push_back(static_cast<char>(val + '0'));
            }
            //完整处理第2块
            threeWordsHandle(2, buf + 1);
            //完整处理第3块
            threeWordsHandle(1, buf + 2);
        }
        i = r;

        // //方法二 统一处理再去零 如果不想搞得很复杂
        // threeWordsHandle(0, buf);
        // threeWordsHandle(2, buf + 1);
        // threeWordsHandle(1, buf + 2);
        // i = r;
    }


    //64 * 3 = 192bit 是3倍数 可以全部转oct
    for (; i < wordArray.size(); i += 3) {
        // //0+ 63 + 1 余1bit给下一个 产生21个字符
        // for (int b = 61; b >= 1; b -= 3) {
        //     val = (w0 >> b) & 0x07;
        //     result.push_back(static_cast<char>('0' + val));
        // }
        // //w0最后1bit || w1最高2bit
        // val = ((*w0 << 2) | (*w1 >> 62)) & 0x07;
        // result.push_back(static_cast<char>('0' + val));
        //等价于上面
        threeWordsHandle(0, &wordArray[i]);

        // //2 + 60 + 2 余2bit给下一个 产生20个字符
        // for (int b = 59; b >= 2; b -= 3) {
        //     val = (w0 >> b) & 0x07;
        //     result.push_back(static_cast<char>('0' + val));
        // }
        // //w1最后2bit || w2最高1bit
        // val = ((*w1 << 1) | (*w2 >> 63)) & 0x07;
        // result.push_back(static_cast<char>('0' + val));
        //等价于上面
        threeWordsHandle(2, &wordArray[i + 1]);

        // //1 + 63 + 0 产生21个字符
        // for (int b = 60; b >= 0; b -= 3) {
        //     val = (w0 >> b) & 0x07;
        //     result.push_back(static_cast<char>('0' + val));
        // }
        //等价于上面
        threeWordsHandle(1, &wordArray[i + 2]);
    }

    //清空前方多余0 一定不存在只有1个0的情况 第一行已经判断
    result.erase(result.begin(), result.begin() + result.find_first_not_of('0'));

    return result;
}

std::string BigNum::toBin() const {
    uint64_t w0 = wordArray[0];
    if (w0 == 0) {
        return "0";
    }

    std::string result;
    result.reserve(wordArray.size() * WORD_BIN_DIGITS);

    //跳过w0前方的0bit
    int start = 63;
    while (((w0 >> start) & 1ull) == 0) {
        --start;
    }

    //从非0bit开始
    for (int b = start; b >= 0; --b) {
        result.push_back(static_cast<char>('0' + ((w0 >> b) & 1ull)));
    }

    //非第0块 无需跳0
    for (size_t i = 1; i < wordArray.size(); ++i) {
        uint64_t w = wordArray[i];
        for (int b = 63; b >= 0; --b) {
            result.push_back(static_cast<char>('0' + ((w >> b) & 1ull)));
        }
    }
    return result;
}

uint64_t BigNum::powMod(uint64_t base, uint64_t exp, uint64_t mod) {
    //mod == 0 无意义
    if (mod == 0) {
        throw std::runtime_error("BigNum::divisor could not be zero");
    }
    //exp == 0
    if (exp == 0) {
        //base == 0 && exp == 0 无意义
        if (base == 0) {
            throw std::runtime_error("BigNum::0 ^ 0 is insignificant");
        }
        //1 % mod (此时mod >= 2时 结果为1 mod==1时 结果为0)
        return 1 % mod;
    }

    if (mod == 1 || (base %= mod) == 0) return 0;

    uint64_t result = 1;
    uint64_t hi, lo;
    //其中保证输入的base,result < mod
    //===> result * base < mod * mod
    //===> base * base < mod * mod
    //故div_u128不会出错
    while (exp) {
        if (exp & 1) {
            // result = result * base % mod;
            //result * base == hi,lo 其中必须hi < mod
            lo = mul_u128(result, base, &hi);
            div_u128(hi, lo, mod, &result);
        }
        exp >>= 1;
        // base = (base * base) % mod;
        //base * base == hi,lo 其中必须hi < mod
        lo = mul_u128(base, base, &hi);
        div_u128(hi, lo, mod, &base);
    }

    return result;
}

BigNum BigNum::powMod(BigNum base, uint64_t exp, const BigNum &mod) {
    //mod == 0 无意义
    if (mod == 0) {
        throw std::runtime_error("BigNum::divisor could not be zero");
    }

    //exp == 0
    if (exp == 0) {
        //base == 0 && exp == 0 无意义
        if (base == 0) {
            throw std::runtime_error("BigNum::0 ^ 0 is insignificant");
        }
        //1 % mod (此时mod >= 2时 结果为1 mod==1时 结果为0)
        return BigNum(mod == 1 ? 0 : 1);
    }

    //mod == 1 任意数mod 1 == 0
    if (mod == 1) return BigNum(0);
    //将base规格化
    if (base >= mod) base %= mod;
    //base是mod的倍数 直接模0
    if (base == 0) return BigNum(0);

    //构造默认结果集1
    BigNum result(1);
    //不断取exp最低位bit
    while (exp) {
        if (exp & 1) {
            //result = result * base % mod;
            (result *= base) %= mod;
        }
        //exp = exp >> 1
        exp >>= 1;
        // 省掉最后一次无用平方
        if (exp) {
            //base = base * base % mod;
            (base *= base) %= mod;
        }
    }

    return result;
}

BigNum BigNum::powMod(BigNum base, BigNum exp, const BigNum &mod) {
    //mod == 0 无意义
    if (mod == 0) {
        throw std::runtime_error("BigNum::divisor could not be zero");
    }
    if (exp == 0) {
        //0 ^ 0 无意义
        if (base == 0) {
            throw std::runtime_error("BigNum::0 ^ 0 is insignificant");
        }
        //简化成1 % mod
        return BigNum(mod == 1 ? 0 : 1);
    }
    if (mod == 1) return BigNum(0);
    if (base >= mod) base %= mod;
    if (base == 0) return BigNum(0);;

    BigNum result(1);
    //不断取exp最低位bit
    while (exp != 0) {
        if (exp.isOdd()) {
            //result = result * base % mod;
            (result *= base) %= mod;
        }
        //exp = exp >> 1
        exp >>= 1;
        // 省掉最后一次无用平方
        if (exp != 0) {
            //base = base * base % mod;
            (base *= base) %= mod;
        }
    }

    return result;
}

void BigNum::skLeftShiftSelf(WordArray &selfArray, size_t shift) {
    //移位0 或者为0 不处理
    if (shift == 0 || afterAllZero(selfArray)) {
        return;
    }

    //内移
    size_t inShift = shift % WORD_BITS;
    //外移
    size_t outShift = shift / WORD_BITS;

    //先块内移位，再尾部补块
    if (inShift) {
        size_t i = 0;
        //最高位可能溢出
        uint64_t carry = selfArray.front() >> (WORD_BITS - inShift);
        if (carry) {
            selfArray.insert(selfArray.begin(), carry);
            i = 1;
        }
        for (; i < selfArray.size() - 1; ++i) {
            selfArray[i] = (selfArray[i] << inShift) | (selfArray[i + 1] >> (WORD_BITS - inShift));
        }
        //单独处理最后一块
        selfArray.back() <<= inShift;
    }

    //块外移位
    if (outShift) {
        selfArray.insert(selfArray.end(), outShift, 0);
    }
}

void BigNum::simdLeftShiftSelf(WordArray &selfArray, size_t shift) {
    //移位0 或者为0 不处理
    if (shift == 0 || afterAllZero(selfArray)) {
        return;
    }

    //内移
    size_t inShift = shift % WORD_BITS;
    //外移
    size_t outShift = shift / WORD_BITS;

    if (inShift) {
        size_t i = 0;
        //最高位可能溢出
        uint64_t carry = selfArray.front() >> (WORD_BITS - inShift);
        if (carry) {
            selfArray.insert(selfArray.begin(), carry);
            i = 1;
        }
        //必须在insert之后，可能重新分配 指针悬空
        uint64_t *self_ptr = selfArray.data();
        //256bit作为1组 且保证能取到5块 i+5表示需要取的最后1块索引
        for (; i + 5 <= selfArray.size(); i += 4) {
            //移动ptr指针
            //前256bit 左移 inShift
            __m256i x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(self_ptr + i));
            //后256bit 右移 WORD_BITS - inShift
            __m256i y = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(self_ptr + i + 1));
            //x | y
            __m256i z = _mm256_or_si256(
                _mm256_slli_epi64(x, static_cast<int>(inShift)),
                _mm256_srli_epi64(y, static_cast<int>(WORD_BITS - inShift))
            );
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(self_ptr + i), z);
        }

        //处理余块
        for (; i < selfArray.size() - 1; ++i) {
            selfArray[i] = (selfArray[i] << inShift) | (selfArray[i + 1] >> (WORD_BITS - inShift));
        }
        //单独处理最后一块
        selfArray.back() <<= inShift;
    }

    //块外移位
    if (outShift) {
        selfArray.insert(selfArray.end(), outShift, 0);
    }
}

void BigNum::skRightShiftSelf(WordArray &selfArray, size_t shift) {
    //移位0 或者为0 不处理
    if (shift == 0 || afterAllZero(selfArray)) {
        return;
    }

    size_t inShift = shift % WORD_BITS;
    size_t outShift = shift / WORD_BITS;

    //移位超出总位数 直接原地赋值0
    if (outShift >= selfArray.size()) {
        selfArray.assign(1, 0);
        return;
    }

    //先去低位块，再块内 等价selfArray.erase(selfArray.end(), selfArray.end() - outShift);
    selfArray.resize(selfArray.size() - outShift);

    if (inShift) {
        for (size_t i = selfArray.size(); i > 1; --i) {
            selfArray[i - 1] = (selfArray[i - 1] >> inShift) | (selfArray[i - 2] << (WORD_BITS - inShift));
        }
        //单独处理最前快
        selfArray.front() >>= inShift;
    }
    //清空前方多余0
    trimFrontZero(selfArray);
}

void BigNum::simdRightShiftSelf(WordArray &selfArray, size_t shift) {
    //移位0 或者为0 不处理
    if (shift == 0 || afterAllZero(selfArray)) {
        return;
    }

    size_t inShift = shift % WORD_BITS;
    size_t outShift = shift / WORD_BITS;

    //移位超出总位数 直接原地赋值0
    if (outShift >= selfArray.size()) {
        selfArray.assign(1, 0);
        return;
    }

    //先去低位块，再块内 等价selfArray.erase(selfArray.end(), selfArray.end() - outShift);
    selfArray.resize(selfArray.size() - outShift);

    if (inShift) {
        size_t i = selfArray.size();
        uint64_t *self_ptr = selfArray.data();
        //256bit作为1组 且保证能取到5块 i表示前方还有可以取的数量
        for (; i >= 5; i -= 4) {
            //移动ptr
            //后256bit 右移 inShift
            __m256i x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(self_ptr + i - 4));
            //前256bit 左移 WORD_BITS - inShift
            __m256i y = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(self_ptr + i - 5));
            //x | y
            __m256i z = _mm256_or_si256(
                _mm256_srli_epi64(x, static_cast<int>(inShift)),
                _mm256_slli_epi64(y, static_cast<int>(WORD_BITS - inShift))
            );
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(self_ptr + i - 4), z);
        }

        //处理余块
        for (; i > 1; --i) {
            selfArray[i - 1] = (selfArray[i - 1] >> inShift) | (selfArray[i - 2] << (WORD_BITS - inShift));
        }
        //单独处理最前快
        selfArray.front() >>= inShift;
    }

    //清空前方多余0
    trimFrontZero(selfArray);
}

void BigNum::simdLogicSelf(WordArray &selfArray, uint64_t otherVal, LogicOp op) {
    switch (op) {
        case LogicOp::AND:
            selfArray.assign(1, selfArray.back() & otherVal);
            break;
        case LogicOp::OR:
            selfArray.back() |= otherVal;
            break;
        case LogicOp::XOR:
            selfArray.back() ^= otherVal;
            break;
    }
    trimFrontZero(selfArray);
}

void BigNum::simdAndSelf(WordArray &selfArray, const WordArray &otherArray) {
    //同一个对象
    if (&selfArray == &otherArray) {
        return;
    }

    //初始化都从0开始
    uint64_t *self_ptr = selfArray.data();
    const uint64_t *other_ptr = otherArray.data();
    size_t diff = 0;
    //块小 self_ptr从0开始 other_ptr跳diff
    if (selfArray.size() < otherArray.size()) {
        diff = otherArray.size() - selfArray.size();
        self_ptr = selfArray.data();
        other_ptr = otherArray.data() + diff;
    }
    //块大 截断selfArray 之后双方都从0开始
    else if (selfArray.size() > otherArray.size()) {
        diff = selfArray.size() - otherArray.size();
        selfArray.erase(selfArray.begin(), selfArray.begin() + diff);
        self_ptr = selfArray.data();
        other_ptr = otherArray.data();
    }

    //剩余块长度对齐
    size_t n = selfArray.size();
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        __m256i a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(self_ptr + i));
        __m256i b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(other_ptr + i));
        __m256i c = _mm256_and_si256(a, b);
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(self_ptr + i), c);
    }
    for (; i < n; ++i) {
        self_ptr[i] &= other_ptr[i];
    }

    trimFrontZero(selfArray);
}

void BigNum::simdOrSelf(WordArray &selfArray, const WordArray &otherArray) {
    //同一个对象
    if (&selfArray == &otherArray) {
        return;
    }

    //初始化都从0开始
    uint64_t *self_ptr = selfArray.data();
    const uint64_t *other_ptr = otherArray.data();
    size_t diff = 0;
    //偏小 selfArray前方填充otherArray多于前方块 双方都从diff开始
    if (selfArray.size() < otherArray.size()) {
        diff = otherArray.size() - selfArray.size();
        selfArray.insert(selfArray.begin(), otherArray.begin(), otherArray.begin() + diff);
        self_ptr = selfArray.data() + diff;
        other_ptr = otherArray.data() + diff;
    }
    //偏大 self_ptr跳diff other_ptr从0
    else if (selfArray.size() > otherArray.size()) {
        diff = selfArray.size() - otherArray.size();
        self_ptr = selfArray.data() + diff;
        other_ptr = otherArray.data();
    }

    //剩余块长度对齐
    size_t n = selfArray.size() - diff;
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        __m256i a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(self_ptr + i));
        __m256i b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(other_ptr + i));
        __m256i c = _mm256_or_si256(a, b);
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(self_ptr + i), c);
    }
    for (; i < n; ++i) {
        self_ptr[i] |= other_ptr[i];
    }

    trimFrontZero(selfArray);
}

void BigNum::simdXorSelf(WordArray &selfArray, const WordArray &otherArray) {
    //同一个对象
    if (&selfArray == &otherArray) {
        selfArray = {0};
        return;
    }

    //初始化都从0开始
    uint64_t *self_ptr = selfArray.data();
    const uint64_t *other_ptr = otherArray.data();
    size_t diff = 0;
    //偏小 selfArray前方填充otherArray多于前方块 双方都从diff开始
    if (selfArray.size() < otherArray.size()) {
        diff = otherArray.size() - selfArray.size();
        selfArray.insert(selfArray.begin(), otherArray.begin(), otherArray.begin() + diff);
        self_ptr = selfArray.data() + diff;
        other_ptr = otherArray.data() + diff;
    }
    //偏大 self_ptr跳diff other_ptr从0
    else if (selfArray.size() > otherArray.size()) {
        diff = selfArray.size() - otherArray.size();
        self_ptr = selfArray.data() + diff;
        other_ptr = otherArray.data();
    }

    //剩余块长度对齐
    size_t n = selfArray.size() - diff;
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        __m256i a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(self_ptr + i));
        __m256i b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(other_ptr + i));
        __m256i c = _mm256_xor_si256(a, b);
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(self_ptr + i), c);
    }
    for (; i < n; ++i) {
        self_ptr[i] ^= other_ptr[i];
    }

    trimFrontZero(selfArray);
}

void BigNum::skAddSelf(WordArray &selfArray, const WordArray &otherArray) {
    // 原地修改selfArray 很多情况下不触发扩容
    if (selfArray.size() < otherArray.size()) {
        selfArray.insert(selfArray.begin(), otherArray.size() - selfArray.size(), 0);
    }

    //此时selfArray 长度 >= otherArray长度 故遍历j
    size_t i = selfArray.size();
    size_t j = otherArray.size();
    uint8_t carry = 0;
    //遍历otherArray 以及 otherArray 遍历结束 进位的传递
    while (j > 0 || carry) {
        //已经遍历结束 仍然有进位
        if (i == 0) {
            selfArray.insert(selfArray.begin(), carry);
            break;
        }
        uint64_t &selfVal = selfArray[--i];
        const uint64_t otherVal = j > 0 ? otherArray[--j] : 0;
        carry = add_u64(carry, selfVal, otherVal, &selfVal);
    }
}

void BigNum::skAddSelf(WordArray &selfArray, uint64_t otherVal) {
    size_t i = selfArray.size();

    //把otherVal当作进位数
    while (otherVal) {
        if (i == 0) {
            selfArray.insert(selfArray.begin(), otherVal);
            break;
        }
        //跟新后的otherVal 只会是0,1
        // selfArray[i - 1] += other
        uint64_t &selfVal = selfArray[--i];
        otherVal = add_u64(0, selfVal, otherVal, &selfVal);
    }
}

void BigNum::skSubSelf(WordArray &selfArray, const WordArray &otherArray) {
    const int cmp = compare(selfArray, otherArray);

    if (cmp < 0) {
        throw std::underflow_error("BigNum::sub underflow");
    }
    if (cmp == 0) {
        selfArray = {0};
        return;
    }

    size_t i = selfArray.size();
    size_t j = otherArray.size();

    // // 方法一 手写借位
    // //j<=i 故遍历j
    // while (j > 0) {
    //     uint64_t &self = selfArray[i - 1];
    //     uint64_t other = otherArray[j - 1];
    //     //够减
    //     if (self >= other) {
    //         self -= other;
    //     }
    //     //不够减
    //     else {
    //         //向更高字借 1
    //         size_t k = i - 1;
    //         while (selfArray[k - 1] == 0) {
    //             --k;
    //         }
    //         selfArray[k - 1] -= 1;
    //         //[k,k-2] 赋值 WORD_MAX
    //         while (k < i - 1) {
    //             selfArray[k++] = WORD_MAX;
    //         }
    //         self = WORD_MAX - other + 1 + self;
    //     }
    //     --i;
    //     --j;
    // }

    // 与加法同一趟扫描：每个字同时处理本字、对齐的减数字和借位
    // other 走完后 borrow 还可能是 1，要继续减更高的字
    uint8_t borrow = 0;
    while (j > 0 || borrow) {
        uint64_t &selfVal = selfArray[--i];
        const uint64_t otherVal = j > 0 ? otherArray[--j] : 0;
        //self = self - other - borrow
        borrow = sub_u64(borrow, selfVal, otherVal, &selfVal);
    }

    trimFrontZero(selfArray);
}

void BigNum::skSubSelf(WordArray &selfArray, uint64_t otherVal) {
    const int cmp = compare(selfArray, otherVal);

    if (cmp < 0) {
        throw std::underflow_error("BigNum::sub underflow");
    }
    if (cmp == 0) {
        selfArray = {0};
        return;
    }

    // otherVal 先是减数，减完最低字后只剩借位 0 或 1
    size_t i = selfArray.size();
    while (otherVal) {
        //selfVal[i-1] -= otherVal
        uint64_t &selfVal = selfArray[--i];
        otherVal = sub_u64(0, selfVal, otherVal, &selfVal);
    }

    //清0
    trimFrontZero(selfArray);
}

BigNum::WordArray BigNum::qMul(WordArray multiplicand, WordArray multiplier) {
    // 0 乘权重仍是 0。给 {0} 补低位 0 会变成一串前导 0，后面的减法按字数比较会出错
    auto mulWeight = [](WordArray &blocks, size_t words) {
        if (blocks.front() != 0) {
            blocks.insert(blocks.end(), words, 0);
        }
    };

    //其中1个为0 直接返回0 不需要对齐就可以判断 减少乘法递归次数 可以提升非常高的效率 因为大部分情况初始数据都是不对齐的
    if (afterAllZero(multiplicand) || afterAllZero(multiplier)) {
        return {0};
    }
    // 为了保证程序不出错 最好还是对齐 牺牲一点效率
    rightAlign(multiplicand, multiplier);

    size_t bSize = multiplicand.size();
    if (bSize == 1) {
        uint64_t high;
        uint64_t low = mul_u128(multiplicand.front(), multiplier.front(), &high);
        if (high != 0) {
            return {high, low};
        }
        return {low};
    }

    //权重计算
    size_t halfSize = bSize / 2;
    size_t leftWeight = bSize - halfSize;
    WordArray a(multiplicand.begin(), multiplicand.begin() + halfSize);
    WordArray b(multiplicand.begin() + halfSize, multiplicand.end());
    WordArray c(multiplier.begin(), multiplier.begin() + halfSize);
    WordArray d(multiplier.begin() + halfSize, multiplier.end());

    // 四次递归方法 小于8*32 = 256bit 时 采用4次递归 乘法与加减法差距不明显 代码更优雅
    // KARATSUBA_THRESHOLD 256b
    // 当时一个块是 uint32，8 块 = 256 bit；现在 Word 是 64 bit，256 bit = 4 个 Word
    if (bSize * WORD_BITS < 256) {
        WordArray ac = qMul(a, c);
        WordArray bc = qMul(b, c);
        WordArray ad = qMul(a, d);
        WordArray bd = qMul(b, d);
        // 乘以权重
        mulWeight(ac, leftWeight * 2);
        mulWeight(bc, leftWeight);
        mulWeight(ad, leftWeight);
        //相加 加法不需要对齐
        skAddSelf(ac, bc);
        skAddSelf(ac, ad);
        skAddSelf(ac, bd);
        return ac;
    }

    // 优化到三次递归
    // 从4次递归 减少到3次 原来的ad+bc = (a+b)(c+d)-ac-bd 所以只需要递归计算ac,bd ,(a+b)(c+d) 递归一次乘法的开销远大于加减法
    WordArray ac = qMul(a, c);
    WordArray bd = qMul(b, d);
    //(a+b)(c+d)
    WordArray a_plus_b = skAdd(a, b), c_plus_d = skAdd(c, d);
    // 必须要对齐!!!
    rightAlign(a_plus_b, c_plus_d);
    WordArray a_plus_b_mul_c_plus_d = qMul(std::move(a_plus_b), std::move(c_plus_d));
    // ac+bd
    WordArray ac_plus_bd = skAdd(ac, bd);
    WordArray midRes = std::move(a_plus_b_mul_c_plus_d);
    skSubSelf(midRes, ac_plus_bd);
    // 乘以权重
    mulWeight(ac, leftWeight * 2);
    mulWeight(midRes, leftWeight);
    // 相加 加法不需要对齐
    skAddSelf(ac, midRes);
    skAddSelf(ac, bd);
    return ac;
}

void BigNum::skMulSelf(WordArray &selfArray, uint64_t otherVal) {
    if (afterAllZero(selfArray) || otherVal == 0) {
        selfArray.assign(1, 0);
        return;
    }

    size_t i = selfArray.size();
    uint64_t carry = 0;
    while (i > 0 || carry) {
        if (i == 0) {
            selfArray.insert(selfArray.begin(), carry);
            break;
        }
        uint64_t &selfVal = selfArray[--i];
        uint64_t high = 0, low = 0;
        //selfVal * otherVal === high , low
        low = mul_u128(selfVal, otherVal, &high);

        // 这里有个坑点 隐式计算uint128_t + uint64_t === 高位传递进位 低位存结果
        //--------------------这两行比较初次比较难理解-----------------------
        high += add_u64(0, low, carry, &selfVal);
        carry = high;
    }
}

BigNum::WordArray BigNum::skMul(const WordArray &multiplicand, const WordArray &multiplier) {
    // 其中1个为0 直接返回0
    if (afterAllZero(multiplicand) || afterAllZero(multiplier)) {
        return {0};
    }

    //预分配最大空间
    WordArray result(multiplicand.size() + multiplier.size(), 0);

    //方法一 比较难理解
    //被乘数块
    for (size_t i = multiplicand.size(); i > 0; --i) {
        //乘数块
        for (size_t j = multiplier.size(); j > 0; --j) {
            // 一字 × 一字 = 两字：low 低字，high 高字
            uint64_t high;
            uint64_t low = mul_u128(multiplicand[i - 1], multiplier[j - 1], &high);
            // 乘积低字距最低字 (n-i)+(m-j) 位，下标 = (n+m-1)-(n-i+m-j) = i+j-1
            // i、j 最小为 1，lowIndex 至少为 1，高字下标 lowIndex-1 不会越界
            // 1. (i-1) + (j-1) + 1 简化为 i + j - 1
            const size_t lowIndex = i + j - 1;
            // 低字加进这一位，溢出进位留给更高的一字
            // 2. result[lowIdx] +=low , 跟新carry
            uint8_t carry = add_u64(0, result[lowIndex], low, &result[lowIndex]);
            // 高字加进相邻更高一字（下标更小），并吃掉上面的进位
            // 3. result[lowIdx-1] += carry + high ,跟新carry
            carry = add_u64(carry, result[lowIndex - 1], high, &result[lowIndex - 1]);
            // 还有进位就继续往更高字传，直到进位为 0。结果多留的那一字吃得下最终进位
            for (size_t k = lowIndex - 1; carry && k > 0; --k) {
                // 4. result[k-1] += carry
                carry = add_u64(carry, result[k - 1], 0, &result[k - 1]);
            }
        }
    }

    //清空前方多余0
    trimFrontZero(result);
    return result;
}

std::pair<BigNum::WordArray, BigNum::WordArray> BigNum::binTrialDivMod(WordArray dividend, WordArray divisor) {
    //除数为0 抛异常
    if (afterAllZero(divisor)) {
        throw std::runtime_error("BigNum::divisor could not be zero");
    }

    //初始化余数为被除数
    WordArray r(std::move(dividend));
    //商的总比特位数
    size_t shift = 0;
    //左移 直到 r < divisor 结束循环
    while (compare(r, divisor) >= 0) {
        ++shift;
        simdLeftShiftSelf(divisor, 1);
    }

    // shift 即商的比特数，最高位一定是 1，按此一次分配
    WordArray q((shift + WORD_BITS - 1) / WORD_BITS, 0);

    //从高位到低位写商。左移让出的最低位，就是这里的 shift 位
    while (shift) {
        --shift;
        //除数右移
        simdRightShiftSelf(divisor, 1);
        //够商
        if (compare(r, divisor) >= 0) {
            // 跟新余数
            skSubSelf(r, divisor);
            //商的该位置 1。shift 从低位计，字块大端
            // 块间偏移 == shift / WORD_BITS
            // 块内偏移 == shift % WORD_BITS
            q[q.size() - 1 - shift / WORD_BITS] |= static_cast<Word>(1) << (shift % WORD_BITS);
        }
    }

    // 基础写法：商从 {0} 逐位左移，默认该位是 0，够减再 +1。
    // 和下面按位写是同一次试商。全 0 的定长缓冲不能这么写：
    // 左移遇到 0 会直接返回，IncSelf 会加到最低字，最高位就错了。
    // WordArray q{0};
    // while (shift) {
    //     --shift;
    //     //除数右移
    //     skRightShiftSelf(divisor, 1);
    //     //商左移 即默认商0
    //     skLeftShiftSelf(q, 1);
    //     //够商
    //     if (compare(r, divisor) >= 0) {
    //         // 跟新余数
    //         skSubSelf(r, divisor);
    //         //商1
    //         IncSelf(q);
    //     }
    // }

    //清空前方多余0
    trimFrontZero(q);
    trimFrontZero(r);

    return std::make_pair(std::move(q), std::move(r));
}

std::pair<BigNum::WordArray, BigNum::WordArray> BigNum::wordTrialDivMod(WordArray dividend, WordArray divisor) {
    //除数为小整数 （ qModSelf 包含了对otherArray == 0的异常判定）
    int cmp = compare(dividend, divisor);
    if (cmp < 0) {
        //商0 余被除数
        divisor.assign(1, 0);
        return std::make_pair(std::move(divisor), std::move(dividend));
    }
    if (cmp == 0) {
        //商1 余0
        dividend.assign(1, 1);
        divisor.assign(1, 0);
        return std::make_pair(std::move(dividend), std::move(divisor));
    }

    //规格化 同时左移 保证divisor最前方出现bit1
    size_t shift = lzcnt_u64(divisor.front());
    simdLeftShiftSelf(dividend, shift);
    simdLeftShiftSelf(divisor, shift);

    //中间参数准备
    size_t m = dividend.size(), n = divisor.size(), k = 0;
    uint64_t d_h0 = divisor.front();
    WordArray trialDivVal{};
    trialDivVal.reserve(n + 1);
    WordArray &q = dividend, r{};
    r.reserve(n + 1);
    r.assign(dividend.begin(), dividend.begin() + n);

    //每一块试商
    auto trialDiv = [&]()-> void {
        uint64_t hi, lo, rem;
        //n + 1
        if (r.size() == n + 1) {
            hi = r[0], lo = r[1];
        }
        //n
        else if (r.size() == n) {
            hi = 0, lo = r[0];
        }
        //<n
        else {
            hi = lo = 0;
        }
        uint64_t q_hat = q_hat = hi >= d_h0
                                     ? WORD_MAX
                                     : div_u128(hi, lo, d_h0, &rem);

        trialDivVal.assign(divisor.begin(), divisor.end());
        skMulSelf(trialDivVal, q_hat);
        while (compare(trialDivVal, r) > 0) {
            skSubSelf(trialDivVal, divisor);
            --q_hat;
        }

        skSubSelf(r, trialDivVal);
        q[k++] = q_hat;
    };

    if (compare(r, divisor) >= 0) {
        trialDiv();
    }

    for (size_t i = n; i < m; ++i) {
        if (afterAllZero(r)) {
            r.assign(1, dividend[i]);
        } else {
            r.push_back(dividend[i]);
        }
        trialDiv();
    }
    //修正商缓冲区
    q.resize(k);

    //余数回退
    simdRightShiftSelf(r, shift);

    //商,q
    return std::make_pair(std::move(q), std::move(r));
}

void BigNum::qDivSelf(WordArray &selfArray, uint64_t otherVal) {
    if (otherVal == 0) {
        throw std::runtime_error("BigNum::divisor could not be zero");
    }
    uint64_t r = 0;
    for (uint64_t &low: selfArray) {
        low = div_u128(r, low, otherVal, &r);
    }
    trimFrontZero(selfArray);
}

void BigNum::qModSelf(WordArray &selfArray, uint64_t otherVal) {
    if (otherVal == 0) {
        throw std::runtime_error("BigNum::divisor could not be zero");
    }
    uint64_t r = 0;
    for (uint64_t low: selfArray) {
        low = div_u128(r, low, otherVal, &r);
    }
    selfArray.assign(1, r);
}

void BigNum::IncSelf(WordArray &selfArray) {
    size_t i = selfArray.size();
    while (i > 0 && selfArray[i - 1] == WORD_MAX) {
        --i;
    }
    if (i == 0) {
        selfArray.insert(selfArray.begin(), 0);
        i = 1;
    }
    selfArray[i - 1] += 1;
    while (i < selfArray.size()) {
        selfArray[i++] = 0;
    }
}

void BigNum::DecSelf(WordArray &selfArray) {
    if (afterAllZero(selfArray)) {
        throw std::underflow_error("BigNum::Dec on zero");
    }

    size_t i = selfArray.size();
    while (selfArray[i - 1] == 0) {
        --i;
    }
    selfArray[i - 1] -= 1;
    while (i < selfArray.size()) {
        selfArray[i++] = WORD_MAX;
    }
    trimFrontZero(selfArray);
}
