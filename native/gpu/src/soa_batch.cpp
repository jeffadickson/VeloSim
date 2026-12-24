#include "velosim_gpu/soa_batch.hpp"

#include <algorithm>
#include <bit>
#include <stdexcept>

namespace velosim::gpu {

namespace {

inline Word4 mask_word(Word4 w, int width) {
    uint64_t m = width_mask64(width);
    return {w.a & m, w.b & m};
}

inline bool is_known(Word4 w, int width) {
    return (w.b & width_mask64(width)) == 0ULL;
}

inline bool is_truthy(Word4 w, int width) {
    uint64_t m = width_mask64(width);
    // Known 1 in any bit makes condition true; X/Z alone is false (Verilog if semantics).
    return ((w.a & ~w.b) & m) != 0ULL;
}

inline Word4 all_x(int width) {
    uint64_t m = width_mask64(width);
    return {m, m};
}

inline Word4 logical_not(Word4 x) {
    if ((x.a & ~x.b) != 0ULL) return {0ULL, 0ULL};
    return x.b ? Word4{1ULL, 1ULL} : Word4{1ULL, 0ULL};
}

// Storing into a two-state signal turns X and Z into 0.
inline Word4 store_word(Word4 w, const Signal& sig) {
    if (sig.two_state) w = {w.a & ~w.b, 0ULL};
    return mask_word(w, sig.width);
}

Word4 eval_expr_scalar(const Design& d, const Expr& e, const std::vector<Word4>& state) {
    const int w = e.width;
    if (e.kind == "ref") {
        return mask_word(state[e.signal_id], w);
    }
    if (e.kind == "const") {
        return mask_word({e.aval, e.bval}, w);
    }
    if (e.kind == "bitselect") {
        Word4 v = eval_expr_scalar(d, *e.value, state);
        Word4 ix = eval_expr_scalar(d, *e.index, state);
        if (!is_known(ix, e.index->width)) return {1ULL, 1ULL};
        if (ix.a >= static_cast<uint64_t>(e.value->width)) return {1ULL, 1ULL};
        uint64_t a = (v.a >> ix.a) & 1ULL;
        uint64_t b = (v.b >> ix.a) & 1ULL;
        return {a, b};
    }
    if (e.kind == "partselect") {
        Word4 v = eval_expr_scalar(d, *e.value, state);
        int r = e.right;
        uint64_t a = (r < 64) ? (v.a >> r) : 0ULL;
        uint64_t b = (r < 64) ? (v.b >> r) : 0ULL;
        // Bits above source width become X.
        for (int i = 0; i < w; ++i) {
            if (r + i >= e.value->width) {
                a |= (1ULL << i);
                b |= (1ULL << i);
            }
        }
        return mask_word({a, b}, w);
    }

    if (e.kind == "bitnot") {
        Word4 x = eval_expr_scalar(d, *e.args[0], state);
        // ~: unknown bits become X (a=1, b=1); known bits invert a.
        return mask_word({(~x.a) | x.b, x.b}, w);
    }
    if (e.kind == "not") {
        return logical_not(eval_expr_scalar(d, *e.args[0], state));
    }
    if (e.kind == "pos") {
        return mask_word(eval_expr_scalar(d, *e.args[0], state), w);
    }
    if (e.kind == "neg") {
        Word4 x = eval_expr_scalar(d, *e.args[0], state);
        if (!is_known(x, e.args[0]->width)) return all_x(w);
        return mask_word({static_cast<uint64_t>(-x.a), 0ULL}, w);
    }
    if (e.kind == "redand" || e.kind == "rednand" || e.kind == "redor" || e.kind == "rednor" ||
        e.kind == "redxor" || e.kind == "redxnor") {
        Word4 x = eval_expr_scalar(d, *e.args[0], state);
        uint64_t m = width_mask64(e.args[0]->width);
        uint64_t known0 = (~x.a & ~x.b) & m;
        uint64_t known1 = (x.a & ~x.b) & m;
        uint64_t unk = x.b & m;
        Word4 out;
        if (e.kind == "redand" || e.kind == "rednand") {
            out = known0 ? Word4{0ULL, 0ULL} : unk ? Word4{1ULL, 1ULL} : Word4{1ULL, 0ULL};
        } else if (e.kind == "redor" || e.kind == "rednor") {
            out = known1 ? Word4{1ULL, 0ULL} : unk ? Word4{1ULL, 1ULL} : Word4{0ULL, 0ULL};
        } else {
            out = unk ? Word4{1ULL, 1ULL} : Word4{static_cast<uint64_t>(std::popcount(known1) & 1), 0ULL};
        }
        return (e.kind == "rednand" || e.kind == "rednor" || e.kind == "redxnor") ? logical_not(out) : out;
    }

    if (e.kind == "bitand" || e.kind == "bitor" || e.kind == "bitxor" || e.kind == "bitxnor") {
        Word4 l = eval_expr_scalar(d, *e.args[0], state);
        Word4 r = eval_expr_scalar(d, *e.args[1], state);
        if (e.kind == "bitand") {
            uint64_t k0 = (~l.a & ~l.b) | (~r.a & ~r.b);
            uint64_t k1 = (l.a & ~l.b) & (r.a & ~r.b);
            uint64_t unk = ~(k0 | k1);
            return mask_word({k1 | unk, unk}, w);
        }
        if (e.kind == "bitor") {
            uint64_t k1 = (l.a & ~l.b) | (r.a & ~r.b);
            uint64_t k0 = (~l.a & ~l.b) & (~r.a & ~r.b);
            uint64_t unk = ~(k0 | k1);
            return mask_word({k1 | unk, unk}, w);
        }
        uint64_t unk = l.b | r.b;
        uint64_t res = (e.kind == "bitxor") ? (l.a ^ r.a) : ~(l.a ^ r.a);
        return mask_word({res | unk, unk}, w);
    }

    if (e.kind == "add" || e.kind == "sub") {
        Word4 l = eval_expr_scalar(d, *e.args[0], state);
        Word4 r = eval_expr_scalar(d, *e.args[1], state);
        if (!is_known(l, w) || !is_known(r, w)) return all_x(w);
        uint64_t res = (e.kind == "add") ? (l.a + r.a) : (l.a - r.a);
        return mask_word({res, 0ULL}, w);
    }

    if (e.kind == "shl" || e.kind == "shr") {
        Word4 l = eval_expr_scalar(d, *e.args[0], state);
        Word4 r = eval_expr_scalar(d, *e.args[1], state);
        if (!is_known(r, e.args[1]->width)) return all_x(w);
        if (r.a >= 64ULL) return {0ULL, 0ULL};
        uint64_t sh = r.a;
        if (e.kind == "shl") {
            return mask_word({l.a << sh, l.b << sh}, w);
        }
        return mask_word({l.a >> sh, l.b >> sh}, w);
    }

    if (e.kind == "eq" || e.kind == "neq" || e.kind == "lt" || e.kind == "le" || e.kind == "gt" || e.kind == "ge") {
        int cw = std::max(e.args[0]->width, e.args[1]->width);
        Word4 l = mask_word(eval_expr_scalar(d, *e.args[0], state), cw);
        Word4 r = mask_word(eval_expr_scalar(d, *e.args[1], state), cw);
        if (e.kind == "eq" || e.kind == "neq") {
            // Bits known on both sides that differ decide the result even when other bits are unknown.
            uint64_t unk = l.b | r.b;
            Word4 same = ((l.a ^ r.a) & ~unk) ? Word4{0ULL, 0ULL} : unk ? Word4{1ULL, 1ULL} : Word4{1ULL, 0ULL};
            return e.kind == "eq" ? same : logical_not(same);
        }
        if (!is_known(l, cw) || !is_known(r, cw)) return {1ULL, 1ULL};
        bool cmp = false;
        if (e.kind == "lt") cmp = (l.a < r.a);
        else if (e.kind == "le") cmp = (l.a <= r.a);
        else if (e.kind == "gt") cmp = (l.a > r.a);
        else cmp = (l.a >= r.a);
        return {cmp ? 1ULL : 0ULL, 0ULL};
    }

    if (e.kind == "and" || e.kind == "or") {
        Word4 l = eval_expr_scalar(d, *e.args[0], state);
        Word4 r = eval_expr_scalar(d, *e.args[1], state);
        uint64_t lm = width_mask64(e.args[0]->width);
        uint64_t rm = width_mask64(e.args[1]->width);
        bool l_t = ((l.a & ~l.b) & lm) != 0ULL;
        bool r_t = ((r.a & ~r.b) & rm) != 0ULL;
        bool l_f = !l_t && ((l.b & lm) == 0ULL);
        bool r_f = !r_t && ((r.b & rm) == 0ULL);
        if (e.kind == "and") {
            if (l_f || r_f) return {0ULL, 0ULL};
            if (l_t && r_t) return {1ULL, 0ULL};
            return {1ULL, 1ULL};
        }
        if (l_t || r_t) return {1ULL, 0ULL};
        if (l_f && r_f) return {0ULL, 0ULL};
        return {1ULL, 1ULL};
    }

    if (e.kind == "concat") {
        Word4 hi = eval_expr_scalar(d, *e.args[0], state);
        Word4 lo = eval_expr_scalar(d, *e.args[1], state);
        int lw = e.args[1]->width;
        uint64_t a = (lw < 64 ? (hi.a << lw) : 0ULL) | lo.a;
        uint64_t b = (lw < 64 ? (hi.b << lw) : 0ULL) | lo.b;
        return mask_word({a, b}, w);
    }

    if (e.kind == "cond") {
        Word4 c = eval_expr_scalar(d, *e.args[0], state);
        Word4 t = mask_word(eval_expr_scalar(d, *e.args[1], state), w);
        Word4 f = mask_word(eval_expr_scalar(d, *e.args[2], state), w);
        uint64_t cm = width_mask64(e.args[0]->width);
        bool c_t = ((c.a & ~c.b) & cm) != 0ULL;
        bool c_f = !c_t && ((c.b & cm) == 0ULL);
        if (c_t) return t;
        if (c_f) return f;
        // Unknown selector merges equal bits, produces X where branches differ.
        uint64_t diff = (t.a ^ f.a) | (t.b ^ f.b);
        return mask_word({t.a | diff, t.b | diff}, w);
    }

    throw std::runtime_error("Unsupported scalar expression kind: " + e.kind);
}

void exec_stmt_scalar(const Design& d,
                      const Stmt& s,
                      std::vector<Word4>& cur,
                      std::vector<Word4>& nba_next,
                      std::vector<bool>& nba_dirty) {
    if (s.kind == "block") {
        for (const auto& item : s.items) {
            exec_stmt_scalar(d, *item, cur, nba_next, nba_dirty);
        }
        return;
    }
    if (s.kind == "blocking") {
        Word4 v = store_word(eval_expr_scalar(d, *s.value, cur), d.signals[s.target_id]);
        cur[s.target_id] = v;
        return;
    }
    if (s.kind == "nba") {
        Word4 v = store_word(eval_expr_scalar(d, *s.value, cur), d.signals[s.target_id]);
        nba_next[s.target_id] = v;
        nba_dirty[s.target_id] = true;
        return;
    }
    if (s.kind == "if") {
        Word4 cond = eval_expr_scalar(d, *s.condition, cur);
        if (is_truthy(cond, s.condition->width)) {
            exec_stmt_scalar(d, *s.then_branch, cur, nba_next, nba_dirty);
        } else {
            exec_stmt_scalar(d, *s.else_branch, cur, nba_next, nba_dirty);
        }
        return;
    }
    throw std::runtime_error("Unsupported scalar statement kind: " + s.kind);
}

void eval_continuous_scalar(const Design& d, std::vector<Word4>& state) {
    for (const auto& ca : d.continuous) {
        Word4 v = store_word(eval_expr_scalar(d, *ca.value, state), d.signals[ca.target_id]);
        state[ca.target_id] = v;
    }
}

// u32x2 limb helper mirroring WGSL math for the CPU SoA batch engine.
struct U32x2 {
    uint32_t lo = 0;
    uint32_t hi = 0;
};

struct Word4Limbs {
    U32x2 a;
    U32x2 b;
};

inline Word4Limbs mask_limbs(Word4Limbs w, int width) {
    uint32_t m0 = limb_mask32(width, 0);
    uint32_t m1 = limb_mask32(width, 1);
    return {{w.a.lo & m0, w.a.hi & m1}, {w.b.lo & m0, w.b.hi & m1}};
}

inline Word4Limbs store_limbs(Word4Limbs w, const Signal& sig) {
    if (sig.two_state) w = {{w.a.lo & ~w.b.lo, w.a.hi & ~w.b.hi}, {0u, 0u}};
    return mask_limbs(w, sig.width);
}

inline U32x2 shl_u32x2(U32x2 v, uint32_t sh) {
    if (sh == 0u) return v;
    if (sh >= 64u) return {0u, 0u};
    if (sh >= 32u) return {0u, v.lo << (sh - 32u)};
    return {v.lo << sh, (v.hi << sh) | (v.lo >> (32u - sh))};
}

inline U32x2 shr_u32x2(U32x2 v, uint32_t sh) {
    if (sh == 0u) return v;
    if (sh >= 64u) return {0u, 0u};
    if (sh >= 32u) return {v.hi >> (sh - 32u), 0u};
    return {(v.lo >> sh) | (v.hi << (32u - sh)), v.hi >> sh};
}

inline U32x2 add_u32x2(U32x2 l, U32x2 r) {
    uint32_t lo = l.lo + r.lo;
    uint32_t carry = (lo < l.lo) ? 1u : 0u;
    uint32_t hi = l.hi + r.hi + carry;
    return {lo, hi};
}

inline U32x2 sub_u32x2(U32x2 l, U32x2 r) {
    uint32_t lo = l.lo - r.lo;
    uint32_t borrow = (l.lo < r.lo) ? 1u : 0u;
    uint32_t hi = l.hi - r.hi - borrow;
    return {lo, hi};
}

inline Word4Limbs pack_from_word4(Word4 w) {
    return {{static_cast<uint32_t>(w.a), static_cast<uint32_t>(w.a >> 32)},
            {static_cast<uint32_t>(w.b), static_cast<uint32_t>(w.b >> 32)}};
}

inline Word4 unpack_to_word4(Word4Limbs w) {
    return {(static_cast<uint64_t>(w.a.hi) << 32) | w.a.lo,
            (static_cast<uint64_t>(w.b.hi) << 32) | w.b.lo};
}

Word4Limbs eval_expr_limbs(const Design& d, const Expr& e, const std::vector<Word4Limbs>& cur) {
    // Use exact u32x2 arithmetic for shifts/add/sub/bitwise to mirror WGSL codegen.
    const int w = e.width;
    if (e.kind == "ref") return mask_limbs(cur[e.signal_id], w);
    if (e.kind == "const") return mask_limbs(pack_from_word4({e.aval, e.bval}), w);

    if (e.kind == "shl" || e.kind == "shr") {
        Word4Limbs l = eval_expr_limbs(d, *e.args[0], cur);
        Word4Limbs r = eval_expr_limbs(d, *e.args[1], cur);
        uint32_t rm0 = limb_mask32(e.args[1]->width, 0);
        uint32_t rm1 = limb_mask32(e.args[1]->width, 1);
        if (((r.b.lo & rm0) | (r.b.hi & rm1)) != 0u) {
            return mask_limbs({{0xFFFFFFFFu, 0xFFFFFFFFu}, {0xFFFFFFFFu, 0xFFFFFFFFu}}, w);
        }
        if (r.a.hi != 0u || r.a.lo >= 64u) return {{0u, 0u}, {0u, 0u}};
        if (e.kind == "shl") {
            return mask_limbs({shl_u32x2(l.a, r.a.lo), shl_u32x2(l.b, r.a.lo)}, w);
        }
        return mask_limbs({shr_u32x2(l.a, r.a.lo), shr_u32x2(l.b, r.a.lo)}, w);
    }

    if (e.kind == "add" || e.kind == "sub") {
        Word4Limbs l = eval_expr_limbs(d, *e.args[0], cur);
        Word4Limbs r = eval_expr_limbs(d, *e.args[1], cur);
        uint32_t m0 = limb_mask32(w, 0), m1 = limb_mask32(w, 1);
        if ((((l.b.lo | r.b.lo) & m0) | ((l.b.hi | r.b.hi) & m1)) != 0u) {
            return mask_limbs({{0xFFFFFFFFu, 0xFFFFFFFFu}, {0xFFFFFFFFu, 0xFFFFFFFFu}}, w);
        }
        U32x2 res = (e.kind == "add") ? add_u32x2(l.a, r.a) : sub_u32x2(l.a, r.a);
        return mask_limbs({res, {0u, 0u}}, w);
    }

    if (e.kind == "bitand" || e.kind == "bitor" || e.kind == "bitxor" || e.kind == "bitxnor") {
        Word4Limbs l = eval_expr_limbs(d, *e.args[0], cur);
        Word4Limbs r = eval_expr_limbs(d, *e.args[1], cur);
        auto op32 = [&](uint32_t la, uint32_t lb, uint32_t ra, uint32_t rb, uint32_t& oa, uint32_t& ob) {
            if (e.kind == "bitand") {
                uint32_t k0 = (~la & ~lb) | (~ra & ~rb);
                uint32_t k1 = (la & ~lb) & (ra & ~rb);
                uint32_t unk = ~(k0 | k1);
                oa = k1 | unk; ob = unk;
            } else if (e.kind == "bitor") {
                uint32_t k1 = (la & ~lb) | (ra & ~rb);
                uint32_t k0 = (~la & ~lb) & (~ra & ~rb);
                uint32_t unk = ~(k0 | k1);
                oa = k1 | unk; ob = unk;
            } else {
                uint32_t unk = lb | rb;
                uint32_t res = (e.kind == "bitxor") ? (la ^ ra) : ~(la ^ ra);
                oa = res | unk; ob = unk;
            }
        };
        Word4Limbs out;
        op32(l.a.lo, l.b.lo, r.a.lo, r.b.lo, out.a.lo, out.b.lo);
        op32(l.a.hi, l.b.hi, r.a.hi, r.b.hi, out.a.hi, out.b.hi);
        return mask_limbs(out, w);
    }

    // Fallback for remaining ops delegates via unpacked Word4 (exact same semantics).
    std::vector<Word4> tmp(cur.size());
    for (std::size_t i = 0; i < cur.size(); ++i) tmp[i] = unpack_to_word4(cur[i]);
    return pack_from_word4(eval_expr_scalar(d, e, tmp));
}

void exec_stmt_limbs(const Design& d,
                     const Stmt& s,
                     std::vector<Word4Limbs>& cur,
                     std::vector<Word4Limbs>& nba_next,
                     std::vector<bool>& nba_dirty) {
    if (s.kind == "block") {
        for (const auto& item : s.items) {
            exec_stmt_limbs(d, *item, cur, nba_next, nba_dirty);
        }
        return;
    }
    if (s.kind == "blocking") {
        Word4Limbs v = store_limbs(eval_expr_limbs(d, *s.value, cur), d.signals[s.target_id]);
        cur[s.target_id] = v;
        return;
    }
    if (s.kind == "nba") {
        Word4Limbs v = store_limbs(eval_expr_limbs(d, *s.value, cur), d.signals[s.target_id]);
        nba_next[s.target_id] = v;
        nba_dirty[s.target_id] = true;
        return;
    }
    if (s.kind == "if") {
        Word4Limbs c = eval_expr_limbs(d, *s.condition, cur);
        uint32_t m0 = limb_mask32(s.condition->width, 0);
        uint32_t m1 = limb_mask32(s.condition->width, 1);
        bool truthy = (((c.a.lo & ~c.b.lo) & m0) | ((c.a.hi & ~c.b.hi) & m1)) != 0u;
        if (truthy) {
            exec_stmt_limbs(d, *s.then_branch, cur, nba_next, nba_dirty);
        } else {
            exec_stmt_limbs(d, *s.else_branch, cur, nba_next, nba_dirty);
        }
        return;
    }
    throw std::runtime_error("Unsupported SoA statement kind: " + s.kind);
}

} // namespace

void soa_write_word(const SoaLayout& layout, std::vector<uint32_t>& buf,
                    std::size_t sig_id, uint32_t tid, Word4 w) {
    buf[layout.offset_aval_lo(sig_id, tid)] = static_cast<uint32_t>(w.a);
    buf[layout.offset_aval_hi(sig_id, tid)] = static_cast<uint32_t>(w.a >> 32);
    if (!layout.two_state) {
        buf[layout.offset_bval_lo(sig_id, tid)] = static_cast<uint32_t>(w.b);
        buf[layout.offset_bval_hi(sig_id, tid)] = static_cast<uint32_t>(w.b >> 32);
    }
}

Word4 soa_read_word(const SoaLayout& layout, const std::vector<uint32_t>& buf,
                    std::size_t sig_id, uint32_t tid) {
    uint64_t alo = buf[layout.offset_aval_lo(sig_id, tid)];
    uint64_t ahi = buf[layout.offset_aval_hi(sig_id, tid)];
    uint64_t blo = 0, bhi = 0;
    if (!layout.two_state) {
        blo = buf[layout.offset_bval_lo(sig_id, tid)];
        bhi = buf[layout.offset_bval_hi(sig_id, tid)];
    }
    return {(ahi << 32) | alo, (bhi << 32) | blo};
}

std::vector<Word4> initial_state(const Design& d) {
    std::vector<Word4> state(d.signals.size());
    for (const auto& sig : d.signals) {
        if (!sig.two_state) state[sig.id] = all_x(sig.width);
    }
    if (d.initialization) {
        std::vector<Word4> nba_next(d.signals.size());
        std::vector<bool> nba_dirty(d.signals.size(), false);
        exec_stmt_scalar(d, *d.initialization, state, nba_next, nba_dirty);
    }
    return state;
}

void eval_scalar_cycles(const Design& d,
                        std::vector<Word4>& state,
                        uint32_t num_cycles,
                        bool drive_inputs_with_ca90_150,
                        uint64_t prng_seed) {
    if (state.size() != d.signals.size()) {
        throw std::runtime_error("Scalar state size mismatch.");
    }
    std::vector<Word4> nba_next(d.signals.size());
    std::vector<bool> nba_dirty(d.signals.size(), false);
    uint64_t prng = (prng_seed == 0ULL) ? 1ULL : prng_seed;

    eval_continuous_scalar(d, state);
    for (uint32_t cyc = 0; cyc < num_cycles; ++cyc) {
        if (drive_inputs_with_ca90_150) {
            for (const auto& sig : d.signals) {
                if (sig.direction == "input" && (!d.has_clock || sig.id != d.clock_id)) {
                    prng = ca90_150_step64(prng);
                    state[sig.id] = mask_word({prng, 0ULL}, sig.width);
                }
            }
        }
        eval_continuous_scalar(d, state);
        if (d.body) {
            std::fill(nba_dirty.begin(), nba_dirty.end(), false);
            exec_stmt_scalar(d, *d.body, state, nba_next, nba_dirty);
            for (std::size_t i = 0; i < d.signals.size(); ++i) {
                if (nba_dirty[i]) state[i] = nba_next[i];
            }
        }
        eval_continuous_scalar(d, state);
    }
}

void eval_soa_batch_cpu(const Design& d,
                        const SoaLayout& layout,
                        std::vector<uint32_t>& soa_buf,
                        const BatchConfig& cfg) {
    if (soa_buf.size() != layout.total_u32_elements()) {
        throw std::runtime_error("SoA buffer size mismatch.");
    }
    const std::size_t nsig = d.signals.size();
    std::vector<Word4Limbs> cur(nsig);
    std::vector<Word4Limbs> nba_next(nsig);
    std::vector<bool> nba_dirty(nsig, false);

    for (uint32_t tid = 0; tid < layout.num_instances; ++tid) {
        for (std::size_t s = 0; s < nsig; ++s) {
            cur[s].a.lo = soa_buf[layout.offset_aval_lo(s, tid)];
            cur[s].a.hi = soa_buf[layout.offset_aval_hi(s, tid)];
            if (!layout.two_state) {
                cur[s].b.lo = soa_buf[layout.offset_bval_lo(s, tid)];
                cur[s].b.hi = soa_buf[layout.offset_bval_hi(s, tid)];
            } else {
                cur[s].b = {0u, 0u};
            }
        }

        uint64_t seed64 = instance_seed64(tid, cfg.base_seed);
        uint32_t prng_lo = static_cast<uint32_t>(seed64);
        uint32_t prng_hi = static_cast<uint32_t>(seed64 >> 32);

        auto eval_cont = [&]() {
            for (const auto& ca : d.continuous) {
                Word4Limbs v = store_limbs(eval_expr_limbs(d, *ca.value, cur), d.signals[ca.target_id]);
                cur[ca.target_id] = v;
            }
        };

        eval_cont();
        for (uint32_t cyc = 0; cyc < cfg.num_cycles; ++cyc) {
            if (cfg.drive_inputs_with_ca90_150) {
                for (const auto& sig : d.signals) {
                    if (sig.direction == "input" && (!d.has_clock || sig.id != d.clock_id)) {
                        uint32_t nlo = 0, nhi = 0;
                        ca90_150_step_u32x2(prng_lo, prng_hi, nlo, nhi);
                        prng_lo = nlo;
                        prng_hi = nhi;
                        cur[sig.id] = mask_limbs({{prng_lo, prng_hi}, {0u, 0u}}, sig.width);
                    }
                }
            }
            eval_cont();
            if (d.body) {
                std::fill(nba_dirty.begin(), nba_dirty.end(), false);
                exec_stmt_limbs(d, *d.body, cur, nba_next, nba_dirty);
                for (std::size_t s = 0; s < nsig; ++s) {
                    if (nba_dirty[s]) cur[s] = nba_next[s];
                }
            }
            eval_cont();
        }

        for (std::size_t s = 0; s < nsig; ++s) {
            soa_buf[layout.offset_aval_lo(s, tid)] = cur[s].a.lo;
            soa_buf[layout.offset_aval_hi(s, tid)] = cur[s].a.hi;
            if (!layout.two_state) {
                soa_buf[layout.offset_bval_lo(s, tid)] = cur[s].b.lo;
                soa_buf[layout.offset_bval_hi(s, tid)] = cur[s].b.hi;
            }
        }
    }
}

} // namespace velosim::gpu
