#pragma once
#include "mathematics.h"

#if defined(__GNUC__)
#include <immintrin.h>
#endif

#include <cstdint>
#include <cstring>
#include <iostream>
#include <ostream>
#include <stdexcept>
#include <type_traits>

class gmp_uint {
public:
    //-------------------------------------------构造函数----------------------------------//

    explicit gmp_uint() {
        initialize(0);
    }

    template <typename Integer, typename std::enable_if<std::is_integral<Integer>::value, int>::type = 0>
    explicit gmp_uint(Integer x) {
        initialize(static_cast<uint64_t>(x));
    }

    explicit gmp_uint(const char* CStr) {
        initialize(0);
    }

    // 小端字数组：words[0] 最低字。n==0 或空指针视为 0
    explicit gmp_uint(const uint64_t* words, size_t n) {
        if (!words || n == 0) {
            initialize(0);
            return;
        }
        assign(words, n);
        trimAfterZero();
    }

    gmp_uint(const gmp_uint& other) {
        Size = other.Size;
        Capacity = other.Capacity;
        if (Capacity) {
            Data = new uint64_t[Capacity];
            copyWords(Data, other.Data, Size);
        } else {
            Data = nullptr;
        }
    }

    gmp_uint(gmp_uint&& other) noexcept {
        Data = other.Data;
        Size = other.Size;
        Capacity = other.Capacity;

        other.Data = nullptr;
        other.Size = other.Capacity = 0;
    }

    ~gmp_uint() {
        delete[] Data;
        Data = nullptr;
        Size = Capacity = 0;
    }

private:
    // 仅内部使用 不做任何校验
    explicit gmp_uint(uint64_t* data, size_t size, size_t capacity)
        : Data(data), Size(size), Capacity(capacity) {
    }

public:
    //-------------------------------------------赋值运算符----------------------------------//

    template <typename Integer, typename std::enable_if<std::is_integral<Integer>::value, int>::type = 0>
    gmp_uint& operator=(Integer x) {
        assign(1, static_cast<uint64_t>(x));
        return *this;
    }

    gmp_uint& operator=(const gmp_uint& other) {
        if (this != &other) {
            // 收缩赋值（用Size，而不是Capacity）
            assign(other.Data, other.Size);
        }
        return *this;
    }

    gmp_uint& operator=(gmp_uint&& other) noexcept {
        if (this != &other) {
            delete[] Data;
            Data = other.Data;
            Size = other.Size;
            Capacity = other.Capacity;

            other.Data = nullptr;
            other.Size = other.Capacity = 0;
        }
        return *this;
    }

    //-------------------------------------------比较运算符----------------------------------//

    bool operator==(const gmp_uint& other) const {
        return compare(*this, other) == 0;
    }

    bool operator==(uint64_t other) const {
        return compare(*this, other) == 0;
    }

    bool operator!=(const gmp_uint& other) const {
        return compare(*this, other) != 0;
    }

    bool operator<(const gmp_uint& other) const {
        return compare(*this, other) < 0;
    }

    bool operator<=(const gmp_uint& other) const {
        return compare(*this, other) <= 0;
    }

    bool operator>(const gmp_uint& other) const {
        return compare(*this, other) > 0;
    }

    bool operator>=(const gmp_uint& other) const {
        return compare(*this, other) >= 0;
    }

    //-------------------------------------------算术运算符----------------------------------//

    uint64_t lowest() const {
        return Data[0];
    }

    uint64_t highest() const {
        return Data[Size - 1];
    }

    void trimToSmall(uint64_t x) {
        Size = 1;
        Data[0] = x;
    }

    // 两侧大整数 朴素乘法 左长右短 cn = an + bn ,默认不填充0（主要是为了qmul）
    static void gg_umul(uint64_t* c, const uint64_t* a, size_t an, const uint64_t* b, size_t bn) {
        // 只有前侧有很多0 下面的优化在有效果 几乎不会碰到
        //  //低位0 即权重
        //  size_t za = 0, zb = 0;
        //  while (za < an && a[za] == 0) ++za;
        //  while (zb < bn && b[zb] == 0) ++zb;
        //  //其中1个为0 直接返回0
        //  if (za == an || zb == bn) {
        //      return;
        //  }
        //  //乘左侧0权重
        //  if (za + zb) {
        //      memset(c, 0, (za + zb) * sizeof(*c));
        //  }
        //  a += za, an -= za;
        //  b += zb, bn -= zb;
        //  c += za + zb;
        if (an < bn) {
            gg_umul(c, b, bn, a, an);
            return;
        }

        memset(c, 0, sizeof(uint64_t) * (an + bn));

        for (size_t i = 0; i < an; ++i) {
            uint64_t carry = 0;
            for (size_t j = 0; j < bn; ++j) {
                const size_t loIdx = i + j;
                // hi, lo = a[i] * b[j]
                uint64_t hi, lo = mul_u128(a[i], b[j], &hi);
                // hi += lo += a[loIdx]
                hi += add_u64(0, lo, c[loIdx], &lo);
                // a[loIdx] = lo + carry (低位) hi+= lo + carry (高位)
                hi += add_u64(0, lo, carry, &c[loIdx]);
                // 跟新carry
                carry = hi;
            }
            // 最高位carry
            c[i + bn] = carry;
        }
    }

    // 两侧大整数 朴素加法 左长右短
    static void gg_uadd(uint64_t* c, uint8_t carry, const uint64_t* a, size_t an, const uint64_t* b, size_t bn) {
        size_t k = 0;
        // 对齐相加
        while (k < bn) {
            carry = add_u64(carry, a[k], b[k], &c[k]);
            ++k;
        }
        // 进位传递
        while (k < an && carry) {
            carry = add_u64(carry, a[k], 0, &c[k]);
            ++k;
        }
        // 进位提前终止 且非原地 需要拷贝剩余
        if (k < an && c != a) {
            copyWords(c + k, a + k, an - k);
        }
        //(k == an || c == a) && carry
        else if (carry) {
            c[k] = carry;
        }
    }

    // 两侧大整数 朴素减法 左长右短 调用方保证 a >= b
    static void gg_usub(uint64_t* c, const uint64_t* a, size_t an, const uint64_t* b, size_t bn) {
        size_t k = 0;
        uint8_t borrow = 0;
        while (k < bn) {
            borrow = sub_u64(borrow, a[k], b[k], &c[k]);
            ++k;
        }
        while (k < an && borrow) {
            borrow = sub_u64(borrow, a[k], 0, &c[k]);
            ++k;
        }
        if (k < an && c != a) {
            copyWords(c + k, a + k, an - k);
        }
    }

    // Karatsuba：ab = AC·β^{2l} + [(A+B)(C+D)-AC-BD]·β^l + BD
    //
    // c[0, cn) 只放积。pool 按层切开，禁止每层都从 Pool[0] 起：
    //   s1[sn] A+B，s2[sn] C+D，t[2sn] (A+B)(C+D)，t 的递归 scratch 从 pool+4*sn
    //   BD/AC 先算，可复用本层 pool；写完 s1/s2 之后，t 的递归必须错开。
    //   sn = r+1
    //
    //   下标:  0          l         2l        2n
    //   c:    [--------- BD (2l) ----------]
    //                  [-------- AD+BC --------]
    //                            [-------- AC (2r) ---------]
    static void gg_qumul(uint64_t* c, const uint64_t* a, size_t an, const uint64_t* b, size_t bn, uint64_t* const poolBegin = MemPool) {
        if (an == 0 || bn == 0) {
            return;
        }
        // 对外约定 an >= bn。切块最后一段会短于 B，递归进来必须再摆正，否则按 bn
        // 读短块会踩堆。
        if (an < bn) {
            gg_qumul(c, b, bn, a, an, poolBegin);
            return;
        }

        if (bn <= QUMUL_LEAF) {
            gg_umul(c, a, an, b, bn);
            return;
        }
        // 不等长：A = … + A1·β^{bn} + A0，AB = … + (A1B)·β^{bn} + A0B。
        // 每块和 B 等长（最后一块可能更短），快乘后再按偏移加到 c。
        // 后续块的积放 pool 头，这块的 scratch 从积后面起，避免踩 tmp。
        if (an != bn) {
            const size_t cn = an + bn;
            gg_qumul(c, a, bn, b, bn, poolBegin);
            // 第一段只写 2*bn 字，c 高部可能是脏的，加后续块之前必须清 c，不是清
            // Pool。
            memset(c + 2 * bn, 0, (an - bn) * sizeof(uint64_t));
            for (size_t off = bn, left = an - bn; left > 0;) {
                const size_t chunk = left < bn ? left : bn;
                uint64_t* const tmp = poolBegin;
                gg_qumul(tmp, a + off, chunk, b, bn, poolBegin + chunk + bn);
                gg_uadd(c + off, 0, c + off, cn - off, tmp, chunk + bn);
                off += chunk;
                left -= chunk;
            }
            return;
        }

        const size_t l = an / 2, r = an - l;
        const size_t cn = an + bn;
        const size_t sn = r + 1;
        const uint64_t *A = a + l, *B = a;
        const uint64_t *C = b + l, *D = b;

        uint64_t* const s1 = poolBegin;
        uint64_t* const s2 = poolBegin + sn;
        uint64_t* const t = poolBegin + 2 * sn;

        // BD 写 [0, 2l)。scratch 在 pool，返回后可被 AC 复用。
        gg_qumul(c, B, l, D, l, poolBegin);

        // AC 写 [2l, 2l+2r)。dest 与 pool 不重叠，清 AC 只为 dest 可能带脏字。
        memset(c + 2 * l, 0, 2 * r * sizeof(uint64_t));
        gg_qumul(c + 2 * l, A, r, C, r, poolBegin);

        // AD+BC = (A+B)(C+D) - AC - BD。AC、BD 还在 c 里，只能读，减在 t 上做。
        // A、C 更长（r >= l），和写成 r+1 字。低 r 字 gg_uadd
        // 会整段覆盖，只需清进位字。
        s1[r] = 0;
        s2[r] = 0;
        gg_uadd(s1, 0, A, r, B, l);
        gg_uadd(s2, 0, C, r, D, l);

        // t 落在 pool 里，内层 scratch 必须从 pool+4*sn 起，否则会覆盖 s1/s2/t。
        gg_qumul(t, s1, sn, s2, sn, poolBegin + 4 * sn);
        gg_usub(t, t, 2 * sn, c + 2 * l, 2 * r);
        gg_usub(t, t, 2 * sn, c, 2 * l);
        // c+l 就是低位那 l 个 0。窗口 cn-l，进位往 AC 高字传。
        gg_uadd(c + l, 0, c + l, cn - l, t, 2 * sn);
    }

    static void g_square(uint64_t* c, const uint64_t* a, size_t an) {
    }

    static void divmod(uint64_t& remainder, gmp_uint& dividend,
                       uint64_t divisor) {
        // divisor == 0 异常
        catchDivisorException(divisor);

        remainder = 0;
        // divisor == 1 ===> 商dividend,余0
        if (divisor != 1) {
            size_t i = dividend.Size;
            while (i > 0) {
                uint64_t& low = dividend.Data[--i];
                remainder = div_u128(remainder, low, divisor, &low);
            }
        }
        dividend.trimAfterZero();
    }

    gmp_uint& operator+=(const gmp_uint& other) {
        // 只在自己更短时补高 0；等长不预留进位字，有进位再在尾部插 1
        if (Size < other.Size) {
            resize(other.Size + 1);
        }

        size_t j = 0;
        uint8_t carry = 0;
        // 对齐相加
        while (j < other.Size) {
            carry = add_u64(carry, Data[j], other.Data[j], &Data[j]);
            ++j;
        }
        // 进位传递
        while (carry) {
            if (j == Size) {
                pushWord(carry);
                break;
            }
            carry = add_u64(carry, Data[j], 0, &Data[j]);
            ++j;
        }
        return *this;
    }

    gmp_uint& operator+=(uint64_t other) {
        for (size_t i = 0; i < Size && other; ++i) {
            other = add_u64(0, Data[i], other, &Data[i]);
        }
        // 还有进位
        if (other) {
            pushWord(other);
        }
        return *this;
    }

    gmp_uint& operator-=(const gmp_uint& other) {
        int cmp = compare(*this, other);
        if (cmp < 0) {
            throw std::underflow_error("gmp_uint::sub underflow");
        }
        if (cmp == 0) {
            assign(1, 0);
            return *this;
        }
        uint8_t borrow = 0;
        size_t j = 0;
        while (j < other.Size) {
            borrow = sub_u64(borrow, Data[j], other.Data[j], &Data[j]);
            ++j;
        }
        // 因为A > B 故j不会越界
        while (borrow) {
            borrow = sub_u64(borrow, Data[j], 0, &Data[j]);
            ++j;
        }
        // trimAfterZero(*this);

        return *this;
    }

    gmp_uint& operator-=(uint64_t other) {
        int cmp = compare(*this, other);
        if (cmp < 0) {
            throw std::underflow_error("gmp_uint::sub underflow");
        }
        if (cmp == 0) {
            assign(1, 0);
            return *this;
        }
        // A > B 故一定不会溢出
        for (int i = 0; i < Size && other; ++i) {
            other = sub_u64(0, Data[i], other, &Data[i]);
        }
        // trimAfterZero(*this);
        return *this;
    }

    gmp_uint& operator*=(const gmp_uint& other) {
        if (eqSmall(0)) {
            return *this;
        }
        if (other.Size == 1) {
            return *this *= other.Data[0];
        }

        size_t newSize = Size + other.Size;
        uint64_t* result = new uint64_t[newSize]{};

        gg_qumul(result, Data, Size, other.Data, other.Size);

        if (newSize > 1 && result[newSize - 1] == 0) {
            --newSize;
        }

        return *this = gmp_uint(result, newSize, newSize);
    }

    // 乘法大部分情况下 是要扩容的
    gmp_uint& operator*=(uint64_t other) {
        if (eqSmall(0) || other == 1) {
            return *this;
        }
        if (other == 0) {
            trimToSmall(0);
            return *this;
        }
        uint64_t carry = 0;
        for (size_t i = 0; i < Size; ++i) {
            // hi,lo = a[i] * other
            uint64_t hi, lo = mul_u128(Data[i], other, &hi);
            // a[loIdx] = lo + carry (低位) hi+= lo + carry (高位)
            hi += add_u64(0, lo, carry, &Data[i]);
            // 跟新carry
            carry = hi;
        }
        if (carry) {
            pushWord(carry);
        }
        return *this;
    }

    gmp_uint& operator/=(uint64_t other) {
        uint64_t remainder;
        divmod(remainder, *this, other);
        return *this;
    }

    gmp_uint& operator%=(uint64_t other) {
        uint64_t remainder;
        divmod(remainder, *this, other);
        trimToSmall(remainder);
        return *this;
    }

    gmp_uint& operator<<=(size_t shift) {
        if (shift == 0) {
            return *this;
        }
        const size_t outShift = shift / 64;
        const size_t inShift = shift % 64;

        // 块内
        if (inShift) {
            size_t i = Size;
            const uint64_t carry = Data[Size - 1] >> (64 - inShift);
            if (carry) {
                reserve(Size + 1 + outShift);
                insert(Size, 1, carry);
            } else {
                reserve(Size + outShift);
            }

            for (; i >= 5; i -= 4) {
                const __m256i x =
                    _mm256_loadu_si256(reinterpret_cast<const __m256i*>(Data + i - 4));
                const __m256i y =
                    _mm256_loadu_si256(reinterpret_cast<const __m256i*>(Data + i - 5));
                const __m256i z = _mm256_or_si256(
                                                  _mm256_slli_epi64(x, static_cast<int>(inShift)),
                                                  _mm256_srli_epi64(y, static_cast<int>(64 - inShift)));
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(Data + i - 4), z);
            }
            while (i > 1) {
                --i;
                Data[i] = (Data[i] << inShift) | (Data[i - 1] >> (64 - inShift));
            }
            Data[0] <<= inShift;
            // 把 YMM 寄存器的高 128 位清零，只保留低 128 位（XMM）。
            _mm256_zeroupper();
        }

        // 块间
        if (outShift) {
            insert(0, outShift, 0);
        }
        return *this;
    }

    gmp_uint& operator>>=(size_t shift) {
        if (shift == 0) {
            return *this;
        }
        const size_t outShift = shift / 64;
        const size_t inShift = shift % 64;

        // 块间
        if (outShift) {
            if (outShift >= Size) {
                assign(1, 0);
                return *this;
            }
            // 擦除前方
            erase(0, outShift);
        }

        // 块内
        if (inShift) {
            size_t i = 0;
            for (; i + 5 <= Size; i += 4) {
                const __m256i x =
                    _mm256_loadu_si256(reinterpret_cast<const __m256i*>(Data + i));
                const __m256i y =
                    _mm256_loadu_si256(reinterpret_cast<const __m256i*>(Data + i + 1));
                const __m256i z = _mm256_or_si256(
                                                  _mm256_srli_epi64(x, static_cast<int>(inShift)),
                                                  _mm256_slli_epi64(y, static_cast<int>(64 - inShift)));
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(Data + i), z);
            }
            for (; i + 1 < Size; ++i) {
                Data[i] = (Data[i] >> inShift) | (Data[i + 1] << (64 - inShift));
            }
            Data[Size - 1] >>= inShift;
            // 把 YMM 寄存器的高 128 位清零，只保留低 128 位（XMM）。
            _mm256_zeroupper();
        }
        trimAfterZero();
        return *this;
    }

    gmp_uint& operator&=(const gmp_uint& other) {
        // 小端对齐低字；多出的高字与 0 相与，直接丢掉
        const size_t n = Size < other.Size ? Size : other.Size;
        for (size_t i = 0; i < n; ++i) {
            Data[i] &= other.Data[i];
        }
        Size = n;
        trimAfterZero();
        return *this;
    }

    gmp_uint& operator&=(uint64_t other) {
        assign(1, Data[0] & other);
        return *this;
    }

    gmp_uint& operator|=(const gmp_uint& other) {
        // 小端对齐低字：重叠 [0, min)，other 更长则把高字接到尾部
        const size_t n = Size < other.Size ? Size : other.Size;
        for (size_t i = 0; i < n; ++i) {
            Data[i] |= other.Data[i];
        }
        if (Size < other.Size) {
            insert(Size, other.Data + Size, other.Size - Size);
        }
        // 不需要trim
        return *this;
    }

    gmp_uint& operator|=(uint64_t other) {
        Data[0] |= other;
        return *this;
    }

    gmp_uint& operator^=(const gmp_uint& other) {
        // 必须先异或重叠低字，再接 other
        // 的高字；先头插再整段异或会把补上的高字自异或成 0
        const size_t n = Size < other.Size ? Size : other.Size;
        for (size_t i = 0; i < n; ++i) {
            Data[i] ^= other.Data[i];
        }
        if (Size < other.Size) {
            insert(Size, other.Data + Size, other.Size - Size);
        }
        trimAfterZero();
        return *this;
    }

    gmp_uint& operator^=(uint64_t other) {
        Data[0] ^= other;
        return *this;
    }

    bool isOdd() const {
        return (Data[0] & 1) == 1;
    }

    bool isEven() const {
        return (Data[0] & 1) == 0;
    }

    bool isSmall() const {
        return Size == 1;
    }

    bool eqSmall(uint64_t x) const {
        return Size == 1 && Data[0] == x;
    }

    gmp_uint operator*(const gmp_uint& other) const {
        gmp_uint result(*this);
        result *= other;
        return result;
    }

    gmp_uint operator*(uint64_t other) const {
        gmp_uint result(*this);
        result *= other;
        return result;
    }

    friend gmp_uint operator*(uint64_t multiplicand, const gmp_uint& multiplier) {
        return multiplier * multiplicand;
    }

    //-------------------------------------------流运算符----------------------------------//

    friend std::ostream& operator<<(std::ostream& os, const gmp_uint& gmp) {
        return os;
    }

    void show() const {
        for (size_t i = 0; i < Size; ++i) {
            std::cout << Data[i] << " ";
        }
        std::cout << std::endl;
    }

private:
    //-------------------------------------------核心参数----------------------------------//

    // 叶子走 gg_umul。c 只要积 an+bn；Karatsuba scratch 走静态 MemPool。
    // S(512)=2020 字，快乘上限 512 字=32768bit。Pool 取 2048 字=16KB（2 次幂，比
    // 2020 多 224B）。
    enum : size_t {
        QUMUL_LEAF = 32,
        QUMUL_MAX_WORDS = 512,
        QUMUL_POOL_WORDS = 2048
    };

    uint64_t* Data{};
    size_t Size{};
    size_t Capacity{};
    // BSS 静态 scratch，加载时映射，乘法路径不整池 memset。S(512)=2020，对齐到
    // 2048 字。
    static uint64_t MemPool[QUMUL_POOL_WORDS];

    //-------------------------------------------分配相关----------------------------------//

    void initialize(uint64_t x) {
        Data = new uint64_t[1]{x};
        Size = Capacity = 1;
    }

    // 重新分配缓冲区 Size清零
    void reMallocClearOldData(size_t newCapacity) {
        newCapacity = qmax(newCapacity, 1);
        delete[] Data;
        Data = new uint64_t[newCapacity];
        Capacity = newCapacity;
        Size = 0;
    }

    // 重新分配缓冲区 拷贝旧数据
    void reMallocPadOldData(size_t newCapacity) {
        newCapacity = qmax(newCapacity, 1);
        Size = qmin(newCapacity, Size);

        uint64_t* fresh = new uint64_t[newCapacity];
        copyWords(fresh, Data, Size);
        delete[] Data;
        Data = fresh;
        Capacity = newCapacity;
    }

    // 扩容时按插入点拆开拷：旧[0,off)→新[0,off)，旧[off,Size)→新[off+n,...)，中间空
    // n 个字
    void reMallocOffPadOldData(size_t newCapacity, size_t off, size_t n) {
        newCapacity = qmax(newCapacity, 1);
        Size = qmin(newCapacity, Size);
        off = qmin(off, Size);

        uint64_t* fresh = new uint64_t[newCapacity];
        copyWords(fresh, Data, off);
        copyWords(fresh + off + n, Data + off, Size - off);
        delete[] Data;
        Data = fresh;
        Capacity = newCapacity;
    }

public:
    const uint64_t* begin() const {
        return Data;
    }

    const uint64_t* end() const {
        return Data + Size;
    }

    // 尾部追加一字；进位/乘高字走这里，不走通用 insert
    void pushWord(uint64_t w) {
        if (Size == Capacity) {
            reMallocPadOldData(adjustBase(Size + 1));
        }
        Data[Size++] = w;
    }

    // 16 字节（2 字）走 CRT memcpy 会用 XMM；AVX 移位后若没 vzeroupper 会很慢
    static void copyWords(uint64_t* dst, const uint64_t* src, size_t n) {
        if (n > 2) {
            memcpy(dst, src, n * sizeof(uint64_t));
            return;
        }
        while (n) {
            --n;
            dst[n] = src[n];
        }
    }

    // 2次幂调节：ceil 到 1,2,4,8,... ；base==0/1 -> 1
    static size_t adjustBase(size_t base) {
        if (base <= 1) {
            return 1;
        }

        const size_t lz = lzcnt_u64(base - 1);
        if (lz == 0) {
            throw std::overflow_error("adjustBase::base overflow");
        }
        return 1ull << (64 - lz);
    }

    //------------------------------------------缓冲区分配--------------------------------------//

    // 自适应扩容到 >= newSize 的 2 次幂 清空旧数据 触发扩容true
    bool adaptExpandClearOldData(size_t newSize) {
        if (newSize > Capacity) {
            reMallocClearOldData(adjustBase(newSize));
            return true;
        }
        return false;
    }

    // 自适应扩容到 >= newSize 的 2 次幂 填充旧数据 触发扩容true
    bool adaptExpandPadOldData(size_t newSize) {
        if (newSize > Capacity) {
            reMallocPadOldData(adjustBase(newSize));
            return true;
        }
        return false;
    }

    // 根据Size收缩合适Capacity
    void shrink_to_fit() {
        reMallocPadOldData(adjustBase(Size));
    }

    // 重新预留缓冲区
    void reserve(size_t newCapacity) {
        adaptExpandPadOldData(newCapacity);
    }

    // 扩大高位填 val，缩小丢掉高字。算术对齐/进位字走这里
    void resize(size_t newSize, uint64_t val = 0) {
        adaptExpandPadOldData(newSize);
        while (Size < newSize) {
            Data[Size++] = val;
        }
    }

    //------------------------------------------插入删除--------------------------------------//
    // 只用到整数运算要用到的常规插入,删除,扩容即可 private不对外提供调用 仅仅测试

    // 指定区间删除 [first,last)
    void erase(size_t first, size_t last) {
        if (first < last) {
            while (last < Size) {
                Data[first++] = Data[last++];
            }
            Size = first;
        }
    }

    void push_back(size_t count, uint64_t val = 0) {
        resize(Size + count, val);
    }

    void push_front(size_t count, uint64_t val = 0) {
        insert(0, count, val);
    }

    // 指定位置插入，可插索引 [0, Size]
    void insert(size_t where, size_t count, uint64_t val) {
        if (!count || where > Size) {
            return;
        }
        if (count > static_cast<size_t>(-1) - Size) {
            throw std::overflow_error("insert overflow");
        }
        const size_t newSize = Size + count;
        // 触发扩容：一次拷贝出 [where, where+count) 空洞，不再二次搬移
        if (newSize > Capacity) {
            reMallocOffPadOldData(adjustBase(newSize), where, count);
        } else {
            for (size_t i = Size; i > where;) {
                --i;
                Data[i + count] = Data[i];
            }
        }
        for (size_t i = 0; i < count; ++i) {
            Data[where + i] = val;
        }
        Size = newSize;
    }

    template <typename Ptr,
              typename std::enable_if<std::is_pointer<Ptr>::value, int>::type = 0>
    void insert(size_t where, const Ptr b, size_t n) {
        if (!b || !n || where > Size) {
            return;
        }
        if (n > static_cast<size_t>(-1) - Size) {
            throw std::overflow_error("insert overflow");
        }
        const size_t newSize = Size + n;
        if (newSize > Capacity) {
            reMallocOffPadOldData(adjustBase(newSize), where, n);
        } else {
            for (size_t i = Size; i > where;) {
                --i;
                Data[i + n] = Data[i];
            }
        }
        for (size_t i = 0; i < n; ++i) {
            Data[where + i] = b[i];
        }
        Size = newSize;
    }

    // 重新分配(原地覆盖) count为0 不能忽略
    void assign(size_t count, uint64_t val) {
        adaptExpandClearOldData(count);
        Size = count;
        for (size_t i = 0; i < count; ++i) {
            Data[i] = val;
        }
    }

    template <typename Ptr,
              typename std::enable_if<std::is_pointer<Ptr>::value, int>::type = 0>
    void assign(const Ptr b, size_t n) {
        adaptExpandClearOldData(n);
        Size = n;
        copyWords(Data, b, n);
    }

    void trimAfterZero() {
        if (Size == 0) {
            pushWord(0);
            return;
        }
        while (Size > 1 && Data[Size - 1] == 0) {
            --Size;
        }
    }

    static void leftAlign(gmp_uint& leftVal, gmp_uint& rightVal) {
        if (leftVal.Size < rightVal.Size) {
            leftVal.insert(leftVal.Size, rightVal.Size - leftVal.Size, 0);
        }
        if (leftVal.Size > rightVal.Size) {
            rightVal.insert(rightVal.Size, leftVal.Size - rightVal.Size, 0);
        }
    }

    //------------------------------------------整数运算---------------------------------------//

    // 约定调用方已 trimAfterZero：Size 即有效长度，最高字除非就是 0 否则不为 0
    static int compare(const gmp_uint& leftVal, const gmp_uint& rightVal) {
        if (leftVal.Size < rightVal.Size) {
            return -1;
        }
        if (leftVal.Size > rightVal.Size) {
            return 1;
        }
        size_t i = leftVal.Size;
        while (i > 0) {
            --i;
            if (leftVal.Data[i] < rightVal.Data[i]) {
                return -1;
            }
            if (leftVal.Data[i] > rightVal.Data[i]) {
                return 1;
            }
        }
        return 0;
    }

    static int compare(const gmp_uint& leftVal, uint64_t rightVal) {
        if (leftVal.Size > 1) {
            return 1;
        }
        if (leftVal.Data[0] < rightVal) {
            return -1;
        }
        if (leftVal.Data[0] > rightVal) {
            return 1;
        }
        return 0;
    }

    static int compare(uint64_t leftVal, const gmp_uint& rightVal) {
        return -compare(rightVal, leftVal);
    }

    static uint64_t qmax(uint64_t x, uint64_t y) {
        return x >= y ? x : y;
    }

    static uint64_t qmin(uint64_t x, uint64_t y) {
        return x <= y ? x : y;
    }

    void catchDivisorException() const {
        if (eqSmall(0)) {
            throw std::runtime_error("gmp_uint::divisor could not be zero");
        }
    }

    static void catchDivisorException(uint64_t x) {
        if (x == 0) {
            throw std::runtime_error("gmp_uint::divisor could not be zero");
        }
    }

    template <typename T>
    static void qswap(T& left, T& right) {
        T temp = left;
        left = right;
        right = temp;
    }
};
