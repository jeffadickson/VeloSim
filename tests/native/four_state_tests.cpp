// Independent scalar truth table. Codes 0,1,2,3 denote 0,1,Z,X.
#include "velosim_lv.hpp"
#include <cstdio>

int main() {
    const auto scalar = [](unsigned code) { return vsim_rt::lv_bit1(code & 1, code >> 1); };
    unsigned failures = 0;
    using namespace vsim_rt;
    // Rows and columns are 0, 1, Z, X. A binary operator returns X for
    // unresolved results. Wildcard equality ignores only right-hand X/Z.
    auto check = [&](Lv<1> bit, char expected) {
        if ("01zx"[bit.bit_a(0) + 2 * bit.bit_b(0)] != expected) ++failures;
    };
    for (unsigned i = 0; i < 4; ++i) {
        check(lv_not(scalar(i)), "10xx"[i]);
        for (unsigned j = 0; j < 4; ++j) {
            const auto x = scalar(i), y = scalar(j);
            const unsigned k = i * 4 + j;
            check(lv_and(x, y), "000001xx0xxx0xxx"[k]);
            check(lv_or(x, y), "01xx1111x1xxx1xx"[k]);
            check(lv_xor(x, y), "01xx10xxxxxxxxxx"[k]);
            check(lv_eq(x, y), "10xx01xxxxxxxxxx"[k]);
            check(lv_ceq(x, y), "1000010000100001"[k]);
            check(lv_weq(x, y), "10110111xx11xx11"[k]);
            // Change the source inside the RHS to expose a late read of lhs.
            unsigned calls = 0;
            auto lhs = x;
            auto rhs = [&]() { ++calls; lhs = lv_false(); return y; };
            check(lv_logic_lazy<true>(lhs, rhs), "000001xx0xxx0xxx"[k]);
            if (calls != (i != 0)) ++failures;
            lhs = x;
            calls = 0;
            check(lv_logic_lazy<false>(lhs, rhs), "01xx1111x1xxx1xx"[k]);
            if (calls != (i != 1)) ++failures;
            const auto from = lv_edge(x), to = lv_edge(y);
            if (lv_posedge(from, to) != ("0111000001000100"[k] == '1')) ++failures;
            if (lv_negedge(from, to) != ("0000101110001000"[k] == '1')) ++failures;
        }
    }
    // A 65-bit -1 has a partial high limb. A positive 2^63 cannot fit
    // the signed host index and must never alias a negative array index.
    const auto minus = lv_idx(Lv<65>::ones(), true);
    if (minus.x || minus.v != -1) ++failures;
    if (!lv_idx(Lv<65>::from({1ULL << 63, 0}, {}), true).x) ++failures;
    if (!lv_idx(Lv<64>::ones(), false).x) ++failures;
    if (!lv_idx(Lv<129>::allz(), false).x) ++failures;
    if (!lv_idx_add({INT64_MAX, false}, 1).x || !lv_idx_plus({INT64_MIN, false}, {-1, false}).x) ++failures;
    if (!Lv<8>::ones().slice<2>(INT64_MAX).same(Lv<2>::allx())) ++failures;
    if (!Lv<8>::zero().put(INT64_MAX, Lv<2>::ones()).same(Lv<8>::zero())) ++failures;
    const std::vector<Lv<1>> array{lv_true()};
    check(lv_ard(array, minus, -1), '1');
    check(lv_ard(array, {INT64_MAX, false}, -1), 'x');
    check(lv_ard<true>(array, {INT64_MAX, false}, -1), '0');
    check(lv_ard<true>(array, {-1, true}, -1), '0');
    check(lv_ard<true>(array, minus, -1), '1');
    for (unsigned cond = 0; cond < 4; ++cond) {
        for (unsigned yes = 0; yes < 4; ++yes) {
            for (unsigned no = 0; no < 4; ++no) {
                const unsigned expected = cond == 0 ? no : cond == 1 ? yes : yes == no ? yes : 3;
                const auto result = vsim_rt::lv_cond(scalar(cond), scalar(yes), scalar(no));
                unsigned yesCalls = 0, noCalls = 0;
                auto selector = scalar(cond);
                const auto lazy = lv_cond_lazy(selector,
                    [&]() { ++yesCalls; selector = lv_true(); return scalar(yes); },
                    [&]() { ++noCalls; return scalar(no); });
                if (!lazy.same(result) || yesCalls != (cond != 0) || noCalls != (cond != 1)) ++failures;
                const unsigned actual = result.bit_a(0) + 2 * result.bit_b(0);
                if (actual != expected) {
                    std::fprintf(stderr, "%u ? %u : %u expected %u got %u\n", cond, yes, no, expected, actual);
                    ++failures;
                }
            }
        }
    }
    // Check both sides of limb boundaries, including zero padding above bit 128.
    Lv<129> data;
    data.set_bit(63, 1, 1);
    data.set_bit(64, 0, 1);
    data.set_bit(128, 1, 0);
    if (lv_countbits(data, {scalar(0)}).a[0] != 126 ||
        lv_countbits(data, {scalar(3), scalar(2), scalar(3)}).a[0] != 2 ||
        lv_countbits(data, {scalar(1)}).a[0] != 1) ++failures;
    const Lv<1> atoms[4] = {lv_false(), lv_true(), lv_x1(), lv_bit1(0, 1)};
    // IEEE 1800 §11.4.7 truth tables across {0, 1, X, Z} x {0, 1, X, Z}:
    // Implication (a -> b) == (!a || b): rows a in {0, 1, X, Z}, cols b in {0, 1, X, Z}
    const int implyExp[4][4] = {
        {1, 1, 1, 1},   // 0 -> b == 1
        {0, 1, -1, -1}, // 1 -> b == b (Z maps to X)
        {-1, 1, -1, -1},// X -> 1 == 1, else X
        {-1, 1, -1, -1},// Z -> 1 == 1, else X
    };
    // Equivalence (a <-> b) == ((a -> b) && (b -> a)):
    const int iffExp[4][4] = {
        {1, 0, -1, -1},
        {0, 1, -1, -1},
        {-1, -1, -1, -1},
        {-1, -1, -1, -1},
    };
    for (int ai = 0; ai < 4; ++ai) {
        for (int bi = 0; bi < 4; ++bi) {
            int rhsCalls = 0;
            const auto imp = lv_imply_lazy(atoms[ai], [&]() { ++rhsCalls; return atoms[bi]; });
            const int impTri = imp.has_unknown() ? -1 : static_cast<int>(imp.a[0] & 1ULL);
            if (impTri != implyExp[ai][bi]) ++failures;
            if (imp.has_unknown() && (imp.bit_b(0) != 1 || imp.bit_a(0) != 1)) ++failures;
            if ((ai == 0 && rhsCalls != 0) || (ai != 0 && rhsCalls != 1)) ++failures;

            const auto eqv = lv_iff(atoms[ai], atoms[bi]);
            const int eqvTri = eqv.has_unknown() ? -1 : static_cast<int>(eqv.a[0] & 1ULL);
            if (eqvTri != iffExp[ai][bi]) ++failures;
            if (eqv.has_unknown() && (eqv.bit_b(0) != 1 || eqv.bit_a(0) != 1)) ++failures;
        }
    }
    // Multi-bit logical truth reductions: 2'b1x is known-true (any bit == 1),
    // 2'b0x is unknown (no bit == 1, some bit unknown), 2'b00 is known-false.
    Lv<2> two1x{}, two0x{}, two01{}, two00{};
    two1x.set_bit(1, 1, 0); two1x.set_bit(0, 1, 1);
    two0x.set_bit(1, 0, 0); two0x.set_bit(0, 1, 1);
    two01.set_bit(1, 0, 0); two01.set_bit(0, 1, 0);
    two00.set_bit(1, 0, 0); two00.set_bit(0, 0, 0);
    if (lv_tri(lv_imply_lazy(two1x, [&]() { return lv_false(); })) != 0) ++failures;
    if (lv_tri(lv_imply_lazy(two0x, [&]() { return lv_true(); })) != 1) ++failures;
    if (lv_tri(lv_imply_lazy(two0x, [&]() { return lv_false(); })) != 2) ++failures;
    if (lv_tri(lv_imply_lazy(two00, [&]() { ++failures; return lv_false(); })) != 1) ++failures;
    if (lv_tri(lv_iff(two1x, two01)) != 1) ++failures;
    if (lv_tri(lv_iff(two1x, two00)) != 0) ++failures;
    if (lv_tri(lv_iff(two0x, two01)) != 2) ++failures;

    // IEEE 1800 Table 11-4 lv_pow cases
    if (!lv_pow(Lv<8>(2ULL), false, Lv<8>(3ULL), false).same(Lv<8>(8ULL))) ++failures;
    if (!lv_pow(Lv<8>(0ULL), false, Lv<8>(0ULL), false).same(Lv<8>(1ULL))) ++failures;
    if (!lv_pow(Lv<8>::allx(), false, Lv<8>(0ULL), false).same(Lv<8>::allx())) ++failures;
    if (!lv_pow(Lv<8>(2ULL), false, Lv<8>::allx(), false).same(Lv<8>::allx())) ++failures;
    if (!lv_pow(Lv<8>(0ULL), true, Lv<8>::ones(), true).same(Lv<8>::allx())) ++failures;
    if (!lv_pow(Lv<8>(1ULL), true, Lv<8>::ones(), true).same(Lv<8>(1ULL))) ++failures;
    if (!lv_pow(Lv<8>::ones(), true, Lv<8>(0xFDULL), true).same(Lv<8>::ones())) ++failures;
    if (!lv_pow(Lv<8>::ones(), true, Lv<8>(0xFEULL), true).same(Lv<8>(1ULL))) ++failures;
    if (!lv_pow(Lv<8>(2ULL), true, Lv<8>::ones(), true).same(Lv<8>(0ULL))) ++failures;
    if (!lv_pow(Lv<8>(0xFEULL), true, Lv<8>(3ULL), false).same(Lv<8>(0xF8ULL))) ++failures;
    // Wide & huge-exponent early termination cases
    Lv<128> bigExp{};
    bigExp.set_bit(100u, 1u, 0u);
    if (!lv_pow(Lv<16>(3ULL), false, bigExp, false).same(Lv<16>(1ULL))) ++failures;
    if (!lv_pow(Lv<16>(2ULL), false, bigExp, false).same(Lv<16>(0ULL))) ++failures;
    if (!lv_pow(Lv<72>(3ULL), false, Lv<8>(5ULL), false).same(Lv<72>(243ULL))) ++failures;

    // 4-state lv_stream_rl (divisible roundtrip, IEEE 1800 non-multiple double-apply, X/Z preservation)
    if (!lv_stream_rl(Lv<16>(0x1234ULL), 4u).same(Lv<16>(0x4321ULL))) ++failures;
    if (!lv_stream_rl(Lv<16>(0x4321ULL), 4u).same(Lv<16>(0x1234ULL))) ++failures;
    if (!lv_stream_rl(Lv<4>(1ULL), 3u).same(Lv<4>(2ULL))) ++failures;
    if (!lv_stream_rl(lv_stream_rl(Lv<4>(1ULL), 3u), 3u).same(Lv<4>(4ULL))) ++failures;
    if (!lv_stream_rl(Lv<11>(0x497ULL), 4u).same(Lv<11>(0x3ccULL))) ++failures;
    Lv<10> p10{};
    for (unsigned i = 0; i < 10u; ++i) p10.set_bit(i, (i & 1u), (i % 3u == 0u) ? 1u : 0u);
    const Lv<10> r10 = lv_stream_rl(p10, 4u);
    for (unsigned k = 0; k < 4u; ++k) {
        if (r10.bit_a(6u + k) != p10.bit_a(k) || r10.bit_b(6u + k) != p10.bit_b(k)) ++failures;
        if (r10.bit_a(2u + k) != p10.bit_a(4u + k) || r10.bit_b(2u + k) != p10.bit_b(4u + k)) ++failures;
    }
    for (unsigned k = 0; k < 2u; ++k) {
        if (r10.bit_a(k) != p10.bit_a(8u + k) || r10.bit_b(k) != p10.bit_b(8u + k)) ++failures;
    }
    if (!lv_stream_rl(p10, 10u).same(p10) || !lv_stream_rl(p10, 0u).same(p10)) ++failures;
    Lv<70> p70{};
    for (unsigned i = 0; i < 70u; ++i) p70.set_bit(i, (i * 3u) & 1u, (i % 5u == 0u) ? 1u : 0u);
    const Lv<70> r70 = lv_stream_rl(p70, 8u);
    for (unsigned k = 0; k < 6u; ++k) {
        if (r70.bit_a(k) != p70.bit_a(64u + k) || r70.bit_b(k) != p70.bit_b(64u + k)) ++failures;
    }
    for (unsigned k = 0; k < 8u; ++k) {
        if (r70.bit_a(62u + k) != p70.bit_a(k) || r70.bit_b(62u + k) != p70.bit_b(k)) ++failures;
    }

    if (failures) std::fprintf(stderr, "%u four-state failures\n", failures);
    return failures ? 1 : 0;
}
