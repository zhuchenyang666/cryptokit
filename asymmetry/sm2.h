#pragma once
#include "../Integer/BigNum.h"

const BigNum P("0xFFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF00000000FFFFFFFFFFFFFFFF");
const BigNum A("0xFFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF00000000FFFFFFFFFFFFFFFC");
const BigNum B("0x28E9FA9E9D9F5E344D5A9E4BCF6509A7F39789F515AB8F92DDBCBD414D940E93");
const BigNum N("0xFFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFF7203DF6B21C6052B53BBF40939D54123");
const BigNum Gx("0x32C4AE2C1F1981195F9904466A39C9948FE30BBFF2660BE1715A4589334C74C7");
const BigNum Gy("0xBC3736A2F4F6779C59BDCEE36B692153D0A9877CC62A474002DF32E52139F0A0");
const BigNum H(1);

class SM2Point {
public:
    SM2Point(const BigNum &x, const BigNum &y, bool isInfinity = false) {
        if (isInfinity) {
            this->x = x;
            if (x >= P) {
                this->x %= P;
            }
            this->y = y;
            if (y >= P) {
                this->y %= P;
            }
        }
        this->isInfinity = isInfinity;
    }

    bool isOnCurve() const {
        if (isInfinity) {
            return true;
        }
        BigNum left = y * y % P;
        BigNum right = (x * x * x + A + x + B) % P;
        return left == right;
    }

private:
    BigNum x{}, y{};
    bool isInfinity{};
};
