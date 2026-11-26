#pragma once
#include <cstdint>
//-----------------------------------------兼容 cl / gcc /llm---------------------------------------

#if defined(_MSC_VER)
#include <intrin.h>

inline uint8_t add_u64(uint8_t carry, uint64_t augend, uint64_t addend, uint64_t* lowProduct) {
    return _addcarry_u64(carry, augend, addend, lowProduct);
}

inline uint8_t sub_u64(uint8_t borrow, uint64_t minuend, uint64_t subtrahend, uint64_t* lowProduct) {
    return _subborrow_u64(borrow, minuend, subtrahend, lowProduct);
}

inline uint64_t mul_u128(uint64_t multiplier, uint64_t multiplicand, uint64_t* highProduct) {
    return _umul128(multiplier, multiplicand, highProduct);
}

inline uint64_t div_u128(uint64_t hiDividend, uint64_t loDividend, uint64_t divisor, uint64_t* remainder) {
    return _udiv128(hiDividend, loDividend, divisor, remainder);
}

inline size_t lzcnt_u64(uint64_t x) {
    return _lzcnt_u64(x);
}

#elif defined(__GNUC__)
// GCC、Clang、Apple Clang 都会定义 __GNUC__（没有 _GNU_ / _GUN_）

inline uint8_t add_u64(uint8_t carry, uint64_t augend, uint64_t addend, uint64_t* lowProduct) {
    const unsigned __int128 sum =
        static_cast<unsigned __int128>(augend) + addend + carry;
    *lowProduct = static_cast<uint64_t>(sum);
    return static_cast<uint8_t>(sum >> 64);
}

inline uint8_t sub_u64(uint8_t borrow, uint64_t minuend, uint64_t subtrahend, uint64_t* lowProduct) {
    const unsigned __int128 rhs =
        static_cast<unsigned __int128>(subtrahend) + borrow;
    const unsigned __int128 diff = static_cast<unsigned __int128>(minuend) - rhs;
    *lowProduct = static_cast<uint64_t>(diff);
    // minuend - (borror + subtrahend) 变小 ===> 有借位
    return static_cast<unsigned __int128>(minuend) < rhs;
}

inline uint64_t mul_u128(uint64_t multiplier, uint64_t multiplicand, uint64_t* highProduct) {
    const unsigned __int128 prod =
        static_cast<unsigned __int128>(multiplier) * multiplicand;
    *highProduct = static_cast<uint64_t>(prod >> 64);
    return static_cast<uint64_t>(prod);
}

inline uint64_t div_u128(uint64_t hiDividend, uint64_t loDividend, uint64_t divisor, uint64_t* remainder) {
    const unsigned __int128 dividend =
        (static_cast<unsigned __int128>(hiDividend) << 64) | loDividend;
    *remainder = static_cast<uint64_t>(dividend % divisor);
    return static_cast<uint64_t>(dividend / divisor);
}

inline size_t lzcnt_u64(uint64_t x) {
    return x ? static_cast<size_t>(__builtin_clzll(x)) : 64;
}

#endif
