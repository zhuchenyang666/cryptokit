#pragma once
#include "mathematics.h"
#include <cstdint>
#include <type_traits>
#include <cstring>
#include <stdexcept>
#include <utility>

//只用在sm2算法中256bit即32B私钥长度
//因为椭圆上点x,y是2个uint256_t且也不需要合并
//采用小端方式：wordArray[0] 最低 64bit，wordArray[3] 最高 64bit
class uint256_t {
public:
    //----------------------------------------构造函数--------------------------------------------//
    using WordArray = uint64_t[4];

    uint256_t() = default;

    // 所有整数（含 0、1、int、uint64_t）都走这里，比 const char* 更匹配
    template<typename Integer, typename std::enable_if<std::is_integral<Integer>::value, int>::type = 0>
    uint256_t(Integer x) {
        wordArray[0] = static_cast<uint64_t>(x);
    }

    //字符串构造
    explicit uint256_t(const char *CStr, size_t Count = static_cast<size_t>(-1)) {
        if (CStr == nullptr || Count == 0) {
            return;
        }
        if (Count == static_cast<uint32_t>(-1)) {
            Count = strlen(CStr);
        }
    }

    //字节串构造
    explicit uint256_t(const uint8_t *bytes, size_t Count, bool bigOrder = true) {
    }

    uint256_t(const uint256_t &otherVal) = default;

    uint256_t(uint256_t &&otherVal) = default;

    //-----------------------------------------赋值----------------------------------------------//
    uint256_t &operator=(const uint256_t &otherVal) = default;

    uint256_t &operator=(uint256_t &&otherVal) = default;

    template<typename Integer, typename std::enable_if<std::is_integral<Integer>::value, int>::type = 0>
    uint256_t &operator=(Integer x) {
        clear();
        wordArray[0] = static_cast<uint64_t>(x);
        return *this;
    }

    //----------------------------------------获取high,low-----------------------------------------//
    uint64_t highest() const {
        return wordArray[3];
    }

    uint64_t lowest() const {
        return wordArray[0];
    }

private:
    uint64_t &highest() {
        return wordArray[3];
    }

    uint64_t &lowest() {
        return wordArray[0];
    }

public:
    //--------比较：uint256_t 与 uint64_t 直接走 compare，避免小整数隐式构造--------------//
    // 1. 大数 OP 大数
    friend bool operator==(const uint256_t &leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) == 0;
    }

    // 2. 小数 OP 大数
    friend bool operator==(uint64_t leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) == 0;
    }

    // 3. 大数 OP 小数
    friend bool operator==(const uint256_t &leftVal, uint64_t rightVal) {
        return compare(leftVal, rightVal) == 0;
    }

    friend bool operator!=(const uint256_t &leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) != 0;
    }

    friend bool operator!=(uint64_t leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) != 0;
    }

    friend bool operator!=(const uint256_t &leftVal, uint64_t rightVal) {
        return compare(leftVal, rightVal) != 0;
    }

    friend bool operator<(const uint256_t &leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) < 0;
    }

    friend bool operator<(uint64_t leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) < 0;
    }

    friend bool operator<(const uint256_t &leftVal, uint64_t rightVal) {
        return compare(leftVal, rightVal) < 0;
    }

    friend bool operator<=(const uint256_t &leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) <= 0;
    }

    friend bool operator<=(uint64_t leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) <= 0;
    }

    friend bool operator<=(const uint256_t &leftVal, uint64_t rightVal) {
        return compare(leftVal, rightVal) <= 0;
    }

    friend bool operator>(const uint256_t &leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) > 0;
    }

    friend bool operator>(uint64_t leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) > 0;
    }

    friend bool operator>(const uint256_t &leftVal, uint64_t rightVal) {
        return compare(leftVal, rightVal) > 0;
    }

    friend bool operator>=(const uint256_t &leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) >= 0;
    }

    friend bool operator>=(uint64_t leftVal, const uint256_t &rightVal) {
        return compare(leftVal, rightVal) >= 0;
    }

    friend bool operator>=(const uint256_t &leftVal, uint64_t rightVal) {
        return compare(leftVal, rightVal) >= 0;
    }

    //----------------------------------原地四则 / 逻辑运算----------------------------------//
    static uint8_t addcarry_u256(uint8_t carry, const uint256_t &augend, const uint256_t &addend, uint256_t &low) {
        for (int i = 0; i <= 3; ++i) {
            carry = add_u64(carry, augend.wordArray[i], addend.wordArray[i], &low.wordArray[i]);
        }
        return carry;
    }

    // 1.大数 OP 大数
    uint256_t &operator+=(const uint256_t &otherVal) {
        addcarry_u256(0, *this, otherVal, *this);
        return *this;
    }

    // 2.大数 OP 小数
    uint256_t &operator+=(uint64_t otherVal) {
        //把otherVal当进位
        for (int i = 0; i <= 3 && otherVal != 0; ++i) {
            otherVal = add_u64(0, wordArray[i], otherVal, &wordArray[i]);
        }
        return *this;
    }

    static uint8_t subborrow_u256(
        uint8_t borrow, const uint256_t &minuend, const uint256_t &subtrahend, uint256_t &low
    ) {
        for (int i = 0; i <= 3; ++i) {
            borrow = sub_u64(borrow, minuend.wordArray[i], subtrahend.wordArray[i], &low.wordArray[i]);
        }
        return borrow;
    }

    uint256_t &operator-=(const uint256_t &otherVal) {
        subborrow_u256(0, *this, otherVal, *this);
        return *this;
    }

    uint256_t &operator-=(uint64_t otherVal) {
        for (int i = 0; i <= 3 && otherVal; i++) {
            otherVal = sub_u64(0, wordArray[i], otherVal, &wordArray[i]);
        }
        return *this;
    }

    static uint256_t umul512(const uint256_t &multiplicand, const uint256_t &multiplier, uint256_t &high) {
        uint64_t result[8]{};
        for (int i = 0; i <= 3; ++i) {
            for (int j = 0; j <= 3; ++j) {
                uint64_t hi, lo;
                uint8_t carry;
                int loIdx = i + j;
                lo = mul_u128(multiplicand.wordArray[i], multiplier.wordArray[j], &hi);
                //result[loIdx] += lo
                carry = add_u64(0, result[loIdx], lo, &result[loIdx]);
                //result[loIdx+1] += hi +carry
                carry = add_u64(carry, result[loIdx + 1], hi, &result[loIdx + 1]);
                //result[loIdx+2] += carry ......
                for (int k = loIdx + 2; carry && k <= 7; ++k) {
                    carry = add_u64(carry, result[k], 0, &result[k]);
                }
            }
        }
        uint256_t low{};
        for (int i = 0; i <= 3; ++i) {
            low.wordArray[i] = result[i];
            high.wordArray[i] = result[i + 4];
        }
        return low;
    }

    uint256_t &operator*=(const uint256_t &otherVal) {
        uint256_t result{};
        for (int i = 0; i <= 3; ++i) {
            for (int j = 0; i + j <= 3; ++j) {
                uint64_t hi, lo;
                //a[i]*b[j] 的低位 落在 word[i+j]
                int loIdx = i + j;
                lo = mul_u128(wordArray[i], otherVal.wordArray[j], &hi);
                uint8_t carry = 0;
                uint64_t addend = lo;
                // word[loIdx] += lo ,word[loIdx+1] += carry + hi,word[loIdx + 2] += carry ...... 越界的 hi/carry 自然丢掉
                for (int k = loIdx; k <= 3; ++k) {
                    carry = add_u64(carry, result.wordArray[k], addend, &result.wordArray[k]);
                    addend = k == loIdx ? hi : 0;
                }
            }
        }
        return *this = result;
    }

    uint256_t &operator*=(uint64_t otherVal) {
        uint64_t carry = 0;
        for (int i = 0; i <= 3; ++i) {
            uint64_t hi, lo = 0;
            lo = mul_u128(wordArray[i], otherVal, &hi);
            hi += add_u64(0, lo, carry, &wordArray[i]);
            carry = hi;
        }
        return *this;
    }

    // static uint256_t udiv512(
    //     const uint256_t &highDividend, const uint256_t &lowDividend, const uint256_t &divisor, uint256_t &remainder
    // ) {
    //     catchDivisorException(divisor);
    //     if (highDividend >= divisor) {
    //         throw std::overflow_error("uint256_t::highDividend could not >= divisor");
    //     }
    // }

    static std::pair<uint256_t, uint256_t> binDivMod(uint256_t dividend, uint256_t divisor) {
        catchDivisorException(divisor);

        if (divisor == 1) {
            return {dividend, 0};
        }
        int cmp = compare(dividend, divisor);
        if (cmp < 0) {
            return {0, dividend};
        }
        if (cmp == 0) {
            return {1, 0};
        }
        if (divisor == 1) {
            return {dividend, 0};
        }
        //有效块个数（排除高块0）
        int n = 4;
        while (divisor.wordArray[n - 1] == 0) {
            --n;
        }
        // 除数 1 个 word：滚动 (r:word[i]) / d
        if (n == 1) {
            return wordDivMod(dividend, divisor.wordArray[n - 1]);
        }

        // 二进制恢复余数：r 左移并入被除数下一位，能减则减并置商 bit
        // 左移的是余数而不是除数，溢出只需记 1 bit
        uint256_t q{}, r{};
        for (int bit = 255; bit >= 0; --bit) {
            r <<= 1;
            r.wordArray[0] |= (dividend.wordArray[bit / 64] >> (bit % 64)) & 1ull;
            //试商
            if (compare(r, divisor) >= 0) {
                r -= divisor;
                q.wordArray[bit / 64] |= 1ull << (bit % 64);
            }
        }

        return {q, r};
    }

    static std::pair<uint256_t, uint256_t> wordDivMod(uint256_t dividend, uint256_t divisor);

    uint256_t &operator/=(const uint256_t &otherVal) {
        return *this = wordDivMod(*this, otherVal).first;
    }

    static std::pair<uint256_t, uint256_t> wordDivMod(uint256_t dividend, uint64_t divisor) {
        catchDivisorException(divisor);

        uint256_t &q = dividend;
        uint64_t r = 0;
        for (int i = 3; i >= 0; --i) {
            q.wordArray[i] = div_u128(r, dividend.wordArray[i], divisor, &r);
        }
        return {q, uint256_t(r)};
    }

    uint256_t &operator/=(uint64_t otherVal) {
        catchDivisorException(otherVal);
        //滚动余数 r初始化为0 同时原地覆盖被除数
        uint64_t r = 0;
        for (int i = 3; i >= 0; --i) {
            wordArray[i] = div_u128(r, wordArray[i], otherVal, &r);
        }
        return *this;
    }

    uint256_t &operator%=(const uint256_t &otherVal) {
        return *this = wordDivMod(*this, otherVal).second;
    }

    uint256_t &operator%=(uint64_t otherVal) {
        catchDivisorException(otherVal);
        //滚动余数 r初始化为0
        uint64_t r = 0;
        for (int i = 3; i >= 0; --i) {
            div_u128(r, wordArray[i], otherVal, &r);
        }
        clear();
        wordArray[0] = r;
        return *this;
    }

    uint256_t &operator&=(const uint256_t &otherVal) {
        for (int i = 0; i <= 3; ++i) {
            wordArray[i] &= otherVal.wordArray[i];
        }
        return *this;
    }

    uint256_t &operator&=(uint64_t otherVal) {
        wordArray[0] &= otherVal;
        for (int i = 1; i <= 3; ++i) {
            wordArray[i] = 0;
        }
        return *this;
    }

    uint256_t &operator|=(const uint256_t &otherVal) {
        for (int i = 0; i <= 3; ++i) {
            wordArray[i] |= otherVal.wordArray[i];
        }
        return *this;
    }

    uint256_t &operator|=(uint64_t otherVal) {
        wordArray[0] |= otherVal;
        return *this;
    }

    uint256_t &operator^=(const uint256_t &otherVal) {
        for (int i = 0; i <= 3; ++i) {
            wordArray[i] ^= otherVal.wordArray[i];
        }
        return *this;
    }

    uint256_t &operator^=(uint64_t otherVal) {
        wordArray[0] ^= otherVal;
        return *this;
    }

    uint256_t &operator<<=(const uint256_t &otherVal) {
        if (!otherVal.afterAllZero()) {
            return this->clear();
        }
        return *this <<= otherVal.lowest();
    }

    uint256_t &operator<<=(uint64_t otherVal) {
        if (otherVal >= 256) {
            clear();
            return *this;
        }
        int outShift = otherVal / 64;
        int inShift = otherVal % 64;

        if (outShift) {
            //覆盖
            for (int i = 3; i >= outShift; --i) {
                wordArray[i] = wordArray[i - outShift];
            }
            //归零
            for (int i = outShift - 1; i >= 0; --i) {
                wordArray[i] = 0;
            }
        }
        if (inShift) {
            //左移需要拼接低位块
            for (int i = 3; i > 0; --i) {
                wordArray[i] = (wordArray[i] << inShift) | (wordArray[i - 1] >> (64 - inShift));
            }
            wordArray[0] <<= inShift;
        }
        return *this;
    }

    uint256_t &operator>>=(const uint256_t &otherVal) {
        if (!otherVal.afterAllZero()) {
            return this->clear();
        }
        return *this >>= otherVal.lowest();
    }

    uint256_t &operator>>=(uint64_t otherVal) {
        if (otherVal >= 256) {
            return this->clear();
        }
        int outShift = otherVal / 64;
        int inShift = otherVal % 64;

        if (outShift) {
            //覆盖
            for (int i = 0; i <= 3 - outShift; ++i) {
                wordArray[i] = wordArray[i + outShift];
            }
            //归零
            for (int i = 3 - outShift + 1; i <= 3; ++i) {
                wordArray[i] = 0;
            }
        }
        if (inShift) {
            //右移需要拼接高位块
            for (int i = 0; i < 3; ++i) {
                wordArray[i] = (wordArray[i] >> inShift) | (wordArray[i + 1] << (64 - inShift));
            }
            wordArray[3] >>= inShift;
        }
        return *this;
    }

    // ----------------------非原地运算：1.大OP大  2.大OP小  3.小OP大------------------------------
    friend uint256_t operator+(const uint256_t &leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) += rightVal;
    }

    friend uint256_t operator+(const uint256_t &leftVal, uint64_t rightVal) {
        return uint256_t(leftVal) += rightVal;
    }

    friend uint256_t operator+(uint64_t leftVal, const uint256_t &rightVal) {
        return rightVal + leftVal;
    }

    friend uint256_t operator-(const uint256_t &leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) -= rightVal;
    }

    friend uint256_t operator-(const uint256_t &leftVal, uint64_t rightVal) {
        return uint256_t(leftVal) -= rightVal;
    }

    friend uint256_t operator-(uint64_t leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) -= rightVal;
    }

    friend uint256_t operator*(const uint256_t &leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) *= rightVal;
    }

    friend uint256_t operator*(const uint256_t &leftVal, uint64_t rightVal) {
        return uint256_t(leftVal) *= rightVal;
    }

    friend uint256_t operator*(uint64_t leftVal, const uint256_t &rightVal) {
        return rightVal * leftVal;
    }

    friend uint256_t operator/(const uint256_t &leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) /= rightVal;
    }

    friend uint256_t operator/(const uint256_t &leftVal, uint64_t rightVal) {
        return uint256_t(leftVal) /= rightVal;
    }

    friend uint256_t operator/(uint64_t leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) /= rightVal;
    }

    friend uint256_t operator%(const uint256_t &leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) %= rightVal;
    }

    friend uint256_t operator%(const uint256_t &leftVal, uint64_t rightVal) {
        return uint256_t(leftVal) %= rightVal;
    }

    friend uint256_t operator%(uint64_t leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) %= rightVal;
    }

    friend uint256_t operator&(const uint256_t &leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) &= rightVal;
    }

    friend uint256_t operator&(const uint256_t &leftVal, uint64_t rightVal) {
        return uint256_t(leftVal) &= rightVal;
    }

    friend uint256_t operator&(uint64_t leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) &= rightVal;
    }

    friend uint256_t operator|(const uint256_t &leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) |= rightVal;
    }

    friend uint256_t operator|(const uint256_t &leftVal, uint64_t rightVal) {
        return uint256_t(leftVal) |= rightVal;
    }

    friend uint256_t operator|(uint64_t leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) |= rightVal;
    }

    friend uint256_t operator^(const uint256_t &leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) ^= rightVal;
    }

    friend uint256_t operator^(const uint256_t &leftVal, uint64_t rightVal) {
        return uint256_t(leftVal) ^= rightVal;
    }

    friend uint256_t operator^(uint64_t leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) ^= rightVal;
    }

    friend uint256_t operator<<(const uint256_t &leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) <<= rightVal;
    }

    friend uint256_t operator<<(const uint256_t &leftVal, uint64_t rightVal) {
        return uint256_t(leftVal) <<= rightVal;
    }

    friend uint256_t operator<<(uint64_t leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) <<= rightVal;
    }

    friend uint256_t operator>>(const uint256_t &leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) >>= rightVal;
    }

    friend uint256_t operator>>(const uint256_t &leftVal, uint64_t rightVal) {
        return uint256_t(leftVal) >>= rightVal;
    }

    friend uint256_t operator>>(uint64_t leftVal, const uint256_t &rightVal) {
        return uint256_t(leftVal) >>= rightVal;
    }

    //-----------------------------------------单个运算符----------------------------------------------//
    uint256_t operator+() const {
        return *this;
    }

    uint256_t operator~() const {
        uint256_t val{};
        for (int i = 0; i <= 3; ++i) {
            val.wordArray[i] = ~wordArray[i];
        }
        return val;
    }

    uint256_t &operator++() {
        int i = 0;
        while (i <= 3 && wordArray[i] == UINT64_MAX) {
            wordArray[i++] = 0;
        }
        if (i <= 3) {
            wordArray[i] += 1;
        }
        return *this;
    }

    uint256_t operator++(int) {
        uint256_t val(*this);
        ++*this;
        return val;
    }

    uint256_t &operator--() {
        int i = 0;
        while (i <= 0 && wordArray[i] == 0) {
            wordArray[i--] = UINT64_MAX;
        }
        if (i <= 3) {
            wordArray[i] -= 1;
        }
        return *this;
    }

    uint256_t operator--(int) {
        uint256_t val(*this);
        --*this;
        return val;
    }

    bool isOdd() const {
        return (lowest() & 1) == 1;
    }

    bool isEven() const {
        return (lowest() & 1) == 0;
    }

    //------------------------------------------------数论----------------------------------------------
    static uint256_t addMod(uint256_t augend, uint256_t addend, const uint256_t &mod) {
        if (augend >= mod) {
            augend %= mod;
        }
        if (addend >= mod) {
            addend %= mod;
        }

        uint256_t add{};
        uint8_t carry = addcarry_u256(0, augend, addend, add);

        if (carry || add >= mod) {
            add -= mod;
        }
        return add;
    }

    static uint256_t subMod(uint256_t minuend, uint256_t subtrahend, const uint256_t &mod) {
        if (minuend >= mod) {
            minuend %= mod;
        }
        if (subtrahend >= mod) {
            subtrahend %= mod;
        }

        //给minuend+mod 再做减法
        if (minuend < subtrahend) {
            addcarry_u256(0, minuend, mod, minuend);
        }
        uint256_t sub{};
        subborrow_u256(0, minuend, subtrahend, sub);
        return sub;
    }

    static uint256_t mulMod(uint256_t multiplicand, uint256_t multiplier, const uint256_t &mod) {
        if (multiplicand >= mod) {
            multiplicand %= mod;
        }
        if (multiplier >= mod) {
            multiplier %= mod;
        }

        uint256_t result{};

        while (multiplier != 0) {
            if (multiplier.isOdd()) {
                result = addMod(result, multiplicand, mod);
            }
            multiplier >>= 1;
            multiplicand = addMod(multiplicand, multiplicand, mod);
        }
        return result;
    }

    static uint256_t powMod(uint256_t base, uint256_t exp, const uint256_t &mod) {
        catchDivisorException(mod);

        if (exp == 0) {
            if (base == 0) {
                throw std::runtime_error("uin256_t::0 ^ 0 is insignificant");
            }
            return 1 % mod;
        }

        if (mod == 1 || (base %= mod) == 0) {
            return 0;
        }

        uint256_t result(1ull);
        while (exp != 0) {
            if (exp.isOdd()) {
                // (result *= base) %= mod;
            }
            exp >>= 1;
            // (base *= base) %= mod;
        }
        return result;
    }

private:
    WordArray wordArray{};

    explicit uint256_t(const WordArray &wordArray) {
        memcpy(this->wordArray, wordArray, 32);
    }

    // wordArray[1..3] 全 0，数值落在最低 64bit 内
    bool afterAllZero() const {
        for (int i = 0 + 1; i <= 3; ++i) {
            if (wordArray[i] != 0) {
                return false;
            }
        }
        return true;
    }

    bool allZero() const {
        return afterAllZero() && wordArray[0] == 0;
    }

    static void catchDivisorException(const uint256_t &val) {
        if (val.allZero()) {
            throw std::runtime_error("uint256_t::divisor could not be zero");
        }
    }

    static void catchDivisorException(uint64_t val) {
        if (val == 0) {
            throw std::runtime_error("uint256_t::divisor could not be zero");
        }
    }

    uint256_t &clear() {
        for (uint64_t &x: wordArray) {
            x = 0;
        }
        return *this;
    }

    static int compare(const uint256_t &leftVal, const uint256_t &rightVal) {
        for (int i = 3; i >= 0; --i) {
            if (leftVal.wordArray[i] < rightVal.wordArray[i]) {
                return -1;
            }
            if (leftVal.wordArray[i] > rightVal.wordArray[i]) {
                return 1;
            }
        }
        return 0;
    }

    static int compare(const uint256_t &leftVal, uint64_t rightVal) {
        if (!leftVal.afterAllZero()) {
            return 1;
        }
        if (leftVal.lowest() < rightVal) {
            return -1;
        }
        if (leftVal.lowest() > rightVal) {
            return 1;
        }
        return 0;
    }

    static int compare(uint64_t leftVal, const uint256_t &rightVal) {
        if (!rightVal.afterAllZero()) {
            return -1;
        }
        if (leftVal < rightVal.lowest()) {
            return -1;
        }
        if (leftVal > rightVal.lowest()) {
            return 1;
        }
        return 0;
    }
};
