#include "BigNum.h"
#include "gmp.h"

#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

using WordArray = std::vector<uint64_t>;
using Clock = std::chrono::steady_clock;

static volatile uint64_t g_sink = 0;

struct GmpVsBignumTest {
    static WordArray make_le(std::mt19937_64 &rng, size_t n, bool nzHigh = true) {
        WordArray w(n);
        for (size_t i = 0; i < n; ++i) {
            w[i] = rng();
        }
        if (n == 0) {
            w.assign(1, 0);
            return w;
        }
        if (nzHigh) {
            w.back() |= 1ull;
            if (w.back() == 0) {
                w.back() = 1;
            }
        }
        return w;
    }

    static WordArray to_be(const WordArray &le) {
        return WordArray(le.rbegin(), le.rend());
    }

    static WordArray trim_le(WordArray w) {
        while (w.size() > 1 && w.back() == 0) {
            w.pop_back();
        }
        if (w.empty()) {
            w.push_back(0);
        }
        return w;
    }

    static WordArray gmp_le(const gmp_uint &g) {
        return trim_le(WordArray(g.begin(), g.end()));
    }

    static WordArray bignum_le(const BigNum &b) {
        return trim_le(WordArray(b.wordArray.rbegin(), b.wordArray.rend()));
    }

    static bool same_value(const gmp_uint &g, const BigNum &b) {
        return gmp_le(g) == bignum_le(b);
    }

    static void dump_le(const char *tag, const WordArray &w) {
        std::cout << "  " << tag << " n=" << w.size() << " [";
        const size_t show = w.size() < 6 ? w.size() : 6;
        for (size_t i = 0; i < show; ++i) {
            if (i) {
                std::cout << ' ';
            }
            std::cout << std::hex << w[i] << std::dec;
        }
        if (w.size() > show) {
            std::cout << " ...";
        }
        std::cout << "]\n";
    }

    static bool expect_eq(const char *op, size_t bits, const gmp_uint &g, const BigNum &b) {
        if (same_value(g, b)) {
            return true;
        }
        std::cout << "FAIL " << op << " bits=" << bits << "\n";
        dump_le("gmp", gmp_le(g));
        dump_le("vec", bignum_le(b));
        return false;
    }

    static gmp_uint make_gmp(const WordArray &le) {
        return gmp_uint(le.data(), le.size());
    }

    static BigNum make_big(const WordArray &le) {
        return BigNum(to_be(le));
    }

    static uint64_t big_low(const BigNum &b) {
        return b.wordArray.back();
    }

    static bool le_less(const WordArray &a, const WordArray &b) {
        const WordArray ta = trim_le(a);
        const WordArray tb = trim_le(b);
        if (ta.size() != tb.size()) {
            return ta.size() < tb.size();
        }
        for (size_t i = ta.size(); i-- > 0;) {
            if (ta[i] != tb[i]) {
                return ta[i] < tb[i];
            }
        }
        return false;
    }

    static int cmp3(int x) {
        if (x < 0) {
            return -1;
        }
        if (x > 0) {
            return 1;
        }
        return 0;
    }

    template<typename F>
    static double ns_per_op(size_t iters, F fn) {
        fn();
        const auto t0 = Clock::now();
        for (size_t i = 0; i < iters; ++i) {
            fn();
        }
        const auto t1 = Clock::now();
        const double ns = std::chrono::duration<double, std::nano>(t1 - t0).count();
        return ns / static_cast<double>(iters);
    }

    static size_t iters_for(size_t words, bool heavy) {
        if (heavy) {
            const size_t den = words * words + 1;
            size_t n = 800000 / den;
            return n < 16 ? 16 : n;
        }
        size_t n = 3000000 / (words < 1 ? 1 : words);
        return n < 64 ? 64 : n;
    }

    static bool check_one_pair(size_t bits, const WordArray &la, const WordArray &lb, uint64_t s) {
        const gmp_uint ga = make_gmp(la);
        const gmp_uint gb = make_gmp(lb);
        const BigNum ba = make_big(la);
        const BigNum bb = make_big(lb);

        if (!expect_eq("ctor", bits, ga, ba) || !expect_eq("ctor", bits, gb, bb)) {
            return false;
        }

        {
            gmp_uint g = ga;
            BigNum b = ba;
            g += gb;
            b += bb;
            if (!expect_eq("+=", bits, g, b)) {
                return false;
            }
            g += s;
            b += s;
            if (!expect_eq("+=u64", bits, g, b)) {
                return false;
            }
        }

        {
            const bool a_lt_b = le_less(la, lb);
            gmp_uint g = a_lt_b ? gb : ga;
            BigNum b = a_lt_b ? bb : ba;
            const gmp_uint &gs = a_lt_b ? ga : gb;
            const BigNum &bs = a_lt_b ? ba : bb;
            g -= gs;
            b -= bs;
            if (!expect_eq("-=", bits, g, b)) {
                return false;
            }
            gmp_uint g2 = ga;
            BigNum b2 = ba;
            if (gmp_uint::compare(ga, s) >= 0 && BigNum::compare(ba.wordArray, s) >= 0) {
                g2 -= s;
                b2 -= s;
                if (!expect_eq("-=u64", bits, g2, b2)) {
                    return false;
                }
            }
        }

        {
            gmp_uint g = ga;
            BigNum b = ba;
            g *= gb;
            b *= bb;
            if (!expect_eq("*=", bits, g, b)) {
                return false;
            }
            gmp_uint g2 = ga;
            BigNum b2 = ba;
            g2 *= s;
            b2 *= s;
            if (!expect_eq("*=u64", bits, g2, b2)) {
                return false;
            }
        }

        const size_t sh[6] = {1, 63, 64, 65, bits / 2 + 3, bits + 7};
        for (int k = 0; k < 6; ++k) {
            gmp_uint g = ga;
            BigNum b = ba;
            g <<= sh[k];
            b <<= sh[k];
            if (!expect_eq("<<=", bits, g, b)) {
                std::cout << "  shift=" << sh[k] << "\n";
                return false;
            }
            gmp_uint g2 = ga;
            BigNum b2 = ba;
            g2 >>= sh[k];
            b2 >>= sh[k];
            if (!expect_eq(">>=", bits, g2, b2)) {
                std::cout << "  shift=" << sh[k] << "\n";
                return false;
            }
        }

        {
            gmp_uint g = ga;
            BigNum b = ba;
            g &= gb;
            b &= bb;
            if (!expect_eq("&=", bits, g, b)) {
                return false;
            }
            gmp_uint g2 = ga;
            BigNum b2 = ba;
            g2 &= s;
            b2 &= s;
            if (!expect_eq("&=u64", bits, g2, b2)) {
                return false;
            }
        }
        {
            gmp_uint g = ga;
            BigNum b = ba;
            g |= gb;
            b |= bb;
            if (!expect_eq("|=", bits, g, b)) {
                return false;
            }
            gmp_uint g2 = ga;
            BigNum b2 = ba;
            g2 |= s;
            b2 |= s;
            if (!expect_eq("|=u64", bits, g2, b2)) {
                return false;
            }
        }
        {
            gmp_uint g = ga;
            BigNum b = ba;
            g ^= gb;
            b ^= bb;
            if (!expect_eq("^=", bits, g, b)) {
                return false;
            }
            gmp_uint g2 = ga;
            BigNum b2 = ba;
            g2 ^= s;
            b2 ^= s;
            if (!expect_eq("^=u64", bits, g2, b2)) {
                return false;
            }
        }

        if (cmp3(gmp_uint::compare(ga, gb)) != cmp3(BigNum::compare(ba.wordArray, bb.wordArray))) {
            std::cout << "FAIL cmp bits=" << bits << "\n";
            return false;
        }
        if ((ga == gb) != (ba == bb) || (ga < gb) != (ba < bb) || (ga > gb) != (ba > bb)) {
            std::cout << "FAIL cmp-op bits=" << bits << "\n";
            return false;
        }
        if (ga.isOdd() != ba.isOdd() || ga.isEven() != ba.isEven()) {
            std::cout << "FAIL odd/even bits=" << bits << "\n";
            return false;
        }

        {
            gmp_uint g = ga;
            BigNum b = ba;
            g += g;
            b += b;
            if (!expect_eq("+=self", bits, g, b)) {
                return false;
            }
        }
        return true;
    }

    static bool check_edges() {
        const uint64_t z = 0, one = 1, mx = ~0ull;
        const WordArray wz(&z, &z + 1);
        const WordArray w1(&one, &one + 1);
        const WordArray wm(&mx, &mx + 1);

        if (!expect_eq("zero", 64, make_gmp(wz), make_big(wz))) {
            return false;
        }
        if (!expect_eq("one", 64, make_gmp(w1), make_big(w1))) {
            return false;
        }

        gmp_uint g0;
        if (!expect_eq("default", 64, g0, BigNum())) {
            return false;
        }

        {
            gmp_uint g = make_gmp(wm);
            BigNum b = make_big(wm);
            g += mx;
            b += mx;
            if (!expect_eq("u64max+=", 64, g, b)) {
                return false;
            }
        }
        {
            gmp_uint g = make_gmp(wm);
            BigNum b = make_big(wm);
            g *= mx;
            b *= mx;
            if (!expect_eq("u64max*=", 64, g, b)) {
                return false;
            }
        }
        {
            WordArray ff(4, ~0ull);
            gmp_uint g = make_gmp(ff);
            BigNum b = make_big(ff);
            g += make_gmp(ff);
            b += make_big(ff);
            if (!expect_eq("allff+=", 256, g, b)) {
                return false;
            }
            g = make_gmp(ff);
            b = make_big(ff);
            g *= 2;
            b *= 2ull;
            if (!expect_eq("allff*2", 256, g, b)) {
                return false;
            }
        }
        {
            gmp_uint g = make_gmp(w1);
            BigNum b = make_big(w1);
            g ^= one;
            b ^= one;
            if (!expect_eq("1^=1", 64, g, b)) {
                return false;
            }
        }
        {
            WordArray a(3);
            a[0] = 0x0123456789abcdefull;
            a[1] = 0xfedcba9876543210ull;
            a[2] = 0x1111111111111111ull;
            WordArray c(1);
            c[0] = 0x0f0f0f0f0f0f0f0full;
            gmp_uint g = make_gmp(a);
            BigNum b = make_big(a);
            g &= make_gmp(c);
            b &= make_big(c);
            if (!expect_eq("and-short", 192, g, b)) {
                return false;
            }
            g = make_gmp(c);
            b = make_big(c);
            g |= make_gmp(a);
            b |= make_big(a);
            if (!expect_eq("or-long", 192, g, b)) {
                return false;
            }
            g = make_gmp(c);
            b = make_big(c);
            g ^= make_gmp(a);
            b ^= make_big(a);
            if (!expect_eq("xor-long", 192, g, b)) {
                return false;
            }
        }
        return true;
    }

    struct BenchRow {
        size_t bits;
        const char *op;
        size_t iters;
        double gmp_ns;
        double vec_ns;
    };

    static void print_rows(const std::vector<BenchRow> &rows) {
        std::cout << std::left
                << std::setw(8) << "bits"
                << std::setw(10) << "op"
                << std::right
                << std::setw(10) << "iters"
                << std::setw(14) << "gmp_uint ns"
                << std::setw(14) << "BigNum ns"
                << std::setw(10) << "ratio"
                << "\n";
        for (size_t i = 0; i < rows.size(); ++i) {
            const BenchRow &r = rows[i];
            const double ratio = r.vec_ns > 0.0 ? r.gmp_ns / r.vec_ns : 0.0;
            std::cout << std::left
                    << std::setw(8) << r.bits
                    << std::setw(10) << r.op
                    << std::right
                    << std::setw(10) << r.iters
                    << std::setw(14) << std::fixed << std::setprecision(1) << r.gmp_ns
                    << std::setw(14) << r.vec_ns
                    << std::setw(9) << std::setprecision(2) << ratio << "x"
                    << "\n";
        }
    }

    static int run() {
        std::mt19937_64 rng(1);

        std::cout << "========== correctness (gmp_uint vs vector BigNum) ==========\n";
        if (!check_edges()) {
            return 1;
        }

        const size_t bitSizes[] = {64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384};
        const int nSizes = 9;
        for (int si = 0; si < nSizes; ++si) {
            const size_t bits = bitSizes[si];
            const size_t words = bits / 64;
            const int trials = bits >= 16384 ? 4 : bits >= 4096 ? 8 : 24;
            for (int t = 0; t < trials; ++t) {
                WordArray la = make_le(rng, words);
                WordArray lb = make_le(rng, words);
                if (t % 3 == 1 && words > 1) {
                    lb = make_le(rng, words / 2);
                }
                if (t % 5 == 0) {
                    WordArray tmp = la;
                    la = lb;
                    lb = tmp;
                }
                const uint64_t s = rng() | 1ull;
                if (!check_one_pair(bits, la, lb, s)) {
                    return 1;
                }
            }
            std::cout << bits << "-bit OK (" << trials << " trials)\n";
        }
        std::cout << "all correctness checks passed\n\n";

        std::cout << "========== bench: *=  BigNum schoolbook vs gmp_uint Karatsuba ==========\n";
        std::cout << "ratio = gmp_uint / BigNum  (<1 means gmp_uint faster)\n";
        std::cout << "Pool is BSS " << 2048 << " words ("
                << "16384B), not heap-inited per mul\n";
        {
            const size_t mulBits[] = {1024, 2048, 4096, 8192, 16384};
            std::vector<BenchRow> mulRows;
            rng.seed(2);
            for (size_t si = 0; si < sizeof(mulBits) / sizeof(mulBits[0]); ++si) {
                const size_t bits = mulBits[si];
                const size_t words = bits / 64;
                WordArray la = make_le(rng, words);
                WordArray lb = make_le(rng, words);
                const gmp_uint ga = make_gmp(la);
                const gmp_uint gb = make_gmp(lb);
                const BigNum ba = make_big(la);
                const BigNum bb = make_big(lb);
                const size_t nMul = iters_for(words, true);
                BenchRow r;
                r.bits = bits;
                r.op = "*=";
                r.iters = nMul;
                r.gmp_ns = ns_per_op(nMul, [&]() {
                    gmp_uint x = ga;
                    x *= gb;
                    g_sink ^= x.lowest();
                });
                r.vec_ns = ns_per_op(nMul, [&]() {
                    BigNum x = ba;
                    x *= bb;
                    g_sink ^= big_low(x);
                });
                mulRows.push_back(r);
            }
            print_rows(mulRows);
            std::cout << "\n";
        }

        std::cout << "========== bench: copy + in-place op, ns/op ==========\n";
        std::cout << "ratio = gmp_uint / BigNum  (<1 means gmp_uint faster)\n";
        std::vector<BenchRow> rows;
        rng.seed(2);

        for (int si = 0; si < nSizes; ++si) {
            const size_t bits = bitSizes[si];
            const size_t words = bits / 64;
            WordArray la = make_le(rng, words);
            WordArray lb = make_le(rng, words);
            if (le_less(la, lb)) {
                WordArray tmp = la;
                la = lb;
                lb = tmp;
            }
            const uint64_t s = rng() | 1ull;
            const size_t shift = (bits / 4) + 17;

            const gmp_uint ga = make_gmp(la);
            const gmp_uint gb = make_gmp(lb);
            const BigNum ba = make_big(la);
            const BigNum bb = make_big(lb);

            const size_t nAdd = iters_for(words, false);
            const size_t nMul = iters_for(words, true);

            auto add_row = [&rows, bits](const char *op, size_t iters, double g, double v) {
                BenchRow r;
                r.bits = bits;
                r.op = op;
                r.iters = iters;
                r.gmp_ns = g;
                r.vec_ns = v;
                rows.push_back(r);
            };

            add_row("+=", nAdd,
                    ns_per_op(nAdd, [&]() {
                        gmp_uint x = ga;
                        x += gb;
                        g_sink ^= x.lowest();
                    }),
                    ns_per_op(nAdd, [&]() {
                        BigNum x = ba;
                        x += bb;
                        g_sink ^= big_low(x);
                    }));
            add_row("+=u64", nAdd,
                    ns_per_op(nAdd, [&]() {
                        gmp_uint x = ga;
                        x += s;
                        g_sink ^= x.lowest();
                    }),
                    ns_per_op(nAdd, [&]() {
                        BigNum x = ba;
                        x += s;
                        g_sink ^= big_low(x);
                    }));
            add_row("-=", nAdd,
                    ns_per_op(nAdd, [&]() {
                        gmp_uint x = ga;
                        x -= gb;
                        g_sink ^= x.lowest();
                    }),
                    ns_per_op(nAdd, [&]() {
                        BigNum x = ba;
                        x -= bb;
                        g_sink ^= big_low(x);
                    }));
            add_row("*=", nMul,
                    ns_per_op(nMul, [&]() {
                        gmp_uint x = ga;
                        x *= gb;
                        g_sink ^= x.lowest();
                    }),
                    ns_per_op(nMul, [&]() {
                        BigNum x = ba;
                        x *= bb;
                        g_sink ^= big_low(x);
                    }));
            add_row("*=u64", nAdd,
                    ns_per_op(nAdd, [&]() {
                        gmp_uint x = ga;
                        x *= s;
                        g_sink ^= x.lowest();
                    }),
                    ns_per_op(nAdd, [&]() {
                        BigNum x = ba;
                        x *= s;
                        g_sink ^= big_low(x);
                    }));
            add_row("<<=", nAdd,
                    ns_per_op(nAdd, [&]() {
                        gmp_uint x = ga;
                        x <<= shift;
                        g_sink ^= x.lowest();
                    }),
                    ns_per_op(nAdd, [&]() {
                        BigNum x = ba;
                        x <<= shift;
                        g_sink ^= big_low(x);
                    }));
            add_row(">>=", nAdd,
                    ns_per_op(nAdd, [&]() {
                        gmp_uint x = ga;
                        x >>= shift;
                        g_sink ^= x.lowest();
                    }),
                    ns_per_op(nAdd, [&]() {
                        BigNum x = ba;
                        x >>= shift;
                        g_sink ^= big_low(x);
                    }));
            add_row("&=", nAdd,
                    ns_per_op(nAdd, [&]() {
                        gmp_uint x = ga;
                        x &= gb;
                        g_sink ^= x.lowest();
                    }),
                    ns_per_op(nAdd, [&]() {
                        BigNum x = ba;
                        x &= bb;
                        g_sink ^= big_low(x);
                    }));
            add_row("|=", nAdd,
                    ns_per_op(nAdd, [&]() {
                        gmp_uint x = ga;
                        x |= gb;
                        g_sink ^= x.lowest();
                    }),
                    ns_per_op(nAdd, [&]() {
                        BigNum x = ba;
                        x |= bb;
                        g_sink ^= big_low(x);
                    }));
            add_row("^=", nAdd,
                    ns_per_op(nAdd, [&]() {
                        gmp_uint x = ga;
                        x ^= gb;
                        g_sink ^= x.lowest();
                    }),
                    ns_per_op(nAdd, [&]() {
                        BigNum x = ba;
                        x ^= bb;
                        g_sink ^= big_low(x);
                    }));
            add_row("cmp", nAdd * 4,
                    ns_per_op(nAdd * 4, [&]() {
                        g_sink += static_cast<uint64_t>(ga < gb);
                    }),
                    ns_per_op(nAdd * 4, [&]() {
                        g_sink += static_cast<uint64_t>(ba < bb);
                    }));
        }

        print_rows(rows);
        std::cout << "\nsink=" << g_sink << "\n";
        return 0;
    }
};

int test_gmp_vs_bignum() {
    return GmpVsBignumTest::run();
}

// 直接打裸指针 gg_umul / gg_qumul：正确性对齐，再比效率。
// qumul 缓冲区按 qumulCapacity 精开，末尾放哨兵查越界。
struct GgQumulVsUmulTest {
    static WordArray make_le(std::mt19937_64 &rng, size_t n, bool nzHigh = true) {
        WordArray w(n ? n : 1, 0);
        if (n == 0) {
            return w;
        }
        for (size_t i = 0; i < n; ++i) {
            w[i] = rng();
        }
        if (nzHigh) {
            w.back() |= 1ull;
        }
        return w;
    }

    static void fill_pattern(uint64_t *p, size_t n, uint64_t pat) {
        for (size_t i = 0; i < n; ++i) {
            p[i] = pat;
        }
    }

    static bool same_prod(const uint64_t *u, const uint64_t *q, size_t n) {
        for (size_t i = 0; i < n; ++i) {
            if (u[i] != q[i]) {
                return false;
            }
        }
        return true;
    }

    static void dump_prod(const char *tag, const uint64_t *p, size_t n) {
        std::cout << "  " << tag << " n=" << n << " [";
        const size_t show = n < 6 ? n : 6;
        for (size_t i = 0; i < show; ++i) {
            if (i) {
                std::cout << ' ';
            }
            std::cout << std::hex << p[i] << std::dec;
        }
        if (n > show) {
            std::cout << " ... " << std::hex << p[n - 1] << std::dec;
        }
        std::cout << "]\n";
    }

    static bool check_one(const char *tag, const uint64_t *a, size_t an, const uint64_t *b, size_t bn) {
        const size_t cn = an + bn;
        const size_t cap = 2048;
        const uint64_t canary = 0xabcdef0123456789ull;
        std::vector<uint64_t> cu(cn, canary);
        std::vector<uint64_t> cq(cap + 1, canary);

        gmp_uint::gg_umul(cu.data(), a, an, b, bn);
        gmp_uint::gg_qumul(cq.data(), a, an, b, bn);

        if (cq[cap] != canary) {
            std::cout << "FAIL " << tag << " an=" << an << " bn=" << bn
                    << " scratch overrun cap=" << cap << "\n";
            return false;
        }
        if (same_prod(cu.data(), cq.data(), cn)) {
            return true;
        }
        std::cout << "FAIL " << tag << " an=" << an << " bn=" << bn << "\n";
        dump_prod("umul", cu.data(), cn);
        dump_prod("qmul", cq.data(), cn);
        for (size_t i = 0; i < cn; ++i) {
            if (cu[i] != cq[i]) {
                std::cout << "  first diff i=" << i
                        << " umul=" << std::hex << cu[i]
                        << " qmul=" << cq[i] << std::dec << "\n";
                break;
            }
        }
        return false;
    }

    static bool check_fixed() {
        const uint64_t z = 0, one = 1, mx = ~0ull;
        if (!check_one("1x1", &one, 1, &one, 1)) {
            return false;
        }
        if (!check_one("1x0", &one, 1, &z, 1)) {
            return false;
        }
        if (!check_one("maxx1", &mx, 1, &one, 1)) {
            return false;
        }
        if (!check_one("maxxmax", &mx, 1, &mx, 1)) {
            return false;
        }

        uint64_t a3[3] = {0x0123456789abcdefull, 0xfedcba9876543210ull, 0x1111111111111111ull};
        uint64_t b1[1] = {0x0f0f0f0f0f0f0f0full};
        if (!check_one("3x1", a3, 3, b1, 1)) {
            return false;
        }

        std::vector<uint64_t> ff(16, ~0ull);
        if (!check_one("16ff", ff.data(), 16, ff.data(), 16)) {
            return false;
        }
        std::vector<uint64_t> ff9(9, ~0ull);
        if (!check_one("9ff", ff9.data(), 9, ff9.data(), 9)) {
            return false;
        }
        return true;
    }

    static bool check_random(std::mt19937_64 &rng) {
        const size_t equal[] = {1, 2, 7, 8, 9, 16, 17, 31, 32, 33, 64, 65, 128};
        for (size_t k = 0; k < sizeof(equal) / sizeof(equal[0]); ++k) {
            const size_t n = equal[k];
            const int trials = n >= 64 ? 8 : 20;
            for (int t = 0; t < trials; ++t) {
                WordArray a = make_le(rng, n);
                WordArray b = make_le(rng, n);
                if (!check_one("eq", a.data(), n, b.data(), n)) {
                    return false;
                }
            }
            std::cout << "equal " << n << " words OK (" << trials << ")\n";
        }

        const size_t uneven[][2] = {
            {9, 8}, {17, 9}, {20, 9}, {32, 16}, {33, 17},
            {64, 32}, {65, 17}, {100, 30}, {128, 32}, {128, 64}, {256, 64}
        };
        for (size_t k = 0; k < sizeof(uneven) / sizeof(uneven[0]); ++k) {
            const size_t an = uneven[k][0];
            const size_t bn = uneven[k][1];
            const int trials = an >= 64 ? 6 : 16;
            for (int t = 0; t < trials; ++t) {
                WordArray a = make_le(rng, an);
                WordArray b = make_le(rng, bn);
                if (!check_one("uneq", a.data(), an, b.data(), bn)) {
                    return false;
                }
            }
            std::cout << "unequal " << an << "x" << bn << " OK (" << trials << ")\n";
        }
        return true;
    }

    template<typename F>
    static double ns_per_op(size_t iters, F fn) {
        fn();
        const auto t0 = Clock::now();
        for (size_t i = 0; i < iters; ++i) {
            fn();
        }
        const auto t1 = Clock::now();
        return std::chrono::duration<double, std::nano>(t1 - t0).count() / static_cast<double>(iters);
    }

    static size_t iters_for(size_t an, size_t bn) {
        const size_t den = an * bn + 1;
        size_t n = 1200000 / den;
        return n < 8 ? 8 : n;
    }

    static int run() {
        std::mt19937_64 rng(3);

        std::cout << "========== gg_qumul vs gg_umul correctness ==========\n";
        if (!check_fixed() || !check_random(rng)) {
            return 1;
        }
        std::cout << "all pointer-level checks passed\n\n";

        std::cout << "========== bench: bare gg_umul / gg_qumul, ns/op ==========\n";
        std::cout << "ratio = qumul / umul  (<1 means qumul faster)\n";
        std::cout << std::left
                << std::setw(12) << "an x bn"
                << std::right
                << std::setw(8) << "iters"
                << std::setw(14) << "umul ns"
                << std::setw(14) << "qumul ns"
                << std::setw(10) << "ratio"
                << "\n";

        const size_t shapes[][2] = {
            {16, 16}, {32, 32}, {64, 64}, {128, 128}, {256, 256},
            {32, 16}, {64, 32}, {128, 32}, {128, 64}, {256, 64}
        };
        rng.seed(4);
        for (size_t k = 0; k < sizeof(shapes) / sizeof(shapes[0]); ++k) {
            const size_t an = shapes[k][0];
            const size_t bn = shapes[k][1];
            WordArray a = make_le(rng, an);
            WordArray b = make_le(rng, bn);
            const size_t cn = an + bn;
            const size_t cap = 2048;
            std::vector<uint64_t> cu(cn);
            std::vector<uint64_t> cq(cap);
            const size_t iters = iters_for(an, bn);

            const double u = ns_per_op(iters, [&]() {
                gmp_uint::gg_umul(cu.data(), a.data(), an, b.data(), bn);
                g_sink ^= cu[0] ^ cu[cn - 1];
            });
            const double q = ns_per_op(iters, [&]() {
                gmp_uint::gg_qumul(cq.data(), a.data(), an, b.data(), bn);
                g_sink ^= cq[0] ^ cq[cn - 1];
            });
            const double ratio = u > 0.0 ? q / u : 0.0;
            std::cout << std::left << std::setw(5) << an << "x" << std::setw(6) << bn
                    << std::right
                    << std::setw(8) << iters
                    << std::setw(14) << std::fixed << std::setprecision(1) << u
                    << std::setw(14) << q
                    << std::setw(9) << std::setprecision(2) << ratio << "x"
                    << "\n";
        }
        std::cout << "\nsink=" << g_sink << "\n";
        return 0;
    }
};

int test_gg_qumul_vs_umul() {
    return GgQumulVsUmulTest::run();
}
