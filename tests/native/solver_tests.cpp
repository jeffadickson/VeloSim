// The constraint solver on its own. Every operator is compared with a full search over 4-bit values.
#include "velosim_solver.hpp"

#include <cstdio>
#include <map>

using namespace vsim_solve;

namespace {
int failures = 0;
void check(bool ok, const char* what, int detail = 0) {
    if (ok) return;
    ++failures;
    std::printf("FAIL %s %d\n", what, detail);
}
Val number(uint64_t value, unsigned width) { return Solver::constant(value, width); }

struct Operator {
    const char* name;
    int (*expected)(int x, int y, int sx, int sy); // Raw 4-bit values, then the same as the type reads them.
    Val (*build)(Solver& s, const Val& a, const Val& b, bool sgn);
};

int power(int base, int exponent) {
    if (exponent < 0) return base == 1 ? 1 : base == -1 ? (exponent & 1 ? -1 : 1) : 0;
    int r = 1;
    for (int i = 0; i < exponent; ++i) r = (r * base) & 15;
    return r;
}

const Operator operators[] = {
    {"add", [](int x, int y, int, int) { return x + y; }, [](Solver& s, const Val& a, const Val& b, bool) { return s.add(a, b); }},
    {"sub", [](int x, int y, int, int) { return x - y; }, [](Solver& s, const Val& a, const Val& b, bool) { return s.sub(a, b); }},
    {"mul", [](int x, int y, int, int) { return x * y; }, [](Solver& s, const Val& a, const Val& b, bool) { return s.mul(a, b); }},
    {"div", [](int, int, int x, int y) { return y ? x / y : 0; }, [](Solver& s, const Val& a, const Val& b, bool sgn) { return s.divide(a, b, sgn, false); }},
    {"mod", [](int, int, int x, int y) { return y ? x % y : 0; }, [](Solver& s, const Val& a, const Val& b, bool sgn) { return s.divide(a, b, sgn, true); }},
    {"pow", [](int, int, int x, int y) { return power(x, y); }, [](Solver& s, const Val& a, const Val& b, bool sgn) { return s.power(a, b, sgn, sgn); }},
    {"and", [](int x, int y, int, int) { return x & y; }, [](Solver& s, const Val& a, const Val& b, bool) { return s.bit_and(a, b); }},
    {"or", [](int x, int y, int, int) { return x | y; }, [](Solver& s, const Val& a, const Val& b, bool) { return s.bit_or(a, b); }},
    {"xor", [](int x, int y, int, int) { return x ^ y; }, [](Solver& s, const Val& a, const Val& b, bool) { return s.bit_xor(a, b); }},
    {"shl", [](int x, int y, int, int) { return y > 3 ? 0 : x << y; }, [](Solver& s, const Val& a, const Val& b, bool) { return s.shift(a, b, true, false); }},
    {"shr", [](int x, int y, int, int) { return y > 3 ? 0 : x >> y; }, [](Solver& s, const Val& a, const Val& b, bool) { return s.shift(a, b, false, false); }},
    {"asr", [](int, int y, int x, int) { return y > 3 ? (x < 0 ? 15 : 0) : x >> y; }, [](Solver& s, const Val& a, const Val& b, bool sgn) { return s.shift(a, b, false, sgn); }},
    {"lt", [](int, int, int x, int y) { return int(x < y); }, [](Solver& s, const Val& a, const Val& b, bool sgn) { return s.bit(s.less(a, b, sgn, false), 4); }},
    {"le", [](int, int, int x, int y) { return int(x <= y); }, [](Solver& s, const Val& a, const Val& b, bool sgn) { return s.bit(s.less(a, b, sgn, true), 4); }},
    {"eq", [](int x, int y, int, int) { return int(x == y); }, [](Solver& s, const Val& a, const Val& b, bool) { return s.bit(s.eq(a, b), 4); }},
    {"neg", [](int x, int, int, int) { return -x; }, [](Solver& s, const Val& a, const Val&, bool) { return s.negate(a); }},
    {"ones", [](int x, int, int, int) { return __builtin_popcount(static_cast<unsigned>(x)); }, [](Solver& s, const Val& a, const Val&, bool) { return s.count_ones(a, 4); }},
    {"any", [](int x, int, int, int) { return int(x != 0); }, [](Solver& s, const Val& a, const Val&, bool) { return s.bit(s.truth(a), 4); }},
};

void test_operators(std::mt19937_64& rng) {
    for (const auto& op : operators)
        for (int sgn = 0; sgn < 2; ++sgn)
            for (int n = 0; n < 40; ++n) {
                const auto expected = [&](int x, int y) {
                    return op.expected(x, y, sgn && x > 7 ? x - 16 : x, sgn && y > 7 ? y - 16 : y) & 15;
                };
                uint8_t a = 0, b = 0, c = 0;
                Solver s(rng, false);
                for (auto* slot : {&a, &b, &c}) s.field(*slot, 4, sgn != 0, true);
                s.hard(kTrue, s.eq(op.build(s, s.read(a, 4), s.read(b, 4), sgn != 0), s.read(c, 4)));
                const bool pinned = n >= 16;
                if (pinned) s.hard(kTrue, s.eq(s.read(c, 4), number(static_cast<uint64_t>(n % 16), 4)));
                bool possible = false;
                for (int x = 0; x < 16; ++x)
                    for (int y = 0; y < 16; ++y) possible |= !pinned || expected(x, y) == n % 16;
                const bool solved = s.solve();
                check(solved == possible, op.name, n);
                if (!solved) continue;
                s.publish();
                check(expected(a, b) == c, op.name, n);
            }
}

void test_ranges(std::mt19937_64& rng) {
    std::map<int, int> seen;
    for (int i = 0; i < 3000; ++i) {
        uint32_t x = 0;
        check(draw(rng, [&](Solver& s) { s.field(x, 32, true, true); }, [&](Solver& s) {
            const Val v = s.read(x, 32);
            s.hard(kTrue, s.either(s.both(s.less(number(3, 32), v, true, true), s.less(v, number(5, 32), true, true)),
                                   s.eq(v, number(static_cast<uint64_t>(-7), 32))));
            s.hard(kTrue, s.eq(v, number(4, 32)) ^ 1);
        }) != 0, "range");
        ++seen[static_cast<int>(x)];
    }
    check(seen.size() == 3 && seen[-7] > 800 && seen[3] > 800 && seen[5] > 800, "even spread");
}

void test_order(std::mt19937_64& rng) {
    std::map<int, int> seen;
    for (int i = 0; i < 3000; ++i) {
        uint8_t op = 0;
        uint16_t data = 0;
        check(draw(rng, [&](Solver& s) { s.field(op, 2, false, true, {0, 1, 2, 3}); s.field(data, 16, false, true); }, [&](Solver& s) {
            const Val o = s.read(op, 2), d = s.read(data, 16);
            s.dist(kTrue, o, {{number(1, 2), number(1, 2), 4, true}, {number(2, 2), number(2, 2), 4, true}, {number(3, 2), number(3, 2), 1, true}}, false);
            s.hard(s.eq(o, number(3, 2)), s.less(number(0x8000, 16), d, false, false));
            s.before({o}, {d});
        }) != 0, "dist");
        ++seen[op];
        check(op != 3 || data > 0x8000, "implication");
    }
    // Weights 4, 4 and 1.
    check(!seen.contains(0) && seen[1] > 1150 && seen[2] > 1150 && seen[3] > 230 && seen[3] < 450, "weights", seen[3]);
}

void test_arrays(std::mt19937_64& rng) {
    std::vector<uint8_t> q;
    int sizes = 0;
    for (int i = 0; i < 200; ++i) {
        uint32_t length = 0;
        check(draw(rng, [&](Solver& s) { s.field(length, 32, true, true); s.array(q, 8, false, true); }, [&](Solver& s) {
            const Val n = s.read(length, 32);
            s.hard(kTrue, s.eq(s.size(q), n));
            s.hard(kTrue, s.both(s.less(number(2, 32), n, true, true), s.less(n, number(9, 32), true, true)));
            if (s.sizing()) return;
            std::vector<Val> items;
            for (auto& e : q) {
                s.hard(kTrue, s.less(s.read(e, 8), number(12, 8), false, false));
                items.push_back(s.read(e, 8));
            }
            s.unique(kTrue, items);
        }) != 0, "array");
        check(q.size() == length && length >= 2 && length <= 9, "array size");
        for (size_t a = 0; a < q.size(); ++a)
            for (size_t b = 0; b < a; ++b) check(q[a] < 12 && q[a] != q[b], "unique");
        sizes |= 1 << length;
    }
    check(sizes == 0x3fc, "every size", sizes);
    const auto before = q;
    check(!draw(rng, [&](Solver& s) { s.array(q, 8, false, true); }, [&](Solver& s) {
        s.hard(kTrue, s.eq(s.size(q), number(5, 32)));
        if (!s.sizing()) s.hard(kTrue, s.eq(s.read(q[0], 8), s.bit_xor(s.read(q[0], 8), number(1, 8))));
    }), "impossible");
    check(q == before, "a failed draw changes nothing");
}

void test_cycles(std::mt19937_64& rng) {
    std::vector<bool> used;
    for (int cycle = 0; cycle < 5; ++cycle) {
        int seen = 0;
        for (int i = 0; i < 10; ++i) {
            uint8_t x = 0;
            check(draw(rng, [&](Solver& s) { s.field(x, 4, false, true, {}, &used); },
                       [&](Solver& s) { s.hard(kTrue, s.less(s.read(x, 4), number(10, 4), false, false)); }) != 0, "randc");
            seen |= 1 << x;
        }
        check(seen == 0x3ff, "a cycle visits every value", seen);
    }
}

void test_soft_and_products(std::mt19937_64& rng) {
    for (int i = 0; i < 50; ++i) {
        uint32_t a = 0, b = 0, c = 0;
        check(draw(rng, [&](Solver& s) { for (auto* slot : {&a, &b, &c}) s.field(*slot, 32, false, true); }, [&](Solver& s) {
            const Val x = s.read(a, 32), y = s.read(b, 32), z = s.read(c, 32);
            s.hard(kTrue, s.eq(s.add(x, y), z));
            s.hard(kTrue, s.less(x, y, false, false));
            s.soft(kTrue, s.less(z, number(1000, 32), false, false));
            s.soft(kTrue, s.eq(x, y)); // Cannot hold, so it is dropped.
        }) != 0, "soft");
        check(a + b == c && a < b && c < 1000, "soft values");
    }
    for (int i = 0; i < 5; ++i) {
        uint32_t a = 0, b = 0;
        check(draw(rng, [&](Solver& s) { s.field(a, 16, false, true); s.field(b, 16, false, true); }, [&](Solver& s) {
            s.hard(kTrue, s.eq(s.mul(Solver::extend(s.read(a, 16), 32, false), Solver::extend(s.read(b, 16), 32, false)), number(1234 * 567, 32)));
        }) != 0 && a * b == 1234 * 567, "factors");
    }
}
}

int main() {
    std::mt19937_64 rng(1);
    test_operators(rng);
    test_ranges(rng);
    test_order(rng);
    test_arrays(rng);
    test_cycles(rng);
    test_soft_and_products(rng);
    if (failures == 0) std::puts("solver tests passed");
    return failures != 0;
}
