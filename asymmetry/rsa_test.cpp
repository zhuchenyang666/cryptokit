#include "rsa.h"
#include "../Integer/BigNum.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>

// rsa_test 里这两段 DER 的标签反了：
// priKey 实际是 X.509 SubjectPublicKeyInfo（公钥）
// pubKey 实际是 PKCS#8 PrivateKeyInfo（私钥）
constexpr const char *pubKey =
        "30820122300d06092a864886f70d01010105000382010f003082010a0282010100afcbf449af168133a3e2a9d399ec6274b914871f0fdc6c3c1b45fe24a42b0180064e35488172d0dfd978c5ca5b7f192d6bb87fb2b2e2e461a48ebd36db20fa83fa82e62328f0e64eff2a9daf53354dc6fd2614f96168aa54e331406a78265cacc7ed15386dd9966cea23a898309f9bddc240937f3235bc7a0242d98105a4b1a32df43f34aa6ee9177a457646a53966b02fc47c78edc99278f3e880ba1ba474f10719d25fe10265102bcaef944cfccd36b24d67f3c4950c275689906c7680b5b045a0c3d360363938fe3135f1a3655ea6729050c6b2b69291dea7bfc475c173f04775bf4e9613eca5d39ff6c5d1b558c7aeb30b54bd50d9ffdaa8774d99e7ca910203010001";

constexpr const char *priKey =
        "308204bc020100300d06092a864886f70d0101010500048204a6308204a20201000282010100afcbf449af168133a3e2a9d399ec6274b914871f0fdc6c3c1b45fe24a42b0180064e35488172d0dfd978c5ca5b7f192d6bb87fb2b2e2e461a48ebd36db20fa83fa82e62328f0e64eff2a9daf53354dc6fd2614f96168aa54e331406a78265cacc7ed15386dd9966cea23a898309f9bddc240937f3235bc7a0242d98105a4b1a32df43f34aa6ee9177a457646a53966b02fc47c78edc99278f3e880ba1ba474f10719d25fe10265102bcaef944cfccd36b24d67f3c4950c275689906c7680b5b045a0c3d360363938fe3135f1a3655ea6729050c6b2b69291dea7bfc475c173f04775bf4e9613eca5d39ff6c5d1b558c7aeb30b54bd50d9ffdaa8774d99e7ca910203010001028201005c213d33688918c92178669c38acc3a47c629fb5cdb02d210b021180ce70a3669ee759d157d5fe557239731eebf89e0f49c6f555879e9525ff01b7740a3f2c4b027c9b738dbf4253e0324b5558fc3478b6aec08b395b8af8d5e037ec146fb65deea0f7600d61dd0dd35f40ba11b1741431fb79d14d551023b90fa3c1945d8da221fb59add8d5242edd194711ce6536e7fb108f4e17945f9531eac2e54aa4367fa4a2f6c2a380a1f33d0d6de9594e37b1b01a47d02ce3605f00b6943c326cdd914bd9b57504df53a69645474f3f00377e1b885fec399263d50706cd7d452b1dfa666960cae5cf51755e9b6a882aa091d6d279fb0c539b6f148f314ca9936de16102818100e78e907625c7e74ce9495864dcad6b9f7f83c435fc416a309134ba07ce7f0dcaaca0551ba529dd1699837a55982b806532cdcb6fb6e185fe9f1bd3d6b2426fb4c46c9992ee5af414a7bb5d4c165830fc601aebfa452ebc4f48ba8d1aac78d4a49e0ef10468ba2977422eb59c4ed7e726723afbe580621c518378bbbbe3c454ed02818100c25a907d1de7b613f59f2b68d88ca820c2326bcc4a861f0ef790a9f0b4bd4878d74991428c1c778c56e62abbbcf999fa730d20152b4b950c665a18cf4227e2076b7a0294160e4ee44fee98daee5ab11546c76ab282153c461cbba0bca38d05c17c15e92a4d1db8d4cc058324e941ad063ac74b914bc08613d7544197b415dbb50281804df6d069175b71639200a20483d0d835c1c769df0b6a3308db3b378fbd55461d81761271d6707c0249f9dcccc9098c97863d884bbaf5c019f5147785084c1a34711667b6f30e28b473ad4042881b7592e400ec873d97f8cb711f6eb7166f3099a4a63f3c4eceaf7b7a0b2416d6ed16e4f8fd272724cce3e00636366f92c6de190281804ea1bb81935ed2f0c2585284c9d02699925839fade4fe332f8006471097ee75a54a7e4084b8d9ce47fa801b41121df254ff5087ce8165d483604cfb2d2ee35e990973d81d266998e8fb455cd85cfd583692e77419f959ddc33f5c97368ac3e9ee86828fcbf547e1a422d1cc10b4a52098a3065a77441813d77ca13fb9f95945d0281802e97bd84fa0e51575fba9194e14ac6c03687287d88c7a6be99a2e7e84db6f71499d4f13f6503ba2cdd05c6fa41fe6e1114edcf78a68debce0a40d153e59312dd10074b803bc4802068573985943aa04a77ba14d42a6573af4a3f0fd875b0ac106e4078b6a49ca5d73edeee7b9f2bea0e40f71818b9b0579a79851d7c1457eb9c";

// "Hello RSA" 用上述公钥 e=65537 加密后的模幂结果（无填充）
constexpr const char *kHelloRsaCipherHex =
        "5cfbbdd0c86f3ca5041fb1ba2d5624281c6a8e424b9eb68d6900c32b44467a78"
        "b5c756d315640817270866afc74a1678309880b21671178a10fe1712afa6009b"
        "b0634224c1e886dd3259f039528f33f8761c6ea2f1b6c245803ebabaefad2080"
        "bd1147d7ada4b60c6ea225276ea3790d6efc4542b7dadceef0a9ebb0d5cfd91b"
        "6635f77db995996f480eddbbcd0b2e6c83685f44b0a293ad0e800824765a71f4"
        "ac9098149f77fd77d1f07f956f444f397ebea5eaaeb649feb3bef0ae6bcddde6"
        "561ca569968e716073429df294ede24118b9d7d26caaf8b47efd76cdafd6f8ae"
        "ec9ee177a1969cc0702bbf1a935920662106e95f6945903e0af083009a9915dd";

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

static int hexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static std::vector<uint8_t> hexToBytes(const char *hex) {
    std::vector<uint8_t> out;
    const size_t n = std::strlen(hex);
    out.reserve(n / 2);
    for (size_t i = 0; i + 1 < n; i += 2) {
        const int hi = hexNibble(hex[i]);
        const int lo = hexNibble(hex[i + 1]);
        if (hi < 0 || lo < 0) {
            out.clear();
            return out;
        }
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return out;
}

template<size_t N>
static std::array<uint8_t, N> toArray(const std::vector<uint8_t> &v) {
    std::array<uint8_t, N> a{};
    const size_t n = v.size() < N ? v.size() : N;
    if (n != 0) {
        std::memcpy(a.data(), v.data(), n);
    }
    return a;
}

template<size_t N>
static std::array<uint8_t, N> hexToArray(const char *hex) {
    return toArray<N>(hexToBytes(hex));
}

template<size_t N, size_t M>
static bool significantEq(const std::array<uint8_t, N> &got, const std::array<uint8_t, M> &expect) {
    size_t i = 0;
    while (i + 1 < N && got[i] == 0) {
        ++i;
    }
    return (N - i) == M && std::memcmp(got.data() + i, expect.data(), M) == 0;
}

using TestPub = RSAPublic<2048>;
using TestPri = RSAPrivate<2048>;

static bool loadTestKeys(TestPub &pub, TestPri &pri) {
    const auto spki = toArray<2048>(hexToBytes(pubKey));
    const auto pkcs8 = toArray<2048>(hexToBytes(priKey));
    return pub.updatePublicKey(spki) == 0 && pri.updatePrivateKey(pkcs8) == 0;
}

static void test_small_rsa() {
    const std::array<uint8_t, 2> n{0x0C, 0xA1};
    const std::array<uint8_t, 1> e{0x11};
    const std::array<uint8_t, 2> d{0x0A, 0xC1};
    const std::array<uint8_t, 1> m{0x7B};
    const std::array<uint8_t, 2> expectC{0x03, 0x57};

    std::array<uint8_t, 2> c{};
    RSA_Encrypt(c, m, n, 17ull);
    check(c == expectC, "small RSA encrypt 123^17 mod 3233");

    std::array<uint8_t, 2> back{};
    RSA_Decrypt(back, c, n, d);
    check(significantEq(back, m), "small RSA decrypt recovers 123");

    const std::array<uint8_t, 1> m2{0x41};
    const std::array<uint8_t, 2> expectC2{0x0A, 0xE6};
    RSA_Encrypt(c, m2, n, e);
    check(c == expectC2, "small RSA encrypt bytes e 65^17 mod 3233");

    RSA_Decrypt(back, c, n, d);
    check(significantEq(back, m2), "small RSA decrypt recovers 65");
}

static void test_parse_generated_keys() {
    TestPub pub;
    TestPri pri;
    check(loadTestKeys(pub, pri), "parse SPKI public + PKCS#8 private");
    check(pub.getN().size() == 256 && pri.getN().size() == 256, "modulus is 2048-bit");
    check(pub.getN() == pri.getN(), "public n matches private n");

    const BigNum ePub(pub.getE().data(), pub.getE().size());
    const BigNum ePri(pri.getE().data(), pri.getE().size());
    check(ePub == 65537ull && ePri == 65537ull, "public exponent is 65537");
    check(pri.getD().size() == 256, "private exponent is 2048-bit");
    check(pri.getP().size() == 128 && pri.getQ().size() == 128, "CRT primes are 1024-bit");
    check(pri.getDP().size() == 128 && pri.getDQ().size() == 128 && pri.getQInv().size() == 128,
          "CRT exponents are 1024-bit");

    const BigNum nNum(pub.getN().data(), pub.getN().size());
    check(nNum.toHex() ==
          "AFCBF449AF168133A3E2A9D399EC6274B914871F0FDC6C3C1B45FE24A42B0180"
          "064E35488172D0DFD978C5CA5B7F192D6BB87FB2B2E2E461A48EBD36DB20FA83"
          "FA82E62328F0E64EFF2A9DAF53354DC6FD2614F96168AA54E331406A78265CAC"
          "C7ED15386DD9966CEA23A898309F9BDDC240937F3235BC7A0242D98105A4B1A3"
          "2DF43F34AA6EE9177A457646A53966B02FC47C78EDC99278F3E880BA1BA474F1"
          "0719D25FE10265102BCAEF944CFCCD36B24D67F3C4950C275689906C7680B5B0"
          "45A0C3D360363938FE3135F1A3655EA6729050C6B2B69291DEA7BFC475C173F0"
          "4775BF4E9613ECA5D39FF6C5D1B558C7AEB30B54BD50D9FFDAA8774D99E7CA91",
          "BigNum(bytes) reconstructs n");
}

template<size_t MSize>
static bool rsaRoundtrip(const std::array<uint8_t, MSize> &m,
                         const TestPub &pub, const TestPri &pri,
                         bool useByteE) {
    TestPub::ModArray c{};
    if (useByteE) {
        pub.encrypt(c, m);
    } else {
        RSA_Encrypt(c, m, pub.getN(), 65537ull);
    }

    TestPub::ModArray back{};
    pri.decrypt(back, c);
    return significantEq(back, m);
}

static void test_generated_key_crypt() {
    TestPub pub;
    TestPri pri;
    if (!loadTestKeys(pub, pri)) {
        check(false, "load generated keys");
        return;
    }

    const std::array<uint8_t, 9> hello{'H', 'e', 'l', 'l', 'o', ' ', 'R', 'S', 'A'};
    TestPub::ModArray c{};
    RSA_Encrypt(c, hello, pub.getN(), 65537ull);

    const TestPub::ModArray expectC = hexToArray<TestPub::ModByte>(kHelloRsaCipherHex);
    check(c == expectC, "2048-bit encrypt Hello RSA matches known C");

    TestPub::ModArray back{};
    pri.decrypt(back, c);
    check(significantEq(back, hello), "2048-bit decrypt recovers Hello RSA");

    pub.encrypt(c, hello);
    check(c == expectC, "2048-bit encrypt with byte e matches uint64 e");

    const std::array<uint8_t, 1> one{0x01};
    check(rsaRoundtrip(one, pub, pri, false), "2048-bit roundtrip 0x01");

    const std::array<uint8_t, 16> msg{
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
        0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x01
    };
    check(rsaRoundtrip(msg, pub, pri, true), "2048-bit roundtrip 16-byte message with byte e");
}

int test_rsa() {
    test_small_rsa();
    test_parse_generated_keys();
    test_generated_key_crypt();

    std::printf("\nRSA tests: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
