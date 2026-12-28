#include "to_wgsl.hpp"

#include <algorithm>
#include <cstring>
#include <functional>
#include <set>
#include <sstream>

namespace velosim::gpu::ir {

namespace {

std::string num(uint64_t v) { return std::to_string(v) + "u"; }

const char* const kPrelude = R"(// Written by VeloSim: a model that was translated from LLVM IR.
struct Params { n: u32, first: u32, count: u32, seed: u32 }
@group(0) @binding(0) var<uniform> P: Params;
@group(0) @binding(1) var<storage, read_write> mem: array<u32>;
@group(0) @binding(2) var<storage, read> con: array<u32>;
var<private> tid: u32;
var<private> stop: u32;
var<private> sp: u32;

fn halt(code: u32, detail: u32) {
  if (stop == 0u) { stop = code; mem[0u * P.n + tid] = code; mem[1u * P.n + tid] = detail; }
}
fn mb_32(a: u32) -> u32 { return mem[place(a)]; }
fn cb_32(a: u32) -> u32 { return con[(a & 0x7FFFFFFFu) >> 2u]; }
fn ub_32(a: u32) -> u32 { if ((a >> 31u) != 0u) { return cb_32(a); } return mb_32(a); }
fn s_32(a: u32, v: u32) { mem[place(a)] = v; }
fn s_8(a: u32, v: u32) {
  let i = place(a); let s = (a & 3u) * 8u;
  mem[i] = (mem[i] & ~(255u << s)) | ((v & 255u) << s);
}
fn s_16(a: u32, v: u32) {
  let i = place(a); let s = (a & 2u) * 8u;
  mem[i] = (mem[i] & ~(65535u << s)) | ((v & 65535u) << s);
}
fn s_16x(a: u32, v: u32) { s_8(a, v); s_8(a + 1u, v >> 8u); }
fn s_32x(a: u32, v: u32) {
  if ((a & 3u) == 0u) { s_32(a, v); return; }
  s_8(a, v); s_8(a + 1u, v >> 8u); s_8(a + 2u, v >> 16u); s_8(a + 3u, v >> 24u);
}
fn fill(to: u32, byte: u32, n: u32) {
  let word = (byte & 255u) * 0x01010101u;
  var i = 0u;
  if ((to & 3u) == 0u) { loop { if (i + 4u > n) { break; } s_32(to + i, word); i += 4u; } }
  loop { if (i >= n) { break; } s_8(to + i, word); i += 1u; }
}
fn copy(to: u32, from_: u32, n: u32) {
  if (to == from_ || n == 0u) { return; }
  let words = ((to | from_) & 3u) == 0u;
  if (to > from_ && to < from_ + n) { // The end first
    var i = n;
    if (words) { loop { if ((i & 3u) == 0u) { break; } i -= 1u; s_8(to + i, ub_8(from_ + i)); }
      loop { if (i == 0u) { break; } i -= 4u; s_32(to + i, ub_32(from_ + i)); } }
    loop { if (i == 0u) { break; } i -= 1u; s_8(to + i, ub_8(from_ + i)); }
    return;
  }
  var i = 0u;
  if (words) { loop { if (i + 4u > n) { break; } s_32(to + i, ub_32(from_ + i)); i += 4u; } }
  loop { if (i >= n) { break; } s_8(to + i, ub_8(from_ + i)); i += 1u; }
}
fn differ(a: u32, b: u32, n: u32) -> u32 {
  var i = 0u;
  loop {
    if (i >= n) { break; }
    let x = ub_8(a + i); let y = ub_8(b + i);
    if (x != y) { return select(1u, 0xFFFFFFFFu, x < y); }
    i += 1u;
  }
  return 0u;
}
fn length(a: u32) -> u32 { var i = 0u; loop { if (ub_8(a + i) == 0u) { break; } i += 1u; } return i; }
fn allocate(n: u32) -> u32 {
  let units = max(1u, (n + 15u) >> 4u); var c = units - 1u; var bytes = units * 16u;
  if (units > 16u) { let k = 32u - countLeadingZeros(units - 1u); c = k + 11u; bytes = 16u << k; }
  if (c >= 28u) { halt(4u, 0u); return 0u; }
  let list = 16u + 4u * c; let old = mb_32(list);
  if (old != 0u) { s_32(list, mb_32(old)); return old; }
  let at = mb_32(8u); let end = at + bytes + 16u;
  if (end > mb_32(12u)) { halt(4u, 0u); return 0u; }
  s_32(at, c); s_32(8u, end);
  return at + 16u;
}
fn release(at: u32) {
  if (at == 0u) { return; }
  let list = 16u + 4u * mb_32(at - 16u);
  s_32(at, mb_32(list)); s_32(list, at);
}
fn sx(v: u32, bits: u32) -> u32 { let k = 32u - bits; return bitcast<u32>(bitcast<i32>(v << k) >> k); }
fn u2(v: bool) -> u32 { return select(0u, 1u, v); }

alias L = vec2<u32>;
fn l_add(a: L, b: L) -> L { let lo = a.x + b.x; return L(lo, a.y + b.y + u2(lo < a.x)); }
fn l_sub(a: L, b: L) -> L { return L(a.x - b.x, a.y - b.y - u2(a.x < b.x)); }
fn mul_wide(a: u32, b: u32) -> L {
  let a0 = a & 0xFFFFu; let a1 = a >> 16u; let b0 = b & 0xFFFFu; let b1 = b >> 16u;
  let p00 = a0 * b0; let p01 = a0 * b1; let p10 = a1 * b0;
  let mid = (p00 >> 16u) + (p01 & 0xFFFFu) + (p10 & 0xFFFFu);
  return L((p00 & 0xFFFFu) | (mid << 16u), a1 * b1 + (p01 >> 16u) + (p10 >> 16u) + (mid >> 16u));
}
fn l_mul(a: L, b: L) -> L { var r = mul_wide(a.x, b.x); r.y += a.x * b.y + a.y * b.x; return r; }
fn l_shl(a: L, n: u32) -> L {
  let s = n & 31u;
  if (n >= 64u) { return L(0u, 0u); }
  if (n >= 32u) { return L(0u, a.x << s); }
  if (s == 0u) { return a; }
  return L(a.x << s, (a.y << s) | (a.x >> (32u - s)));
}
fn l_shr(a: L, n: u32) -> L {
  let s = n & 31u;
  if (n >= 64u) { return L(0u, 0u); }
  if (n >= 32u) { return L(a.y >> s, 0u); }
  if (s == 0u) { return a; }
  return L((a.x >> s) | (a.y << (32u - s)), a.y >> s);
}
fn l_sar(a: L, n: u32) -> L {
  let s = n & 31u; let fill_ = bitcast<u32>(bitcast<i32>(a.y) >> 31u);
  if (n >= 64u) { return L(fill_, fill_); }
  if (n >= 32u) { return L(bitcast<u32>(bitcast<i32>(a.y) >> s), fill_); }
  if (s == 0u) { return a; }
  return L((a.x >> s) | (a.y << (32u - s)), bitcast<u32>(bitcast<i32>(a.y) >> s));
}
fn l_eq(a: L, b: L) -> bool { return a.x == b.x && a.y == b.y; }
fn l_ult(a: L, b: L) -> bool { return a.y < b.y || (a.y == b.y && a.x < b.x); }
fn l_slt(a: L, b: L) -> bool { return bitcast<i32>(a.y) < bitcast<i32>(b.y) || (a.y == b.y && a.x < b.x); }
fn l_sx(a: L, bits: u32) -> L { return l_sar(l_shl(a, 64u - bits), 64u - bits); }
fn l_neg(a: L) -> L { return l_sub(L(0u, 0u), a); }
struct LL { q: L, r: L }
fn l_div(a: L, b: L) -> LL {
  if (a.y == 0u && b.y == 0u) { if (b.x == 0u) { return LL(L(0u, 0u), a); } return LL(L(a.x / b.x, 0u), L(a.x % b.x, 0u)); }
  var q = L(0u, 0u); var r = L(0u, 0u);
  for (var i = 63i; i >= 0i; i--) {
    let top = r.y >> 31u;
    r = l_shl(r, 1u); r.x |= l_shr(a, u32(i)).x & 1u;
    if (top != 0u || !l_ult(r, b)) { r = l_sub(r, b); if (i >= 32i) { q.y |= 1u << u32(i - 32i); } else { q.x |= 1u << u32(i); } }
  }
  return LL(q, r);
}
fn l_sdiv(a: L, b: L) -> LL {
  let na = (a.y >> 31u) != 0u; let nb = (b.y >> 31u) != 0u;
  var d = l_div(select(a, l_neg(a), na), select(b, l_neg(b), nb));
  if (na != nb) { d.q = l_neg(d.q); }
  if (na) { d.r = l_neg(d.r); }
  return d;
}
)";

/// Loads of parts of words, for m (memory), c (constants) and u (either).
std::string part_loads() {
    std::string s;
    for (const std::string p : {"mb", "cb", "ub"}) {
        s += "fn " + p + "_8(a: u32) -> u32 { return (" + p + "_32(a) >> ((a & 3u) * 8u)) & 255u; }\n";
        s += "fn " + p + "_16(a: u32) -> u32 { return (" + p + "_32(a) >> ((a & 2u) * 8u)) & 65535u; }\n";
        s += "fn " + p + "_16x(a: u32) -> u32 { return " + p + "_8(a) | (" + p + "_8(a + 1u) << 8u); }\n";
        s += "fn " + p + "_32x(a: u32) -> u32 { let s = (a & 3u) * 8u; let lo = " + p + "_32(a); if (s == 0u) { return lo; } return (lo >> s) | (" + p + "_32(a + 4u) << (32u - s)); }\n";
    }
    return s;
}

/// Arithmetic on values of n words, n > 2.
std::string wide_helpers(unsigned n) {
    std::string s = R"(
alias W# = array<u32, #>;
fn w#_add(a: W#, b: W#) -> W# { var x = a; var y = b; var r: W#; var c = 0u; for (var i = 0u; i < #u; i++) { let t = x[i] + c; let u = t + y[i]; c = u2(t < c) + u2(u < t); r[i] = u; } return r; }
fn w#_not(a: W#) -> W# { var r = a; for (var i = 0u; i < #u; i++) { r[i] = ~r[i]; } return r; }
fn w#_neg(a: W#) -> W# { var r = a; var c = 1u; for (var i = 0u; i < #u; i++) { let t = ~r[i] + c; c = u2(t < c); r[i] = t; } return r; }
fn w#_sub(a: W#, b: W#) -> W# { var x = a; var y = b; var r: W#; var c = 0u; for (var i = 0u; i < #u; i++) { let t = x[i] - y[i]; r[i] = t - c; c = u2(x[i] < y[i]) | u2(t < c); } return r; }
fn w#_mul(a: W#, b: W#) -> W# { var x = a; var y = b; var r: W#;
  for (var i = 0u; i < #u; i++) { if (x[i] == 0u) { continue; } var c = 0u;
    for (var j = 0u; i + j < #u; j++) { let p = l_add(l_add(mul_wide(x[i], y[j]), L(r[i + j], 0u)), L(c, 0u)); r[i + j] = p.x; c = p.y; } }
  return r; }
fn w#_and(a: W#, b: W#) -> W# { var r = a; var y = b; for (var i = 0u; i < #u; i++) { r[i] &= y[i]; } return r; }
fn w#_or(a: W#, b: W#) -> W# { var r = a; var y = b; for (var i = 0u; i < #u; i++) { r[i] |= y[i]; } return r; }
fn w#_xor(a: W#, b: W#) -> W# { var r = a; var y = b; for (var i = 0u; i < #u; i++) { r[i] ^= y[i]; } return r; }
fn w#_eq(a: W#, b: W#) -> bool { var x = a; var y = b; var d = 0u; for (var i = 0u; i < #u; i++) { d |= x[i] ^ y[i]; } return d == 0u; }
fn w#_ult(a: W#, b: W#) -> bool { var x = a; var y = b; for (var i = #u; i > 0u; i--) { if (x[i - 1u] != y[i - 1u]) { return x[i - 1u] < y[i - 1u]; } } return false; }
fn w#_slt(a: W#, b: W#) -> bool { let x = a[%]; let y = b[%]; if (((x ^ y) >> 31u) != 0u) { return (x >> 31u) != 0u; } return w#_ult(a, b); }
fn w#_shl(a: W#, n: u32) -> W# { var x = a; var r: W#; let k = n >> 5u; let s = n & 31u;
  for (var i = k; i < #u; i++) { r[i] = x[i - k] << s; if (s != 0u && i > k) { r[i] |= x[i - k - 1u] >> (32u - s); } } return r; }
fn w#_shf(a: W#, n: u32, f: u32) -> W# { var x = a; var r: W#; let k = min(n >> 5u, #u); let s = n & 31u;
  for (var i = 0u; i < #u; i++) { var lo = f; var hi = f; if (i + k < #u) { lo = x[i + k]; } if (i + k + 1u < #u) { hi = x[i + k + 1u]; }
    r[i] = lo >> s; if (s != 0u) { r[i] |= hi << (32u - s); } } return r; }
fn w#_shr(a: W#, n: u32) -> W# { return w#_shf(a, n, 0u); }
fn w#_sar(a: W#, n: u32) -> W# { return w#_shf(a, n, bitcast<u32>(bitcast<i32>(a[%]) >> 31u)); }
fn w#_sx(a: W#, bits: u32) -> W# { return w#_sar(w#_shl(a, #u * 32u - bits), #u * 32u - bits); }
fn w#_sel(f: W#, t: W#, c: bool) -> W# { if (c) { return t; } return f; }
struct D# { q: W#, r: W# }
fn w#_div(a: W#, b: W#) -> D# { var x = a; var q: W#; var r: W#;
  for (var i = #u * 32u; i > 0u; i--) { let k = i - 1u; let top = r[%] >> 31u; r = w#_shl(r, 1u); r[0] |= (x[k >> 5u] >> (k & 31u)) & 1u;
    if (top != 0u || !w#_ult(r, b)) { r = w#_sub(r, b); q[k >> 5u] |= 1u << (k & 31u); } }
  return D#(q, r); }
fn w#_sdiv(a: W#, b: W#) -> D# { let na = (a[%] >> 31u) != 0u; let nb = (b[%] >> 31u) != 0u;
  var d = w#_div(w#_sel(a, w#_neg(a), na), w#_sel(b, w#_neg(b), nb));
  if (na != nb) { d.q = w#_neg(d.q); } if (na) { d.r = w#_neg(d.r); } return d; }
fn w#_pop(a: W#) -> u32 { var x = a; var r = 0u; for (var i = 0u; i < #u; i++) { r += countOneBits(x[i]); } return r; }
fn w#_ctz(a: W#, bits: u32) -> u32 { var x = a; for (var i = 0u; i < #u; i++) { if (x[i] != 0u) { return i * 32u + countTrailingZeros(x[i]); } } return bits; }
fn w#_clz(a: W#, bits: u32) -> u32 { var x = a; for (var i = #u; i > 0u; i--) { if (x[i - 1u] != 0u) { return bits - (i * 32u - countLeadingZeros(x[i - 1u])); } } return bits; }
)";
    std::string r;
    for (const char c : s) {
        if (c == '#') r += std::to_string(n);
        else if (c == '%' ) r += std::to_string(n - 1) + "u";
        else r += c;
    }
    return r;
}

enum class Space { None, Memory, Constant, Either };
Space join(Space a, Space b) { return a == Space::None ? b : b == Space::None || a == b ? a : Space::Either; }

struct Graph {
    std::vector<std::vector<int>> next, before; // Without doubles, only between blocks that can be reached
    std::vector<int> order, place, dominator;   // Order: every block behind those that lead to it, apart from loops
    std::vector<int> loop;                      // The innermost loop of a block, by its first block, or -1
    std::vector<int> around;                    // The loop around a loop, for first blocks
    std::vector<bool> header;

    bool dominates(int a, int b) const {
        while (b != a && b != 0) b = dominator[static_cast<size_t>(b)];
        return a == b;
    }
    bool in_loop(int block, int head) const {
        for (int l = loop[static_cast<size_t>(block)]; l >= 0; l = around[static_cast<size_t>(l)]) if (l == head) return true;
        return false;
    }

    explicit Graph(const Function& f) {
        const size_t n = f.blocks.size();
        next.resize(n); before.resize(n); place.assign(n, -1); dominator.assign(n, -1); loop.assign(n, -1); around.assign(n, -1); header.assign(n, false);
        for (size_t i = 0; i < n; ++i) {
            const Inst& last = f.blocks[i].insts.back();
            for (const int to : last.blocks) if (std::ranges::find(next[i], to) == next[i].end()) next[i].push_back(to);
        }
        std::vector<char> seen(n, 0);
        std::vector<std::pair<int, size_t>> stack{{0, 0}};
        seen[0] = 1;
        while (!stack.empty()) {
            auto& [b, k] = stack.back();
            const auto& out = next[static_cast<size_t>(b)];
            if (k == out.size()) { order.push_back(b); stack.pop_back(); continue; }
            const int to = out[k++];
            if (!seen[static_cast<size_t>(to)]) { seen[static_cast<size_t>(to)] = 1; stack.emplace_back(to, 0); }
        }
        std::ranges::reverse(order);
        for (size_t i = 0; i < order.size(); ++i) place[static_cast<size_t>(order[i])] = static_cast<int>(i);
        for (const int b : order) for (const int to : next[static_cast<size_t>(b)]) before[static_cast<size_t>(to)].push_back(b);
        dominator[0] = 0;
        for (bool changed = true; changed;) {
            changed = false;
            for (const int b : order) {
                if (b == 0) continue;
                int d = -1;
                for (const int p : before[static_cast<size_t>(b)]) {
                    if (dominator[static_cast<size_t>(p)] < 0) continue;
                    if (d < 0) { d = p; continue; }
                    int x = d, y = p;
                    while (x != y) {
                        while (place[static_cast<size_t>(x)] > place[static_cast<size_t>(y)]) x = dominator[static_cast<size_t>(x)];
                        while (place[static_cast<size_t>(y)] > place[static_cast<size_t>(x)]) y = dominator[static_cast<size_t>(y)];
                    }
                    d = x;
                }
                if (d != dominator[static_cast<size_t>(b)]) { dominator[static_cast<size_t>(b)] = d; changed = true; }
            }
        }
        // Loops, the inner ones first: their first blocks come later in the order.
        for (size_t i = order.size(); i-- > 0;) {
            const int h = order[i];
            std::vector<int> work;
            for (const int p : before[static_cast<size_t>(h)]) {
                if (place[static_cast<size_t>(p)] < place[static_cast<size_t>(h)]) continue;
                if (!dominates(h, p)) throw Error("a loop with two entries in " + f.name);
                header[static_cast<size_t>(h)] = true;
                work.push_back(p);
            }
            if (!header[static_cast<size_t>(h)]) continue;
            std::set<int> inside{h};
            while (!work.empty()) {
                const int b = work.back();
                work.pop_back();
                if (!inside.insert(b).second) continue;
                for (const int p : before[static_cast<size_t>(b)]) work.push_back(p);
            }
            for (const int b : inside) {
                if (b == h) { loop[static_cast<size_t>(b)] = h; continue; }
                int l = loop[static_cast<size_t>(b)];
                if (l < 0) { loop[static_cast<size_t>(b)] = h; continue; }
                while (around[static_cast<size_t>(l)] >= 0 && around[static_cast<size_t>(l)] != h) l = around[static_cast<size_t>(l)];
                if (l != h) around[static_cast<size_t>(l)] = h;
            }
        }
    }
};

class Writer {
public:
    Writer(const Module& m, const std::string& entry, const std::vector<uint8_t>& memory, int copies, std::vector<uint32_t> registers, unsigned group)
        : m_(m), entry_(entry), memory_(memory), copies_of_each_(copies), registers_(std::move(registers)), group_(group) {}

    Shader run() {
        const Function* const start = m_.find(entry_);
        if (!start) throw Error("no function " + entry_);
        reach(*start);
        find_spaces();
        find_stops();
        std::string body;
        std::map<std::pair<const Function*, int>, uint64_t> sizes; // With all that it calls: drivers put every call in line
        for (const Copy& c : copies_) { level_ = c.level; const std::string text = function(*c.function); sizes[{c.function, c.level}] = text.size(); body += text; }
        struct Whole { uint64_t size; uint32_t stack; };
        std::map<std::pair<const Function*, int>, Whole> all_sizes;
        const std::function<Whole(const Function*, int)> whole = [&](const Function* f, int level) -> Whole {
            const auto it = all_sizes.find({f, level});
            if (it != all_sizes.end()) return it->second;
            uint64_t n = sizes.at({f, level});
            uint32_t below = 0;
            each_inst(*f, [&](const Inst& in) {
                if (!is_call(in)) return;
                out_.allocates |= known_function(in.name) == Known::New;
                for (const auto& [address, to] : targets(in)) if (const int next = level_of(*f, level, *to); next < copies_of_each_) {
                    const Whole w = whole(to, next);
                    n += w.size;
                    below = std::max(below, w.stack);
                }
            });
            return all_sizes[{f, level}] = {std::min(n, uint64_t{1} << 50), below + (f->frame + 15) / 16 * 16};
        };
        const Whole w = whole(start, 0);
        out_.inlined = w.size;
        out_.stack = w.stack;
        std::string all = kPrelude + part_loads(), before, after;
        out_.constants = m_.constants;
        out_.constants.resize((out_.constants.size() + 3) / 4 * 4);
        if (registers_.empty()) all += "fn place(a: u32) -> u32 { return (a >> 2u) * P.n + tid; }\n";
        else {
            // One bit for each word from the first to the last.
            const uint32_t low = registers_.front(), n = registers_.back() - low + 1;
            std::vector<uint8_t> bits((n + 31) / 32 * 4);
            for (const uint32_t w : registers_) {
                bits[(w - low) / 8] |= static_cast<uint8_t>(1u << ((w - low) % 8));
                const std::string r = "r" + std::to_string(w), at = "mem[" + num(w) + " * P.n + tid]";
                all += "var<private> " + r + ": u32;\n";
                before += "  " + r + " = " + at + ";\n";
                after += "  " + at + " = " + r + ";\n";
            }
            all += "fn place(a: u32) -> u32 {\n  let w = a >> 2u; let k = w - " + num(low) + ";\n  if (k < " + num(n) + ") { if (((con[" + num(out_.constants.size() / 4) +
                   " + (k >> 5u)] >> (k & 31u)) & 1u) != 0u) { halt(" + num(static_cast<uint32_t>(Stop::Register)) + ", a); } }\n  return w * P.n + tid;\n}\n";
            out_.constants.insert(out_.constants.end(), bits.begin(), bits.end());
        }
        for (const unsigned n : wide_) all += wide_helpers(n);
        all += "\n" + body;
        all += "@compute @workgroup_size(" + num(group_) + ")\nfn main(@builtin(global_invocation_id) id: vec3<u32>) {\n  tid = id.x;\n  if (tid >= P.n) { return; }\n"
               "  stop = mem[tid] | (con[0] & 0u);\n  if (stop != 0u) { return; }\n  sp = mb_32(12u);\n" + before + "  " + fname(*start, 0) + "(tid, P.first, P.count, P.seed);\n" + after + "}\n";
        out_.source = std::move(all);
        out_.functions = copies_.size();
        return std::move(out_);
    }

private:
    const Module& m_;
    std::string entry_;
    const std::vector<uint8_t>& memory_;
    int copies_of_each_;
    std::vector<uint32_t> registers_; // In order
    unsigned group_;
    Shader out_;
    struct Copy { const Function* function; int level; };
    std::vector<const Function*> reached_;
    std::set<const Function*> known_;
    std::set<uint32_t> taken_;                            // Addresses of functions that a pointer can have
    // WGSL has no recursion. A function that can call itself is written several times, and calls that go deeper use the next copy.
    std::map<const Function*, int> group_of_, finished_;  // Functions that call each other, and the order in which a search leaves them
    std::set<int> recursive_;
    std::vector<Copy> copies_;
    std::map<std::pair<const Function*, int>, size_t> ids_;
    int level_ = 0;
    std::map<const Function*, std::vector<Space>> spaces_;
    std::set<const Function*> stops_;
    std::set<unsigned> wide_;

    std::string fname(const Function& f, int level) const { return "fn_" + std::to_string(ids_.at({&f, level})); }
    std::string fname(const Function& f) const { return fname(f, level_); }

    static bool is_call(const Inst& in) { return in.op == "call" || in.op == "invoke"; }
    bool through_pointer(const Inst& in) const { return is_call(in) && in.name.empty(); }

    /// Finds functions whose address is in some memory, and in the constants that it points to.
    void look_for_pointers(const std::vector<uint8_t>& bytes, size_t from, size_t to) {
        for (size_t at = (from + 7) / 8 * 8; at + 8 <= to; at += 8) {
            uint32_t v[2];
            std::memcpy(v, bytes.data() + at, 8);
            if (!v[1]) pointer(v[0]);
        }
    }
    std::set<uint32_t> seen_;
    void pointer(uint32_t v) {
        if (v < kConstantBase || !seen_.insert(v).second) return;
        if (v >= kFunctionBase) {
            if ((v - kFunctionBase) % 16 == 0 && (v - kFunctionBase) / 16 < m_.function_names.size()) taken_.insert(v);
            return;
        }
        if (constants_.empty()) for (const Global& g : m_.globals) if (g.constant && g.address >= kConstantBase) constants_.emplace(g.address, &g);
        auto it = constants_.upper_bound(v);
        if (it == constants_.begin()) return;
        const Global& g = *(--it)->second;
        const size_t start = g.address - kConstantBase, size = size_of(*g.type);
        if (v - g.address <= size) look_for_pointers(m_.constants, start, std::min(start + size, m_.constants.size()));
    }
    std::map<uint32_t, const Global*> constants_;

    /// The functions that a call can reach.
    std::vector<std::pair<uint32_t, const Function*>> targets(const Inst& in) {
        if (!in.name.empty()) {
            const Function* const to = m_.find(in.name);
            return to ? std::vector<std::pair<uint32_t, const Function*>>{{0u, to}} : std::vector<std::pair<uint32_t, const Function*>>{};
        }
        const auto shape = [](const Type& t) { std::vector<unsigned> v; for (const Type* p : flat(t)) v.push_back(p->width() == 1 ? 1 : p->limbs() * 32); return v; };
        std::vector<unsigned> args;
        for (size_t i = 1; i < in.args.size(); ++i) for (const unsigned w : shape(*in.args[i].type)) args.push_back(w);
        std::vector<std::pair<uint32_t, const Function*>> r;
        for (const uint32_t v : taken_) {
            const Function* const f = m_.find(m_.function_names[(v - kFunctionBase) / 16]);
            if (!f || shape(*f->result) != (in.type ? shape(*in.type) : std::vector<unsigned>{})) continue;
            std::vector<unsigned> params;
            for (const int p : f->params) for (const unsigned w : shape(*f->locals[static_cast<size_t>(p)])) params.push_back(w);
            if (params == args) r.emplace_back(v, f);
        }
        return r;
    }

    template <class F> void each_inst(const Function& f, const F& use) {
        const Graph graph(f);
        for (const int b : graph.order) for (const Inst& in : f.blocks[static_cast<size_t>(b)].insts) use(in);
    }

    void reach(const Function& start) {
        look_for_pointers(memory_, kFirstGlobal, memory_.size());
        const auto add = [&](const Function* f) { if (known_.insert(f).second) reached_.push_back(f); };
        add(&start);
        for (size_t before = 0; before != reached_.size() + taken_.size();) {
            before = reached_.size() + taken_.size();
            for (size_t i = 0; i < reached_.size(); ++i) each_inst(*reached_[i], [&](const Inst& in) {
                for (const Value& v : in.args) if (v.local < 0) for (const auto& limbs : v.scalars) if (!limbs.empty()) pointer(limbs[0]);
                if (is_call(in)) for (const auto& [address, f] : targets(in)) add(f);
            });
        }
        // Tarjan's search for functions that call each other
        std::map<const Function*, std::vector<const Function*>> calls;
        for (const Function* f : reached_) each_inst(*f, [&](const Inst& in) { if (is_call(in)) for (const auto& [address, to] : targets(in)) calls[f].push_back(to); });
        std::map<const Function*, int> number, lowest;
        std::vector<const Function*> open;
        int groups = 0;
        const std::function<void(const Function*)> visit = [&](const Function* f) {
            number[f] = lowest[f] = static_cast<int>(number.size());
            open.push_back(f);
            for (const Function* to : calls[f]) {
                if (to == f) recursive_.insert(-1 - number[f]);
                if (!number.contains(to)) { visit(to); lowest[f] = std::min(lowest[f], lowest[to]); }
                else if (!group_of_.contains(to)) lowest[f] = std::min(lowest[f], number[to]);
            }
            const int order = static_cast<int>(finished_.size());
            finished_[f] = order;
            if (lowest[f] != number[f]) return;
            const int group = groups++;
            if (open.back() != f || recursive_.contains(-1 - number[f])) recursive_.insert(group);
            for (;;) { const Function* const one = open.back(); open.pop_back(); group_of_[one] = group; if (one == f) break; }
        };
        visit(&start);
        ids_[{&start, 0}] = 0;
        copies_.push_back({&start, 0});
        for (size_t i = 0; i < copies_.size(); ++i) {
            const Copy c = copies_[i];
            for (const Function* to : calls[c.function])
                if (const int level = level_of(*c.function, c.level, *to); level < copies_of_each_ && ids_.emplace(std::pair{to, level}, copies_.size()).second) copies_.push_back({to, level});
        }
    }
    int level_of(const Function& from, int level, const Function& to) const {
        if (group_of_.at(&from) != group_of_.at(&to)) return 0;
        return finished_.at(&to) < finished_.at(&from) ? level : level + 1;
    }

    Space space_of(const Function& f, const Value& v) {
        if (v.local >= 0) return spaces_[&f][static_cast<size_t>(v.local)];
        if (v.scalars.empty() || v.scalars[0].empty()) return Space::None;
        return v.scalars[0][0] >= kConstantBase ? Space::Constant : v.scalars[0][0] < kFirstGlobal ? Space::None : Space::Memory;
    }
    void find_spaces() {
        for (const Function* f : reached_) spaces_[f].assign(f->locals.size(), Space::None);
        for (bool changed = true; changed;) {
            changed = false;
            for (const Function* f : reached_) {
                std::vector<Space>& s = spaces_[f];
                const auto set = [&](std::vector<Space>& to, int id, Space v) {
                    Space& old = to[static_cast<size_t>(id)];
                    if (const Space now = join(old, v); now != old) { old = now; changed = true; }
                };
                for (const Block& b : f->blocks) for (const Inst& in : b.insts) {
                    if (in.op == "call" || in.op == "invoke") {
                        const size_t skip = in.name.empty() ? 1 : 0;
                        for (const auto& [address, to] : targets(in)) if (known_.contains(to))
                            for (size_t i = skip; i < in.args.size() && i - skip < to->params.size(); ++i)
                                if (in.args[i].type->kind == Type::Kind::Ptr) set(spaces_[to], to->params[i - skip], space_of(*f, in.args[i]));
                    }
                    if (in.result < 0 || !in.type || in.type->kind != Type::Kind::Ptr) continue;
                    if (in.op == "getelementptr" || in.op == "freeze" || in.name.starts_with("@llvm.threadlocal")) set(s, in.result, space_of(*f, in.args[0]));
                    else if (in.op == "alloca") set(s, in.result, Space::Memory);
                    else if (in.op == "phi") for (const Value& v : in.args) set(s, in.result, space_of(*f, v));
                    else if (in.op == "select") { set(s, in.result, space_of(*f, in.args[1])); set(s, in.result, space_of(*f, in.args[2])); }
                    else set(s, in.result, known_function(in.name) == Known::New ? Space::Memory : Space::Either);
                }
            }
        }
    }

    void find_stops() {
        for (bool changed = true; changed;) {
            changed = false;
            for (const Function* f : reached_) {
                if (stops_.contains(f)) continue;
                if (recursive_.contains(group_of_.at(f))) { stops_.insert(f); changed = true; continue; }
                for (const Block& b : f->blocks) for (const Inst& in : b.insts) {
                    bool s = in.op == "unreachable" || in.op == "unsupported" || (in.op.starts_with("f") && in.op != "freeze" && in.op != "fence") || in.op.ends_with("fp");
                    if (in.op == "call" || in.op == "invoke") {
                        const Function* to = m_.find(in.name);
                        s = to ? stops_.contains(to) : true;
                    }
                    if (s && stops_.insert(f).second) changed = true;
                }
            }
        }
    }

    // ---- one function ----
    const Function* f_ = nullptr;
    const Graph* g_ = nullptr;
    std::string text_;
    int depth_ = 0;
    std::vector<char> outer_;                              // Values that a loop makes and that are read behind it: var, not let
    std::map<int, std::vector<int>> hoisted_;              // Those, by the loop in front of which they are declared
    std::map<int, std::vector<int>> inside_, behind_;      // Blocks that are written at the end of a block, and behind a loop
    std::string returned_;                                 // Type of the result
    int temps_ = 0;

    void line(const std::string& s) { text_.append(static_cast<size_t>(std::min(depth_, 40)) * 1 + 1, ' ') += s + "\n"; }

    std::string wtype(const Type& t) {
        const unsigned w = t.width(), n = t.limbs();
        if (w == 1) return "bool";
        if (n == 1) return "u32";
        if (n == 2) return "L";
        wide_.insert(n);
        return "W" + std::to_string(n);
    }
    static std::vector<const Type*> flat(const Type& t) { std::vector<const Type*> v; flatten(t, v); return v; }
    static std::string local_name(int id, size_t part, size_t parts) { return "v" + std::to_string(id) + (parts > 1 ? "_" + std::to_string(part) : ""); }

    std::string literal(const std::vector<uint32_t>& limbs, const Type& t) {
        if (t.width() == 1) return !limbs.empty() && limbs[0] ? "true" : "false";
        const auto limb = [&](size_t i) { return num(i < limbs.size() ? limbs[i] : 0); };
        if (t.limbs() == 1) return limb(0);
        std::string s = wtype(t) + "(";
        for (unsigned i = 0; i < t.limbs(); ++i) s += (i ? ", " : "") + limb(i);
        return s + ")";
    }
    std::vector<std::string> read(const Value& v) {
        const auto types = flat(*v.type);
        std::vector<std::string> r;
        for (size_t i = 0; i < types.size(); ++i) r.push_back(v.local >= 0 ? local_name(v.local, i, types.size()) : literal(v.scalars[i], *types[i]));
        return r;
    }
    std::string read1(const Value& v) { return read(v).at(0); }
    /// The low 32 bits of a number.
    std::string low(const Value& v) {
        if (v.local < 0) return num(v.scalars[0].empty() ? 0 : v.scalars[0][0]);
        const std::string s = read1(v);
        const unsigned n = v.type->limbs();
        return v.type->width() == 1 ? "u2(" + s + ")" : n == 1 ? s : n == 2 ? s + ".x" : s + "[0]";
    }
    void set(int id, const Type& t, const std::vector<std::string>& values) {
        const auto types = flat(t);
        for (size_t i = 0; i < types.size(); ++i) line((outer_[static_cast<size_t>(id)] ? "" : "let ") + local_name(id, i, types.size()) + " = " + values.at(i) + ";");
    }
    void set(const Inst& in, const std::string& v) { set(in.result, *in.type, {v}); }
    void declare(int id, const Type& t) {
        const auto types = flat(t);
        for (size_t i = 0; i < types.size(); ++i) line("var " + local_name(id, i, types.size()) + ": " + wtype(*types[i]) + ";");
    }

    std::string masked(const std::string& v, const Type& t) {
        const unsigned w = t.width(), n = t.limbs();
        if (w % 32 == 0) return v;
        const uint32_t mask = (1u << (w % 32)) - 1;
        if (n == 1) return "(" + v + " & " + num(mask) + ")";
        if (n == 2) return "(" + v + " & L(4294967295u, " + num(mask) + "))";
        std::string all = wtype(t) + "(";
        for (unsigned i = 0; i < n; ++i) all += i + 1 < n ? "4294967295u, " : num(mask) + ")";
        return pre(t) + "_and(" + v + ", " + all + ")";
    }
    std::string pre(const Type& t) { wtype(t); return t.limbs() == 2 ? "l" : "w" + std::to_string(t.limbs()); }
    std::string extended(const std::string& v, const Type& t) { // With copies of its sign above
        const unsigned w = t.width();
        if (w % 32 == 0) return v;
        return (t.limbs() == 1 ? "sx(" : pre(t) + "_sx(") + v + ", " + num(w) + ")";
    }
    /// A value of another width, from its words.
    std::string words_of(const std::string& v, const Type& from, const Type& to) {
        const auto word = [&](unsigned i) -> std::string {
            if (i >= from.limbs()) return "0u";
            if (from.width() == 1) return "u2(" + v + ")";
            return from.limbs() == 1 ? v : from.limbs() == 2 ? v + (i ? ".y" : ".x") : v + "[" + std::to_string(i) + "]";
        };
        if (to.width() == 1) return "((" + word(0) + " & 1u) != 0u)";
        if (to.limbs() == from.limbs() && from.width() != 1) return to.width() < from.width() ? masked(v, to) : v;
        if (to.limbs() == 1) return to.width() < from.width() ? masked(word(0), to) : word(0);
        std::string s = wtype(to) + "(";
        for (unsigned i = 0; i < to.limbs(); ++i) s += (i ? ", " : "") + word(i);
        s += ")";
        return to.width() < from.width() ? masked(s, to) : s;
    }

    std::string address(const std::string& base, uint64_t more) {
        if (!more) return base;
        if (base.ends_with("u") && std::isdigit(static_cast<unsigned char>(base[0]))) return num(static_cast<uint32_t>(std::stoull(base) + more));
        return "(" + base + " + " + num(more) + ")";
    }
    /// The word at a known address: in a register or in the memory.
    std::string known_word(uint64_t address) const {
        const auto w = static_cast<uint32_t>(address / 4);
        return std::ranges::binary_search(registers_, w) ? "r" + std::to_string(w) : "mem[" + num(w) + " * P.n + tid]";
    }
    std::string load_part(const std::string& space, const std::string& at, unsigned bytes, unsigned align) {
        if (std::isdigit(static_cast<unsigned char>(at[0])) && bytes < 3)
            if (const uint64_t a = std::stoull(at); a < kConstantBase && a % 4 + bytes <= 4) return "((" + known_word(a) + " >> " + num(a % 4 * 8) + ") & " + num(bytes == 1 ? 255 : 65535) + ")";
        // Across two words, or a word whose alignment the compiler didn't say.
        if (std::isdigit(static_cast<unsigned char>(at[0])) && bytes != 3 && bytes > 1)
            if (const uint64_t a = std::stoull(at); a < kConstantBase) {
                if (bytes == 4 && a % 4 == 0) return known_word(a);
                std::string all = load_part(space, at, 1, 1);
                for (unsigned i = 1; i < bytes; ++i) all += " | (" + load_part(space, address(at, i), 1, 1) + " << " + num(i * 8) + ")";
                return "(" + all + ")";
            }
        if (bytes == 4) {
            if (align >= 4 && std::isdigit(static_cast<unsigned char>(at[0]))) {
                const uint64_t a = std::stoull(at);
                return a >= kConstantBase ? "con[" + num((a - kConstantBase) / 4) + "]" : known_word(a);
            }
            return space + "_32" + (align >= 4 ? "(" : "x(") + at + ")";
        }
        if (bytes == 3) return "(" + load_part(space, at, 2, align) + " | (" + load_part(space, address(at, 2), 1, 1) + " << 16u))";
        if (bytes == 2) return space + "_16" + (align >= 2 ? "(" : "x(") + at + ")";
        return space + "_8(" + at + ")";
    }
    static void places(const Type& t, uint64_t at, std::vector<std::pair<const Type*, uint64_t>>& out) {
        if (t.scalar()) { out.emplace_back(&t, at); return; }
        const bool structure = t.kind == Type::Kind::Struct;
        for (size_t i = 0; i < (structure ? t.parts.size() : t.count); ++i) {
            const Type& p = *t.parts[structure ? i : 0];
            places(p, at + (structure ? offset_of(t, i) : i * size_of(p)), out);
        }
    }
    void load(const Inst& in) {
        const Space s = space_of(*f_, in.args[0]);
        const std::string space = s == Space::Memory ? "mb" : s == Space::Constant ? "cb" : "ub", base = read1(in.args[0]);
        std::vector<std::pair<const Type*, uint64_t>> parts;
        places(*in.type, 0, parts);
        std::vector<std::string> values;
        for (const auto& [t, offset] : parts) {
            const unsigned bytes = (t->width() + 7) / 8, align = offset ? std::min<unsigned>(std::max(in.align, 1u), static_cast<unsigned>(offset & -offset)) : std::max(in.align, 1u);
            std::vector<std::string> words;
            for (unsigned i = 0; i < bytes; i += 4) words.push_back(load_part(space, address(base, offset + i), std::min(4u, bytes - i), align));
            std::string v;
            if (t->width() == 1) v = "((" + words[0] + " & 1u) != 0u)";
            else if (words.size() == 1) v = t->width() % 8 ? masked(words[0], *t) : words[0];
            else {
                v = wtype(*t) + "(";
                for (size_t i = 0; i < words.size(); ++i) v += (i ? ", " : "") + words[i];
                v += ")";
                if (t->width() % 8) v = masked(v, *t);
            }
            values.push_back(v);
        }
        set(in.result, *in.type, values);
    }
    void store(const Inst& in) {
        const std::string base = read1(in.args[1]);
        const auto values = read(in.args[0]);
        std::vector<std::pair<const Type*, uint64_t>> parts;
        places(*in.type, 0, parts);
        for (size_t k = 0; k < parts.size(); ++k) {
            const auto& [t, offset] = parts[k];
            const unsigned bytes = t->kind == Type::Kind::Ptr ? 8 : (t->width() + 7) / 8;
            const unsigned align = offset ? std::min<unsigned>(std::max(in.align, 1u), static_cast<unsigned>(offset & -offset)) : std::max(in.align, 1u);
            const auto word = [&](unsigned i) -> std::string {
                if (t->width() == 1) return "u2(" + values[k] + ")";
                if (t->limbs() == 1) return i ? "0u" : values[k];
                return t->limbs() == 2 ? values[k] + (i ? ".y" : ".x") : values[k] + "[" + std::to_string(i) + "]";
            };
            for (unsigned i = 0; i < bytes; i += 4) {
                const std::string at = address(base, offset + i);
                const unsigned n = std::min(4u, bytes - i);
                const bool known = std::isdigit(static_cast<unsigned char>(at[0]));
                const uint64_t a = known ? std::stoull(at) : 0;
                if (n == 4 && a % 4 == 0 && known) line(known_word(a) + " = " + word(i / 4) + ";");
                else if (known && a % 4 + n > 4) {
                    for (unsigned k = 0; k < n; ++k)
                        line(known_word(a + k) + " = (" + known_word(a + k) + " & " + num(~(255u << ((a + k) % 4 * 8))) + ") | (((" + word(i / 4) + " >> " + num(k * 8) + ") & 255u) << " + num((a + k) % 4 * 8) + ");");
                } else if (known) {
                    const uint32_t mask = ~0u >> (32 - 8 * n);
                    line(known_word(a) + " = (" + known_word(a) + " & " + num(~(mask << (a % 4 * 8))) + ") | ((" + word(i / 4) + " & " + num(mask) + ") << " + num(a % 4 * 8) + ");");
                }
                else if (n == 4) line(std::string("s_32") + (align >= 4 ? "(" : "x(") + at + ", " + word(i / 4) + ");");
                else if (n == 1) line("s_8(" + at + ", " + word(i / 4) + ");");
                else {
                    line(std::string("s_16") + (align >= 2 ? "(" : "x(") + at + ", " + word(i / 4) + ");");
                    if (n == 3) line("s_8(" + address(at, 2) + ", " + word(i / 4) + " >> 16u);");
                }
            }
        }
    }

    void leave() { line(returned_.empty() ? "return;" : "return none_" + fname(*f_) + "();"); }
    /// Ends the instance. Nothing behind it in the block is written.
    void halt(Stop stop, const std::string& why) {
        const auto it = std::ranges::find(out_.details, why);
        const size_t id = static_cast<size_t>(it - out_.details.begin());
        if (it == out_.details.end()) out_.details.push_back(why);
        line("halt(" + num(static_cast<uint32_t>(stop)) + ", " + num(id) + ");");
        leave();
    }

    /// Returns false if the instance ends here.
    bool inst(const Inst& in) {
        const std::string& op = in.op;
        if (op == "load") { load(in); return true; }
        if (op == "store") { store(in); return true; }
        if (op == "alloca") { set(in, address("frame", in.frame)); return true; }
        if (op == "fence" || op == "landingpad") return true;
        if (op == "getelementptr") {
            const Type* inside = in.element;
            std::string s = read1(in.args[0]);
            uint64_t more = 0;
            for (size_t i = 1; i < in.args.size(); ++i) {
                const Value& index = in.args[i];
                if (i > 1 && inside->kind == Type::Kind::Struct) {
                    const uint32_t k = index.scalars.at(0).at(0);
                    more += offset_of(*inside, k);
                    inside = inside->parts[k];
                    continue;
                }
                if (i > 1) inside = inside->parts[0];
                const uint64_t scale = size_of(*inside);
                if (index.local < 0) {
                    uint32_t k = index.scalars[0].empty() ? 0 : index.scalars[0][0];
                    if (const unsigned b = index.type->width(); b < 32 && (k >> (b - 1) & 1)) k |= ~0u << b;
                    more += static_cast<uint32_t>(k * static_cast<uint32_t>(scale));
                } else {
                    std::string k = low(index);
                    if (index.type->width() < 32) k = "sx(" + k + ", " + num(index.type->width()) + ")";
                    s += " + " + (scale == 1 ? k : k + " * " + num(scale));
                }
            }
            more &= 0xFFFFFFFFu;
            set(in, more ? s + " + " + num(more) : s);
            return true;
        }
        if (op == "freeze") { set(in.result, *in.type, read(in.args[0])); return true; }
        if (op == "select") {
            const auto c = read(in.args[0]), a = read(in.args[1]), b = read(in.args[2]);
            const auto types = flat(*in.type);
            std::vector<std::string> r;
            for (size_t i = 0; i < a.size(); ++i) {
                const std::string& cond = c[c.size() == a.size() ? i : 0];
                r.push_back((types[i]->limbs() > 2 ? pre(*types[i]) + "_sel(" : std::string("select(")) + b[i] + ", " + a[i] + ", " + cond + ")");
            }
            set(in.result, *in.type, r);
            return true;
        }
        if (op == "extractvalue" || op == "insertvalue") {
            auto all = read(in.args[0]);
            size_t at = 0;
            const Type* t = in.args[0].type;
            for (const uint64_t i : in.indexes) {
                for (uint64_t k = 0; k < i; ++k) at += flat(*t->parts[t->kind == Type::Kind::Struct ? k : 0]).size();
                t = t->parts[t->kind == Type::Kind::Struct ? i : 0];
            }
            const size_t n = flat(*t).size();
            if (op == "extractvalue") all = std::vector<std::string>(all.begin() + static_cast<long>(at), all.begin() + static_cast<long>(at + n));
            else { const auto v = read(in.args[1]); std::ranges::copy(v, all.begin() + static_cast<long>(at)); }
            set(in.result, *in.type, all);
            return true;
        }
        if (op == "extractelement") {
            const auto all = read(in.args[0]);
            if (in.args[1].local < 0) { set(in, all.at(in.args[1].scalars[0][0])); return true; }
            std::string s = all[0];
            for (size_t i = 1; i < all.size(); ++i) s = (in.type->limbs() > 2 ? pre(*in.type) + "_sel(" : std::string("select(")) + s + ", " + all[i] + ", " + low(in.args[1]) + " == " + num(i) + ")";
            set(in, s);
            return true;
        }
        if (op == "insertelement") {
            auto all = read(in.args[0]);
            const std::string v = read1(in.args[1]);
            const Type& part = *in.type->parts[0];
            for (size_t i = 0; i < all.size(); ++i) {
                if (in.args[2].local < 0) { if (in.args[2].scalars[0][0] == i) all[i] = v; }
                else all[i] = (part.limbs() > 2 ? pre(part) + "_sel(" : std::string("select(")) + all[i] + ", " + v + ", " + low(in.args[2]) + " == " + num(i) + ")";
            }
            set(in.result, *in.type, all);
            return true;
        }
        if (op == "shufflevector") {
            auto all = read(in.args[0]);
            for (const std::string& s : read(in.args[1])) all.push_back(s);
            std::vector<std::string> r;
            for (const uint64_t i : in.indexes) r.push_back(all.at(i == ~0ull ? 0 : i));
            set(in.result, *in.type, r);
            return true;
        }
        if (op == "call" || op == "invoke") return call(in);
        if (op == "atomicrmw" && in.type->limbs() <= 2 && in.type->width() >= 32 && (in.name == "add" || in.name == "xchg" || in.name == "sub")) {
            // Every instance is alone in its memory.
            const std::string at = read1(in.args[0]), v = read1(in.args[1]);
            const bool two = in.type->limbs() == 2;
            set(in, two ? "L(mb_32(" + at + "), mb_32(" + address(at, 4) + "))" : "mb_32(" + at + ")");
            const std::string old = local_name(in.result, 0, 1), next = "t" + std::to_string(temps_++);
            line("let " + next + " = " + (in.name == "xchg" ? v : two ? "l_" + in.name + "(" + old + ", " + v + ")" : old + (in.name == "add" ? " + " : " - ") + v) + ";");
            line("s_32(" + at + ", " + next + (two ? ".x" : "") + ");");
            if (two) line("s_32(" + address(at, 4) + ", " + next + ".y);");
            return true;
        }
        if (op == "unreachable") { halt(Stop::Unreachable, "unreachable in " + f_->name); return false; }
        if (op == "unsupported" || op == "atomicrmw" || op == "resume") {
            halt(Stop::Unsupported, (op == "unsupported" ? in.name : op) + " in " + f_->name);
            return false;
        }
        const auto from = flat(*in.args.at(0).type), to = in.type ? flat(*in.type) : std::vector<const Type*>{};
        const bool real = !from.empty() && (from[0]->kind == Type::Kind::Float || from[0]->kind == Type::Kind::Double);
        if ((real && op != "bitcast") || op.ends_with("tofp")) {
            halt(Stop::Unsupported, op + " in " + f_->name);
            return false;
        }
        const auto a = read(in.args[0]), b = in.args.size() > 1 ? read(in.args[1]) : std::vector<std::string>{};
        std::vector<std::string> r;
        if (op == "bitcast" && a.size() != to.size()) { bitcast(in, a, from, to); return true; }
        for (size_t i = 0; i < a.size(); ++i) {
            std::vector<uint32_t> known;
            const bool constant = in.args.size() > 1 && in.args[1].local < 0;
            if (constant) known = in.args[1].scalars[i];
            r.push_back(scalar(in, a[i], b.empty() ? "" : b[i], *from[i], *to[i], constant, known));
        }
        set(in.result, *in.type, r);
        return true;
    }

    void bitcast(const Inst& in, const std::vector<std::string>& a, const std::vector<const Type*>& from, const std::vector<const Type*>& to) {
        // Through single words or parts of them
        const unsigned small = std::min(from[0]->width(), to[0]->width());
        std::vector<std::string> units; // Of min(32, small) bits
        const unsigned unit = std::min(32u, small);
        for (size_t i = 0; i < a.size(); ++i)
            for (unsigned at = 0; at < from[i]->width(); at += unit) {
                const std::string word = from[i]->width() == 1 ? "u2(" + a[i] + ")" : from[i]->limbs() == 1 ? a[i] : from[i]->limbs() == 2 ? a[i] + (at >= 32 ? ".y" : ".x") : a[i] + "[" + std::to_string(at / 32) + "]";
                units.push_back(unit == 32 ? word : "((" + word + " >> " + num(at % 32) + ") & " + num((1u << unit) - 1) + ")");
            }
        std::vector<std::string> r;
        size_t next = 0;
        for (const Type* t : to) {
            if (t->width() == 1) { r.push_back("(" + units.at(next++) + " != 0u)"); continue; }
            std::vector<std::string> words(t->limbs(), "");
            for (unsigned at = 0; at < t->width(); at += unit) {
                std::string& w = words[at / 32];
                const std::string u = units.at(next++);
                w += (w.empty() ? "" : " | ") + (at % 32 ? "(" + u + " << " + num(at % 32) + ")" : u);
            }
            std::string s = words.size() == 1 ? "(" + words[0] + ")" : wtype(*t) + "(";
            if (words.size() > 1) { for (size_t i = 0; i < words.size(); ++i) s += (i ? ", " : "") + words[i]; s += ")"; }
            r.push_back(s);
        }
        set(in.result, *in.type, r);
    }

    std::string scalar(const Inst& in, const std::string& a, const std::string& b, const Type& from, const Type& to, bool constant, const std::vector<uint32_t>& known) {
        const std::string& op = in.op;
        const unsigned w = from.width(), n = from.limbs();
        if (op == "trunc" || op == "zext" || op == "ptrtoint" || op == "inttoptr" || op == "bitcast" || op == "addrspacecast") return words_of(a, from, to);
        if (op == "sext") {
            if (w == 1) {
                if (to.limbs() == 1) return "select(0u, " + num(to.width() % 32 ? (1u << to.width()) - 1 : ~0u) + ", " + a + ")";
                std::string s = wtype(to) + "(";
                for (unsigned i = 0; i < to.limbs(); ++i) s += (i ? ", " : "") + std::string("select(0u, 4294967295u, ") + a + ")";
                return masked(s + ")", to);
            }
            const std::string x = "t" + std::to_string(temps_++);
            line("let " + x + " = " + extended(a, from) + ";");
            if (to.limbs() == n) return masked(x, to);
            const std::string top = n == 1 ? x : n == 2 ? x + ".y" : x + "[" + std::to_string(n - 1) + "]", sign = "t" + std::to_string(temps_++);
            line("let " + sign + " = bitcast<u32>(bitcast<i32>(" + top + ") >> 31u);");
            std::string s = wtype(to) + "(";
            for (unsigned i = 0; i < to.limbs(); ++i) s += (i ? ", " : "") + (i >= n ? sign : n == 1 ? x : n == 2 ? x + (i ? ".y" : ".x") : x + "[" + std::to_string(i) + "]");
            return masked(s + ")", to);
        }
        if (w == 1) {
            if (op == "and" || op == "mul") return "(" + a + " & " + b + ")";
            if (op == "or") return "(" + a + " | " + b + ")";
            if (op == "xor" || op == "add" || op == "sub") return "(" + a + " != " + b + ")";
            if (op == "icmp") {
                const std::string& p = in.name;
                if (p == "eq") return "(" + a + " == " + b + ")";
                if (p == "ne") return "(" + a + " != " + b + ")";
                if (p == "ugt" || p == "slt") return "(" + a + " & !" + b + ")";
                if (p == "ult" || p == "sgt") return "(!" + a + " & " + b + ")";
                if (p == "uge" || p == "sle") return "(" + a + " | !" + b + ")";
                return "(!" + a + " | " + b + ")";
            }
            return a; // Shifts by nothing, divisions by one
        }
        if (op == "icmp") {
            const std::string& p = in.name;
            if (p == "eq" || p == "ne") {
                const std::string e = n == 1 ? "(" + a + " == " + b + ")" : pre(from) + "_eq(" + a + ", " + b + ")";
                return p == "eq" ? e : "!" + e;
            }
            const bool sign = p[0] == 's', swap = p.ends_with("gt") || p.ends_with("le"), invert = p.ends_with("ge") || p.ends_with("le");
            const std::string x = sign ? extended(swap ? b : a, from) : swap ? b : a, y = sign ? extended(swap ? a : b, from) : swap ? a : b;
            const std::string less = n == 1 ? (sign ? "(bitcast<i32>(" + x + ") < bitcast<i32>(" + y + "))" : "(" + x + " < " + y + ")") : pre(from) + (sign ? "_slt(" : "_ult(") + x + ", " + y + ")";
            return invert ? "!" + less : less;
        }
        if (op == "and" || op == "or" || op == "xor") {
            const char* const sign = op == "and" ? " & " : op == "or" ? " | " : " ^ ";
            return n <= 2 ? "(" + a + sign + b + ")" : pre(from) + "_" + op + "(" + a + ", " + b + ")";
        }
        if (op == "shl" || op == "lshr" || op == "ashr") {
            if (constant) {
                const uint32_t by = known.empty() ? 0 : known[0];
                if (by >= w) return literal({}, from); // Undefined
                if (n == 1) {
                    if (op == "shl") return masked("(" + a + " << " + num(by) + ")", from);
                    if (op == "lshr") return "(" + a + " >> " + num(by) + ")";
                    return masked("bitcast<u32>(bitcast<i32>(" + extended(a, from) + ") >> " + num(by) + ")", from);
                }
                if (n == 2 && op == "shl") {
                    if (by == 0) return a;
                    return masked(by == 32 ? "L(0u, " + a + ".x)" : by > 32 ? "L(0u, " + a + ".x << " + num(by - 32) + ")" :
                        "L(" + a + ".x << " + num(by) + ", (" + a + ".y << " + num(by) + ") | (" + a + ".x >> " + num(32 - by) + "))", from);
                }
                if (n == 2 && op == "lshr") {
                    if (by == 0) return a;
                    return by == 32 ? "L(" + a + ".y, 0u)" : by > 32 ? "L(" + a + ".y >> " + num(by - 32) + ", 0u)" :
                        "L((" + a + ".x >> " + num(by) + ") | (" + a + ".y << " + num(32 - by) + "), " + a + ".y >> " + num(by) + ")";
                }
            }
            const std::string by = low(in.args[1]);
            if (n == 1) {
                if (op == "shl") return masked("(" + a + " << (" + by + " & 31u))", from);
                if (op == "lshr") return "(" + a + " >> (" + by + " & 31u))";
                return masked("bitcast<u32>(bitcast<i32>(" + extended(a, from) + ") >> (" + by + " & 31u))", from);
            }
            return masked(pre(from) + (op == "shl" ? "_shl(" + a : op == "lshr" ? "_shr(" + a : "_sar(" + extended(a, from)) + ", " + by + ")", from);
        }
        if (op == "udiv" || op == "urem") {
            if (n == 1) return "(" + a + (op == "udiv" ? " / " : " % ") + b + ")";
            return pre(from) + "_div(" + a + ", " + b + ")" + (op == "udiv" ? ".q" : ".r");
        }
        if (op == "sdiv" || op == "srem") {
            const std::string x = extended(a, from), y = extended(b, from);
            if (n == 1) return masked("bitcast<u32>(bitcast<i32>(" + x + ")" + (op == "sdiv" ? " / " : " % ") + "bitcast<i32>(" + y + "))", from);
            return masked(pre(from) + "_sdiv(" + x + ", " + y + ")" + (op == "sdiv" ? ".q" : ".r"), from);
        }
        if (op == "add" || op == "sub" || op == "mul") {
            if (n == 1) return masked("(" + a + (op == "add" ? " + " : op == "sub" ? " - " : " * ") + b + ")", from);
            return masked(pre(from) + "_" + op + "(" + a + ", " + b + ")", from);
        }
        throw Error("no shader code for " + op);
    }

    bool call(const Inst& in) {
        if (in.name.starts_with("@llvm.")) return intrinsic(in);
        if (in.name.empty()) return call_through_pointer(in);
        const Function* const to = m_.find(in.name);
        std::string args;
        if (to) {
            const int level = level_of(*f_, level_, *to);
            if (level >= copies_of_each_) { halt(Stop::TooDeep, to->name); return false; }
            size_t count = 0;
            for (const Value& v : in.args) { if (count++ >= to->params.size()) break; for (const std::string& s : read(v)) args += (args.empty() ? "" : ", ") + s; }
            const std::string c = fname(*to, level) + "(" + args + ")";
            const auto types = flat(*to->result);
            if (types.empty()) line(c + ";");
            else {
                const std::string t = "t" + std::to_string(temps_++);
                line("let " + t + " = " + c + ";");
                if (in.result >= 0) {
                    std::vector<std::string> parts;
                    for (size_t i = 0; i < types.size(); ++i) parts.push_back(types.size() == 1 ? t : t + ".m" + std::to_string(i));
                    set(in.result, *in.type, parts);
                }
            }
            if (stops_.contains(to)) { line("if (stop != 0u) {"); ++depth_; leave(); --depth_; line("}"); }
            return true;
        }
        const auto give = [&](const std::string& v) { // A number of 32 bits as the result
            if (in.result < 0) return;
            const Type word{.kind = Type::Kind::Int, .bits = 32};
            set(in, words_of(v, word, *in.type));
        };
        switch (known_function(in.name)) {
            case Known::New: {
                const std::string t = "t" + std::to_string(temps_++);
                line("let " + t + " = allocate(" + low(in.args[0]) + ");");
                line("if (stop != 0u) {"); ++depth_; leave(); --depth_; line("}");
                give(t);
                return true;
            }
            case Known::Delete: line("release(" + read1(in.args[0]) + ");"); return true;
            case Known::Nothing: return true;
            case Known::Zero: case Known::Text: give("0u"); return true;
            case Known::One: give("1u"); return true;
            case Known::Copy: case Known::Move:
                line("copy(" + read1(in.args[0]) + ", " + read1(in.args[1]) + ", " + low(in.args[2]) + ");");
                give(read1(in.args[0]));
                return true;
            case Known::Fill: line("fill(" + read1(in.args[0]) + ", " + low(in.args[1]) + ", " + low(in.args[2]) + ");"); give(read1(in.args[0])); return true;
            case Known::Compare: give("differ(" + read1(in.args[0]) + ", " + read1(in.args[1]) + ", " + low(in.args[2]) + ")"); return true;
            case Known::Length: give("length(" + read1(in.args[0]) + ")"); return true;
            case Known::Throw: halt(Stop::Thrown, in.name); return false;
            case Known::No: break;
        }
        halt(Stop::Unsupported, (in.name.empty() ? "a call through a pointer" : in.name) + " in " + f_->name);
        return false;
    }

    bool call_through_pointer(const Inst& in) {
        const auto all = targets(in);
        const auto types = in.type ? flat(*in.type) : std::vector<const Type*>{};
        std::string args;
        for (size_t i = 1; i < in.args.size(); ++i) for (const std::string& s : read(in.args[i])) args += (args.empty() ? "" : ", ") + s;
        std::vector<std::string> parts;
        for (const Type* t : types) { parts.push_back("t" + std::to_string(temps_++)); line("var " + parts.back() + ": " + wtype(*t) + ";"); }
        line("switch (" + read1(in.args[0]) + ") {");
        ++depth_;
        for (const auto& [address, to] : all) {
            line("case " + num(address) + ": {");
            ++depth_;
            const int level = level_of(*f_, level_, *to);
            if (level >= copies_of_each_) halt(Stop::TooDeep, to->name);
            else if (types.empty()) line(fname(*to, level) + "(" + args + ");");
            else if (types.size() == 1) line(parts[0] + " = " + fname(*to, level) + "(" + args + ");");
            else {
                const std::string t = "t" + std::to_string(temps_++);
                line("let " + t + " = " + fname(*to, level) + "(" + args + ");");
                for (size_t i = 0; i < types.size(); ++i) line(parts[i] + " = " + t + ".m" + std::to_string(i) + ";");
            }
            --depth_;
            line("}");
        }
        line("default: {");
        ++depth_;
        halt(Stop::Unsupported, "a call through a pointer in " + f_->name);
        --depth_;
        line("}");
        --depth_;
        line("}");
        line("if (stop != 0u) {"); ++depth_; leave(); --depth_; line("}");
        if (in.result >= 0) set(in.result, *in.type, parts);
        return true;
    }

    bool intrinsic(const Inst& in) {
        const auto is = [&](std::string_view s) { return in.name.starts_with("@llvm." + std::string(s)); };
        if (is("lifetime.") || is("assume") || is("dbg.") || is("experimental.noalias") || is("prefetch") || is("invariant.")) return true;
        if (is("expect") || is("threadlocal.address") || is("launder.") || is("strip.")) { set(in.result, *in.type, read(in.args[0])); return true; }
        if (is("memset") || is("memcpy") || is("memmove")) {
            const bool set_ = is("memset"), aligned = in.args[0].align >= 4 && (set_ || in.args[1].align >= 4) && in.args[2].local < 0;
            const uint32_t n = in.args[2].local < 0 ? in.args[2].scalars[0][0] : 0;
            if (names_words(in, set_)) {
                const uint32_t to = in.args[0].scalars[0][0], from = in.args[1].scalars[0].empty() ? 0 : in.args[1].scalars[0][0];
                std::vector<std::string> words;
                for (uint32_t i = 0; i < n; i += 4) {
                    if (set_) { words.push_back(num((from & 255) * 0x01010101u)); continue; }
                    words.push_back("t" + std::to_string(temps_++));
                    line("let " + words.back() + " = " + load_part("mb", num(from + i), 4, 4) + ";");
                }
                for (uint32_t i = 0; i < n; i += 4) {
                    const uint32_t mask = n - i < 4 ? ~0u >> (32 - 8 * (n - i)) : ~0u;
                    const std::string at = known_word(to + i);
                    line(at + " = " + (mask == ~0u ? words[i / 4] : "(" + at + " & " + num(~mask) + ") | (" + words[i / 4] + " & " + num(mask) + ")") + ";");
                }
                return true;
            }
            if (aligned && n % 4 == 0 && n <= 64 && (!set_ || in.args[1].local < 0)) {
                const std::string at = read1(in.args[0]);
                std::vector<std::string> words;
                const Space s = set_ ? Space::Memory : space_of(*f_, in.args[1]);
                for (uint32_t i = 0; i < n; i += 4) {
                    if (set_) { words.push_back(num((in.args[1].scalars[0].empty() ? 0 : in.args[1].scalars[0][0]) * 0x01010101u)); continue; }
                    words.push_back("t" + std::to_string(temps_++));
                    line("let " + words.back() + " = " + load_part(s == Space::Memory ? "mb" : s == Space::Constant ? "cb" : "ub", address(read1(in.args[1]), i), 4, 4) + ";");
                }
                for (uint32_t i = 0; i < n; i += 4) line("s_32(" + address(at, i) + ", " + words[i / 4] + ");");
                return true;
            }
            line((set_ ? "fill(" : "copy(") + read1(in.args[0]) + ", " + (set_ ? low(in.args[1]) : read1(in.args[1])) + ", " + low(in.args[2]) + ");");
            return true;
        }
        if (in.args.empty()) { halt(Stop::Unsupported, in.name + " in " + f_->name); return false; }
        const auto from = flat(*in.args[0].type);
        const auto a = read(in.args[0]);
        const auto b = in.args.size() > 1 ? read(in.args[1]) : std::vector<std::string>{};
        std::vector<std::string> r;
        const auto temp = [&](const std::string& v) { const std::string t = "t" + std::to_string(temps_++); line("let " + t + " = " + v + ";"); return t; };
        for (size_t i = 0; i < a.size(); ++i) {
            const Type& t = *from[i];
            const unsigned w = t.width(), n = t.limbs();
            const Type word{.kind = Type::Kind::Int, .bits = 32};
            const std::string y = i < b.size() ? b[i] : "";
            const auto less = [&](bool sign, const std::string& p, const std::string& q) {
                if (w == 1) return sign ? "(" + p + " & !" + q + ")" : "(!" + p + " & " + q + ")";
                const std::string u = sign ? extended(p, t) : p, v = sign ? extended(q, t) : q;
                return n == 1 ? (sign ? "(bitcast<i32>(" + u + ") < bitcast<i32>(" + v + "))" : "(" + u + " < " + v + ")") : pre(t) + (sign ? "_slt(" : "_ult(") + u + ", " + v + ")";
            };
            const auto pick = [&](const std::string& no, const std::string& yes, const std::string& c) { return (n > 2 ? pre(t) + "_sel(" : std::string("select(")) + no + ", " + yes + ", " + c + ")"; };
            const auto math = [&](const char* op, const std::string& p, const std::string& q) {
                if (w == 1) return "(" + p + " != " + q + ")";
                if (n == 1) return masked("(" + p + (op[0] == 'a' ? " + " : op[0] == 's' ? " - " : " * ") + q + ")", t);
                return masked(pre(t) + "_" + op + "(" + p + ", " + q + ")", t);
            };
            if (is("umin") || is("umax")) r.push_back(n == 1 && w > 1 ? (is("umin") ? "min(" : "max(") + a[i] + ", " + y + ")" : is("umin") ? pick(y, a[i], less(false, a[i], y)) : pick(a[i], y, less(false, a[i], y)));
            else if (is("smin") || is("smax")) r.push_back(is("smin") ? pick(y, a[i], less(true, a[i], y)) : pick(a[i], y, less(true, a[i], y)));
            else if (is("abs")) r.push_back(pick(a[i], math("sub", literal({}, t), a[i]), less(true, a[i], literal({}, t))));
            else if (is("ctpop")) r.push_back(w == 1 ? a[i] : words_of(n == 1 ? "countOneBits(" + a[i] + ")" : n == 2 ? temp("countOneBits(" + a[i] + ".x) + countOneBits(" + a[i] + ".y)") : pre(t) + "_pop(" + a[i] + ")", word, t));
            else if (is("cttz")) r.push_back(words_of(n == 1 ? "min(countTrailingZeros(" + a[i] + "), " + num(w) + ")" :
                    n == 2 ? "min(select(countTrailingZeros(" + a[i] + ".x), 32u + countTrailingZeros(" + a[i] + ".y), " + a[i] + ".x == 0u), " + num(w) + ")" : pre(t) + "_ctz(" + a[i] + ", " + num(w) + ")", word, t));
            else if (is("ctlz")) r.push_back(words_of(n == 1 ? "(countLeadingZeros(" + a[i] + ") - " + num(32 - w) + ")" :
                    n == 2 ? "(select(countLeadingZeros(" + a[i] + ".y), 32u + countLeadingZeros(" + a[i] + ".x), " + a[i] + ".y == 0u) - " + num(64 - w) + ")" : pre(t) + "_clz(" + a[i] + ", " + num(w) + ")", word, t));
            else if (is("bswap") && w <= 64) {
                const auto swap = [&](const std::string& v) { return "((" + v + " >> 24u) | ((" + v + " >> 8u) & 65280u) | ((" + v + " << 8u) & 16711680u) | (" + v + " << 24u))"; };
                r.push_back(n == 2 ? "L(" + swap(a[i] + ".y") + ", " + swap(a[i] + ".x") + ")" : w == 32 ? swap(a[i]) : "(" + swap(a[i]) + " >> 16u)");
            } else if (is("bitreverse") && w <= 64) r.push_back(n == 2 ? w == 64 ? "L(reverseBits(" + a[i] + ".y), reverseBits(" + a[i] + ".x))" : "l_shr(L(reverseBits(" + a[i] + ".y), reverseBits(" + a[i] + ".x)), " + num(64 - w) + ")"
                                                                       : "(reverseBits(" + a[i] + ") >> " + num(32 - w) + ")");
            else if ((is("fshl") || is("fshr")) && w > 1) {
                const auto by = read(in.args[2]);
                const std::string k = temp(in.args[2].local < 0 ? num((in.args[2].scalars[i].empty() ? 0 : in.args[2].scalars[i][0]) % w) : "(" + (n == 1 ? by[i] : n == 2 ? by[i] + ".x" : by[i] + "[0]") + " % " + num(w) + ")");
                const std::string left = is("fshl") ? k : temp(num(w) + " - " + k), right = is("fshl") ? temp(num(w) + " - " + k) : k;
                // Shifts by the whole width give 0, which only the ones of several words do by themselves.
                if (n == 1) r.push_back(masked(is("fshl") ? "select((" + a[i] + " << " + left + ") | (" + y + " >> (" + right + " & 31u)), " + a[i] + ", " + k + " == 0u)"
                                                          : "select((" + a[i] + " << (" + left + " & 31u)) | (" + y + " >> " + right + "), " + y + ", " + k + " == 0u)", t));
                else {
                    const std::string u = pre(t) + "_shl(" + a[i] + ", " + left + ")", v = pre(t) + "_shr(" + y + ", " + right + ")";
                    r.push_back(masked(n == 2 ? "(" + u + " | " + v + ")" : pre(t) + "_or(" + u + ", " + v + ")", t));
                }
            } else if (is("usub.sat")) r.push_back(pick(math("sub", a[i], y), literal({}, t), less(false, a[i], y)));
            else if (is("uadd.sat")) {
                const std::string s = temp(math("add", a[i], y));
                std::vector<uint32_t> ones(n, ~0u);
                if (w % 32) ones.back() = (1u << (w % 32)) - 1;
                r.push_back(pick(s, literal(ones, t), less(false, s, a[i])));
            } else if (is("uadd.with.overflow")) { const std::string s = temp(math("add", a[i], y)); r.push_back(s); r.push_back(less(false, s, a[i])); }
            else if (is("usub.with.overflow")) { r.push_back(math("sub", a[i], y)); r.push_back(less(false, a[i], y)); }
            else if (is("umul.with.overflow") && w == 32) { const std::string s = temp("mul_wide(" + a[i] + ", " + y + ")"); r.push_back(s + ".x"); r.push_back("(" + s + ".y != 0u)"); }
            else if (is("umul.with.overflow") && w == 64) {
                const Type four{.kind = Type::Kind::Int, .bits = 128};
                const std::string wide = wtype(four), s = temp("w4_mul(" + wide + "(" + a[i] + ".x, " + a[i] + ".y, 0u, 0u), " + wide + "(" + y + ".x, " + y + ".y, 0u, 0u))");
                r.push_back("L(" + s + "[0], " + s + "[1])");
                r.push_back("((" + s + "[2] | " + s + "[3]) != 0u)");
            } else if (is("vector.reduce.or") || is("vector.reduce.and") || is("vector.reduce.xor") || is("vector.reduce.add")) {
                if (r.empty()) { r.push_back(a[i]); continue; }
                if (is("vector.reduce.add")) r[0] = math("add", r[0], a[i]);
                else {
                    const char* const sign = is("vector.reduce.or") ? " | " : is("vector.reduce.and") ? " & " : w == 1 ? " != " : " ^ ";
                    r[0] = n <= 2 ? "(" + r[0] + sign + a[i] + ")" : pre(t) + (is("vector.reduce.or") ? "_or(" : is("vector.reduce.and") ? "_and(" : "_xor(") + r[0] + ", " + a[i] + ")";
                }
            } else { halt(Stop::Unsupported, in.name + " in " + f_->name); return false; }
        }
        set(in.result, *in.type, r);
        return true;
    }

    // ---- blocks ----
    // WGSL has no goto. A block that only one other leads to is written in that one's place. Other blocks are written behind the
    // block that dominates them, and branches to them set `to` and fall through to there. A block can only be left at its end, so
    // nothing runs in between.
    using Targets = std::set<int>;

    /// Values for the phis of a block, on the way to it.
    void phis(int from, int to) {
        std::vector<std::pair<const Inst*, const Value*>> all;
        std::set<int> written;
        for (const Inst& in : f_->blocks[static_cast<size_t>(to)].insts) {
            if (in.op != "phi") break;
            for (size_t i = 0; i < in.blocks.size(); ++i) if (in.blocks[i] == from) { all.emplace_back(&in, &in.args[i]); break; }
            written.insert(in.result);
        }
        bool crossed = false;
        for (const auto& [in, v] : all) crossed |= v->local >= 0 && v->local != in->result && written.contains(v->local);
        std::vector<std::string> later;
        for (const auto& [in, v] : all) {
            if (v->local == in->result) continue;
            const auto types = flat(*in->type);
            const auto values = read(*v);
            for (size_t i = 0; i < types.size(); ++i) {
                if (v->local < 0 && v->scalars[i].empty()) continue; // Undefined
                std::string value = values[i];
                if (crossed && v->local >= 0) { value = "t" + std::to_string(temps_++); line("let " + value + " = " + values[i] + ";"); }
                later.push_back(local_name(in->result, i, types.size()) + " = " + value + ";");
            }
        }
        for (const std::string& s : later) line(s);
    }

    int parent(int b, bool& behind_loop) const {
        const int d = g_->dominator[static_cast<size_t>(b)];
        behind_loop = false;
        int out = d;
        for (int l = g_->loop[static_cast<size_t>(d)]; l >= 0; l = g_->around[static_cast<size_t>(l)]) {
            if (l != b && !g_->in_loop(b, l)) { out = l; behind_loop = true; }
        }
        return out;
    }
    /// Whether the block is written where its only predecessor branches to it.
    bool inlined(int b) const {
        if (b == 0) return false;
        int ways = 0;
        for (const int p : g_->before[static_cast<size_t>(b)]) if (g_->place[static_cast<size_t>(p)] < g_->place[static_cast<size_t>(b)]) ++ways;
        bool behind = false;
        parent(b, behind);
        return ways == 1 && !behind;
    }

    Targets go(int from, int to) {
        phis(from, to);
        if (inlined(to) && g_->place[static_cast<size_t>(from)] < g_->place[static_cast<size_t>(to)]) return tree(to);
        line("to = " + std::to_string(to) + "u;");
        return {to};
    }

    void children(const std::vector<int>& blocks, Targets& open) {
        for (const int b : blocks) {
            if (!open.contains(b)) continue;
            if (open.size() == 1) { open = tree(b); continue; }
            open.erase(b);
            line("if (to == " + std::to_string(b) + "u) {");
            ++depth_;
            const Targets more = tree(b);
            --depth_;
            line("}");
            open.insert(more.begin(), more.end());
        }
    }
    void declare_phis(const std::vector<int>& blocks) {
        for (const int b : blocks) for (const Inst& in : f_->blocks[static_cast<size_t>(b)].insts) {
            if (in.op != "phi") break;
            if (!outer_[static_cast<size_t>(in.result)]) declare(in.result, *in.type);
        }
    }

    Targets tree(int b) {
        if (!g_->header[static_cast<size_t>(b)]) return block(b);
        if (const auto it = hoisted_.find(b); it != hoisted_.end()) for (const int id : it->second) declare(id, *f_->locals[static_cast<size_t>(id)]);
        const std::vector<int>& behind = behind_[b];
        declare_phis(behind);
        line("loop {");
        ++depth_;
        Targets open = block(b);
        if (open.size() == 1 && open.contains(b)) {} // Without an end
        else if (open.contains(b)) line("if (to != " + std::to_string(b) + "u) { break; }");
        else if (!open.empty()) line("break;");
        --depth_;
        line("}");
        open.erase(b);
        children(behind, open);
        return open;
    }

    Targets block(int b) {
        const std::vector<int>& inside = inside_[b];
        std::vector<int> single;
        for (const int to : g_->next[static_cast<size_t>(b)]) if (inlined(to) && g_->place[static_cast<size_t>(to)] > g_->place[static_cast<size_t>(b)]) single.push_back(to);
        declare_phis(inside);
        declare_phis(single);
        const Block& code = f_->blocks[static_cast<size_t>(b)];
        Targets open;
        for (const Inst& in : code.insts) {
            if (in.op == "phi") continue;
            if (in.op == "ret") {
                if (f_->frame) line("sp = frame;");
                if (in.args.empty()) line("return;");
                else {
                    const auto v = read(in.args[0]);
                    if (v.size() == 1) line("return " + v[0] + ";");
                    else {
                        std::string s = "return " + returned_ + "(";
                        for (size_t i = 0; i < v.size(); ++i) s += (i ? ", " : "") + v[i];
                        line(s + ");");
                    }
                }
                return {};
            }
            if (in.op == "br" && (in.args.empty() || in.blocks[0] == in.blocks[1])) { open = go(b, in.blocks[0]); break; }
            if (in.op == "br") {
                line("if (" + read1(in.args[0]) + ") {");
                ++depth_;
                open = go(b, in.blocks[0]);
                --depth_;
                line("} else {");
                ++depth_;
                const Targets other = go(b, in.blocks[1]);
                --depth_;
                line("}");
                open.insert(other.begin(), other.end());
                break;
            }
            if (in.op == "switch") {
                const Type& t = *in.args[0].type;
                std::map<int, std::vector<size_t>> cases;
                for (size_t i = 1; i < in.args.size(); ++i) if (in.blocks[i] != in.blocks[0]) cases[in.blocks[i]].push_back(i);
                const std::string v = read1(in.args[0]);
                const bool real = t.limbs() == 1 && t.width() > 1;
                if (real) { line("switch (" + v + ") {"); ++depth_; }
                size_t closing = 0;
                for (const auto& [to, which] : cases) {
                    std::string s;
                    for (const size_t i : which) {
                        const std::string c = literal(in.args[i].scalars[0], t);
                        s += real ? (s.empty() ? "" : ", ") + c : (s.empty() ? "" : " || ") + (t.width() == 1 ? "(" + v + " == " + c + ")" : pre(t) + "_eq(" + v + ", " + c + ")");
                    }
                    line(real ? "case " + s + ": {" : "if (" + s + ") {");
                    ++depth_;
                    const Targets more = go(b, to);
                    --depth_;
                    line(real ? "}" : "} else {");
                    if (!real) { ++closing; ++depth_; }
                    open.insert(more.begin(), more.end());
                }
                if (real) { line("default: {"); ++depth_; }
                const Targets more = go(b, in.blocks[0]);
                open.insert(more.begin(), more.end());
                if (real) { --depth_; line("}"); --depth_; line("}"); }
                for (; closing; --closing) { --depth_; line("}"); }
                break;
            }
            if (!inst(in)) return {};
            if (in.op == "invoke") { open = go(b, in.blocks[0]); break; }
        }
        children(inside, open);
        return open;
    }

    std::string function(const Function& f) {
        f_ = &f;
        const Graph graph(f);
        g_ = &graph;
        text_.clear();
        depth_ = 0;
        temps_ = 0;
        inside_.clear(); behind_.clear(); hoisted_.clear();
        outer_.assign(f.locals.size(), 0);
        for (const int b : graph.order) {
            if (b == 0 || inlined(b)) continue;
            bool behind = false;
            const int p = parent(b, behind);
            (behind ? behind_ : inside_)[p].push_back(b);
        }
        // Values that leave their loop
        std::vector<int> home(f.locals.size(), -1);
        for (const int b : graph.order) for (const Inst& in : f.blocks[static_cast<size_t>(b)].insts) if (in.result >= 0) home[static_cast<size_t>(in.result)] = b;
        std::set<int> phi_results;
        const auto used = [&](const Value& v, int at) {
            if (v.local < 0 || home[static_cast<size_t>(v.local)] < 0) return;
            const int from = home[static_cast<size_t>(v.local)];
            int front = -1;
            for (int l = graph.loop[static_cast<size_t>(from)]; l >= 0; l = graph.around[static_cast<size_t>(l)]) if (!graph.in_loop(at, l)) front = l;
            if (front >= 0) leaving_[v.local] = leaving_.contains(v.local) && graph.place[static_cast<size_t>(leaving_[v.local])] < graph.place[static_cast<size_t>(front)] ? leaving_[v.local] : front;
        };
        leaving_.clear();
        for (const int b : graph.order) for (const Inst& in : f.blocks[static_cast<size_t>(b)].insts) {
            for (size_t i = 0; i < in.args.size(); ++i) used(in.args[i], in.op == "phi" ? in.blocks[i] : b);
            if (in.op == "phi") phi_results.insert(in.result);
        }
        for (const auto& [id, front] : leaving_) {
            // The phis of the first block of a loop are declared in front of it anyway.
            if (phi_results.contains(id) && home[static_cast<size_t>(id)] == front) continue;
            outer_[static_cast<size_t>(id)] = 1;
            hoisted_[front].push_back(id);
        }
        if (graph.header[0]) throw Error("the first block of " + f.name + " is in a loop");

        const auto types = flat(*f.result);
        returned_ = types.empty() ? "" : types.size() == 1 ? wtype(*types[0]) : "R" + std::to_string(ids_.at({&f, level_}));
        std::string head;
        if (types.size() > 1) {
            head += "struct " + returned_ + " {";
            for (size_t i = 0; i < types.size(); ++i) head += (i ? ", " : " ") + std::string("m") + std::to_string(i) + ": " + wtype(*types[i]);
            head += " }\n";
        }
        if (!types.empty()) head += "fn none_" + fname(f) + "() -> " + returned_ + " { var r: " + returned_ + "; return r; }\n";
        head += "// " + f.name + (level_ ? " (copy " + std::to_string(level_ + 1) + ")" : "") + "\nfn " + fname(f) + "(";
        bool first = true;
        for (const int p : f.params) {
            const auto parts = flat(*f.locals[static_cast<size_t>(p)]);
            for (size_t i = 0; i < parts.size(); ++i) { head += (first ? "" : ", ") + local_name(p, i, parts.size()) + ": " + wtype(*parts[i]); first = false; }
        }
        head += ")" + (returned_.empty() ? "" : " -> " + returned_) + " {\n  var to = 0u;\n";
        if (f.frame) head += "  let frame = sp;\n  sp = frame + " + num((f.frame + 15) / 16 * 16) + ";\n  if (sp > arrayLength(&mem) / P.n * 4u) { halt(4u, 1u); return" + (returned_.empty() ? "" : " none_" + fname(f) + "()") + "; }\n";
        const Targets open = tree(0);
        if (!open.empty()) throw Error("a branch without its target in " + f.name);
        // The end can't be reached, but the language wants a return there unless it is one.
        const size_t last = text_.rfind('\n', text_.size() - 2);
        if (!returned_.empty() && !std::string_view(text_).substr(last == std::string::npos ? 0 : last + 1).starts_with(" return")) line("return none_" + fname(f) + "();");
        return head + text_ + "}\n";
    }
    std::map<int, int> leaving_;
};

} // namespace

Shader to_wgsl(const Module& m, const std::string& function, const Memory& start, int copies, std::vector<uint32_t> registers, unsigned workgroup_size) {
    std::ranges::sort(registers);
    return Writer(m, function, start.bytes, copies, std::move(registers), workgroup_size).run();
}

} // namespace velosim::gpu::ir
