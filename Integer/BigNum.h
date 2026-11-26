#pragma once
#include <cstdint>
#include <vector>
#include <ostream>
#include <type_traits>
#include <stdexcept>

class BigNum {
public:
    using Byte = uint8_t;
    using Word = uint64_t;
    using ByteArray = std::vector<Byte>;
    using WordArray = std::vector<Word>;

    //-------------------------------------编译期间静态常量-------------------------------

    // Word总字节数
    constexpr static size_t WORD_BYTES = sizeof(Word);
    // Word总比特数
    constexpr static size_t WORD_BITS = WORD_BYTES * 8;
    // Word转hex的长度
    constexpr static size_t WORD_HEX_DIGITS = 16;
    // Word转dec的长度
    constexpr static size_t WORD_DEC_DIGITS = 20;
    // Word转oct的长度
    constexpr static size_t WORD_OCT_DIGITS = 22;
    // Word转bin的长度
    constexpr static size_t WORD_BIN_DIGITS = 64;
    // WORD_MAX
    constexpr static Word WORD_MAX = static_cast<Word>(-1);

    //-------------------------------------运算枚举--------------------------------------
    //进制枚举 只提供bin,oct,dec,hex
    enum class NumBase {
        BIN = 1,
        OCT = 8,
        DEC = 10,
        HEX = 16,
    };

    //逻辑运算
    enum class LogicOp {
        AND,
        OR,
        XOR,
    };

    //算术运算
    enum class ArithOp {
        ADD,
        SUB,
        MUL,
        DIV,
        MOD,
        LEFT_SHIFT,
        RIGHT_SHIFT,
    };

    //-------------------------------------构造函数--------------------------------------

    // 所有整数（含 0、1、int、uint64_t）都走这里，比 const char* 更匹配
    template<typename Integer, typename std::enable_if<std::is_integral<Integer>::value, int>::type = 0>
    explicit BigNum(Integer x) {
        wordArray.assign(1, static_cast<uint64_t>(x));
    }

    // 空构造0
    explicit BigNum() {
        wordArray.assign(1, 0ull);
    }

    // 十进制可无前缀；bin/oct/hex 须 0b/0o/0x（0d 可选）
    explicit BigNum(const char *CStr) {
        *this = CStr;
    }

    //bytes构造
    explicit BigNum(const uint8_t *bytes, size_t bSize, bool bigOrder = true);

    //拷贝构造
    BigNum(const BigNum &other) = default;

    //移动构造
    BigNum(BigNum &&other) noexcept {
        wordArray = std::move(other.wordArray);
    }

private:
    //'A' -> 0x0A
    static int hexValue(char c) {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        if (c >= 'A' && c <= 'F') {
            return c - 'A' + 0x0A;
        }
        if (c >= 'a' && c <= 'f') {
            return c - 'a' + 0x0A;
        }
        return -1;
    }

    static int decValue(char c) {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        return -1;
    }

    static int octValue(char c) {
        if (c >= '0' && c <= '7') {
            return c - '0';
        }
        return -1;
    }

    static int binValue(char c) {
        if (c >= '0' && c <= '1') {
            return c - '0';
        }
        return -1;
    }

    // 空指针、空串、非法字符、全 0：返回 false，调用方 return BigNum{}
    // 成功时 digits 指向第一个非 '0'，validLen 为剩余有效长度
    static bool beforeConvertHandle(const char *cStr, int (*baseValue)(char), const char *&digits, size_t &validLen);

    static void fromBinSkipPrefixSelf(WordArray &selfArray, const char *binCStr);

    static void fromOctSkipPrefixSelf(WordArray &selfArray, const char *octCStr);

    static void fromDecSkipPrefixSelf(WordArray &selfArray, const char *decCStr);

    static void fromHexSkipPrefixSelf(WordArray &selfArray, const char *hexCStr);

public:
    // 十六进制、字节序列与数值不是同一类内容，只提供具名构造
    // 直接读原缓冲。跳过前导 0 后，余数作最高 Word，其后每 WORD_HEX_DIGITS 个 hex 为一块
    [[maybe_unused]]
    static BigNum fromBin(const char *binCStr) {
        BigNum bigNum{};
        if (binCStr && binCStr[0] == '0' && tolower(binCStr[1]) == 'b') {
            binCStr += 2;
        }
        fromBinSkipPrefixSelf(bigNum.wordArray, binCStr);
        return bigNum;
    }

    [[maybe_unused]]
    static BigNum fromOct(const char *octCStr) {
        BigNum bigNum{};
        if (octCStr && octCStr[0] == '0' && tolower(octCStr[1]) == 'o') {
            octCStr += 2;
        }
        fromOctSkipPrefixSelf(bigNum.wordArray, octCStr);
        return bigNum;
    }

    static BigNum fromDec(const char *decCStr) {
        BigNum bigNum{};
        if (decCStr && decCStr[0] == '0' && tolower(decCStr[1]) == 'd') {
            decCStr += 2;
        }
        fromDecSkipPrefixSelf(bigNum.wordArray, decCStr);
        return bigNum;
    }

    static BigNum fromHex(const char *hexCStr) {
        BigNum bigNum{};
        if (hexCStr && hexCStr[0] == '0' && tolower(hexCStr[1]) == 'x') {
            hexCStr += 2;
        }
        fromHexSkipPrefixSelf(bigNum.wordArray, hexCStr);
        return bigNum;
    }

    // 从字节构造
    // static BigNum fromBytes(const Byte *data, size_t size, bool big = true);

    // 拷贝赋值
    BigNum &operator=(const BigNum &other) = default;

    // 移动赋值
    BigNum &operator=(BigNum &&other) noexcept {
        wordArray = std::move(other.wordArray);
        return *this;
    }

    // 小整数统一按uint64_t处理
    template<typename Integer, typename std::enable_if<std::is_integral<Integer>::value, int>::type = 0>
    BigNum &operator=(Integer x) {
        wordArray.assign(1, static_cast<uint64_t>(x));
        return *this;
    }

    //字符串赋值运算符
    BigNum &operator=(const char *CStr) {
        if (CStr == nullptr) {
            wordArray.assign(1, 0);
            return *this;
        }
        // 0x/0b/0o/0d 吃掉前缀；其余一律十进制（"123"、"0"、"000123"）
        if (CStr[0] == '0') {
            switch (CStr[1]) {
                case 'x':
                case 'X':
                    fromHexSkipPrefixSelf(wordArray, CStr + 2);
                    return *this;
                case 'b':
                case 'B':
                    fromBinSkipPrefixSelf(wordArray, CStr + 2);
                    return *this;
                case 'o':
                case 'O':
                    fromOctSkipPrefixSelf(wordArray, CStr + 2);
                    return *this;
                case 'd':
                case 'D':
                    fromDecSkipPrefixSelf(wordArray, CStr + 2);
                    return *this;
                default: ;
            }
        }
        fromDecSkipPrefixSelf(wordArray, CStr);
        return *this;
    }

    //--------比较：BigNum 与 uint64_t 直接走 compare，避免小整数隐式构造 BigNum--------------//

    // 1. 大数 OP 大数
    friend bool operator==(const BigNum &leftNum, const BigNum &rightNum) {
        return compare(leftNum.wordArray, rightNum.wordArray) == 0;
    }

    // 2. 小数 OP 大数
    friend bool operator==(uint64_t leftVal, const BigNum &rightNum) {
        return compare(leftVal, rightNum.wordArray) == 0;
    }

    // 3. 大数 OP 小数
    friend bool operator==(const BigNum &leftNum, uint64_t rightVal) {
        return compare(leftNum.wordArray, rightVal) == 0;
    }

    friend bool operator!=(const BigNum &leftNum, const BigNum &rightNum) {
        return compare(leftNum.wordArray, rightNum.wordArray) != 0;
    }

    friend bool operator!=(uint64_t leftVal, const BigNum &rightNum) {
        return compare(leftVal, rightNum.wordArray) != 0;
    }

    friend bool operator!=(const BigNum &leftNum, uint64_t rightVal) {
        return compare(leftNum.wordArray, rightVal) != 0;
    }

    friend bool operator<(const BigNum &leftNum, const BigNum &rightNum) {
        return compare(leftNum.wordArray, rightNum.wordArray) < 0;
    }

    friend bool operator<(uint64_t leftVal, const BigNum &rightNum) {
        return compare(leftVal, rightNum.wordArray) < 0;
    }

    friend bool operator<(const BigNum &leftNum, uint64_t rightVal) {
        return compare(leftNum.wordArray, rightVal) < 0;
    }

    friend bool operator<=(const BigNum &leftNum, const BigNum &rightNum) {
        return compare(leftNum.wordArray, rightNum.wordArray) <= 0;
    }

    friend bool operator<=(uint64_t leftVal, const BigNum &rightNum) {
        return compare(leftVal, rightNum.wordArray) <= 0;
    }

    friend bool operator<=(const BigNum &leftNum, uint64_t rightVal) {
        return compare(leftNum.wordArray, rightVal) <= 0;
    }

    friend bool operator>(const BigNum &leftNum, const BigNum &rightNum) {
        return compare(leftNum.wordArray, rightNum.wordArray) > 0;
    }

    friend bool operator>(uint64_t leftVal, const BigNum &rightNum) {
        return compare(leftVal, rightNum.wordArray) > 0;
    }

    friend bool operator>(const BigNum &leftNum, uint64_t rightVal) {
        return compare(leftNum.wordArray, rightVal) > 0;
    }

    friend bool operator>=(const BigNum &leftNum, const BigNum &rightNum) {
        return compare(leftNum.wordArray, rightNum.wordArray) >= 0;
    }

    friend bool operator>=(uint64_t leftVal, const BigNum &rightNum) {
        return compare(leftVal, rightNum.wordArray) >= 0;
    }

    friend bool operator>=(const BigNum &leftNum, uint64_t rightVal) {
        return compare(leftNum.wordArray, rightVal) >= 0;
    }

    //----------------------------------原地四则运算----------------------------------//

    // 1.大数 OP 大数
    BigNum &operator+=(const BigNum &otherNum) {
        skAddSelf(wordArray, otherNum.wordArray);
        return *this;
    }

    // 2.大数 OP 小数
    BigNum &operator+=(uint64_t otherVal) {
        skAddSelf(wordArray, otherVal);
        return *this;
    }

    BigNum &operator-=(const BigNum &otherNum) {
        skSubSelf(wordArray, otherNum.wordArray);
        return *this;
    }

    BigNum &operator-=(uint64_t otherVal) {
        skSubSelf(wordArray, otherVal);
        return *this;
    }

    BigNum &operator*=(const BigNum &otherNum) {
        skMulSelf(wordArray, otherNum.wordArray);
        return *this;
    }

    BigNum &operator*=(uint64_t otherVal) {
        skMulSelf(wordArray, otherVal);
        return *this;
    }

    BigNum &operator/=(const BigNum &otherNum) {
        wordTrialDivSelf(wordArray, otherNum.wordArray);
        return *this;
    }

    BigNum &operator/=(uint64_t otherVal) {
        qDivSelf(wordArray, otherVal);
        return *this;
    }

    BigNum &operator%=(const BigNum &otherNum) {
        wordTrialModSelf(wordArray, otherNum.wordArray);
        return *this;
    }

    BigNum &operator%=(uint64_t otherVal) {
        qModSelf(wordArray, otherVal);
        return *this;
    }

    BigNum &operator&=(const BigNum &otherNum) {
        simdLogicSelf(wordArray, otherNum.wordArray, LogicOp::AND);
        return *this;
    }

    BigNum &operator&=(uint64_t otherVal) {
        simdLogicSelf(wordArray, otherVal, LogicOp::AND);
        return *this;
    }

    BigNum &operator|=(const BigNum &otherNum) {
        simdLogicSelf(wordArray, otherNum.wordArray, LogicOp::OR);
        return *this;
    }

    BigNum &operator|=(uint64_t otherVal) {
        simdLogicSelf(wordArray, otherVal, LogicOp::OR);
        return *this;
    }

    BigNum &operator^=(const BigNum &otherNum) {
        simdLogicSelf(wordArray, otherNum.wordArray, LogicOp::XOR);
        return *this;
    }

    BigNum &operator^=(uint64_t otherVal) {
        simdLogicSelf(wordArray, otherVal, LogicOp::XOR);
        return *this;
    }

    BigNum &operator<<=(uint64_t shift) {
        simdLeftShiftSelf(wordArray, shift);
        return *this;
    }

    BigNum &operator>>=(uint64_t shift) {
        simdRightShiftSelf(wordArray, shift);
        return *this;
    }


    // ----------------------非原地运算必定会产生新BigNum对象------------------------------

    //加法 乘法 左移适合传值 因为BigNum augend 的 capacity 只会变大不会缩小
    // 1.大整数 OP 大整数
    friend BigNum operator+(BigNum augend, const BigNum &addend) {
        skAddSelf(augend.wordArray, addend.wordArray);
        return augend;
    }

    // 2.大整数 OP 小整数
    friend BigNum operator+(BigNum augend, uint64_t addend) {
        skAddSelf(augend.wordArray, addend);
        return augend;
    }

    // 3.小整数 OP 大整数
    friend BigNum operator+(uint64_t augend, const BigNum &addend) {
        return BigNum(skAdd(augend, addend.wordArray));
    }

    friend BigNum operator-(BigNum minuend, const BigNum &subtrahend) {
        skSubSelf(minuend.wordArray, subtrahend.wordArray);
        return minuend;
    }

    friend BigNum operator-(BigNum minuend, uint64_t subtrahend) {
        skSubSelf(minuend.wordArray, subtrahend);
        return minuend;
    }

    friend BigNum operator-(uint64_t minuend, const BigNum &subtrahend) {
        return BigNum(skSub(minuend, subtrahend.wordArray));
    }

    friend BigNum operator*(BigNum multiplicand, const BigNum &multiplier) {
        skMulSelf(multiplicand.wordArray, multiplier.wordArray);
        return multiplicand;
    }

    friend BigNum operator*(BigNum multiplicand, uint64_t multiplier) {
        skMulSelf(multiplicand.wordArray, multiplier);
        return multiplicand;
    }

    friend BigNum operator*(uint64_t multiplicand, const BigNum &multiplier) {
        return BigNum(skMul(multiplicand, multiplier.wordArray));
    }

    friend BigNum operator/(BigNum dividend, const BigNum &divisor) {
        wordTrialDivSelf(dividend.wordArray, divisor.wordArray);
        return dividend;
    }

    friend BigNum operator/(BigNum dividend, uint64_t divisor) {
        qDivSelf(dividend.wordArray, divisor);
        return dividend;
    }

    friend BigNum operator/(uint64_t dividend, const BigNum &divisor) {
        return BigNum(qDiv(dividend, divisor.wordArray));
    }

    friend BigNum operator%(BigNum dividend, const BigNum &divisor) {
        wordTrialModSelf(dividend.wordArray, divisor.wordArray);
        return dividend;
    }

    friend BigNum operator%(BigNum dividend, uint64_t divisor) {
        qModSelf(dividend.wordArray, divisor);
        return dividend;
    }

    friend BigNum operator%(uint64_t dividend, const BigNum &divisor) {
        return BigNum(qMod(dividend, divisor.wordArray));
    }

    friend BigNum operator&(BigNum leftNum, const BigNum &rightNum) {
        simdLogicSelf(leftNum.wordArray, rightNum.wordArray, LogicOp::AND);
        return leftNum;
    }

    friend BigNum operator&(BigNum leftNum, uint64_t rightVal) {
        simdLogicSelf(leftNum.wordArray, rightVal, LogicOp::AND);
        return leftNum;
    }

    friend BigNum operator&(uint64_t leftVal, const BigNum &rightNum) {
        return BigNum(simdLogic(leftVal, rightNum.wordArray, LogicOp::AND));
    }

    friend BigNum operator|(BigNum leftNum, const BigNum &rightNum) {
        simdLogicSelf(leftNum.wordArray, rightNum.wordArray, LogicOp::OR);
        return leftNum;
    }

    friend BigNum operator|(BigNum leftNum, uint64_t rightVal) {
        simdLogicSelf(leftNum.wordArray, rightVal, LogicOp::OR);
        return leftNum;
    }

    friend BigNum operator|(uint64_t leftVal, const BigNum &rightNum) {
        return BigNum(simdLogic(leftVal, rightNum.wordArray, LogicOp::OR));
    }

    friend BigNum operator^(BigNum leftNum, const BigNum &rightNum) {
        simdLogicSelf(leftNum.wordArray, rightNum.wordArray, LogicOp::XOR);
        return leftNum;
    }

    friend BigNum operator^(BigNum leftNum, uint64_t rightVal) {
        simdLogicSelf(leftNum.wordArray, rightVal, LogicOp::XOR);
        return leftNum;
    }

    friend BigNum operator^(uint64_t leftVal, const BigNum &rightNum) {
        return BigNum(simdLogic(leftVal, rightNum.wordArray, LogicOp::XOR));
    }

    // 移位只提供大整数 OP 小整数，不提供大大、小大
    friend BigNum operator<<(BigNum leftNum, uint64_t shift) {
        simdLeftShiftSelf(leftNum.wordArray, shift);
        return leftNum;
    }

    friend BigNum operator>>(BigNum leftNum, uint64_t shift) {
        simdRightShiftSelf(leftNum.wordArray, shift);
        return leftNum;
    }

    //+得到自身值
    BigNum operator+() const {
        return *this;
    }

    //取反
    BigNum operator~() const {
        return BigNum(Not(this->wordArray));
    }

    //++前置
    BigNum &operator++() {
        IncSelf(wordArray);
        return *this;
    }

    //后置++
    BigNum operator++(int) {
        BigNum tmp(*this);
        IncSelf(wordArray);
        return tmp;
    }

    //--前置
    BigNum &operator--() {
        DecSelf(wordArray);
        return *this;
    }

    //后置--
    BigNum operator--(int) {
        BigNum tmp(*this);
        DecSelf(wordArray);
        return tmp;
    }

    //转bytes
    int toBytes(uint8_t *bytes, uint32_t *bSize, bool bigOrder = true) const;

    //转byteArray
    ByteArray toByteArray(bool bigOrder = true) const {
        ByteArray byteArray(byteSize());
        uint32_t size = static_cast<uint32_t>(byteArray.size());
        if (toBytes(byteArray.data(), &size, bigOrder) != 0) {
            byteArray.resize(0);
        }
        return byteArray;
    }

    //转hex
    std::string toHex() const;

    //-----------------------滚动余数+原地覆盖+大小商------------------------
    //转dec
    std::string toDec() const;

    //转oct
    [[maybe_unused]]
    std::string toOct() const;

    //转bin
    [[maybe_unused]]
    std::string toBin() const;

    //截断成uint64_t
    uint64_t toSmallNum() const {
        return wordArray.back();
    }

    //字节大小
    size_t byteSize() const {
        return wordArray.size() * WORD_BYTES;
    }

    //测试阶段提供打印
    friend std::ostream &operator<<(std::ostream &os, const BigNum &bigNum) {
        os << bigNum.toHex();
        return os;
    }

    //求和
    template<typename Array>
    [[maybe_unused]]
    static BigNum Sum(const Array &args) {
        BigNum result{};
        for (auto &bigNum: args) {
            result += bigNum;
        }
        return result;
    }

    bool equalZero() const {
        return afterAllZero(wordArray);
    }

    bool isOdd() const {
        return (wordArray.back() & 1) != 0;
    }

    bool isEven() const {
        return (wordArray.back() & 1) == 0;
    }

    //-----------------------------------------数论算法---------------------------------------

    //乘模
    static BigNum mulMod(BigNum multiplicand, BigNum multiplier, const BigNum &mod);

    //幂模
    static uint64_t powMod(uint64_t base, uint64_t exp, uint64_t mod);

    //大部分情况下exp不需要BigNum
    static BigNum powMod(BigNum base, uint64_t exp, const BigNum &mod);

    static BigNum powMod(BigNum base, BigNum exp, const BigNum &mod);

    //gcd 最大公约数
    static BigNum gcd() {
        BigNum result{};

        return result;
    }

    //lcm 最小公倍数
    static BigNum lcm() {
        BigNum result{};

        return result;
    }

private:
    //数据字块 1个字64bit；内核运算均为无符号绝对值（WordArray）
    WordArray wordArray{};

    // 去掉前导 0，至少保留一个 0
    //template<typename Integer, typename std::enable_if<std::is_integral<Integer>::value, int>::type = 0>
    template<typename UINTX, typename std::enable_if<std::is_integral<UINTX>::value, int>::type = 0>
    static void trimFrontZero(std::vector<UINTX> &wordArray) {
        //空 返回{0}
        if (wordArray.empty()) {
            wordArray.push_back(0);
            return;
        }

        //前方不为0 直接返回
        if (wordArray.front() != 0) {
            return;
        }

        //前方为0
        size_t pos = 1;
        while (pos < wordArray.size() && wordArray[pos] == 0) {
            ++pos;
        }

        // 全 0 -> {0}
        if (pos == wordArray.size()) {
            wordArray.resize(1);
            return;
        }

        //清空前方多余0
        wordArray.erase(wordArray.begin(), wordArray.begin() + pos);
    }

    //右对齐 左补0
    static void rightAlign(WordArray &leftArray, WordArray &rightArray) {
        if (leftArray.size() < rightArray.size()) {
            leftArray.insert(leftArray.begin(), rightArray.size() - leftArray.size(), 0);
        }
        if (leftArray.size() > rightArray.size()) {
            rightArray.insert(rightArray.begin(), leftArray.size() - rightArray.size(), 0);
        }
    }

    //左对齐，右补0
    static void leftAlign(WordArray &leftArray, WordArray &rightArray) {
        if (leftArray.size() < rightArray.size()) {
            leftArray.insert(leftArray.end(), rightArray.size() - leftArray.size(), 0);
        }
        if (leftArray.size() > rightArray.size()) {
            rightArray.insert(rightArray.end(), leftArray.size() - rightArray.size(), 0);
        }
    }

    //该构造方式易混淆 不对外提供 仅内部使用
    //只接右值，调用方必须 std::move；内部只 move 一次进成员
    explicit BigNum(WordArray &&wordArray)
        : wordArray(std::move(wordArray)) {
        trimFrontZero(this->wordArray);
    }

    explicit BigNum(const WordArray &wordArray)
        : wordArray(wordArray) {
        trimFrontZero(this->wordArray);
    }

    // ---------------------------- 以下均为 WordArray 上的无符号绝对值运算 ---------------------------

    static bool afterAllZero(const WordArray &wordArray, size_t beg = 0) {
        for (size_t i = beg; i < wordArray.size(); ++i) {
            if (wordArray[i] != 0) return false;
        }
        return true;
    }

    //比较两个字块数组 左侧小返回-1 左侧大返回1 相等返回0
    static int compare(const WordArray &leftArray, const WordArray &rightArray) {
        if (leftArray.size() < rightArray.size()) {
            return -1;
        }
        if (leftArray.size() > rightArray.size()) {
            return 1;
        }
        for (size_t i = 0; i < leftArray.size(); ++i) {
            if (leftArray[i] < rightArray[i]) {
                return -1;
            }
            if (leftArray[i] > rightArray[i]) {
                return 1;
            }
        }
        return 0;
    }

    static int compare(const WordArray &leftArray, uint64_t rightVal) {
        //长度为1 再比较
        if (leftArray.size() == 1) {
            uint64_t leftVal = leftArray.front();
            if (leftVal < rightVal) return -1;
            if (leftVal > rightVal) return 1;
            return 0;
        }
        return 1;
    }

    static int compare(uint64_t leftVal, const WordArray &rightArray) {
        //长度为1 再比较
        if (rightArray.size() == 1) {
            uint64_t rightVal = rightArray.front();
            if (leftVal < rightVal) return -1;
            if (leftVal > rightVal) return 1;
            return 0;
        }
        return -1;
    }

    //-----------------------------------------移位-----------------------------------------//
    static void skLeftShiftSelf(WordArray &selfArray, size_t shift);

    //simd左移
    static void simdLeftShiftSelf(WordArray &selfArray, size_t shift);

    static WordArray skLeftShift(WordArray leftArray, size_t shift) {
        skLeftShiftSelf(leftArray, shift);
        return leftArray;
    }

    static WordArray simdLeftShift(WordArray leftArray, size_t shift) {
        simdLeftShiftSelf(leftArray, shift);
        return leftArray;
    }

    static void skRightShiftSelf(WordArray &selfArray, size_t shift);

    //simd右移
    static void simdRightShiftSelf(WordArray &selfArray, size_t shift);

    static WordArray skRightShift(WordArray leftArray, size_t shift) {
        skRightShiftSelf(leftArray, shift);
        return leftArray;
    }

    static WordArray simdRightShift(WordArray leftArray, size_t shift) {
        simdRightShiftSelf(leftArray, shift);
        return leftArray;
    }

    //---------------------------------------逻辑运算--------------------------------------//

    // SSE2：一条指令同时做 2 个 Word（128 bit）的 & | ^。x64 默认可用。
    // 一次做 4 个 Word 时换成 AVX2：_mm256_loadu_si256 / _mm256_and_si256 / _mm256_or_si256 / _mm256_xor_si256 / _mm256_storeu_si256，并加 /arch:AVX2。
    static void simdLogicSelf(WordArray &selfArray, const WordArray &otherArray, LogicOp op) {
        switch (op) {
            case LogicOp::AND:
                simdAndSelf(selfArray, otherArray);
                break;
            case LogicOp::OR:
                simdOrSelf(selfArray, otherArray);
                break;
            case LogicOp::XOR:
                simdXorSelf(selfArray, otherArray);
                break;
        }
    }

    // uint64_t 只有最低一个字。高位在 front，所以改 back。
    // AND 还要把更高的字清掉，和 simdAndSelf 截掉高位的对齐方式一致。
    static void simdLogicSelf(WordArray &selfArray, uint64_t otherVal, LogicOp op);

    static WordArray simdLogic(WordArray leftArray, const WordArray &rightArray, LogicOp op) {
        simdLogicSelf(leftArray, rightArray, op);
        return leftArray;
    }

    static WordArray simdLogic(WordArray leftArray, uint64_t rightVal, LogicOp op) {
        simdLogicSelf(leftArray, rightVal, op);
        return leftArray;
    }

    static WordArray simdLogic(uint64_t leftVal, const WordArray &rightArray, LogicOp op) {
        return simdLogic(rightArray, leftVal, op);
    }

    static void simdAndSelf(WordArray &selfArray, const WordArray &otherArray);

    static void simdOrSelf(WordArray &selfArray, const WordArray &otherArray);

    static void simdXorSelf(WordArray &selfArray, const WordArray &otherArray);

    //-------------------------------------进位加法--------------------------------------//

    // 朴素加法
    static void skAddSelf(WordArray &selfArray, const WordArray &otherArray);

    static void skAddSelf(WordArray &selfArray, uint64_t otherVal);

    // 非原地加法
    static WordArray skAdd(WordArray augend, const WordArray &addend) {
        skAddSelf(augend, addend);
        return augend;
    }

    static WordArray skAdd(WordArray augend, uint64_t addend) {
        skAddSelf(augend, addend);
        return augend;
    }

    static WordArray skAdd(uint64_t augend, const WordArray &addend) {
        return skAdd(addend, augend);
    }

    //-------------------------------------借位减法--------------------------------------//
    // 借位减法；要求 left >= right
    static void skSubSelf(WordArray &selfArray, const WordArray &otherArray);

    static void skSubSelf(WordArray &selfArray, uint64_t otherVal);

    static WordArray skSub(WordArray minuend, const WordArray &subtrahend) {
        skSubSelf(minuend, subtrahend);
        return minuend;
    }

    static WordArray skSub(WordArray minuend, uint64_t subtrahend) {
        skSubSelf(minuend, subtrahend);
        return minuend;
    }

    static WordArray skSub(uint64_t minuend, const WordArray &subtrahend) {
        if (subtrahend.size() > 1 || minuend < subtrahend.front()) {
            throw std::underflow_error("BigNum::sub underflow");
        }
        return {minuend - subtrahend.front()};
    }

    //-------------------------------------分块乘法-----------------------------------//
    // 快乘
    [[maybe_unused]]
    static void qMulSelf(WordArray &selfArray, const WordArray &otherArray) {
        selfArray = qMul(selfArray, otherArray);
    }

    // 快乘 卡拉次巴算法 递归版本。当前乘法走 skMul。
    // 每次切块都会分配 vector，没有自定义内存池时，分配开销大于少做的字乘。内存池就绪后再接入。
    // WordArray 为大端，尾部补一个 Word 等价于乘 2^WORD_BITS。块里可以有前导 0。
    // 经常修改输入块 故不传递const&
    [[maybe_unused]]
    static WordArray qMul(WordArray multiplicand, WordArray multiplier);

    // 原地乘法竖式只读两个操作数再写入新结果，左右是同一块内存也可以。
    static void skMulSelf(WordArray &selfArray, const WordArray &otherArray) {
        //传递了2个引用，返回右键引用移动构造 ---> 1个临时变量
        selfArray = skMul(selfArray, otherArray);
    }

    // 原地乘法
    static void skMulSelf(WordArray &selfArray, uint64_t otherVal);

    //朴素竖式乘法：每个字两两相乘，按字位错开累加。只分配一块结果。!!!!!!非常适合学习和应用 !!!!!!
    static WordArray skMul(const WordArray &multiplicand, const WordArray &multiplier);

    static WordArray skMul(WordArray multiplicand, uint64_t multiplier) {
        skMulSelf(multiplicand, multiplier);
        return multiplicand;
    }

    static WordArray skMul(uint64_t multiplicand, const WordArray &multiplier) {
        return skMul(multiplier, multiplicand);
    }

    //-------------------------------------试商-------------------------------------//

    // 同时获得商模。按值接收：左值拷贝，右值移动。divisor 内部会反复移位，这份工作拷贝省不掉
    static std::pair<WordArray, WordArray> binTrialDivMod(WordArray dividend, WordArray divisor);

    // 二进制试商：把 selfArray 移进 dividend 当余数工作区，商是新缓冲，再移回
    static void binTrialDivSelf(WordArray &selfArray, const WordArray &otherArray) {
        selfArray = binTrialDivMod(std::move(selfArray), otherArray).first;
    }

    // 二进制求模：被除数移进当余数缓冲，算完移回；divisor 必须拷贝
    static void binTrialModSelf(WordArray &selfArray, const WordArray &otherArray) {
        selfArray = binTrialDivMod(std::move(selfArray), otherArray).second;
    }

    // 同时获得商模。按值接收：左值拷贝，右值移动。divisor 内部会规格化移位，这份工作拷贝省不掉
    static std::pair<WordArray, WordArray> wordTrialDivMod(WordArray dividend, WordArray divisor);

    // 字块试商：把 selfArray 移进 dividend，内部 q 复用这块缓冲，再移回商
    static void wordTrialDivSelf(WordArray &selfArray, const WordArray &otherArray) {
        selfArray = wordTrialDivMod(std::move(selfArray), otherArray).first;
    }

    // 字块求模：被除数仍可移进当工作区，余数是新缓冲，移回 selfArray；divisor 必须拷贝
    static void wordTrialModSelf(WordArray &selfArray, const WordArray &otherArray) {
        selfArray = wordTrialDivMod(std::move(selfArray), otherArray).second;
    }

    //----------测试-------------
    friend int test_word_vs_bin_trial_div();

    friend int test_sk_vs_simd_shift();

    friend int test_string_parse();

    friend int test_gmp_vs_bignum();
    friend struct GmpVsBignumTest;

    //-----------------------------------滚动余数-----------------------------------//

    //商
    static void qDivSelf(WordArray &selfArray, uint64_t otherVal);

    static WordArray qDiv(WordArray dividend, uint64_t divisor) {
        qDivSelf(dividend, divisor);
        return dividend;
    }

    static WordArray qDiv(uint64_t dividend, const WordArray &divisor) {
        if (afterAllZero(divisor)) {
            throw std::runtime_error("BigNum::divisor could not be zero");
        }
        if (divisor.size() > 1) {
            return {0};
        }
        return {dividend / divisor.front()};
    }

    //模
    static void qModSelf(WordArray &selfArray, uint64_t otherVal);

    static WordArray qMod(WordArray dividend, uint64_t divisor) {
        qModSelf(dividend, divisor);
        return dividend;
    }

    static WordArray qMod(uint64_t dividend, const WordArray &divisor) {
        if (afterAllZero(divisor)) {
            throw std::runtime_error("BigNum::divisor could not be zero");
        }
        if (divisor.size() > 1) {
            return {dividend};
        }
        return {dividend % divisor.front()};
    }

    //---------------------------------单运算符--------------------------------------//
    // 原地自增
    static void IncSelf(WordArray &selfArray);

    //非原地自增
    static WordArray Inc(WordArray wordArray) {
        IncSelf(wordArray);
        return wordArray;
    }

    // 原地自减
    static void DecSelf(WordArray &selfArray);

    // 非原地自减
    static WordArray Dec(WordArray wordArray) {
        DecSelf(wordArray);
        return wordArray;
    }

    // 原地取反
    static void NotSelf(WordArray &selfArray) {
        for (auto &x: selfArray) {
            x = ~x;
        }
        trimFrontZero(selfArray);
    }

    // 非原地取反
    static WordArray Not(WordArray wordArray) {
        NotSelf(wordArray);
        return wordArray;
    }

    // 原地补码
    static void MendCodeSelf(WordArray &selfArray) {
        //0 的补码 还是0
        if (afterAllZero(selfArray)) {
            return;
        }
        //取反
        NotSelf(selfArray);
        //自增1
        IncSelf(selfArray);
        //因为不可能是0 故一定不会溢出
    }

    // 非原地补码
    static WordArray MendCode(WordArray wordArray) {
        MendCodeSelf(wordArray);
        return wordArray;
    }
};
