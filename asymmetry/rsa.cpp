#include "rsa.h"
#include "../Integer/BigNum.h"

void RSA_Encrypt(
    uint8_t *C, uint32_t *cSize, const uint8_t *M, uint32_t mSize,
    const uint8_t *n, uint32_t nSize, uint64_t e
) {
    //构造大整数
    BigNum base(M, mSize), N(n, nSize);
    //加密 m ^ e % n
    base = BigNum::powMod(std::move(base), e, N);
    //转回字节
    base.toBytes(C, cSize);
}

void RSA_Encrypt(
    uint8_t *C, uint32_t *cSize, const uint8_t *M, uint32_t mSize,
    const uint8_t *n, uint32_t nSize, const uint8_t *e, uint32_t eSize
) {
    //构造大整数
    BigNum base(M, mSize), E(e, eSize), N(n, nSize);
    //加密 m ^ e % n
    base = BigNum::powMod(std::move(base), std::move(E), N);
    //转回字节
    base.toBytes(C, cSize);
}

void RSA_Decrypt(
    uint8_t *M, uint32_t *mSize, const uint8_t *C, uint32_t cSize,
    const uint8_t *n, uint32_t nSize, const uint8_t *d, uint32_t dSize
) {
    //构造大整数
    BigNum base(C, cSize), D(d, dSize), N(n, nSize);
    //解密 c ^ d % n
    base = BigNum::powMod(std::move(base), std::move(D), N);
    //转回字节
    base.toBytes(M, mSize);
}


