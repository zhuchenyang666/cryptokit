#include "base.h"

#include <cstdio>
#include <cstring>
#include <cstdint>

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *name) {
    if (ok) {
        ++g_pass;
        std::printf("[PASS] %s\n", name);
    } else {
        ++g_fail;
        std::printf("[FAIL] %s\n", name);
    }
}

static bool bytes_eq(const void *a, const void *b, uint32_t n) {
    return n == 0 || std::memcmp(a, b, n) == 0;
}

static bool encode_eq(const uint8_t *in, uint32_t inSize, const char *expect) {
    char out[1024];
    uint32_t outSize = sizeof(out);
    const uint32_t expectSize = static_cast<uint32_t>(std::strlen(expect));
    if (encode64(out, &outSize, in, inSize) != 0) {
        return false;
    }
    return outSize == expectSize && bytes_eq(out, expect, expectSize);
}

static bool decode_eq(const char *in, const uint8_t *expect, uint32_t expectSize) {
    uint8_t out[1024];
    uint32_t outSize = sizeof(out);
    const uint32_t inSize = static_cast<uint32_t>(std::strlen(in));
    if (decode64(out, &outSize, in, inSize) != 0) {
        return false;
    }
    return outSize == expectSize && bytes_eq(out, expect, expectSize);
}

static bool roundtrip(const uint8_t *in, uint32_t inSize) {
    char enc[2048];
    uint32_t encSize = sizeof(enc);
    if (encode64(enc, &encSize, in, inSize) != 0) {
        return false;
    }
    uint8_t dec[2048];
    uint32_t decSize = sizeof(dec);
    if (decode64(dec, &decSize, enc, encSize) != 0) {
        return false;
    }
    return decSize == inSize && bytes_eq(dec, in, inSize);
}

static void test_rfc4648() {
    struct Case {
        const char *plain;
        const char *b64;
    };
    const Case cases[] = {
        {"", ""},
        {"f", "Zg=="},
        {"fo", "Zm8="},
        {"foo", "Zm9v"},
        {"foob", "Zm9vYg=="},
        {"fooba", "Zm9vYmE="},
        {"foobar", "Zm9vYmFy"},
        {"M", "TQ=="},
        {"Ma", "TWE="},
        {"Man", "TWFu"},
    };
    for (const auto &c : cases) {
        const auto *plain = reinterpret_cast<const uint8_t *>(c.plain);
        const uint32_t n = static_cast<uint32_t>(std::strlen(c.plain));
        char name[80];
        std::snprintf(name, sizeof(name), "RFC4648 encode \"%s\"", c.plain);
        check(encode_eq(plain, n, c.b64), name);
        std::snprintf(name, sizeof(name), "RFC4648 decode \"%s\"", c.b64);
        check(decode_eq(c.b64, plain, n), name);
    }
}

static void test_roundtrip_lengths() {
    uint8_t buf[64];
    for (uint32_t i = 0; i < sizeof(buf); ++i) {
        buf[i] = static_cast<uint8_t>(0xA5 ^ i);
    }
    for (uint32_t n = 0; n <= sizeof(buf); ++n) {
        char name[40];
        std::snprintf(name, sizeof(name), "roundtrip len=%u", n);
        check(roundtrip(buf, n), name);
    }
}

static void test_binary() {
    const uint8_t zeros[6] = {0, 0, 0, 0, 0, 0};
    check(encode_eq(zeros, 3, "AAAA"), "encode 000000");
    check(decode_eq("AAAA", zeros, 3), "decode AAAA");
    check(roundtrip(zeros, 6), "roundtrip 6 zero bytes");

    const uint8_t maxb[] = {0xFF, 0xFF, 0xFF};
    check(encode_eq(maxb, 3, "////"), "encode FFFFFF");
    check(decode_eq("////", maxb, 3), "decode ////");

    const uint8_t plus[] = {0xFB, 0xEF, 0xBE};
    check(encode_eq(plus, 3, "++++"), "encode alphabet +");
    check(decode_eq("++++", plus, 3), "decode ++++");

    uint8_t all[256];
    for (int i = 0; i < 256; ++i) {
        all[i] = static_cast<uint8_t>(i);
    }
    check(roundtrip(all, 256), "roundtrip 0..255");
}

static void test_encode_errors() {
    char out[16];
    uint32_t outSize = sizeof(out);
    const uint8_t in[] = {'f'};

    check(encode64(nullptr, &outSize, in, 1) == 1, "encode null outData");
    check(encode64(out, nullptr, in, 1) == 1, "encode null outSize");
    check(encode64(out, &outSize, nullptr, 1) == 1, "encode null inData");

    outSize = 3;
    check(encode64(out, &outSize, in, 1) == 2, "encode buffer too small");
    check(outSize == 3, "encode small buffer keeps outSize");

    outSize = 4;
    check(encode64(out, &outSize, in, 1) == 0 && outSize == 4, "encode exact buffer");
}

static void test_decode_errors() {
    uint8_t out[16];
    uint32_t outSize = sizeof(out);
    const char *ok = "Zg==";

    check(decode64(nullptr, &outSize, ok, 4) == 1, "decode null outData");
    check(decode64(out, nullptr, ok, 4) == 1, "decode null outSize");
    check(decode64(out, &outSize, nullptr, 4) == 1, "decode null inData");

    outSize = sizeof(out);
    check(decode64(out, &outSize, "Zg=", 3) == 2, "decode length not multiple of 4");

    outSize = 0;
    check(decode64(out, &outSize, ok, 4) == 2, "decode buffer too small");

    outSize = sizeof(out);
    check(decode64(out, &outSize, "Zg!?", 4) == 3, "decode invalid char");
    outSize = sizeof(out);
    check(decode64(out, &outSize, "====", 4) == 3, "decode too many padding");
    outSize = sizeof(out);
    check(decode64(out, &outSize, "A===", 4) == 3, "decode three padding");
}

static void test_min_buffer() {
    uint8_t d1[1];
    uint32_t n = 1;
    check(decode64(d1, &n, "Zg==", 4) == 0 && n == 1 && d1[0] == 'f', "decode min buf pad2");

    uint8_t d2[2];
    n = 2;
    check(decode64(d2, &n, "Zm8=", 4) == 0 && n == 2 && d2[0] == 'f' && d2[1] == 'o',
          "decode min buf pad1");

    uint8_t d3[3];
    n = 3;
    const uint8_t foo[] = {'f', 'o', 'o'};
    check(decode64(d3, &n, "Zm9v", 4) == 0 && n == 3 && bytes_eq(d3, foo, 3), "decode min buf pad0");

    char e2[4];
    n = 4;
    const uint8_t fo[] = {'f', 'o'};
    check(encode64(e2, &n, fo, 2) == 0 && n == 4 && bytes_eq(e2, "Zm8=", 4), "encode min buf 2B");

    char e5[8];
    n = 8;
    const uint8_t fooba[] = {'f', 'o', 'o', 'b', 'a'};
    check(encode64(e5, &n, fooba, 5) == 0 && n == 8 && bytes_eq(e5, "Zm9vYmE=", 8), "encode min buf 5B");

    uint8_t d5[5];
    n = 5;
    check(decode64(d5, &n, e5, 8) == 0 && n == 5 && bytes_eq(d5, fooba, 5), "decode min buf 5B");
}

int test_base64() {
    test_rfc4648();
    test_roundtrip_lengths();
    test_binary();
    test_encode_errors();
    test_decode_errors();
    test_min_buffer();

    std::printf("\nbase64 tests: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
