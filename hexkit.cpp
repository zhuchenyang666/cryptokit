#include "hexkit.h"

static bool checkHex(const char *hexStr, uint32_t hSize) {
    if (hexStr == nullptr) return false;
    for (uint32_t i = 0; i < hSize; ++i) {
        char ch = hexStr[i];
        if (!(ch >= '0' && ch <= '9' || ch >= 'A' && ch <= 'F' || ch >= 'a' && ch <= 'f')) {
            return false;
        }
    }
    return true;
}

int hexToBytes(uint8_t *bytes, uint32_t *bSize, const char *hexStr, uint32_t hSize) {
    if (!hexStr || !bytes || !bSize) {
        return 1;
    }
    if (*bSize < (hSize + 1) / 2) {
        return 2;
    }

    auto hexValue = [](char ch)-> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'A' && ch <= 'F') return ch - 'A' + 0x0A;
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 0x0A;
        return -1;
    };

    uint32_t i = 0;
    uint32_t k = 0;
    int hi, lo;
    if (hSize % 2 == 1) {
        lo = hexValue(hexStr[0]);
        if (lo == -1) return -1;
        bytes[k++] = lo;
        i = 1;
    }

    for (; i < hSize; i += 2) {
        hi = hexValue(hexStr[i]);
        lo = hexValue(hexStr[i + 1]);
        if (hi == -1 || lo == -1) return -1;
        bytes[k++] = static_cast<uint8_t>(hi << 4) | lo;
    }

    *bSize = k;
    return 0;
}

int bytesToHex(char *hexStr, uint32_t *hSize, const uint8_t *bytes, uint32_t bSize) {
    if (!hexStr || !bytes || !hSize) {
        return 1;
    }

    if (*hSize < bSize * 2) {
        return 2;
    }

    for (uint32_t i = 0; i < bSize; ++i) {
        const char *bytesHexMap = "0123456789ABCDEF";
        uint8_t b = bytes[i];
        hexStr[2 * i] = bytesHexMap[b >> 4];
        hexStr[2 * i + 1] = bytesHexMap[b & 0x0F];
    }

    hexStr[2 * bSize] = '\0';
    return 0;
}
