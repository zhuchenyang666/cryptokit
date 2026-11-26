#pragma once
#include <array>
#include <cstdint>
#include <cstring>

//e 常取 小整数65537
void RSA_Encrypt(
    uint8_t *C, uint32_t *cSize, const uint8_t *M, uint32_t mSize,
    const uint8_t *n, uint32_t nSize, uint64_t e
);

//e 取 大整数
void RSA_Encrypt(
    uint8_t *C, uint32_t *cSize, const uint8_t *M, uint32_t mSize,
    const uint8_t *n, uint32_t nSize, const uint8_t *e, uint32_t eSize
);

void RSA_Decrypt(
    uint8_t *M, uint32_t *mSize, const uint8_t *C, uint32_t cSize,
    const uint8_t *n, uint32_t nSize, const uint8_t *d, uint32_t dSize
);

// 大端定宽：有效字节靠右，前方补 0
template<size_t DstN, size_t SrcN>
void rsaRightAlign(std::array<uint8_t, DstN> &dst, const std::array<uint8_t, SrcN> &src, uint32_t used) {
    dst.fill(0);
    if (used == 0 || used > DstN) {
        return;
    }
    memcpy(dst.data() + (DstN - used), src.data(), used);
}

template<size_t CSize, size_t MSize, size_t NSize>
void RSA_Encrypt(
    std::array<uint8_t, CSize> &C,
    const std::array<uint8_t, MSize> &M,
    const std::array<uint8_t, NSize> &n,
    uint64_t e
) {
    constexpr size_t TmpN = CSize < 64 ? 64 : CSize;
    std::array<uint8_t, TmpN> tmp{};
    uint32_t cSize = TmpN;
    RSA_Encrypt(tmp.data(), &cSize, M.data(), static_cast<uint32_t>(MSize),
                n.data(), static_cast<uint32_t>(NSize), e);
    rsaRightAlign(C, tmp, cSize);
}

template<size_t CSize, size_t MSize, size_t NSize, size_t ESize>
void RSA_Encrypt(
    std::array<uint8_t, CSize> &C,
    const std::array<uint8_t, MSize> &M,
    const std::array<uint8_t, NSize> &n,
    const std::array<uint8_t, ESize> &e
) {
    constexpr size_t TmpN = CSize < 64 ? 64 : CSize;
    std::array<uint8_t, TmpN> tmp{};
    uint32_t cSize = TmpN;
    RSA_Encrypt(tmp.data(), &cSize, M.data(), static_cast<uint32_t>(MSize),
                n.data(), static_cast<uint32_t>(NSize),
                e.data(), static_cast<uint32_t>(ESize));
    rsaRightAlign(C, tmp, cSize);
}

template<size_t MSize, size_t CSize, size_t NSize, size_t DSize>
void RSA_Decrypt(
    std::array<uint8_t, MSize> &M,
    const std::array<uint8_t, CSize> &C,
    const std::array<uint8_t, NSize> &n,
    const std::array<uint8_t, DSize> &d
) {
    constexpr size_t TmpN = MSize < 64 ? 64 : MSize;
    std::array<uint8_t, TmpN> tmp{};
    uint32_t mSize = TmpN;
    RSA_Decrypt(tmp.data(), &mSize, C.data(), static_cast<uint32_t>(CSize),
                n.data(), static_cast<uint32_t>(NSize),
                d.data(), static_cast<uint32_t>(DSize));
    rsaRightAlign(M, tmp, mSize);
}

class RSA {
protected:
    struct Cursor {
        const uint8_t *ptr;
        uint32_t beg;
        uint32_t end;
    };

    //光标从TLV的L第一个字节 移动到V的第一个字节
    static bool derLen(Cursor &cursor, uint32_t &len) {
        if (cursor.beg >= cursor.end) {
            return false;
        }

        uint8_t b = cursor.ptr[cursor.beg++];
        //<0x80 即最高位为0
        if (b < 0x80) {
            len = b;
            return cursor.beg + len <= cursor.end;
        }

        //0x8x 即高位1 后7bit表示剩余长度字节 只接受0x81 0x82 0x83 0x84
        uint32_t n = b & 0x7F;
        if (n == 0 || n > 4 || cursor.beg + n > cursor.end) {
            return false;
        }
        len = 0;
        while (n) {
            len = (len << 8) | cursor.ptr[cursor.beg++];
            --n;
        }
        return cursor.beg + len <= cursor.end;
    }

    //Tag校验 outer光标移到外部下1个TLV的T ,inner指向内部第1个TLV的T
    static bool derEnter(uint8_t tag, Cursor &outer, Cursor &inner) {
        if (outer.beg >= outer.end || outer.ptr[outer.beg] != tag) {
            return false;
        }
        //将光标移动到L第1个字节 即跳过Tag
        ++outer.beg;

        uint32_t len = 0;
        //此时光标移动到了Value的第一个字节
        if (!derLen(outer, len)) {
            return false;
        }

        inner.ptr = outer.ptr;
        inner.beg = outer.beg;
        inner.end = outer.beg + len;

        //outer 移动到下一个外部TLV
        outer.beg += len;

        return true;
    }

    //跳过内部TLV
    static bool derSkip(uint8_t tag, Cursor &cursor) {
        Cursor inner{};
        return derEnter(tag, cursor, inner);
    }

    //取 Tag 0x02 整数，去掉符号位前导 0，大端右对齐写入 dst
    template<size_t N>
    static bool derInt(std::array<uint8_t, N> &dst, Cursor &cursor) {
        Cursor inner{};
        if (!derEnter(0x02, cursor, inner)) {
            return false;
        }

        const uint8_t *beg_ptr = inner.ptr + inner.beg;
        const uint8_t *end_ptr = inner.ptr + inner.end;

        //去掉前导0 至少留下1个0
        while (beg_ptr + 1 < end_ptr && *beg_ptr == 0) {
            ++beg_ptr;
        }

        const uint32_t n = static_cast<uint32_t>(end_ptr - beg_ptr);
        if (n == 0 || n > N) {
            return false;
        }
        dst.fill(0);
        memcpy(dst.data() + (N - n), beg_ptr, n);
        return true;
    }
};

template<uint32_t ModBit>
class RSAPublic : public RSA {
public:
    static constexpr uint32_t ModByte = (ModBit + 7) / 8;
    static constexpr uint32_t HalfModByte = ModByte / 2;
    using ModArray = std::array<uint8_t, ModByte>;
    using ExpArray = std::array<uint8_t, 4>;

    RSAPublic() = default;

    template<size_t N>
    explicit RSAPublic(const std::array<uint8_t, N> &bytes) {
        updatePublicKey(bytes);
    }

    //原地覆盖 X.509 SubjectPublicKeyInfo / 裸 PKCS#1 RSAPublicKey
    template<size_t N>
    int updatePublicKey(const std::array<uint8_t, N> &bytes) {
        n.fill(0);
        e.fill(0);
        if (N == 0) {
            return 1;
        }
        Cursor cursor{bytes.data(), 0, static_cast<uint32_t>(N)};
        Cursor seq{};
        if (!derEnter(0x30, cursor, seq)) {
            return 1;
        }
        if (seq.beg >= seq.end) {
            return 1;
        }
        // SPKI: SEQUENCE { AlgorithmIdentifier, BIT STRING }
        // PKCS#1: SEQUENCE { INTEGER n, INTEGER e }
        if (seq.ptr[seq.beg] == 0x02) {
            return parsePKCS1(seq);
        }
        return parseX509(seq);
    }

    const ModArray &getN() const { return n; }
    const ExpArray &getE() const { return e; }

    template<size_t MSize>
    void encrypt(ModArray &C, const std::array<uint8_t, MSize> &M) const {
        RSA_Encrypt(C, M, n, e);
    }

private:
    ModArray n{};
    ExpArray e{};

    int parsePKCS1(Cursor pk) {
        if (!derInt(n, pk)) {
            return 6;
        }
        if (!derInt(e, pk)) {
            return 7;
        }
        return 0;
    }

    int parseX509(Cursor seq) {
        Cursor bits{}, pk{};
        //跳过 AlgorithmIdentifier
        if (!derSkip(0x30, seq)) {
            return 2;
        }
        if (!derEnter(0x03, seq, bits)) {
            return 3;
        }
        //BIT STRING 首字节为 unused bits，RSA 必须为 0
        if (bits.beg >= bits.end || bits.ptr[bits.beg] != 0) {
            return 4;
        }
        ++bits.beg;
        if (!derEnter(0x30, bits, pk)) {
            return 5;
        }
        return parsePKCS1(pk);
    }
};


template<uint32_t ModBit>
class RSAPrivate : public RSA {
public:
    static constexpr uint32_t ModByte = (ModBit + 7) / 8;
    static constexpr uint32_t HalfModByte = ModByte / 2;
    using ModArray = std::array<uint8_t, ModByte>;
    using ExpArray = std::array<uint8_t, 4>;
    using HalfArray = std::array<uint8_t, HalfModByte>;

    RSAPrivate() = default;

    template<size_t N>
    explicit RSAPrivate(const std::array<uint8_t, N> &bytes) {
        updatePrivateKey(bytes);
    }

    //原地覆盖 PKCS#8 PrivateKeyInfo / 裸 PKCS#1 RSAPrivateKey
    template<size_t N>
    int updatePrivateKey(const std::array<uint8_t, N> &bytes) {
        clear();
        if (N == 0) {
            return 1;
        }
        Cursor cursor{bytes.data(), 0, static_cast<uint32_t>(N)};
        Cursor seq{};
        if (!derEnter(0x30, cursor, seq)) {
            return 1;
        }
        if (!derSkip(0x02, seq)) {
            return 2;
        }
        if (seq.beg >= seq.end) {
            return 2;
        }
        // PKCS#8: version 后是 AlgorithmIdentifier(SEQUENCE)
        // PKCS#1: version 后是 n(INTEGER)
        if (seq.ptr[seq.beg] == 0x30) {
            return parsePKCS8(seq);
        }
        if (seq.ptr[seq.beg] == 0x02) {
            Cursor rsa{bytes.data(), 0, static_cast<uint32_t>(N)};
            Cursor inner{};
            if (!derEnter(0x30, rsa, inner)) {
                return 1;
            }
            return parsePKCS1(inner);
        }
        return 3;
    }

    const ModArray &getN() const { return n; }
    const ExpArray &getE() const { return e; }
    const ModArray &getD() const { return d; }
    const HalfArray &getP() const { return p; }
    const HalfArray &getQ() const { return q; }
    const HalfArray &getDP() const { return dP; }
    const HalfArray &getDQ() const { return dQ; }
    const HalfArray &getQInv() const { return qInv; }

    void decrypt(ModArray &M, const ModArray &C) const {
        RSA_Decrypt(M, C, n, d);
    }

private:
    ModArray n{};
    ExpArray e{};
    ModArray d{};
    HalfArray p{};
    HalfArray q{};
    HalfArray dP{};
    HalfArray dQ{};
    HalfArray qInv{};

    void clear() {
        n.fill(0);
        e.fill(0);
        d.fill(0);
        p.fill(0);
        q.fill(0);
        dP.fill(0);
        dQ.fill(0);
        qInv.fill(0);
    }

    //rsa 指向 RSAPrivateKey SEQUENCE 的内容：version, n, e, d, p, q, dP, dQ, qInv
    int parsePKCS1(Cursor rsa) {
        if (!derSkip(0x02, rsa)) {
            return 6;
        }
        if (!derInt(n, rsa)) {
            return 7;
        }
        if (!derInt(e, rsa)) {
            return 8;
        }
        if (!derInt(d, rsa)) {
            return 9;
        }
        if (!derInt(p, rsa)) {
            return 10;
        }
        if (!derInt(q, rsa)) {
            return 11;
        }
        if (!derInt(dP, rsa)) {
            return 12;
        }
        if (!derInt(dQ, rsa)) {
            return 13;
        }
        if (!derInt(qInv, rsa)) {
            return 14;
        }
        return 0;
    }

    //seq 已跳过 PKCS#8 version，当前位置是 AlgorithmIdentifier
    int parsePKCS8(Cursor seq) {
        Cursor oct{}, rsa{};
        if (!derSkip(0x30, seq)) {
            return 3;
        }
        if (!derEnter(0x04, seq, oct)) {
            return 4;
        }
        if (!derEnter(0x30, oct, rsa)) {
            return 5;
        }
        return parsePKCS1(rsa);
    }
};
