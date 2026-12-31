// velosim_lv.hpp - IEEE 1800 four-state (0/1/X/Z) value type for velosim_cc --4state models.
// Lv<W> stores two planes (a = value/X, b = unknown/Z): 0=(0,0) 1=(1,0) Z=(0,1) X=(1,1). Any width, one code path.
// Self-contained C++26. Do not edit: emitted by velosim_cc.
#pragma once
// Also by name: velosim_build precompiles a copy of this file.
#ifndef VELOSIM_LV_HPP
#define VELOSIM_LV_HPP
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>
#if !defined(__SIZEOF_INT128__)
#include <intrin.h>
#endif

namespace vsim_rt {

inline uint64_t lv_mul64(uint64_t x, uint64_t y, uint64_t& hi) {
#if defined(__SIZEOF_INT128__)
    unsigned __int128 p = static_cast<unsigned __int128>(x) * y;
    hi = static_cast<uint64_t>(p >> 64);
    return static_cast<uint64_t>(p);
#elif defined(_M_ARM64)
    hi = __umulh(x, y);
    return x * y;
#else
    return _umul128(x, y, &hi);
#endif
}

struct Idx { int64_t v = 0; bool x = false; };

template <unsigned W> struct Lv {
    static_assert(W >= 1, "zero-width Lv");
    static constexpr unsigned N = (W + 63u) / 64u;
    static constexpr uint64_t TOP = (W % 64u) ? ((1ULL << (W % 64u)) - 1ULL) : ~0ULL;
    uint64_t a[N];
    uint64_t b[N];

    Lv() : a{}, b{} {}
    Lv(uint64_t v) : a{}, b{} { a[0] = v; norm(); }
    void norm() { a[N - 1] &= TOP; b[N - 1] &= TOP; }
    static Lv zero() { return Lv(); }
    static Lv allx() { Lv r; for (unsigned i = 0; i < N; ++i) r.a[i] = r.b[i] = ~0ULL; r.norm(); return r; }
    static Lv allz() { Lv r; for (unsigned i = 0; i < N; ++i) r.b[i] = ~0ULL; r.norm(); return r; }
    static Lv ones() { Lv r; for (unsigned i = 0; i < N; ++i) r.a[i] = ~0ULL; r.norm(); return r; }
    static Lv fillbit(uint64_t av, uint64_t bv) { Lv r; for (unsigned i = 0; i < N; ++i) { r.a[i] = av ? ~0ULL : 0; r.b[i] = bv ? ~0ULL : 0; } r.norm(); return r; }
    static Lv from(std::initializer_list<uint64_t> av, std::initializer_list<uint64_t> bv) {
        Lv r; unsigned i = 0;
        for (uint64_t x : av) { if (i < N) r.a[i] = x; ++i; }
        i = 0;
        for (uint64_t x : bv) { if (i < N) r.b[i] = x; ++i; }
        r.norm(); return r;
    }
    bool has_unknown() const { uint64_t t = 0; for (unsigned i = 0; i < N; ++i) t |= b[i]; return t != 0; }
    bool any_one() const { uint64_t t = 0; for (unsigned i = 0; i < N; ++i) t |= a[i] & ~b[i]; return t != 0; }
    // Lets a C++ host toggle a port, as in `model.clk = !model.clk`. Bits that are X or Z count as zero.
    bool operator!() const { return !any_one(); }
    // Defaulted equality of generated records compares both planes.
    bool operator==(const Lv& o) const { return same(o); }
    bool same(const Lv& o) const { uint64_t t = 0; for (unsigned i = 0; i < N; ++i) t |= (a[i] ^ o.a[i]) | (b[i] ^ o.b[i]); return t == 0; }
    unsigned bit_a(int64_t i) const { return static_cast<unsigned>((a[i >> 6] >> (i & 63)) & 1ULL); }
    unsigned bit_b(int64_t i) const { return static_cast<unsigned>((b[i >> 6] >> (i & 63)) & 1ULL); }
    void set_bit(int64_t i, unsigned av, unsigned bv) {
        const uint64_t m = 1ULL << (i & 63);
        uint64_t& pa = a[i >> 6]; uint64_t& pb = b[i >> 6];
        pa = av ? (pa | m) : (pa & ~m);
        pb = bv ? (pb | m) : (pb & ~m);
    }
    // 64 bits of a plane from bit `at` on, which may lie before or behind the value. Bits outside it are 0.
    static uint64_t word(const uint64_t (&plane)[N], int64_t at) {
        const int64_t q = at >> 6;
        const unsigned r = static_cast<unsigned>(at & 63);
        const uint64_t low = q >= 0 && q < static_cast<int64_t>(N) ? plane[q] : 0;
        if (r == 0) return low;
        const uint64_t high = q >= -1 && q + 1 < static_cast<int64_t>(N) ? plane[q + 1] : 0;
        return low >> r | high << (64 - r);
    }
    uint64_t word_a(int64_t at) const { return word(a, at); }
    uint64_t word_b(int64_t at) const { return word(b, at); }
    // Which of the 64 bits from `at` on belong to the value.
    static uint64_t inside(int64_t at) {
        const int64_t end = static_cast<int64_t>(W) - at;
        if (at <= -64 || end <= 0) return 0;
        return (at < 0 ? ~0ULL << -at : ~0ULL) & (end < 64 ? (1ULL << end) - 1 : ~0ULL);
    }
    Lv to_2state() const { Lv r; for (unsigned i = 0; i < N; ++i) { r.a[i] = a[i] & ~b[i]; r.b[i] = 0; } return r; }
    uint64_t low64() const { return a[0] & ~b[0]; }
    explicit operator uint64_t() const { return a[0] & ~b[0]; }
    template <unsigned W2> Lv<W2> ext(bool sgn) const {
        Lv<W2> r;
        constexpr unsigned n = (N < Lv<W2>::N) ? N : Lv<W2>::N;
        for (unsigned i = 0; i < n; ++i) { r.a[i] = a[i]; r.b[i] = b[i]; }
        if constexpr (W2 > W) {
            unsigned fa = 0, fb = 0;
            if (sgn) { fa = bit_a(W - 1); fb = bit_b(W - 1); }
            if (fa || fb) for (unsigned i = N - 1; i < Lv<W2>::N; ++i) {
                const uint64_t above = i == N - 1 ? ~TOP : ~0ULL;
                if (fa) r.a[i] |= above;
                if (fb) r.b[i] |= above;
            }
        }
        r.norm();
        return r;
    }
    template <unsigned VW> Lv put(int64_t lo, const Lv<VW>& v) const {
        Lv r = *this;
        if (lo >= static_cast<int64_t>(W) || lo <= -static_cast<int64_t>(VW)) return r;
        const int64_t first = lo > 0 ? lo >> 6 : 0, last = std::min<int64_t>(W - 1, lo + VW - 1) >> 6;
        for (int64_t i = first; i <= last; ++i) {
            const int64_t from = i * 64 - lo;
            const uint64_t mask = Lv<VW>::inside(from);
            r.a[i] = (r.a[i] & ~mask) | (v.word_a(from) & mask);
            r.b[i] = (r.b[i] & ~mask) | (v.word_b(from) & mask);
        }
        r.norm();
        return r;
    }
    template <unsigned VW> Lv put_idx(const Idx& lo, const Lv<VW>& v) const { return lo.x ? *this : put(lo.v, v); }
    // Stores what lies inside the part of `width` bits that starts at `from`. `at` counts from there.
    template <unsigned VW> Lv put_inside(const Idx& from, const Idx& at, int64_t width, const Lv<VW>& v) const {
        if (from.x || at.x || at.v >= width || at.v <= -static_cast<int64_t>(VW)) return *this;
        if (at.v >= 0 && at.v + static_cast<int64_t>(VW) <= width) return put(from.v + at.v, v);
        Lv r = *this;
        for (unsigned i = 0; i < VW; ++i) {
            const int64_t d = at.v + static_cast<int64_t>(i), to = from.v + d;
            if (d >= 0 && d < width && to >= 0 && to < static_cast<int64_t>(W)) r.set_bit(to, v.bit_a(i), v.bit_b(i));
        }
        return r;
    }
    template <unsigned OW> Lv<OW> slice(int64_t lo) const {
        if (lo >= static_cast<int64_t>(W) || lo <= -static_cast<int64_t>(OW)) return Lv<OW>::allx();
        Lv<OW> r;
        for (unsigned i = 0; i < Lv<OW>::N; ++i) {
            const int64_t from = lo + static_cast<int64_t>(i) * 64;
            const uint64_t outside = ~inside(from);
            r.a[i] = word_a(from) | outside;
            r.b[i] = word_b(from) | outside;
        }
        r.norm();
        return r;
    }
    template <unsigned OW> Lv<OW> slice_idx(const Idx& lo) const { return lo.x ? Lv<OW>::allx() : slice<OW>(lo.v); }
};

// The value a two-state variable takes: X and Z bits become 0 (IEEE 1800-2023 6.3.1).
template <unsigned W> Lv<W> lv_two_state(Lv<W> x) { for (unsigned i = 0; i < Lv<W>::N; ++i) { x.a[i] &= ~x.b[i]; x.b[i] = 0; } return x; }
// To and from the wide values of two-state models.
template <class Wide, unsigned W> Wide lv_wide(const Lv<W>& x) { Wide r{}; for (unsigned i = 0; i < Lv<W>::N; ++i) r.w[i] = x.a[i] & ~x.b[i]; return r; }
template <unsigned W, class Words> Lv<W> lv_words(const Words& words) { Lv<W> r; for (unsigned i = 0; i < Lv<W>::N; ++i) r.a[i] = words[i]; r.norm(); return r; }
template <unsigned W> Lv<W> lv_not(const Lv<W>& x) { Lv<W> r; for (unsigned i = 0; i < Lv<W>::N; ++i) { r.a[i] = ~x.a[i] | x.b[i]; r.b[i] = x.b[i]; } r.norm(); return r; }
// VALUE where BITS is 1, BELOW elsewhere.
template <unsigned W> Lv<W> lv_under(const Lv<W>& below, const Lv<W>& bits, const Lv<W>& value) {
    Lv<W> r;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        r.a[i] = (below.a[i] & ~bits.a[i]) | (value.a[i] & bits.a[i]);
        r.b[i] = (below.b[i] & ~bits.a[i]) | (value.b[i] & bits.a[i]);
    }
    return r;
}
template <unsigned W> Lv<W> lv_and(const Lv<W>& x, const Lv<W>& y) {
    Lv<W> r;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        const uint64_t k0 = (~x.a[i] & ~x.b[i]) | (~y.a[i] & ~y.b[i]), k1 = (x.a[i] & ~x.b[i]) & (y.a[i] & ~y.b[i]);
        const uint64_t ux = ~(k0 | k1);
        r.a[i] = k1 | ux; r.b[i] = ux;
    }
    r.norm(); return r;
}
template <unsigned W> Lv<W> lv_or(const Lv<W>& x, const Lv<W>& y) {
    Lv<W> r;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        const uint64_t k1 = (x.a[i] & ~x.b[i]) | (y.a[i] & ~y.b[i]), k0 = (~x.a[i] & ~x.b[i]) & (~y.a[i] & ~y.b[i]);
        const uint64_t ux = ~(k0 | k1);
        r.a[i] = k1 | ux; r.b[i] = ux;
    }
    r.norm(); return r;
}
template <unsigned W> Lv<W> lv_xor(const Lv<W>& x, const Lv<W>& y) { Lv<W> r; for (unsigned i = 0; i < Lv<W>::N; ++i) { r.b[i] = x.b[i] | y.b[i]; r.a[i] = (x.a[i] ^ y.a[i]) | r.b[i]; } r.norm(); return r; }
template <unsigned W> Lv<W> lv_xnor(const Lv<W>& x, const Lv<W>& y) { return lv_not(lv_xor(x, y)); }

template <unsigned W> Lv<W> lv_add(const Lv<W>& x, const Lv<W>& y) {
    if (x.has_unknown() || y.has_unknown()) return Lv<W>::allx();
    Lv<W> r; uint64_t c = 0;
    for (unsigned i = 0; i < Lv<W>::N; ++i) { const uint64_t s = x.a[i] + y.a[i]; const uint64_t c1 = s < x.a[i]; const uint64_t t = s + c; const uint64_t c2 = t < s; r.a[i] = t; c = c1 | c2; }
    r.norm(); return r;
}
template <unsigned W> Lv<W> lv_sub(const Lv<W>& x, const Lv<W>& y) {
    if (x.has_unknown() || y.has_unknown()) return Lv<W>::allx();
    Lv<W> r; uint64_t br = 0;
    for (unsigned i = 0; i < Lv<W>::N; ++i) { const uint64_t d = x.a[i] - y.a[i]; const uint64_t b1 = x.a[i] < y.a[i]; const uint64_t t = d - br; const uint64_t b2 = d < br; r.a[i] = t; br = b1 | b2; }
    r.norm(); return r;
}
template <unsigned W> Lv<W> lv_neg(const Lv<W>& x) { return lv_sub(Lv<W>::zero(), x); }
template <unsigned W> Lv<W> lv_mul(const Lv<W>& x, const Lv<W>& y) {
    if (x.has_unknown() || y.has_unknown()) return Lv<W>::allx();
    Lv<W> r;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        uint64_t carry = 0;
        for (unsigned j = 0; i + j < Lv<W>::N; ++j) {
            uint64_t hi; const uint64_t lo = lv_mul64(x.a[i], y.a[j], hi);
            const uint64_t t = r.a[i + j] + lo; const uint64_t c1 = t < lo; const uint64_t t2 = t + carry; const uint64_t c2 = t2 < t;
            r.a[i + j] = t2; carry = hi + c1 + c2;
        }
    }
    r.norm(); return r;
}
template <unsigned W> bool lv_ult_known(const Lv<W>& x, const Lv<W>& y) { for (unsigned i = Lv<W>::N; i-- > 0;) if (x.a[i] != y.a[i]) return x.a[i] < y.a[i]; return false; }
template <unsigned W> bool lv_neg_known(const Lv<W>& x) { return x.bit_a(W - 1) != 0; }
template <unsigned W> Lv<W> lv_udivmod(const Lv<W>& x, const Lv<W>& y, bool want_mod) {
    if (x.has_unknown() || y.has_unknown()) return Lv<W>::allx();
    if (!y.any_one()) return Lv<W>::allx();
    Lv<W> q, r;
    for (unsigned i = W; i-- > 0;) {
        uint64_t carry = x.bit_a(i);
        for (unsigned k = 0; k < Lv<W>::N; ++k) { const uint64_t nc = r.a[k] >> 63; r.a[k] = (r.a[k] << 1) | carry; carry = nc; }
        if (!lv_ult_known(r, y)) { r = lv_sub(r, y); q.a[i >> 6] |= 1ULL << (i & 63); }
    }
    return want_mod ? r : q;
}
template <unsigned W> Lv<W> lv_udiv(const Lv<W>& x, const Lv<W>& y) { return lv_udivmod(x, y, false); }
template <unsigned W> Lv<W> lv_umod(const Lv<W>& x, const Lv<W>& y) { return lv_udivmod(x, y, true); }
template <unsigned W> Lv<W> lv_sdiv(const Lv<W>& x, const Lv<W>& y) {
    if (x.has_unknown() || y.has_unknown()) return Lv<W>::allx();
    const bool nx = lv_neg_known(x), ny = lv_neg_known(y);
    Lv<W> q = lv_udiv(nx ? lv_neg(x) : x, ny ? lv_neg(y) : y);
    return (nx != ny) ? lv_neg(q) : q;
}
template <unsigned W> Lv<W> lv_smod(const Lv<W>& x, const Lv<W>& y) {
    if (x.has_unknown() || y.has_unknown()) return Lv<W>::allx();
    const bool nx = lv_neg_known(x), ny = lv_neg_known(y);
    Lv<W> r = lv_umod(nx ? lv_neg(x) : x, ny ? lv_neg(y) : y);
    return nx ? lv_neg(r) : r;
}

// shift amount: unknown -> all X; huge -> saturates.
template <unsigned SW> bool lv_amount(const Lv<SW>& s, uint64_t& amt) {
    if (s.has_unknown()) return false;
    amt = s.a[0];
    for (unsigned i = 1; i < Lv<SW>::N; ++i) if (s.a[i]) amt = ~0ULL;
    return true;
}
template <unsigned W> Lv<W> lv_shift_plane(const Lv<W>& x, uint64_t amt, bool left) {
    Lv<W> r;
    if (amt >= W) return r;
    const int64_t from = left ? -static_cast<int64_t>(amt) : static_cast<int64_t>(amt);
    for (unsigned i = 0; i < Lv<W>::N; ++i) { r.a[i] = x.word_a(from + static_cast<int64_t>(i) * 64); r.b[i] = x.word_b(from + static_cast<int64_t>(i) * 64); }
    r.norm();
    return r;
}
template <unsigned W, unsigned SW> Lv<W> lv_shl(const Lv<W>& x, const Lv<SW>& s) { uint64_t n; if (!lv_amount(s, n)) return Lv<W>::allx(); return lv_shift_plane(x, n, true); }
template <unsigned W, unsigned SW> Lv<W> lv_shr(const Lv<W>& x, const Lv<SW>& s) { uint64_t n; if (!lv_amount(s, n)) return Lv<W>::allx(); return lv_shift_plane(x, n, false); }
template <unsigned W, unsigned SW> Lv<W> lv_sar(const Lv<W>& x, const Lv<SW>& s) {
    uint64_t n; if (!lv_amount(s, n)) return Lv<W>::allx();
    const uint64_t fa = 0 - static_cast<uint64_t>(x.bit_a(W - 1)), fb = 0 - static_cast<uint64_t>(x.bit_b(W - 1));
    const int64_t from = static_cast<int64_t>(n < W ? n : W);
    Lv<W> r;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        const int64_t at = from + static_cast<int64_t>(i) * 64;
        const uint64_t above = ~Lv<W>::inside(at);
        r.a[i] = x.word_a(at) | (above & fa);
        r.b[i] = x.word_b(at) | (above & fb);
    }
    r.norm();
    return r;
}

// 1-bit results
inline Lv<1> lv_bit1(unsigned a, unsigned b) { Lv<1> r; r.a[0] = a; r.b[0] = b; return r; }
// A bit position contributes once if its (a,b) code occurs in the control
// set. In particular, complemented planes must exclude unused high bits.
template <unsigned W>
Lv<32> lv_countbits(const Lv<W>& data, std::initializer_list<Lv<1>> controls) {
    unsigned mask = 0;
    for (const auto& c : controls)
        mask |= 1u << (c.bit_a(0) + 2 * c.bit_b(0));
    unsigned count = 0;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        const uint64_t a = data.a[i], b = data.b[i];
        uint64_t match = 0;
        if (mask & 1u) match |= ~a & ~b;
        if (mask & 2u) match |=  a & ~b;
        if (mask & 4u) match |= ~a &  b;
        if (mask & 8u) match |=  a &  b;
        if (i + 1 == Lv<W>::N) match &= Lv<W>::TOP;
        count += std::popcount(match);
    }
    return Lv<32>(count);
}
// The ceiling of the logarithm to base 2, and 0 for 0 (20.8.1). An unknown argument has no logarithm.
template <unsigned W>
Lv<32> lv_clog2(const Lv<W>& data) {
    if (data.has_unknown()) return Lv<32>::allx();
    unsigned ones = 0, top = 0;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        ones += std::popcount(data.a[i]);
        if (data.a[i]) top = i * 64 + 63 - std::countl_zero(data.a[i]);
    }
    return Lv<32>(ones > 1 ? top + 1 : top);
}
inline Lv<1> lv_true() { return lv_bit1(1, 0); }
inline Lv<1> lv_false() { return lv_bit1(0, 0); }
inline Lv<1> lv_x1() { return lv_bit1(1, 1); }
template <unsigned W> Lv<1> lv_eq(const Lv<W>& x, const Lv<W>& y) {
    bool unk = false;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        const uint64_t kx = ~x.b[i], ky = ~y.b[i];
        if ((x.a[i] ^ y.a[i]) & kx & ky) return lv_false();
        if (x.b[i] | y.b[i]) unk = true;
    }
    return unk ? lv_x1() : lv_true();
}
template <unsigned W> Lv<1> lv_ne(const Lv<W>& x, const Lv<W>& y) { Lv<1> r = lv_eq(x, y); if (r.b[0]) return r; return lv_bit1(r.a[0] ^ 1u, 0); }
template <unsigned W> Lv<1> lv_ceq(const Lv<W>& x, const Lv<W>& y) { return x.same(y) ? lv_true() : lv_false(); }
template <unsigned W> Lv<1> lv_cne(const Lv<W>& x, const Lv<W>& y) { return x.same(y) ? lv_false() : lv_true(); }
// wildcard equality: X/Z bits of the right operand match anything
template <unsigned W> Lv<1> lv_weq(const Lv<W>& x, const Lv<W>& y) {
    bool unk = false;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        const uint64_t care = ~y.b[i];
        if ((x.a[i] ^ y.a[i]) & care & ~x.b[i]) return lv_false();
        if (x.b[i] & care) unk = true;
    }
    return unk ? lv_x1() : lv_true();
}
template <unsigned W> Lv<1> lv_wne(const Lv<W>& x, const Lv<W>& y) { Lv<1> r = lv_weq(x, y); if (r.b[0]) return r; return lv_bit1(r.a[0] ^ 1u, 0); }
template <unsigned W> Lv<1> lv_rel(const Lv<W>& x, const Lv<W>& y, bool sgn, int op /*0 lt 1 le 2 gt 3 ge*/) {
    if (x.has_unknown() || y.has_unknown()) return lv_x1();
    bool lt;
    if (sgn) { const bool nx = lv_neg_known(x), ny = lv_neg_known(y); lt = nx != ny ? nx : lv_ult_known(x, y); }
    else lt = lv_ult_known(x, y);
    const bool eq = x.same(y);
    bool r = op == 0 ? lt : op == 1 ? (lt || eq) : op == 2 ? (!lt && !eq) : !lt;
    return r ? lv_true() : lv_false();
}
template <unsigned W> Lv<1> lv_red_and(const Lv<W>& x) {
    uint64_t zero = 0;
    for (unsigned i = 0; i < Lv<W>::N; ++i) zero |= ~(x.a[i] | x.b[i]) & (i + 1 == Lv<W>::N ? Lv<W>::TOP : ~0ULL);
    if (zero) return lv_false();
    return x.has_unknown() ? lv_x1() : lv_true();
}
template <unsigned W> Lv<1> lv_red_or(const Lv<W>& x) {
    if (x.any_one()) return lv_true();
    return x.has_unknown() ? lv_x1() : lv_false();
}
template <unsigned W> Lv<1> lv_red_xor(const Lv<W>& x) {
    if (x.has_unknown()) return lv_x1();
    unsigned p = 0; for (unsigned i = 0; i < Lv<W>::N; ++i) p ^= static_cast<unsigned>(std::popcount(x.a[i]) & 1);
    return lv_bit1(p, 0);
}
template <unsigned W> Lv<1> lv_red_nand(const Lv<W>& x) { Lv<1> r = lv_red_and(x); return r.b[0] ? r : lv_bit1(r.a[0] ^ 1u, 0); }
template <unsigned W> Lv<1> lv_red_nor(const Lv<W>& x) { Lv<1> r = lv_red_or(x); return r.b[0] ? r : lv_bit1(r.a[0] ^ 1u, 0); }
template <unsigned W> Lv<1> lv_red_xnor(const Lv<W>& x) { Lv<1> r = lv_red_xor(x); return r.b[0] ? r : lv_bit1(r.a[0] ^ 1u, 0); }

// three-valued truth: 1 = true, 0 = false, 2 = unknown
template <unsigned W> int lv_tri(const Lv<W>& x) { if (x.any_one()) return 1; return x.has_unknown() ? 2 : 0; }
template <unsigned W> bool lv_truth(const Lv<W>& x) { return x.any_one(); }
template <unsigned W> Lv<1> lv_lnot(const Lv<W>& x) { const int t = lv_tri(x); return t == 2 ? lv_x1() : lv_bit1(t == 0 ? 1u : 0u, 0); }
template <unsigned A, unsigned B> Lv<1> lv_land(const Lv<A>& x, const Lv<B>& y) {
    const int p = lv_tri(x), q = lv_tri(y);
    if (p == 0 || q == 0) return lv_false();
    if (p == 1 && q == 1) return lv_true();
    return lv_x1();
}
template <unsigned A, unsigned B> Lv<1> lv_lor(const Lv<A>& x, const Lv<B>& y) {
    const int p = lv_tri(x), q = lv_tri(y);
    if (p == 1 || q == 1) return lv_true();
    if (p == 0 && q == 0) return lv_false();
    return lv_x1();
}
template <unsigned C, unsigned W> Lv<W> lv_cond(const Lv<C>& c, const Lv<W>& t, const Lv<W>& f) {
    const int s = lv_tri(c);
    if (s == 1) return t;
    if (s == 0) return f;
    Lv<W> r;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        // Identical arm bits survive an ambiguous condition, including Z.
        const uint64_t differ = (t.a[i] ^ f.a[i]) | (t.b[i] ^ f.b[i]);
        r.a[i] = t.a[i] | differ;
        r.b[i] = t.b[i] | differ;
    }
    r.norm();
    return r;
}
// Snapshot the controlling operand before any deferred function can write
// its source. X/Z still needs the RHS, which can resolve the result.
template <bool IsAnd, unsigned W, class Eval>
Lv<1> lv_logic_lazy(Lv<W> lhs, Eval rhs) {
    const int state = lv_tri(lhs);
    if constexpr (IsAnd) {
        if (state == 0) return lv_false();
        return lv_land(lhs, rhs());
    } else {
        if (state == 1) return lv_true();
        return lv_lor(lhs, rhs());
    }
}

template <unsigned W, class Eval>
Lv<1> lv_imply_lazy(Lv<W> lhs, Eval rhs) {
    const int state = lv_tri(lhs);
    if (state == 0) return lv_true();
    const int r = lv_tri(rhs());
    if (r == 1) return lv_true();
    if (state == 1 && r == 0) return lv_false();
    return lv_x1();
}

template <unsigned Wa, unsigned Wb>
Lv<1> lv_iff(const Lv<Wa>& lhs, const Lv<Wb>& rhs) {
    const int a = lv_tri(lhs), b = lv_tri(rhs);
    if (a == 2 || b == 2) return lv_x1();
    return (a == b) ? lv_true() : lv_false();
}

// A known condition selects one arm. For an ambiguous condition, capture
// both values exactly once before applying the bitwise conditional merge.
template <unsigned C, class Yes, class No>
auto lv_cond_lazy(Lv<C> cond, Yes yes, No no) {
    const int state = lv_tri(cond);
    if (state == 1) return yes();
    if (state == 0) return no();
    const auto a = yes();
    const auto b = no();
    return lv_cond(cond, a, b);
}

template <unsigned W> uint8_t lv_edge(const Lv<W>& x) { return x.bit_b(0) ? uint8_t{2} : static_cast<uint8_t>(x.bit_a(0)); }
inline bool lv_posedge(uint8_t p, uint8_t c) { return (p == 0 && c != 0) || (p == 2 && c == 1); }
inline bool lv_negedge(uint8_t p, uint8_t c) { return (p == 1 && c != 1) || (p == 2 && c == 0); }
// The last N samples of a value, the newest first, for $past and its relatives.
template <class T, size_t N> struct Samples {
    std::array<T, N> kept{};
    void start(const T& value) { kept.fill(value); }
    const T& operator[](size_t age) const { return kept[age]; }
    void push(const T& value) {
        for (size_t i = N - 1; i > 0; --i) kept[i] = kept[i - 1];
        kept[0] = value;
    }
};

template <unsigned W> Idx lv_idx(const Lv<W>& x, bool sgn) {
    Idx r;
    if (x.has_unknown()) { r.x = true; return r; }
    uint64_t v = x.a[0];
    const bool neg = sgn && x.bit_a(W - 1);
    // Bits above the host sign bit must be a sign extension, excluding
    // padding in the final limb. Out-of-domain indices read X and drop writes.
    for (unsigned i = 1; i < Lv<W>::N; ++i) {
        const uint64_t mask = i + 1 == Lv<W>::N ? Lv<W>::TOP : ~0ULL;
        if (x.a[i] != (neg ? mask : 0ULL)) return {0, true};
    }
    if constexpr (W < 64) {
        if (neg) v |= ~0ULL << W;
    } else if (static_cast<bool>(v >> 63) != neg) return {0, true};
    r.v = static_cast<int64_t>(v);
    return r;
}
inline int64_t lv_index(const Idx& i) { return i.x ? INT64_MIN / 2 : i.v; }
inline Idx lv_idx_const(int64_t v) { Idx r; r.v = v; return r; }
// The position `i` in a row, unknown when the row itself is not one of those that exist.
inline Idx lv_idx_in_row(const Idx& row, int64_t last, const Idx& i) { return row.x || row.v < 0 || row.v > last ? Idx{0, true} : i; }
template <unsigned W> Lv<1> lv_bitsel(const Lv<W>& x, const Idx& i) {
    if (i.x || i.v < 0 || i.v >= static_cast<int64_t>(W)) return lv_x1();
    return lv_bit1(x.bit_a(i.v), x.bit_b(i.v));
}
template <unsigned T, unsigned W> Lv<T> lv_rep(const Lv<W>& x, uint64_t n) { Lv<T> r; for (uint64_t k = 0; k < n; ++k) r = r.put(static_cast<int64_t>(k * W), x); return r; }

// case matching: kind 0 = case (exact 4-state), 1 = casez (Z is wildcard), 2 = casex (X and Z are wildcards)
template <unsigned W> bool lv_case_match(const Lv<W>& sel, const Lv<W>& item, int kind) {
    uint64_t differ = 0;
    for (unsigned i = 0; i < Lv<W>::N; ++i) {
        const uint64_t any = kind == 0 ? 0 : kind == 1 ? (sel.b[i] & ~sel.a[i]) | (item.b[i] & ~item.a[i]) : sel.b[i] | item.b[i];
        differ |= ((sel.a[i] ^ item.a[i]) | (sel.b[i] ^ item.b[i])) & ~any;
    }
    return differ == 0;
}
inline Idx lv_idx_add(Idx i, int64_t k) {
    if (i.x || (k > 0 && i.v > INT64_MAX - k) || (k < 0 && i.v < INT64_MIN - k)) return {0, true};
    return {i.v + k, false};
}
inline Idx lv_idx_sub_from(int64_t hi, const Idx& i) {
    if (i.x || (i.v < 0 && hi > INT64_MAX + i.v) || (i.v > 0 && hi < INT64_MIN + i.v)) return {0, true};
    return {hi - i.v, false};
}
inline Idx lv_idx_plus(Idx i, const Idx& j) { return j.x ? Idx{0, true} : lv_idx_add(i, j.v); }
// IEEE 1800 7.4.5: an invalid unpacked index returns the element type's default.
template <bool TwoState = false, unsigned EW> Lv<EW> lv_ard(const std::vector<Lv<EW>>& arr, const Idx& i, int64_t lo) {
    if (i.x || i.v < lo) return TwoState ? Lv<EW>::zero() : Lv<EW>::allx();
    const uint64_t k = static_cast<uint64_t>(i.v) - static_cast<uint64_t>(lo);
    if (k >= arr.size()) return TwoState ? Lv<EW>::zero() : Lv<EW>::allx();
    return arr[static_cast<size_t>(k)];
}
template <unsigned W, unsigned Wb> Lv<W> lv_pow(const Lv<W>& base, bool base_signed, const Lv<Wb>& exp, bool exp_signed) {
    if (base.has_unknown() || exp.has_unknown()) return Lv<W>::allx();
    const Lv<W> one(1ULL), minus = Lv<W>::ones();
    if (!exp.any_one()) return one;
    if (exp_signed && lv_neg_known(exp)) {
        if (!base.any_one()) return Lv<W>::allx();
        if (base.same(one)) return one;
        if (base_signed && base.same(minus)) return exp.bit_a(0) ? minus : one;
        return Lv<W>::zero();
    }
    if (!base.any_one()) return Lv<W>::zero();
    if (base.same(one)) return one;
    if (base_signed && base.same(minus)) return exp.bit_a(0) ? minus : one;
    unsigned top_bit = Wb;
    while (top_bit > 0u && !exp.bit_a(top_bit - 1u)) --top_bit;
    Lv<W> res = one, cur = base;
    for (unsigned i = 0u; i < top_bit; ++i) {
        if (exp.bit_a(i)) res = lv_mul(res, cur);
        if (i + 1u < top_bit) {
            cur = lv_mul(cur, cur);
            if (!cur.any_one()) return Lv<W>::zero();
            if (cur.same(one)) return res;
        }
    }
    return res;
}
template <unsigned W> Lv<W> lv_stream_rl(const Lv<W>& src, uint32_t slice_w) {
    if (slice_w == 0u || slice_w >= W) return src;
    Lv<W> out;
    for (uint32_t src_lo = 0u; src_lo < W;) {
        const uint32_t chunk = (slice_w < W - src_lo) ? slice_w : (W - src_lo);
        const uint32_t dst_lo = W - src_lo - chunk;
        for (uint32_t k = 0u; k < chunk; ++k) out.set_bit(dst_lo + k, src.bit_a(src_lo + k), src.bit_b(src_lo + k));
        src_lo += chunk;
    }
    return out;
}

inline void lv_resolve_wire_bit(unsigned a0, unsigned b0, unsigned a1, unsigned b1, unsigned& oa, unsigned& ob) {
    if (!a0 && b0) { oa = a1; ob = b1; return; }
    if (!a1 && b1) { oa = a0; ob = b0; return; }
    if (a0 == a1 && b0 == b1) { oa = a0; ob = b0; return; }
    oa = 1u; ob = 1u;
}

template <unsigned W> Lv<W> lv_resolve_wire(std::initializer_list<Lv<W>> ds) {
    Lv<W> acc = Lv<W>::allz();
    for (const Lv<W>& d : ds) {
        for (unsigned i = 0; i < W; ++i) {
            unsigned oa = 0, ob = 0;
            lv_resolve_wire_bit(acc.bit_a(i), acc.bit_b(i), d.bit_a(i), d.bit_b(i), oa, ob);
            acc.set_bit(i, oa, ob);
        }
    }
    acc.norm();
    return acc;
}

// One driver of a net, and the ranks of its strengths when it drives 0 and 1. Rank 0 doesn't drive.
template <unsigned W> struct LvDriver { Lv<W> v; uint8_t s0, s1; };

// The value of a net. KIND is 1 for wand and triand, 2 for wor and trior, otherwise 0.
template <unsigned W> Lv<W> lv_net(std::initializer_list<LvDriver<W>> drivers, int kind) {
    bool usual = kind == 0;
    for (const auto& d : drivers) usual = usual && d.s0 == 6 && d.s1 == 6;
    Lv<W> r = Lv<W>::allz();
    if (usual) {
        for (const auto& d : drivers)
            for (unsigned i = 0; i < Lv<W>::N; ++i) {
                const uint64_t rz = ~r.a[i] & r.b[i], vz = ~d.v.a[i] & d.v.b[i];
                const uint64_t differ = ((r.a[i] ^ d.v.a[i]) | (r.b[i] ^ d.v.b[i])) & ~rz & ~vz;
                const uint64_t a = (rz & d.v.a[i]) | (~rz & r.a[i]), b = (rz & d.v.b[i]) | (~rz & r.b[i]);
                r.a[i] = a | differ;
                r.b[i] = b | differ;
            }
        r.norm();
        return r;
    }
    for (unsigned i = 0; i < W; ++i) {
        // The strongest known 0 and 1, and what unknown drivers could add to each.
        unsigned k0 = 0, k1 = 0, u0 = 0, u1 = 0;
        for (const auto& d : drivers) {
            const unsigned a = d.v.bit_a(i), b = d.v.bit_b(i);
            if (!b) (a ? k1 : k0) = std::max<unsigned>(a ? k1 : k0, a ? d.s1 : d.s0);
            else if (a) { u0 = std::max<unsigned>(u0, d.s0); u1 = std::max<unsigned>(u1, d.s1); }
        }
        const unsigned c0 = std::max(k0, u0), c1 = std::max(k1, u1);
        if (!c0 && !c1) continue;
        const bool zero = kind == 1 ? k0 && k0 >= c1 : k0 > c1;
        const bool one = kind == 2 ? k1 && k1 >= c0 : k1 > c0;
        r.set_bit(i, zero ? 0u : 1u, zero || one ? 0u : 1u);
    }
    r.norm();
    return r;
}

template <unsigned W> Lv<W> lv_resolve_wor(std::initializer_list<Lv<W>> ds) {
    Lv<W> acc = Lv<W>::allz();
    for (const Lv<W>& d : ds) {
        for (unsigned i = 0; i < W; ++i) {
            const unsigned a0 = acc.bit_a(i), b0 = acc.bit_b(i);
            const unsigned a1 = d.bit_a(i), b1 = d.bit_b(i);
            unsigned oa = 0, ob = 0;
            if (!a0 && b0) { oa = a1; ob = b1; }
            else if (!a1 && b1) { oa = a0; ob = b0; }
            else if ((a0 && !b0) || (a1 && !b1)) { oa = 1u; ob = 0u; }
            else if (b0 || b1) { oa = 1u; ob = 1u; }
            else { oa = 0u; ob = 0u; }
            acc.set_bit(i, oa, ob);
        }
    }
    acc.norm();
    return acc;
}

template <unsigned W> Lv<W> lv_resolve_wand(std::initializer_list<Lv<W>> ds) {
    Lv<W> acc = Lv<W>::allz();
    for (const Lv<W>& d : ds) {
        for (unsigned i = 0; i < W; ++i) {
            const unsigned a0 = acc.bit_a(i), b0 = acc.bit_b(i);
            const unsigned a1 = d.bit_a(i), b1 = d.bit_b(i);
            unsigned oa = 0, ob = 0;
            if (!a0 && b0) { oa = a1; ob = b1; }
            else if (!a1 && b1) { oa = a0; ob = b0; }
            else if ((!a0 && !b0) || (!a1 && !b1)) { oa = 0u; ob = 0u; }
            else if (b0 || b1) { oa = 1u; ob = 1u; }
            else { oa = 1u; ob = 0u; }
            acc.set_bit(i, oa, ob);
        }
    }
    acc.norm();
    return acc;
}

template <unsigned W> Lv<W> lv_resolve_tri0(std::initializer_list<Lv<W>> ds) {
    Lv<W> acc = lv_resolve_wire<W>(ds);
    for (unsigned i = 0; i < W; ++i)
        if (!acc.bit_a(i) && acc.bit_b(i)) acc.set_bit(i, 0u, 0u);
    acc.norm();
    return acc;
}

template <unsigned W> Lv<W> lv_resolve_tri1(std::initializer_list<Lv<W>> ds) {
    Lv<W> acc = lv_resolve_wire<W>(ds);
    for (unsigned i = 0; i < W; ++i)
        if (!acc.bit_a(i) && acc.bit_b(i)) acc.set_bit(i, 1u, 0u);
    acc.norm();
    return acc;
}

inline Lv<1> lv_buf1(const Lv<1>& d) {
    return d.bit_b(0) ? Lv<1>::allx() : d;
}

inline Lv<1> lv_bufif_impl(const Lv<1>& data, const Lv<1>& en, bool inv, unsigned active_bit) {
    if (en.bit_b(0)) return Lv<1>::allx();
    if (en.bit_a(0) != active_bit) return Lv<1>::allz();
    return inv ? lv_not(data) : lv_buf1(data);
}
inline Lv<1> lv_bufif1(const Lv<1>& data, const Lv<1>& en) { return lv_bufif_impl(data, en, false, 1u); }
inline Lv<1> lv_bufif0(const Lv<1>& data, const Lv<1>& en) { return lv_bufif_impl(data, en, false, 0u); }
inline Lv<1> lv_notif1(const Lv<1>& data, const Lv<1>& en) { return lv_bufif_impl(data, en, true, 1u); }
inline Lv<1> lv_notif0(const Lv<1>& data, const Lv<1>& en) { return lv_bufif_impl(data, en, true, 0u); }

inline bool lv_udp_match_sym(const Lv<1>& bit, char sym) {
    const unsigned a = bit.bit_a(0), b = bit.bit_b(0);
    switch (sym) {
        case '0': return a == 0u && b == 0u;
        case '1': return a == 1u && b == 0u;
        case 'x': case 'X': return b != 0u;
        case 'b': case 'B': return b == 0u;
        case '?': return true;
        default: return false;
    }
}

// A packed member can alias both its parent and another formal. Keep the
// original lvalue live and splice both value and unknown planes on writes.
template<unsigned W> struct LvRef {
    void* ptr;
    Idx lo{};
    Lv<W> (*read)(void*, Idx) = nullptr;
    void (*write)(void*, Idx, const Lv<W>&) = nullptr;

    LvRef(Lv<W>& v) : ptr(&v) {}
    template<class Parent> LvRef(Parent& parent, Idx at) : ptr(&parent), lo(at) {
        read = [](void* raw, Idx offset) {
            auto& p = *static_cast<Parent*>(raw);
            if constexpr (requires { p.load(); }) return p.load().template slice_idx<W>(offset);
            else return p.template slice_idx<W>(offset);
        };
        write = [](void* raw, Idx offset, const Lv<W>& v) {
            auto& p = *static_cast<Parent*>(raw);
            if constexpr (requires { p.load(); }) p.store(p.load().put_idx(offset, v));
            else p = p.put_idx(offset, v);
        };
    }
    Lv<W> load() const { return read ? read(ptr, lo) : *static_cast<Lv<W>*>(ptr); }
    void store(const Lv<W>& v) {
        if (write) write(ptr, lo, v);
        else *static_cast<Lv<W>*>(ptr) = v;
    }
};

} // namespace vsim_rt

#endif // VELOSIM_LV_HPP
