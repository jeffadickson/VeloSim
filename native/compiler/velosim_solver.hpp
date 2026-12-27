#pragma once
// Also by name: velosim_build precompiles a copy of this file.
#ifndef VELOSIM_SOLVER_HPP
#define VELOSIM_SOLVER_HPP
// General constraint solver for object randomization. Expressions become gates over bits, and a
// conflict-driven search finds values that satisfy them. Generated code includes this header only
// for draws that no specialized plan covers.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "velosim_log.hpp"

namespace vsim_solve {

// A literal is twice the variable number, plus one when negated. Variable 0 is always true.
using Lit = int;
inline constexpr Lit kTrue = 0, kFalse = 1;

class Sat {
public:
    Sat() {
        fresh();
        assign_[0] = 1;
    }

    Lit fresh() {
        const int v = static_cast<int>(assign_.size());
        assign_.push_back(-1);
        level_.push_back(0);
        reason_.push_back(-1);
        phase_.push_back(0);
        activity_.push_back(0.0);
        seen_.push_back(0);
        model_.push_back(0);
        watch_.emplace_back();
        watch_.emplace_back();
        return 2 * v;
    }

    int value(Lit l) const { return assign_[l >> 1] < 0 ? -1 : assign_[l >> 1] ^ (l & 1); }
    bool model(Lit l) const { return (model_[l >> 1] ^ (l & 1)) != 0; }
    void prefer(Lit l, bool on) { phase_[l >> 1] = static_cast<int8_t>(on != ((l & 1) != 0)); }
    void first(std::vector<Lit> order) { order_ = std::move(order); }
    bool gave_up() const { return gave_up_; }

    void add(std::vector<Lit> c) {
        cancel(0);
        std::sort(c.begin(), c.end());
        size_t n = 0;
        for (size_t i = 0; i < c.size(); ++i) {
            if (value(c[i]) == 1 || (i + 1 < c.size() && c[i + 1] == (c[i] ^ 1))) return;
            if (value(c[i]) == 0 || (n && c[n - 1] == c[i])) continue;
            c[n++] = c[i];
        }
        c.resize(n);
        if (c.empty()) ok_ = false;
        else if (n == 1) {
            enqueue(c[0], -1);
            if (propagate() >= 0) ok_ = false;
        } else attach(std::move(c));
    }

    // Finds a model that also satisfies the assumptions.
    bool solve(const std::vector<Lit>& assume) {
        // Each assumption has its own level. Those shared with the previous call are still propagated.
        int same = 0;
        while (same < levels() && same < static_cast<int>(std::min(assume.size(), last_.size())) && last_[same] == assume[same]) ++same;
        cancel(same);
        last_ = assume;
        if (!ok_) return false;
        size_t conflicts = 0, limit = 128;
        for (;;) {
            const int bad = propagate();
            if (bad >= 0) {
                if (levels() == 0) { ok_ = false; return false; }
                ++conflicts;
                if (++total_ > kBudget) { gave_up_ = true; cancel(0); return false; }
                learn(bad);
                bump_ *= 1.05;
                if (bump_ > 1e100) {
                    for (auto& a : activity_) a *= 1e-100;
                    bump_ *= 1e-100;
                }
                continue;
            }
            if (conflicts >= limit) {
                conflicts = 0;
                limit += limit / 2;
                cancel(0);
                continue;
            }
            Lit next = -1;
            while (levels() < static_cast<int>(assume.size())) {
                const Lit a = assume[levels()];
                if (value(a) == 1) { start_.push_back(trail_.size()); continue; }
                if (value(a) == 0) return false;
                next = a;
                break;
            }
            if (next < 0) next = choose();
            if (next < 0) {
                for (size_t v = 0; v < assign_.size(); ++v) model_[v] = assign_[v];
                cancel(static_cast<int>(assume.size()));
                return true;
            }
            start_.push_back(trail_.size());
            enqueue(next, -1);
        }
    }

private:
    static constexpr size_t kBudget = 400000;
    std::vector<int8_t> assign_, phase_, seen_, model_;
    std::vector<int> level_, reason_;
    std::vector<double> activity_;
    std::vector<std::vector<int>> watch_;
    std::vector<std::vector<Lit>> clauses_;
    std::vector<Lit> trail_, order_, last_;
    std::vector<size_t> start_;
    size_t head_ = 0, total_ = 0;
    double bump_ = 1.0;
    bool ok_ = true, gave_up_ = false;

    int levels() const { return static_cast<int>(start_.size()); }

    void enqueue(Lit l, int why) {
        assign_[l >> 1] = static_cast<int8_t>(!(l & 1));
        level_[l >> 1] = levels();
        reason_[l >> 1] = why;
        trail_.push_back(l);
    }

    void cancel(int to) {
        if (levels() <= to) return;
        while (trail_.size() > start_[to]) {
            assign_[trail_.back() >> 1] = -1;
            trail_.pop_back();
        }
        start_.resize(to);
        head_ = trail_.size();
    }

    int attach(std::vector<Lit> c) {
        const int id = static_cast<int>(clauses_.size());
        watch_[c[0]].push_back(id);
        watch_[c[1]].push_back(id);
        clauses_.push_back(std::move(c));
        return id;
    }

    int propagate() {
        while (head_ < trail_.size()) {
            const Lit off = trail_[head_++] ^ 1;
            auto& list = watch_[off];
            size_t keep = 0;
            for (size_t i = 0; i < list.size(); ++i) {
                const int id = list[i];
                auto& c = clauses_[id];
                if (c[0] == off) std::swap(c[0], c[1]);
                if (value(c[0]) == 1) { list[keep++] = id; continue; }
                bool moved = false;
                for (size_t k = 2; k < c.size(); ++k)
                    if (value(c[k]) != 0) {
                        std::swap(c[1], c[k]);
                        watch_[c[1]].push_back(id);
                        moved = true;
                        break;
                    }
                if (moved) continue;
                list[keep++] = id;
                if (value(c[0]) == 0) {
                    while (++i < list.size()) list[keep++] = list[i];
                    list.resize(keep);
                    return id;
                }
                enqueue(c[0], id);
            }
            list.resize(keep);
        }
        return -1;
    }

    // Learns the first unique implication point of a conflict and jumps back.
    void learn(int bad) {
        std::vector<Lit> out{0};
        int open = 0, back = 0;
        size_t at = trail_.size();
        Lit pivot = -1;
        for (;;) {
            for (Lit l : clauses_[bad]) {
                const int v = l >> 1;
                if (l == pivot || seen_[v] || level_[v] == 0) continue;
                seen_[v] = 1;
                activity_[v] += bump_;
                if (level_[v] == levels()) ++open;
                else {
                    out.push_back(l);
                    back = std::max(back, level_[v]);
                }
            }
            while (!seen_[trail_[--at] >> 1]) {}
            pivot = trail_[at];
            seen_[pivot >> 1] = 0;
            if (--open == 0) break;
            bad = reason_[pivot >> 1];
        }
        out[0] = pivot ^ 1;
        for (Lit l : out) seen_[l >> 1] = 0;
        cancel(back);
        if (out.size() == 1) { enqueue(out[0], -1); return; }
        for (size_t i = 2; i < out.size(); ++i)
            if (level_[out[i] >> 1] > level_[out[1] >> 1]) std::swap(out[1], out[i]);
        const Lit unit = out[0];
        enqueue(unit, attach(std::move(out)));
    }

    // Start with the requested bits, so that the random targets decide the result. A search that
    // proves hard switches to the variables of recent conflicts.
    Lit choose() {
        if (total_ < 2000)
            for (Lit l : order_)
                if (value(l) < 0) return (l & ~1) | !phase_[l >> 1];
        int best = -1;
        for (size_t v = 1; v < assign_.size(); ++v)
            if (assign_[v] < 0 && (best < 0 || activity_[v] > activity_[best])) best = static_cast<int>(v);
        return best < 0 ? -1 : 2 * best + !phase_[best];
    }
};

__extension__ using Int = __int128;
using Set = std::vector<std::pair<Int, Int>>; // Sorted, disjoint, inclusive.

// A size as a floating point number, for x >= 0. A direct conversion calls __floattidf, which
// Clang's Windows link line doesn't have.
inline double real(Int x) {
    const double low = static_cast<double>(static_cast<uint64_t>(x));
    const uint64_t high = static_cast<uint64_t>(x >> 64);
    return high ? static_cast<double>(high) * 18446744073709551616.0 + low : low;
}

inline Set normal(Set s) {
    std::sort(s.begin(), s.end());
    Set out;
    for (auto [lo, hi] : s) {
        if (lo > hi) continue;
        if (!out.empty() && lo <= out.back().second + 1) out.back().second = std::max(out.back().second, hi);
        else out.emplace_back(lo, hi);
    }
    return out;
}
inline Set meet(const Set& a, const Set& b) {
    Set out;
    for (auto [l, h] : a) for (auto [x, y] : b) if (std::max(l, x) <= std::min(h, y)) out.emplace_back(std::max(l, x), std::min(h, y));
    return normal(std::move(out));
}

struct Val {
    std::vector<Lit> b;  // Least significant bit first.
    int var = -1;        // The variable whose value this is, if nothing but an extension was applied.
};

// Thrown when a constraint follows a null handle. The draw fails and changes nothing.
struct NullHandle { const char* file; int line; };

struct Weighted { Val lo, hi; uint64_t weight; bool each; };

class Solver {
public:
    Solver(std::mt19937_64& rng, bool sizing) : rng_(rng), sizing_(sizing) {}

    // ---- Variables ----
    template <class T> void field(T& slot, unsigned w, bool sgn, bool enabled,
                                  std::vector<uint64_t> labels = {}, std::vector<bool>* used = nullptr) {
        if (!enabled || at_.contains(&slot)) return;
        Var v;
        v.sgn = sgn;
        v.used = used;
        v.write = [&slot](uint64_t x) { slot = static_cast<T>(x); };
        make(&slot, std::move(v), w);
        if (labels.empty()) return;
        // An active enumerated variable takes one of its names (18.3).
        const Val x = value(static_cast<int>(vars_.size()) - 1);
        Lit any = kFalse;
        for (uint64_t label : labels) any = either(any, eq(x, constant(label, w)));
        hard(kTrue, any);
        vars_.back().touched = false;
        if (vars_.back().domain.empty()) vars_.back().touched = true;
    }
    // The names of an enumerated member at a place inside a wide value.
    struct Labels { unsigned lo, w; std::vector<uint64_t> names; };
    // A value of more than 64 bits. It is filled with random bits, unless a constraint reads it. Then each word is a variable.
    template <class T, class F> void wide(T& slot, unsigned w, F fill, std::vector<Labels> labels = {}) {
        if (wide_at_.contains(&slot)) return;
        Wide v;
        v.w = w;
        v.fill = std::move(fill);
        v.labels = std::move(labels);
        v.store = [&slot](size_t k, uint64_t x) { slot.w[k] = x; };
        wide_at_.emplace(&slot, wides_.size());
        wides_.push_back(std::move(v));
    }

    // Sizes are chosen first, then the elements (18.5.8.1).
    template <class C> void array(C& a, unsigned w, bool sgn, bool enabled, const std::vector<uint64_t>& labels = {}) {
        if (!enabled) return;
        constexpr bool resizes = requires { a.resize(1); };
        if (!sizing_ || !resizes) {
            for (size_t i = 0; i < a.size(); ++i)
                if constexpr (requires { a[i].w[0]; })
                    wide(a[i], w, [this, &e = a[i]] { for (auto& word : e.w) word = rng_(); e.norm(); });
                else field(a[i], w, sgn, true, labels);
            return;
        }
        length(a, true);
    }
    // The size of an array. An array of objects only has this one; its objects take part by themselves.
    template <class C> void length(C& a, bool enabled) {
        if constexpr (requires { a.resize(1); }) {
            if (!enabled || !sizing_ || at_.contains(&a)) return;
            Var v;
            v.sgn = true;
            v.size = true;
            v.write = [this, &a](uint64_t n) {
                auto old = std::make_shared<C>(a);
                undo_.push_back([&a, old] { a = std::move(*old); });
                a.resize(static_cast<size_t>(n));
            };
            make(&a, std::move(v), 32);
            hard(kTrue, less(constant(0, 32), value(static_cast<int>(vars_.size()) - 1), true, true));
            if (moderate_ == kTrue) moderate_ = sat_.fresh();
            hard(moderate_, less(value(static_cast<int>(vars_.size()) - 1), constant(kMostElements, 32), true, true));
            vars_.back().touched = false;
        }
    }
    bool sizing() const { return sizing_; }
    static constexpr uint32_t kMostElements = 1u << 20;
    bool too_long() const { return too_long_; } // Only an array with more elements than that would do
    bool has_arrays() const { return std::any_of(vars_.begin(), vars_.end(), [](const Var& v) { return v.size; }); }
    // Each object takes part once, even when several handles or a cycle reach it.
    bool visit(const void* object) { return visited_.insert(object).second; }
    bool visited(const void* object) const { return visited_.contains(object); }
    bool enter(const void* object) { return entered_.insert(object).second; }

    template <class H> static const H& instance(const H& handle, const char* file, int line) {
        if (!handle) throw NullHandle{file, line};
        return handle;
    }
    // An enumerated member of a structure takes one of its names.
    void labels(const Val& x, const std::vector<uint64_t>& names) {
        Lit any = kFalse;
        for (uint64_t name : names) any = either(any, eq(x, constant(name, static_cast<unsigned>(x.b.size()))));
        hard(kTrue, any);
    }

    template <class T> Val read(const T& slot, unsigned w) {
        if constexpr (requires { slot.w[0]; }) {
            const auto it = wide_at_.find(&slot);
            return it == wide_at_.end() ? constant(slot, w) : wide_value(wides_[it->second]);
        } else {
            if (auto it = at_.find(&slot); it != at_.end()) return value(it->second);
            return constant(static_cast<uint64_t>(slot), w);
        }
    }
    // An element outside the array reads as zero (7.4.5).
    template <class C> Val element(const C& a, int64_t i, unsigned w) {
        return i >= 0 && i < static_cast<int64_t>(a.size()) ? read(a[static_cast<size_t>(i)], w) : constant(0, w);
    }
    template <class C> Val element(const C& a, const Val& index, int64_t first, unsigned w) {
        Val r = constant(0, w);
        for (size_t i = 0; i < a.size(); ++i)
            r = pick(eq(index, constant(static_cast<uint64_t>(first + static_cast<int64_t>(i)), 32)), read(a[i], w), r);
        return r;
    }
    template <class C> Lit member(const Val& x, const C& a, unsigned w, bool sgn) {
        Lit any = kFalse;
        for (const auto& e : a) any = either(any, eq(x, extend(read(e, w), static_cast<unsigned>(x.b.size()), sgn)));
        return any;
    }
    template <class C> Val size(const C& a) {
        if (auto it = at_.find(&a); it != at_.end()) return value(it->second);
        return constant(a.size(), 32);
    }

    // ---- Values ----
    static Val constant(uint64_t x, unsigned w) {
        Val v;
        for (unsigned i = 0; i < w; ++i) v.b.push_back(i < 64 && ((x >> i) & 1) ? kTrue : kFalse);
        return v;
    }
    template <class T> requires requires(const T& x) { x.w[0]; } static Val constant(const T& x, unsigned w) {
        Val v;
        for (unsigned i = 0; i < w; ++i) v.b.push_back(i / 64 < std::size(x.w) && ((x.w[i / 64] >> (i % 64)) & 1) ? kTrue : kFalse);
        return v;
    }
    static Val ones(unsigned w) { return invert(constant(0, w)); }
    static Val bit(Lit l, unsigned w) {
        Val v = constant(0, w);
        v.b[0] = l;
        return v;
    }
    static Val extend(Val v, unsigned w, bool sgn) {
        const Lit top = sgn && !v.b.empty() ? v.b.back() : kFalse;
        if (w < v.b.size()) v.var = -1;
        v.b.resize(w, top);
        return v;
    }
    static Val slice(const Val& v, int64_t lo, unsigned w) {
        Val r;
        for (unsigned i = 0; i < w; ++i) {
            const int64_t k = lo + i;
            r.b.push_back(k >= 0 && k < static_cast<int64_t>(v.b.size()) ? v.b[static_cast<size_t>(k)] : kFalse);
        }
        return r;
    }
    static Val concat(Val high, const Val& low) {
        high.var = -1;
        high.b.insert(high.b.begin(), low.b.begin(), low.b.end());
        return high;
    }
    static Val invert(Val v) { v.var = -1; for (auto& l : v.b) l ^= 1; return v; }
    Val bit_and(const Val& a, const Val& b) { return zip(a, b, [&](Lit x, Lit y) { return both(x, y); }); }
    Val bit_or(const Val& a, const Val& b) { return zip(a, b, [&](Lit x, Lit y) { return either(x, y); }); }
    Val bit_xor(const Val& a, const Val& b) { return zip(a, b, [&](Lit x, Lit y) { return differ(x, y); }); }
    Val add(const Val& a, const Val& b, Lit carry = kFalse) {
        Val r;
        for (size_t i = 0; i < a.b.size(); ++i) {
            const Lit x = a.b[i], y = b.b[i], half = differ(x, y);
            r.b.push_back(differ(half, carry));
            carry = either(both(x, y), both(half, carry));
        }
        return r;
    }
    Val sub(const Val& a, const Val& b) { return add(a, invert(b), kTrue); }
    Val negate(const Val& a) { return sub(constant(0, static_cast<unsigned>(a.b.size())), a); }
    Val mul(const Val& a, const Val& b) {
        const auto w = static_cast<unsigned>(a.b.size());
        if (!is_const(a) && is_const(b)) return mul(b, a);
        Val sum = constant(0, w);
        for (unsigned i = 0; i < w; ++i) {
            if (a.b[i] == kFalse) continue;
            Val row = constant(0, w);
            for (unsigned k = i; k < w; ++k) row.b[k] = both(a.b[i], b.b[k - i]);
            sum = add(sum, row);
        }
        return sum;
    }
    // Division by zero gives zero, as in the rest of a two-state model.
    Val divide(const Val& a, const Val& b, bool sgn, bool remainder) {
        const auto w = static_cast<unsigned>(a.b.size());
        if (sgn) {
            const Lit na = a.b.back(), nb = b.b.back();
            Val r = divide(pick(na, negate(a), a), pick(nb, negate(b), b), false, remainder);
            return pick(remainder ? na : differ(na, nb), negate(r), r);
        }
        Val q, r;
        for (unsigned i = 0; i < w; ++i) { q.b.push_back(sat_.fresh()); r.b.push_back(sat_.fresh()); }
        const Lit zero = truth(b) ^ 1;
        const Val product = mul(extend(q, 2 * w, false), extend(b, 2 * w, false));
        const Val whole = add(product, extend(r, 2 * w, false));
        require(zero, equal_bits(whole, extend(a, 2 * w, false)));
        require(zero, less(r, b, false, false));
        for (unsigned i = 0; i < w; ++i) {
            require(zero ^ 1, q.b[i] ^ 1);
            require(zero ^ 1, r.b[i] ^ 1);
        }
        return remainder ? r : q;
    }
    Val shift(Val a, const Val& by, bool left, bool arithmetic) {
        const auto w = static_cast<int>(a.b.size());
        const Lit fill = arithmetic ? a.b.back() : kFalse;
        a.var = -1;
        for (size_t s = 0; s < by.b.size(); ++s) {
            Val moved = a;
            for (int i = 0; i < w; ++i) {
                const int64_t from = s >= 31 ? -1 : left ? i - (int64_t{1} << s) : i + (int64_t{1} << s);
                moved.b[i] = from >= 0 && from < w ? a.b[from] : fill;
            }
            a = pick(by.b[s], moved, a);
        }
        return a;
    }
    // A negative exponent leaves only 1 and -1 different from zero (11.4.3).
    Val power(const Val& a, const Val& by, bool sgn, bool signed_exponent) {
        const auto w = static_cast<unsigned>(a.b.size());
        const Val one = constant(1, w), zero = constant(0, w), all = ones(w);
        Val r = one, square = a;
        for (size_t i = 0; i < by.b.size(); ++i) {
            if (by.b[i] != kFalse) r = pick(by.b[i], mul(r, square), r);
            if (i + 1 < by.b.size() && std::any_of(by.b.begin() + static_cast<std::ptrdiff_t>(i) + 1, by.b.end(), [](Lit l) { return l != kFalse; }))
                square = mul(square, square);
        }
        if (!signed_exponent || by.b.back() == kFalse) return r;
        Val inverse = pick(equal_bits(a, one), one, zero);
        if (sgn) inverse = pick(equal_bits(a, all), pick(by.b[0], all, one), inverse);
        return pick(by.b.back(), inverse, r);
    }
    Val pick(Lit c, const Val& a, const Val& b) {
        if (c == kTrue) return a;
        if (c == kFalse) return b;
        return zip(a, b, [&](Lit x, Lit y) { return either(both(c, x), both(c ^ 1, y)); });
    }
    Val count_ones(const Val& a, unsigned w) {
        Val sum = constant(0, w);
        for (Lit l : a.b) sum = add(sum, constant(0, w), l);
        return sum;
    }

    // ---- Conditions ----
    Lit truth(const Val& v) {
        if (v.var >= 0) return eq(v, constant(0, static_cast<unsigned>(v.b.size()))) ^ 1;
        Lit any = kFalse;
        for (Lit l : v.b) any = either(any, l);
        return any;
    }
    Lit parity(const Val& v) { Lit r = kFalse; for (Lit l : v.b) r = differ(r, l); return r; }
    Lit eq(const Val& a, const Val& b) {
        const Lit l = equal_bits(a, b);
        if (a.b.size() > kNumber) return l;
        if (is_const(b)) note(l, a, number(b, signed_var(a)), number(b, signed_var(a)));
        else if (is_const(a)) note(l, b, number(a, signed_var(b)), number(a, signed_var(b)));
        return l;
    }
    Lit less(const Val& a, const Val& b, bool sgn, bool or_equal) {
        // From the least significant bit up: the highest differing bit decides.
        Lit r = or_equal ? kTrue : kFalse;
        for (size_t i = 0; i < a.b.size(); ++i) {
            Lit x = a.b[i], y = b.b[i];
            if (sgn && i + 1 == a.b.size()) std::swap(x, y);
            r = either(both(x ^ 1, y), both(differ(x, y) ^ 1, r));
        }
        if (a.b.size() > kNumber) return r;
        const Int edge = or_equal ? 0 : 1;
        if (a.var >= 0 && is_const(b) && comparable(a, sgn)) note(r, a, kLow, number(b, sgn) - edge);
        else if (b.var >= 0 && is_const(a) && comparable(b, sgn)) note(r, b, number(a, sgn) + edge, kHigh);
        return r;
    }
    Lit both(Lit a, Lit b) {
        if (a == kFalse || b == kFalse || a == (b ^ 1)) return kFalse;
        if (a == kTrue || a == b) return b;
        if (b == kTrue) return a;
        if (a > b) std::swap(a, b);
        auto& g = gates_[(static_cast<uint64_t>(a) << 32) | static_cast<uint32_t>(b)];
        if (g) return g;
        const Lit out = sat_.fresh();
        g = out;
        join(out, a);
        join(out, b);
        sat_.add({out ^ 1, a});
        sat_.add({out ^ 1, b});
        sat_.add({out, a ^ 1, b ^ 1});
        // Facts about one variable combine, so its random value can be chosen from the exact set.
        int va, vb;
        Set sa, sb;
        if (fact(a, va, sa) && fact(b, vb, sb) && va == vb) facts_[out] = {va, meet(sa, sb)};
        return out;
    }
    Lit either(Lit a, Lit b) { return both(a ^ 1, b ^ 1) ^ 1; }
    Lit differ(Lit a, Lit b) {
        if (a <= kFalse) return b ^ a ^ 1;
        if (b <= kFalse) return a ^ b ^ 1;
        if (a == b) return kFalse;
        if (a == (b ^ 1)) return kTrue;
        return both(both(a, b) ^ 1, both(a ^ 1, b ^ 1) ^ 1);
    }

    // ---- Constraints ----
    void hard(Lit guard, Lit l) {
        int v;
        Set s;
        if (guard == kTrue && fact(l, v, s)) vars_[v].domain = meet(vars_[v].domain, s);
        require(guard ^ 1, l);
    }
    void soft(Lit guard, Lit l) { soft_.push_back(either(guard ^ 1, l)); }
    // Drops the earlier soft constraints that read the variable (18.5.14.2).
    void drop_soft(const Val&) { soft_.clear(); }
    void dist(Lit guard, const Val& x, std::vector<Weighted> items, bool sgn) {
        Lit any = kFalse;
        Dist d;
        for (auto& i : items) {
            if (!i.weight) continue;
            const Lit in = both(less(i.lo, x, sgn, true), less(x, i.hi, sgn, true));
            any = either(any, in);
            const Int span = x.b.size() <= kNumber && is_const(i.lo) && is_const(i.hi) ? number(i.hi, sgn) - number(i.lo, sgn) + 1 : 1;
            d.weights.push_back(static_cast<double>(i.weight) * (i.each && span > 0 ? real(span) : 1.0));
            d.in.push_back(either(guard ^ 1, in));
        }
        hard(guard, any);
        if (!d.in.empty()) dists_.push_back(std::move(d));
    }
    void unique(Lit guard, const std::vector<Val>& v) {
        for (size_t i = 0; i < v.size(); ++i)
            for (size_t k = i + 1; k < v.size(); ++k) hard(guard, eq(v[i], v[k]) ^ 1);
    }
    void before(const std::vector<Val>& first, const std::vector<Val>& then) {
        for (const auto& a : first) for (const auto& b : then)
            if (a.var >= 0 && b.var >= 0) order_.emplace_back(a.var, b.var);
    }
    template <class C> std::vector<Val> elements(const C& a, unsigned w) {
        std::vector<Val> out;
        for (const auto& e : a) out.push_back(read(e, w));
        return out;
    }

    bool solve() {
        std::vector<Lit> fixed;
        if (moderate_ != kTrue) fixed.push_back(moderate_);
        if (!sat_.solve(fixed)) {
            if (moderate_ != kTrue && !sat_.gave_up()) {
                fixed.clear();
                too_long_ = sat_.solve(fixed);
            }
            return false;
        }
        const auto keep = [&](Lit l) {
            if (l == kTrue) return true;
            if (l == kFalse) return false;
            fixed.push_back(l);
            if (sat_.solve(fixed)) {
                int v;
                Set s;
                if (fact(l, v, s)) vars_[v].domain = meet(vars_[v].domain, s);
                return true;
            }
            fixed.pop_back();
            return false;
        };
        // A randc variable is solved before the others and avoids the values of its current cycle.
        for (auto& v : vars_) if (v.used) {
            Lit fresh = kTrue;
            for (size_t i = 0; i < v.used->size(); ++i)
                if ((*v.used)[i]) fresh = both(fresh, equal_bits(Val{v.b, -1}, constant(i, static_cast<unsigned>(v.b.size()))) ^ 1);
            if (!keep(fresh)) v.used->clear();
            v.touched = true;
            sample(v, fixed);
        }
        // The last soft constraint has the highest priority (18.5.14.1).
        for (size_t i = soft_.size(); i-- > 0;) keep(soft_[i]);
        for (size_t i = 0; i < vars_.size(); ++i) if (vars_[i].size && vars_[i].touched)
            for (unsigned limit : {16u, 256u, 4096u})
                if (keep(less(Val{vars_[i].b, static_cast<int>(i)}, constant(limit, 32), true, true))) break;
        for (auto& d : dists_) {
            while (!d.in.empty()) {
                std::discrete_distribution<size_t> pick_one(d.weights.begin(), d.weights.end());
                const size_t i = pick_one(rng_);
                if (keep(d.in[i])) break;
                d.in.erase(d.in.begin() + static_cast<std::ptrdiff_t>(i));
                d.weights.erase(d.weights.begin() + static_cast<std::ptrdiff_t>(i));
            }
        }
        std::vector<int> rank(vars_.size(), 0);
        for (size_t round = 0; round <= vars_.size(); ++round) {
            bool moved = false;
            for (auto [a, b] : order_) if (rank[b] <= rank[a]) { rank[b] = rank[a] + 1; moved = true; }
            if (!moved) break;
            if (round == vars_.size()) return false; // A cycle in solve...before has no order.
        }
        // Variables that no constraint connects are drawn apart. The others are drawn together, in the order that
        // solve...before asks for.
        std::map<std::pair<int, int>, std::vector<int>> parts;
        for (size_t i = 0; i < vars_.size(); ++i) {
            auto& v = vars_[i];
            if (v.used) continue;
            for (size_t k = 1; k < v.b.size(); ++k) join(v.b[k], v.b[0]);
        }
        for (size_t i = 0; i < vars_.size(); ++i) if (!vars_[i].used) {
            if (vars_[i].touched && !vars_[i].b.empty()) parts[{rank[i], root(vars_[i].b[0])}].push_back(static_cast<int>(i));
            else sample(vars_[i], fixed);
        }
        for (auto& [unused, part] : parts) if (!sample_together(part, fixed)) {
            std::shuffle(part.begin(), part.end(), rng_);
            for (int i : part) sample(vars_[i], fixed);
        }
        return !sat_.gave_up();
    }
    bool gave_up() const { return sat_.gave_up(); }

    // Applies the chosen sizes. Each entry of undo restores one array.
    void publish_sizes(std::vector<std::function<void()>>& undo) {
        for (auto& v : vars_) if (v.size && v.touched) v.write(v.result);
        undo = std::move(undo_);
    }

    void publish() {
        for (auto& v : vars_) {
            v.write(v.result);
            if (v.used) {
                if (v.used->size() <= v.result) v.used->resize(v.result + 1);
                (*v.used)[v.result] = true;
            }
        }
        for (auto& v : wides_) if (v.parts.empty()) v.fill();
    }

private:
    struct Var {
        std::vector<Lit> b;
        std::function<void(uint64_t)> write;
        std::vector<bool>* used = nullptr;
        Set domain;
        uint64_t result = 0;
        bool sgn = false, touched = false, size = false;
    };
    struct Wide {
        unsigned w = 0;
        std::function<void()> fill;
        std::function<void(size_t, uint64_t)> store;
        std::vector<Labels> labels;
        std::vector<int> parts;
    };
    struct Dist { std::vector<double> weights; std::vector<Lit> in; };
    static constexpr size_t kNumber = 100; // More bits are not kept as a number, so nothing is noted about them.
    static constexpr Int kLow = -(Int{1} << 100), kHigh = Int{1} << 100;

    std::mt19937_64& rng_;
    bool sizing_;
    Lit moderate_ = kTrue; // Limits the arrays to kMostElements
    bool too_long_ = false;
    Sat sat_;
    std::deque<Var> vars_;
    std::unordered_map<const void*, int> at_;
    std::unordered_set<const void*> visited_, entered_;
    std::unordered_map<uint64_t, Lit> gates_;
    std::unordered_map<Lit, std::pair<int, Set>> facts_;
    std::vector<Lit> soft_;
    std::vector<Dist> dists_;
    std::vector<std::pair<int, int>> order_;
    std::vector<std::function<void()>> undo_;
    std::deque<Wide> wides_;
    std::unordered_map<const void*, size_t> wide_at_;
    std::vector<int> group_; // Literals that depend on each other lead to the same root.

    int root(Lit l) {
        int v = l >> 1;
        while (group_.size() <= static_cast<size_t>(v)) group_.push_back(static_cast<int>(group_.size()));
        while (group_[v] != v) v = group_[v] = group_[group_[v]];
        return v;
    }
    void join(Lit a, Lit b) { if (a > kFalse && b > kFalse) group_[root(a)] = root(b); }
    void make(const void* at, Var v, unsigned w) {
        for (unsigned i = 0; i < w; ++i) v.b.push_back(sat_.fresh());
        const Int span = Int{1} << w;
        v.domain = v.sgn ? Set{{-(span >> 1), (span >> 1) - 1}} : Set{{0, span - 1}};
        if (at) at_.emplace(at, static_cast<int>(vars_.size()));
        vars_.push_back(std::move(v));
    }
    Val value(int id) {
        vars_[id].touched = true;
        return {vars_[id].b, id};
    }
    Val wide_value(Wide& v) {
        const bool first = v.parts.empty();
        if (first) for (size_t k = 0; k * 64 < v.w; ++k) {
            Var word;
            word.write = [&v, k](uint64_t x) { v.store(k, x); };
            v.parts.push_back(static_cast<int>(vars_.size()));
            make(nullptr, std::move(word), std::min(64u, v.w - static_cast<unsigned>(k) * 64));
        }
        Val all = value(v.parts[0]);
        for (size_t k = 1; k < v.parts.size(); ++k) all = concat(value(v.parts[k]), all);
        if (first) for (const auto& l : v.labels) labels(slice(all, l.lo, l.w), l.names);
        return all;
    }
    template <class F> static Val zip(const Val& a, const Val& b, F f) {
        Val r;
        for (size_t i = 0; i < a.b.size(); ++i) r.b.push_back(f(a.b[i], b.b[i]));
        return r;
    }
    static bool is_const(const Val& v) { return std::all_of(v.b.begin(), v.b.end(), [](Lit l) { return l <= kFalse; }); }
    static Int number(const Val& v, bool sgn) {
        Int x = 0;
        for (size_t i = 0; i < v.b.size() && i < kNumber; ++i) if (v.b[i] == kTrue) x |= Int{1} << i;
        if (sgn && !v.b.empty() && v.b.size() <= kNumber && v.b.back() == kTrue) x -= Int{1} << v.b.size();
        return x;
    }
    bool signed_var(const Val& v) const { return v.var >= 0 && vars_[v.var].sgn; }
    // Whether the comparison orders the variable's values the way its own type does.
    bool comparable(const Val& v, bool sgn) const {
        return vars_[v.var].sgn ? sgn : !sgn || v.b.size() > vars_[v.var].b.size();
    }
    void note(Lit l, const Val& v, Int lo, Int hi) {
        if (v.var < 0 || l <= kFalse) return;
        const auto& d = vars_[v.var];
        // An unsigned extension of a negative number is another value.
        if (d.sgn && v.b.size() > d.b.size() && v.b.back() != d.b.back()) return;
        const Int span = Int{1} << d.b.size();
        facts_[l] = {v.var, meet({{lo, hi}}, d.sgn ? Set{{-(span >> 1), (span >> 1) - 1}} : Set{{0, span - 1}})};
    }
    bool fact(Lit l, int& v, Set& s) const {
        if (auto it = facts_.find(l); it != facts_.end()) { v = it->second.first; s = it->second.second; return true; }
        auto it = facts_.find(l ^ 1);
        if (it == facts_.end()) return false;
        v = it->second.first;
        const Int span = Int{1} << vars_[v].b.size();
        Int next = vars_[v].sgn ? -(span >> 1) : 0;
        const Int end = vars_[v].sgn ? (span >> 1) - 1 : span - 1;
        s.clear();
        for (auto [lo, hi] : it->second.second) { if (next < lo) s.emplace_back(next, lo - 1); next = hi + 1; }
        if (next <= end) s.emplace_back(next, end);
        return true;
    }
    Lit equal_bits(const Val& a, const Val& b) {
        Lit all = kTrue;
        for (size_t i = 0; i < a.b.size(); ++i) all = both(all, differ(a.b[i], b.b[i]) ^ 1);
        return all;
    }
    // Either the escape holds or the literal does.
    void require(Lit escape, Lit l) {
        join(escape, l);
        sat_.add({escape, l});
    }

    static Int count(const Var& v) {
        Int total = 0;
        for (auto [lo, hi] : v.domain) total += hi - lo + 1;
        return total;
    }
    uint64_t any_value(const Var& v) {
        const Int total = count(v);
        if (total <= 0) return rng_();
        Int at = total > static_cast<Int>(UINT64_MAX) ? static_cast<Int>(rng_())
            : static_cast<Int>(std::uniform_int_distribution<uint64_t>(0, static_cast<uint64_t>(total - 1))(rng_));
        for (auto [lo, hi] : v.domain) {
            if (at <= hi - lo) return static_cast<uint64_t>(lo + at);
            at -= hi - lo + 1;
        }
        return 0;
    }

    // Every solution has the same probability (18.3): values are drawn independently until they fit together.
    // If they rarely do, all solutions of a small problem are listed. Returns false if there are too many.
    bool sample_together(const std::vector<int>& part, std::vector<Lit>& fixed) {
        constexpr double kSmall = 4096;
        constexpr size_t kFew = 6;
        double total = 1;
        size_t bits = 0;
        for (int i : part) {
            total *= real(std::max<Int>(count(vars_[i]), 1));
            bits += vars_[i].b.size();
        }
        const size_t base = fixed.size();
        const auto fix = [&](const std::vector<uint64_t>& values) {
            fixed.resize(base);
            for (size_t k = 0; k < part.size(); ++k)
                for (size_t i = 0; i < vars_[part[k]].b.size(); ++i)
                    fixed.push_back(vars_[part[k]].b[i] ^ (((values[k] >> i) & 1) ? 0 : 1));
        };
        const auto take = [&](const std::vector<uint64_t>& values) {
            for (size_t k = 0; k < part.size(); ++k) {
                const auto w = vars_[part[k]].b.size();
                vars_[part[k]].result = values[k] & (w >= 64 ? ~uint64_t{0} : (uint64_t{1} << w) - 1);
            }
            return true;
        };
        std::vector<uint64_t> values(part.size());
        for (int tries = total <= kSmall ? 64 : 4; tries-- > 0;) {
            for (size_t k = 0; k < part.size(); ++k) values[k] = any_value(vars_[part[k]]);
            fix(values);
            if (sat_.solve(fixed)) return take(values);
        }
        fixed.resize(base);
        const size_t most = total <= kSmall ? static_cast<size_t>(kSmall) : kFew;
        const Lit listing = sat_.fresh();
        std::vector<std::vector<uint64_t>> found;
        fixed.push_back(listing);
        while (sat_.solve(fixed)) {
            if (found.size() == most) { found.clear(); break; }
            std::vector<Lit> other{listing ^ 1};
            other.reserve(bits + 1);
            for (size_t k = 0; k < part.size(); ++k) {
                values[k] = 0;
                for (size_t i = 0; i < vars_[part[k]].b.size(); ++i) {
                    const Lit l = vars_[part[k]].b[i];
                    const bool on = sat_.model(l);
                    if (on) values[k] |= uint64_t{1} << i;
                    other.push_back(l ^ (on ? 1 : 0));
                }
            }
            found.push_back(values);
            sat_.add(std::move(other));
        }
        fixed.resize(base);
        sat_.add({listing ^ 1});
        if (found.empty()) return false;
        const auto& chosen = found[std::uniform_int_distribution<size_t>(0, found.size() - 1)(rng_)];
        fix(chosen);
        return take(chosen);
    }

    // Gives one variable a random value that the other constraints still allow.
    void sample(Var& v, std::vector<Lit>& fixed) {
        const auto w = v.b.size();
        const auto draw = [&] { return any_value(v); };
        const uint64_t mask = w >= 64 ? ~uint64_t{0} : (uint64_t{1} << w) - 1;
        if (!v.touched) { v.result = draw() & mask; return; }
        const size_t base = fixed.size();
        std::vector<Lit> high_first(v.b.rbegin(), v.b.rend());
        for (auto& other : vars_) if (&other != &v) high_first.insert(high_first.end(), other.b.rbegin(), other.b.rend());
        for (int tries = 0; tries < 4; ++tries) {
            const uint64_t want = draw();
            fixed.resize(base);
            for (size_t i = 0; i < w; ++i) {
                const bool on = (want >> i) & 1;
                sat_.prefer(v.b[i], on);
                fixed.push_back(v.b[i] ^ (on ? 0 : 1));
            }
            sat_.first(high_first);
            if (sat_.solve(fixed)) { v.result = want & mask; return; }
        }
        fixed.resize(base);
        if (!sat_.solve(fixed)) return;
        v.result = 0;
        for (size_t i = 0; i < w; ++i) {
            const bool on = sat_.model(v.b[i]);
            if (on) v.result |= uint64_t{1} << i;
            fixed.push_back(v.b[i] ^ (on ? 0 : 1));
        }
    }
};

// The object at an index of an array of handles, or null.
template <class C> typename C::value_type element(const C& a, int64_t i) {
    return i >= 0 && i < static_cast<int64_t>(a.size()) ? a[static_cast<size_t>(i)] : typename C::value_type{};
}

// Runs one draw. Nothing changes unless every constraint can hold.
template <class Fields, class Rules> int draw(std::mt19937_64& rng, Fields fields, Rules rules) {
    std::vector<std::function<void()>> undo;
    const auto fail = [&](const Solver& s) {
        for (size_t i = undo.size(); i-- > 0;) undo[i]();
        if (s.gave_up()) vsim_log::message(vsim_log::Level::warning, "%Warning: randomize() stopped: the constraints are too hard to solve\n");
        if (s.too_long()) vsim_log::warning("%%Warning: randomize() failed: the constraints need an array of more than %u elements\n", Solver::kMostElements);
        return 0;
    };
    const auto pass = [&](bool sizing) {
        Solver s(rng, sizing);
        fields(s);
        if (sizing && !s.has_arrays()) return 1;
        try {
            rules(s);
        } catch (const NullHandle& at) {
            vsim_log::warning("%%Warning: %s:%d: randomize() failed: a constraint uses a null handle\n", at.file, at.line);
            return fail(s);
        }
        if (!s.solve()) return fail(s);
        if (sizing) s.publish_sizes(undo);
        else s.publish();
        return 1;
    };
    return pass(true) && pass(false);
}
}

#endif // VELOSIM_SOLVER_HPP
