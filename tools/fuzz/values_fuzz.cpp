// Vectors of the models that velosim_cc and velosim_csharp_uhdm write, against Clang's own integers of any width.
// FUZZ_DOMAIN 4 checks two-state vectors of more than 64 bits (vsim_rt::Wide). Their code is a part of each model, so
// this file is compiled against one (wide_model.sv). FUZZ_DOMAIN 5 checks four-state vectors (velosim_lv.hpp).
#include "Vt.h"
#include "velosim_lv.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace vsim_rt;
namespace {
// Clang 19 crashes on a constant local variable of such a type, so none is const.
template <unsigned W> using U = unsigned _BitInt(W);
template <unsigned W> using S = signed _BitInt(W < 2 ? 2 : W);
template <unsigned W> S<W> as_signed(const U<W>& v) { if constexpr (W == 1) return v ? S<W>(-1) : S<W>(0); else return static_cast<S<W>>(v); }

unsigned width_now;
void require(bool ok, const char* what) {
    if (ok) return;
    std::fprintf(stderr, "FUZZ_WRONG_VALUE domain=%d width=%u operation=%s\n", FUZZ_DOMAIN, width_now, what);
    std::abort();
}

struct Input {
    const uint8_t* data; size_t size, pos = 0;
    uint8_t byte() { return pos < size ? data[pos++] : 0; }
    uint64_t word(unsigned bytes = 8) { uint64_t v = 0; for (unsigned i = 0; i < bytes; ++i) v |= uint64_t{byte()} << (8 * i); return v; }
    // Values at the edges are what carries, borrows and signs depend on, so most come from there.
    template <unsigned W> U<W> value() {
        const uint8_t kind = byte();
        const unsigned at = word(2) % W;
        U<W> v = 0;
        switch (kind % 8) {
            case 0: return byte();
            case 1: return ~U<W>(0) - U<W>(static_cast<unsigned _BitInt(8)>(byte()) % (W < 8 ? 2 : 256));
            case 2: return U<W>(1) << at;
            case 3: return (U<W>(1) << at) - U<W>(1);
            case 4: return ~U<W>(0) << at;
            case 5: v = word(); return W > 64 ? v << (at / 64 * 64 % W) : v;
            default: for (unsigned i = 0; i < W; i += 8) v |= U<W>(byte()) << i; return v;
        }
    }
};

template <unsigned W> bool bit_of(const U<W>& v, unsigned i) { return static_cast<bool>((v >> i) & U<W>(1)); }
template <unsigned W> unsigned ones_of(const U<W>& v) { unsigned n = 0; for (unsigned i = 0; i < W; ++i) n += bit_of<W>(v, i); return n; }
// Bits [at + O - 1 : at]. Those outside of the vector are 0.
template <unsigned O, unsigned W> U<O> part_of(const U<W>& v, int64_t at) {
    U<O> r = 0;
    for (unsigned i = 0; i < O; ++i) { const int64_t j = at + i; if (j >= 0 && j < W && bit_of<W>(v, static_cast<unsigned>(j))) r |= U<O>(1) << i; }
    return r;
}
template <unsigned O, unsigned W> U<W> with_part(U<W> v, int64_t at, const U<O>& part, unsigned count = O) {
    for (unsigned i = 0; i < count; ++i) {
        const int64_t j = at + i;
        if (j < 0 || j >= W) continue;
        U<W> m = U<W>(1) << static_cast<unsigned>(j);
        v = bit_of<O>(part, i) ? v | m : v & ~m;
    }
    return v;
}
template <unsigned W> U<W> reversed(const U<W>& v, unsigned slice) {
    U<W> r = 0;
    for (unsigned from = 0; from < W; from += slice) {
        const unsigned n = std::min(slice, W - from);
        for (unsigned i = 0; i < n; ++i) if (bit_of<W>(v, from + i)) r |= U<W>(1) << (W - from - n + i);
    }
    return r;
}

#if FUZZ_DOMAIN == 4
template <unsigned W> Wide<W> wide(const U<W>& v) { Wide<W> r; for (unsigned i = 0; i < Wide<W>::Words; ++i) r.w[i] = static_cast<uint64_t>(v >> (64 * i)); return r; }
// Unused bits of the last word and padding must stay 0: comparisons and change tests read them.
template <unsigned W> void same(const Wide<W>& got, const U<W>& want, const char* what) {
    const Wide<W> w = wide<W>(want);
    require(std::memcmp(got.w, w.w, sizeof w.w) == 0, what);
}
template <unsigned W, unsigned O> void parts(const U<W>& x, const U<W>& y, int64_t at) {
    const Wide<W> a = wide<W>(x);
    U<O> narrow = static_cast<U<O>>(y);
    same<O>(a.template resize<O>(false), static_cast<U<O>>(x), "resize unsigned");
    same<O>(a.template resize<O>(true), static_cast<U<O>>(static_cast<S<O>>(static_cast<S<W>>(x))), "resize signed");
    same<O>(a.template extract<O>(at), part_of<O, W>(x, at), "extract");
    same<W>(a.put_wide(at, wide<O>(narrow)), with_part<O, W>(x, at, narrow), "put_wide");
    Wide<W> into = a; into.set_wide(at, wide<O>(narrow));
    same<W>(into, with_part<O, W>(x, at, narrow), "set_wide");
    U<W> joined = 0;
    const uint64_t n = W / O;
    for (uint64_t i = 0; i < n; ++i) joined |= static_cast<U<W>>(narrow) << (i * O);
    same<W>(rep_wide<W>(wide<O>(narrow), n), joined, "rep_wide");
    for (unsigned count : {1u, 8u, 33u, 64u}) {
        const int64_t lo = static_cast<int64_t>(static_cast<uint64_t>(y) % (O + 40)) - 20;
        U<O> piece = part_of<O, W>(x, at);
        require(a.template piece_u64<O>(at, lo, count) == static_cast<uint64_t>(part_of<64, O>(piece, lo) & U<64>(count == 64 ? ~0ULL : (1ULL << count) - 1)), "piece_u64");
    }
}
template <unsigned W> void check(Input& in) {
    U<W> x = in.value<W>(), y = in.value<W>();
    S<W> sx = static_cast<S<W>>(x), sy = static_cast<S<W>>(y);
    const Wide<W> a = wide<W>(x), b = wide<W>(y);
    same<W>(a + b, x + y, "+"); same<W>(a - b, x - y, "-"); same<W>(-a, U<W>(0) - x, "negate"); same<W>(a * b, x * y, "*");
    same<W>(a & b, x & y, "&"); same<W>(a | b, x | y, "|"); same<W>(a ^ b, x ^ y, "^"); same<W>(~a, ~x, "~");
    require((a == b) == (x == y) && a == wide<W>(x), "=="); require(a.any() == (x != 0), "any"); require(a.all() == (~x == 0), "all");
    require(a.popcnt() == ones_of<W>(x) && a.parity() == ones_of<W>(x) % 2, "popcnt"); require(a.top_bit() == bit_of<W>(x, W - 1), "top_bit");
    require(a.ult(b) == (x < y) && a.ule(b) == (x <= y) && a.ugt(b) == (x > y) && a.uge(b) == (x >= y), "unsigned order");
    require(a.slt(b) == (sx < sy) && a.sle(b) == (sx <= sy) && a.sgt(b) == (sx > sy) && a.sge(b) == (sx >= sy), "signed order");
    same<W>(a.udiv(b), y == 0 ? U<W>(0) : x / y, "udiv"); same<W>(a.umod(b), y == 0 ? U<W>(0) : x % y, "umod");
    const bool overflow = ~y == 0; // The smallest value by -1 wraps here, and has no defined result in C++.
    same<W>(a.sdiv(b), y == 0 ? U<W>(0) : overflow ? U<W>(0) - x : static_cast<U<W>>(sx / sy), "sdiv");
    same<W>(a.smod(b), y == 0 || overflow ? U<W>(0) : static_cast<U<W>>(sx % sy), "smod");
    unsigned log = 0; while (log < W && x > (U<W>(1) << log)) ++log;
    if (x != 0) require(sv_clog2_wide(a) == log, "clog2");
    require(a.shift_amount() == ((x >> 64) != 0 ? UINT64_MAX : static_cast<uint64_t>(x)), "shift_amount");

    const uint8_t how = in.byte();
    const uint64_t s = how < 200 ? in.word(2) % (W + 70) : in.word();
    const auto shifts = [&](uint64_t n, const Wide<W>& l, const Wide<W>& r, const Wide<W>& ar) {
        same<W>(l, n >= W ? U<W>(0) : x << n, "shl"); same<W>(r, n >= W ? U<W>(0) : x >> n, "shr");
        same<W>(ar, n >= W ? (sx < 0 ? ~U<W>(0) : U<W>(0)) : static_cast<U<W>>(sx >> n), "sar");
    };
    shifts(s, a.shl(s), a.shr(s), a.sar(s));
    // Constant amounts take another way through the same functions.
    shifts(1, a.shl(1), a.shr(1), a.sar(1)); shifts(64, a.shl(64), a.shr(64), a.sar(64)); shifts(67, a.shl(67), a.shr(67), a.sar(67)); shifts(0, a.shl(0), a.shr(0), a.sar(0));

    const int64_t at = how % 4 == 3 ? static_cast<int64_t>(in.word(2) % (2 * W)) - W / 2 : static_cast<int64_t>(in.word(2) % W);
    const unsigned count = 1 + in.byte() % 64;
    const uint64_t v = in.word(), kept = count == 64 ? ~0ULL : (1ULL << count) - 1;
    require(a.get64(at) == static_cast<uint64_t>(part_of<64, W>(x, at)), "get64");
    require(a.bit(at) == (at >= 0 && at < W && bit_of<W>(x, static_cast<unsigned>(at))), "bit");
    require(a.extract_u64(at, count) == (static_cast<uint64_t>(part_of<64, W>(x, at)) & kept), "extract_u64");
    U<W> put = with_part<64, W>(x, at, v, count);
    same<W>(a.put_bits(at, count, v), put, "put_bits"); same<W>(a.put_u64(at, count, v), put, "put_u64");
    Wide<W> into = a; into.set_bits(at, count, v); same<W>(into, put, "set_bits");
    U<W> repeated = 0; const uint64_t n = W / count;
    for (uint64_t i = 0; i < n; ++i) repeated |= U<W>(v & kept) << (i * count);
    if (n * count == W) same<W>(rep_u64<W>(v & kept, count, n), repeated, "rep_u64");
    same<W>(Wide<W>::from_sext(v & kept, count), static_cast<U<W>>(static_cast<S<W>>(static_cast<int64_t>(v << (64 - count)) >> (64 - count))), "from_sext");
    const unsigned slice = 1 + in.word(2) % (W + 3);
    same<W>(vsim_stream_rl(a, slice), reversed<W>(x, slice), "stream");
    if ((x >> 1000 % W) == 0 || W < 1000) {
        const double d = static_cast<double>(static_cast<int64_t>(v)) * (how & 1 ? 1024.0 : 1.0);
        S<W> whole = static_cast<S<W>>(static_cast<S<80>>(static_cast<__int128>(d)));
        same<W>(Wide<W>::from_double(d), static_cast<U<W>>(whole), "from_double");
    }
    parts<W, 65>(x, y, at); parts<W, 128>(x, y, at); parts<W, 130>(x, y, at); parts<W, 257>(x, y, at);
}
#else
// Codes: 0, 1, z and x are (a, b) = 00, 10, 01, 11.
template <unsigned W> struct Pair { U<W> a, b; };
template <unsigned W> Lv<W> lv(const Pair<W>& v) { Lv<W> r; for (unsigned i = 0; i < Lv<W>::N; ++i) { r.a[i] = static_cast<uint64_t>(v.a >> (64 * i % W * (64 * i < W))); r.b[i] = static_cast<uint64_t>(v.b >> (64 * i % W * (64 * i < W))); } return r; }
template <unsigned W> void same(const Lv<W>& got, const Pair<W>& want, const char* what) { const Lv<W> w = lv<W>(want); require(std::memcmp(&got, &w, sizeof w) == 0, what); }
template <unsigned W> void known(const Lv<W>& got, bool unknown, const U<W>& want, const char* what) { same<W>(got, unknown ? Pair<W>{~U<W>(0), ~U<W>(0)} : Pair<W>{want, U<W>(0)}, what); }
void flag(const Lv<1>& got, bool unknown, bool want, const char* what) { require(got.a[0] == (unknown || want) && got.b[0] == unknown, what); }
template <unsigned W> char at(const Pair<W>& v, unsigned i) { return "01zx"[bit_of<W>(v.a, i) + 2 * bit_of<W>(v.b, i)]; }
template <unsigned W, class F> Pair<W> each(F f) {
    Pair<W> r{0, 0};
    for (unsigned i = 0; i < W; ++i) { const char c = f(i); if (c == '1' || c == 'x') r.a |= U<W>(1) << i; if (c == 'z' || c == 'x') r.b |= U<W>(1) << i; }
    return r;
}
template <unsigned W, unsigned O> void parts(const Pair<W>& x, const Pair<W>& y, int64_t lo) {
    const auto a = lv<W>(x);
    Pair<O> part = each<O>([&](unsigned i) { return i < W ? at<W>(y, i) : '1'; });
    same<O>(a.template ext<O>(false), each<O>([&](unsigned i) { return i < W ? at<W>(x, i) : '0'; }), "ext unsigned");
    same<O>(a.template ext<O>(true), each<O>([&](unsigned i) { return at<W>(x, std::min(i, W - 1)); }), "ext signed");
    same<O>(a.template slice<O>(lo), each<O>([&](unsigned i) { const int64_t j = lo + i; return j >= 0 && j < W ? at<W>(x, static_cast<unsigned>(j)) : 'x'; }), "slice");
    same<W>(a.put(lo, lv<O>(part)), each<W>([&](unsigned i) { const int64_t j = i - lo; return j >= 0 && j < O ? at<O>(part, static_cast<unsigned>(j)) : at<W>(x, i); }), "put");
    const uint64_t n = O / W;
    if (n) same<O>(lv_rep<O>(a, n), each<O>([&](unsigned i) { return i < n * W ? at<W>(x, i % W) : '0'; }), "rep");
}
template <unsigned W> void check(Input& in) {
    const uint8_t states = in.byte();
    Pair<W> x{in.value<W>(), states & 1 ? in.value<W>() : U<W>(0)}, y{in.value<W>(), states & 2 ? in.value<W>() : U<W>(0)};
    const auto a = lv<W>(x), b = lv<W>(y);
    const bool u = x.b != 0 || y.b != 0, ux = x.b != 0;
    S<W> sx = as_signed<W>(x.a), sy = as_signed<W>(y.a);
    const auto two = [&](auto f) { return each<W>([&](unsigned i) { return f(at<W>(x, i), at<W>(y, i)); }); };
    const auto is = [](char c) { return c == '0' || c == '1'; };
    same<W>(lv_and(a, b), two([](char l, char r) { return l == '0' || r == '0' ? '0' : l == '1' && r == '1' ? '1' : 'x'; }), "&");
    same<W>(lv_or(a, b), two([](char l, char r) { return l == '1' || r == '1' ? '1' : l == '0' && r == '0' ? '0' : 'x'; }), "|");
    same<W>(lv_xor(a, b), two([&](char l, char r) { return is(l) && is(r) ? (l == r ? '0' : '1') : 'x'; }), "^");
    same<W>(lv_xnor(a, b), two([&](char l, char r) { return is(l) && is(r) ? (l == r ? '1' : '0') : 'x'; }), "~^");
    same<W>(lv_not(a), two([](char l, char) { return l == '0' ? '1' : l == '1' ? '0' : 'x'; }), "~");
    same<W>(lv_two_state(a), Pair<W>{x.a & ~x.b, U<W>(0)}, "two_state");
    known<W>(lv_add(a, b), u, x.a + y.a, "+"); known<W>(lv_sub(a, b), u, x.a - y.a, "-"); known<W>(lv_mul(a, b), u, x.a * y.a, "*"); known<W>(lv_neg(a), ux, U<W>(0) - x.a, "negate");
    const bool nodiv = u || y.a == 0, overflow = ~y.a == 0;
    known<W>(lv_udiv(a, b), nodiv, nodiv ? U<W>(0) : x.a / y.a, "udiv"); known<W>(lv_umod(a, b), nodiv, nodiv ? U<W>(0) : x.a % y.a, "umod");
    known<W>(lv_sdiv(a, b), nodiv, nodiv ? U<W>(0) : overflow ? U<W>(0) - x.a : static_cast<U<W>>(sx / sy), "sdiv");
    known<W>(lv_smod(a, b), nodiv, nodiv || overflow ? U<W>(0) : static_cast<U<W>>(sx % sy), "smod");
    bool differ = false, wrong = false, vague = false;
    for (unsigned i = 0; i < W; ++i) {
        const char l = at<W>(x, i), r = at<W>(y, i);
        if (is(l) && is(r) && l != r) differ = true;
        if (is(r)) { if (!is(l)) vague = true; else if (l != r) wrong = true; }
    }
    const bool identical = x.a == y.a && x.b == y.b;
    flag(lv_eq(a, b), u && !differ, !differ, "=="); flag(lv_ne(a, b), u && !differ, differ, "!=");
    flag(lv_ceq(a, b), false, identical, "==="); flag(lv_cne(a, b), false, !identical, "!==");
    flag(lv_weq(a, b), vague && !wrong, !wrong, "==?"); flag(lv_wne(a, b), vague && !wrong, wrong, "!=?");
    for (int op = 0; op < 4; ++op) {
        const auto holds = [&](auto l, auto r) { return op == 0 ? l < r : op == 1 ? l <= r : op == 2 ? l > r : l >= r; };
        flag(lv_rel(a, b, false, op), u, holds(x.a, y.a), "unsigned order"); flag(lv_rel(a, b, true, op), u, holds(sx, sy), "signed order");
    }
    const bool zero = ((~x.a) & ~x.b) != 0, one = (x.a & ~x.b) != 0, odd = ones_of<W>(x.a) % 2;
    flag(lv_red_and(a), ux && !zero, !zero, "reduce &"); flag(lv_red_nand(a), ux && !zero, zero, "reduce ~&");
    flag(lv_red_or(a), ux && !one, one, "reduce |"); flag(lv_red_nor(a), ux && !one, !one, "reduce ~|"); flag(lv_lnot(a), ux && !one, !one, "!");
    flag(lv_red_xor(a), ux, odd, "reduce ^"); flag(lv_red_xnor(a), ux, !odd, "reduce ~^");
    same<W>(lv_cond(lv<1>({U<1>(0), U<1>(1)}), a, b), two([&](char l, char r) { return l == r && is(l) ? l : l == r && l == 'z' ? 'z' : 'x'; }), "x ? :");

    const uint8_t how = in.byte();
    Pair<70> amount{how < 220 ? U<70>(in.word(2) % (W + 9)) : in.value<70>(), how % 16 == 5 ? U<70>(1) : U<70>(0)};
    const bool lost = amount.b != 0, far = amount.a >= W;
    const unsigned s = far ? 0 : static_cast<unsigned>(amount.a);
    const auto n = lv<70>(amount);
    const auto moved = [&](auto from) { return lost ? Pair<W>{~U<W>(0), ~U<W>(0)} : each<W>(from); };
    same<W>(lv_shl(a, n), moved([&](unsigned i) { return far || i < s ? '0' : at<W>(x, i - s); }), "shl");
    same<W>(lv_shr(a, n), moved([&](unsigned i) { return far || i + s >= W ? '0' : at<W>(x, i + s); }), "shr");
    same<W>(lv_sar(a, n), moved([&](unsigned i) { return far || i + s >= W ? at<W>(x, W - 1) : at<W>(x, i + s); }), "sar");
    const unsigned power = in.byte() % 40; U<W> product = 1; for (unsigned i = 0; i < power; ++i) product *= x.a;
    known<W>(lv_pow(a, how & 1, lv<9>({U<9>(power), U<9>(0)}), how & 2), ux, product, "**");
    const Idx index = lv_idx(a, how & 1);
    S<W + 1> value = how & 1 ? static_cast<S<W + 1>>(sx) : static_cast<S<W + 1>>(x.a);
    const bool fits = W < 64 || (value <= static_cast<S<W + 1>>(INT64_MAX) && (W == 64 || value >= static_cast<S<W + 1>>(INT64_MIN)));
    require(index.x == (ux || !fits) && (index.x || index.v == static_cast<int64_t>(value)), "index");
    const unsigned slice = 1 + in.word(2) % (W + 3);
    Pair<W> turned{reversed<W>(x.a, slice), reversed<W>(x.b, slice)};
    same<W>(lv_stream_rl(a, slice), turned, "stream");
    const int64_t lo = static_cast<int64_t>(in.word(2) % (2 * W + 8)) - (W / 2 + 4);
    parts<W, 1>(x, y, lo); parts<W, 9>(x, y, lo); parts<W, 64>(x, y, lo); parts<W, 65>(x, y, lo); parts<W, 200>(x, y, lo);
}
#endif
template <unsigned... Widths> void pick_width(unsigned i, Input& in) {
    unsigned k = 0;
    ((k++ == i ? (width_now = Widths, check<Widths>(in)) : void()), ...);
}
}
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    Input in{data, size};
#if FUZZ_DOMAIN == 4
    pick_width<65, 96, 127, 128, 129, 191, 192, 193, 256, 257, 300, 512, 513, 1024, 1100>(in.byte() % 15, in);
#else
    pick_width<2, 1, 7, 8, 31, 32, 33, 63, 64, 65, 127, 128, 129, 200>(in.byte() % 14, in);
#endif
    return 0;
}
