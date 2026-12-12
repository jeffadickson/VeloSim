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
    if (failures) std::fprintf(stderr, "%u four-state failures\n", failures);
    return failures ? 1 : 0;
}
