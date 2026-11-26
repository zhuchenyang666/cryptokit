cmake_minimum_required(VERSION 3.16)

project(cryptokit)

set(CMAKE_CXX_STANDARD 11)

add_executable(cryptokit
        main.cpp
        symmetry/sm4.cpp
        symmetry/SymCryptor.cpp
        symmetry/SymCryptor.h
        symmetry/SM4Cryptor.cpp
        hash/sm3.cpp
        CryptoUtils.cpp
        CryptoUtils.h
        hash/sha1.cpp
        symmetry/symmetry.h
        hash/sha256.cpp
        hash/sha384.cpp
        hash/sha512.cpp
        symmetry/des.cpp
        symmetry/des_test.cpp
        symmetry/rc6.cpp
        symmetry/aes.h
        Integer/BigNum.cpp
        base/base.cpp
        base/base.h
        base/base_test.cpp
        symmetry/sm4.h
        symmetry/rc6.h
        symmetry/des.h
        symmetry/aes.cpp
        asymmetry/rsa.cpp
        asymmetry/rsa.h
        asymmetry/rsa_test.cpp
        hexkit.cpp
        hexkit.h
        hash/sha224.cpp
        hash/sha3_256.cpp
        hash/sha3_512.cpp
        hash/md5.cpp
        asymmetry/sm2.cpp
        asymmetry/sm2.h
        Integer/stdintex.cpp
        Integer/stdintex.h
        Integer/gmp.cpp
        Integer/gmp.h
        Integer/gmp_test.cpp
)

if (MSVC)
    target_compile_options(cryptokit PRIVATE /utf-8 /arch:AVX2)
else ()
    target_compile_options(cryptokit PRIVATE -mavx2)
endif ()