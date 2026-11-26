#pragma once
#include <stdexcept>
#include <vector>
#include "sm4.h"
class SymCryptor {
public:
    enum class Direction {
        ENCRYPT,
        DECRYPT
    };

    virtual ~SymCryptor() = default;

    // std::vector<uint8_t> ecb(Direction direction, const std::vector<uint8_t> &inData) {
    //
    // }

private:
    virtual std::vector<uint8_t> SMY_BlockCrypt(Direction direction, const std::vector<uint8_t> &inData) = 0;


    //
    // std::vector<uint8_t> cbc();
    //
    // std::vector<uint8_t> ctr();
    //
    // std::vector<uint8_t> cfb();
    //
    // std::vector<uint8_t> ofb();
};


class SM4Cryptor : public SymCryptor {
public:
    explicit SM4Cryptor(const uint8_t MK[16]) {
        SM4_GenRK(RK, MK);
    }

    explicit SM4Cryptor(const std::vector<uint8_t> &MK)
        : SM4Cryptor(MK.data()) {
    }

private:
    //轮密钥
    uint32_t RK[32]{};

    //单块操作
    std::vector<uint8_t> SMY_BlockCrypt(Direction direction, const std::vector<uint8_t> &inData) override {
        if (inData.size() != SM4_BLOCK_SIZE) {
            throw std::runtime_error("sm4 crypt data block must 128bit");
        }
        std::vector<uint8_t> outData(SM4_BLOCK_SIZE, 0);
        SM4_RKBlockCrypt(outData.data(), static_cast<uint8_t>(direction), inData.data(), RK);
        return outData;
    }
};
