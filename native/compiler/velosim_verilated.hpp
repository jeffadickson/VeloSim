// velosim_verilated.hpp - Verilator-compatible runtime for velosim_cc models.
// Provides VerilatedContext / Verilated / VerilatedVpi / VerilatedVcdC, an IEEE 1364/1800 VPI subset that reads and
// writes live model memory (arbitrary widths), and a zero-overhead "fast" C ABI (velosim_fast_*).
// Self-contained C++20; works with Clang, GCC and MSVC. Do not edit: emitted by velosim_cc.
#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <deque>
#include <format>
#include <initializer_list>
#include <functional>
#include <limits>
#include <memory>
#include <numeric>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#if defined(_WIN32)
#define VS_VPI_EXPORT __declspec(dllexport)
#else
#define VS_VPI_EXPORT __attribute__((visibility("default")))
#endif

#include "velosim_vpi_decls.h"

// Embedded HeapForge static_indexed_heap (bounded, stable D-ary indexed min-heap from J:/dev/HeapForge).
namespace heapforge {
enum class [[nodiscard]] status { ok, empty, full, invalid_handle, counter_exhausted, invalid_owner };
class ownership_domain {
  std::uint64_t next_;
public:
  ownership_domain() noexcept : next_(1) {}
  ownership_domain(const ownership_domain&) = delete;
  ownership_domain& operator=(const ownership_domain&) = delete;
  [[nodiscard]] std::uint64_t acquire() noexcept {
    if (next_ == 0) return 0;
    const auto r = next_;
    next_ = next_ == UINT64_MAX ? 0 : next_ + 1;
    return r;
  }
};
template<class P> struct less {
  constexpr bool operator()(const P& a, const P& b) const noexcept(noexcept(a < b)) { return a < b; }
};
template<class T, class P, std::size_t N, std::size_t D = 4, bool Stable = true,
         class Compare = less<P>, class Counter = std::uint64_t>
class static_indexed_heap {
public:
  class handle_type {
    friend class static_indexed_heap;
    std::uint64_t owner_, generation_;
    std::size_t slot_;
    ownership_domain* domain_;
    handle_type(std::uint64_t o, std::uint64_t g, std::size_t s, ownership_domain* d) noexcept
      : owner_(o), generation_(g), slot_(s), domain_(d) {}
  public:
    handle_type() noexcept : owner_(0), generation_(0), slot_(N), domain_(nullptr) {}
  };
private:
  struct slot { T value; P priority; Counter generation, sequence; std::size_t position; };
  std::array<slot, N> slots_;
  std::array<std::size_t, N> order_, free_;
  std::size_t size_, free_count_;
  std::uint64_t owner_;
  ownership_domain* domain_;
  Counter sequence_;
  static constexpr auto counter_max = static_cast<Counter>(-1);
  Compare compare_;
  bool before(std::size_t a, std::size_t b) const noexcept {
    if (compare_(slots_[a].priority, slots_[b].priority)) return true;
    if constexpr (Stable) return !compare_(slots_[b].priority, slots_[a].priority) && slots_[a].sequence < slots_[b].sequence;
    return false;
  }
  void exchange(std::size_t a, std::size_t b) noexcept {
    const auto t = order_[a]; order_[a] = order_[b]; order_[b] = t;
    slots_[order_[a]].position = a; slots_[order_[b]].position = b;
  }
  void up(std::size_t i) noexcept {
    while (i > 0) { const auto p = (i - 1) / D; if (!before(order_[i], order_[p])) break; exchange(i, p); i = p; }
  }
  void down(std::size_t i) noexcept {
    while (i < size_) {
      const auto first = i * D + 1; if (first >= size_) break;
      auto best = first;
      const auto count = (size_ - first < D) ? size_ - first : D;
      for (std::size_t k = 1; k < count; ++k) if (before(order_[first + k], order_[best])) best = first + k;
      if (!before(order_[best], order_[i])) break;
      exchange(i, best); i = best;
    }
  }
  void repair(std::size_t i) noexcept { if (i > 0 && before(order_[i], order_[(i - 1) / D])) up(i); else down(i); }
public:
  explicit static_indexed_heap(ownership_domain& od) noexcept
    : slots_(), order_(), free_(), size_(0), free_count_(N), owner_(od.acquire()), domain_(&od), sequence_(0), compare_() {
    for (std::size_t i = 0; i < N; ++i) { free_[i] = N - 1 - i; slots_[i].generation = 1; slots_[i].position = N; }
  }
  [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
  [[nodiscard]] bool full() const noexcept { return size_ == N; }
  [[nodiscard]] bool contains(handle_type h) const noexcept {
    return owner_ != 0 && h.domain_ == domain_ && h.owner_ == owner_ && h.slot_ < N &&
           slots_[h.slot_].position < N && slots_[h.slot_].generation == h.generation_;
  }
  status try_push(T value, P priority, handle_type& out) noexcept {
    if (owner_ == 0) return status::invalid_owner;
    if (full()) return status::full;
    if constexpr (Stable) { if (sequence_ == counter_max) return status::counter_exhausted; }
    auto s = free_[--free_count_];
    slots_[s].value = value; slots_[s].priority = priority; slots_[s].sequence = sequence_;
    if constexpr (Stable) ++sequence_;
    slots_[s].position = size_; order_[size_++] = s; up(size_ - 1);
    out = handle_type(owner_, slots_[s].generation, s, domain_);
    return status::ok;
  }
  status try_peek(T& value, P& priority) const noexcept {
    if (empty()) return status::empty;
    value = slots_[order_[0]].value; priority = slots_[order_[0]].priority;
    return status::ok;
  }
  status try_erase(handle_type h) noexcept {
    if (!contains(h)) return status::invalid_handle;
    slot& s = slots_[h.slot_];
    if (s.generation == counter_max) return status::counter_exhausted;
    const auto i = s.position; --size_;
    if (i < size_) { order_[i] = order_[size_]; slots_[order_[i]].position = i; repair(i); }
    s.position = N; ++s.generation; free_[free_count_++] = h.slot_;
    return status::ok;
  }
  status try_pop(T& value, P& priority) noexcept {
    if (empty()) return status::empty;
    const auto s = order_[0];
    if (slots_[s].generation == counter_max) return status::counter_exhausted;
    const T v = slots_[s].value; const P p = slots_[s].priority;
    const status r = try_erase(handle_type(owner_, slots_[s].generation, s, domain_));
    if (r == status::ok) { value = v; priority = p; }
    return r;
  }
  status try_clear() noexcept {
    while (size_ > 0) { auto s = order_[--size_]; ++slots_[s].generation; slots_[s].position = N; free_[free_count_++] = s; }
    return status::ok;
  }
};
} // namespace heapforge


// ---------------------------------------------------------------------------------------------------------------
// Verilated context
// ---------------------------------------------------------------------------------------------------------------
class VerilatedContext {
public:
    VerilatedContext() = default;
    VerilatedContext(const VerilatedContext&) = delete;
    VerilatedContext& operator=(const VerilatedContext&) = delete;
    void commandArgs(int argc, const char* const* argv) {
        args_.clear();
        for (int i = 0; i < argc; ++i) args_.emplace_back(argv[i] ? argv[i] : "");
        argv_.clear();
        for (auto& s : args_) argv_.push_back(s.data());
        argv_.push_back(nullptr);
    }
    void commandArgs(int argc, char** argv) { commandArgs(argc, const_cast<const char* const*>(argv)); }
    // $test$plusargs: true if some "+<prefix>..." argument is present.
    bool testPlusarg(const char* prefix) const {
        const std::string want = std::string("+") + prefix;
        for (const auto& a : args_) if (a.compare(0, want.size(), want) == 0) return true;
        return false;
    }
    uint64_t time() const { return time_; }
    void time(uint64_t t) { time_ = t; }
    void timeInc(uint64_t d) { time_ += d; }
    bool gotFinish() const { return finish_; }
    void gotFinish(bool v) { finish_ = v; }
    void traceEverOn(bool v) { trace_on_ = v; }
    bool traceEverOn() const { return trace_on_; }
    int timeprecision() const { return prec_; }
    void timeprecision(int p) { prec_ = p; }
    int timeunit() const { return prec_; }
    void timeunit(int) {}
    void randReset(int) {}
    void randSeed(int) {}
    void debug(int) {}
    void calcUnusedSigs(bool) {}
    void fatalOnError(bool) {}
    void errorLimit(int) {}
    void assertOn(bool) {}
    int argc() const { return static_cast<int>(args_.size()); }
    char** argv() { return argv_.empty() ? nullptr : argv_.data(); }
private:
    uint64_t time_ = 0;
    bool finish_ = false, trace_on_ = false;
    int prec_ = -12;
    std::vector<std::string> args_;
    std::vector<char*> argv_;
};

struct Verilated {
    static VerilatedContext* defaultContextp() { static VerilatedContext ctx; return &ctx; }
    static void commandArgs(int argc, const char* const* argv) { defaultContextp()->commandArgs(argc, argv); }
    static void commandArgs(int argc, char** argv) { defaultContextp()->commandArgs(argc, argv); }
    static bool gotFinish() { return defaultContextp()->gotFinish(); }
    static void gotFinish(bool v) { defaultContextp()->gotFinish(v); }
    static void traceEverOn(bool v) { defaultContextp()->traceEverOn(v); }
    static void randReset(int) {}
    static void randSeed(int) {}
    static void debug(int) {}
    static void mkdir(const char*) {}
    static void runFlushCallbacks() {}
    static void runExitCallbacks() {}
};

// ---------------------------------------------------------------------------------------------------------------
// Signal registry (live model memory)
// ---------------------------------------------------------------------------------------------------------------
namespace vsim_rt {

struct ScopeDesc { std::string name, full, def; int32_t parent = -1; bool is_pkg = false; };
struct SigDesc { std::string name, full; int32_t scope = 0; void* ptr = nullptr; uint32_t width = 1; int32_t dir = 0, left = 0, right = 0; bool sgn = false, has_range = false; void* b_ptr = nullptr; bool dirty_w = false; bool is_param = false; int kind = 0; std::string* str_ptr = nullptr; std::string str_val; bool has_str = false; bool forced = false; std::vector<uint64_t> force_a, force_b; std::vector<std::pair<int32_t, int32_t>> packed_ranges; };
struct ArrDesc { std::string name, full; int32_t scope = 0; void* base = nullptr; uint32_t ew = 1, stride = 1; int64_t lo = 0, depth = 0; int64_t left = INT64_MIN, right = 0; bool sgn = false; uint32_t b_offset = 0; };

struct View { void* ptr = nullptr; uint32_t width = 1; bool sgn = false; void* b_ptr = nullptr; bool dirty_w = false; };
// Set when a host write lands on a signal the model does not already track as an input; the model re-runs its combinational logic.
inline bool g_dirty = true;

inline uint32_t nwords(uint32_t w) { return (w + 63u) >> 6; }
inline uint64_t mask64(uint32_t w) { return w >= 64u ? ~0ULL : ((1ULL << w) - 1ULL); }
inline uint32_t stride_of(uint32_t w) { return w <= 8 ? 1u : w <= 16 ? 2u : w <= 32 ? 4u : w <= 64 ? 8u : nwords(w) * 8u; }

inline void v_read(const View& v, uint64_t* out) {
    if (v.b_ptr) { const uint32_t n = nwords(v.width); const uint64_t* pa = static_cast<const uint64_t*>(v.ptr); const uint64_t* pb = static_cast<const uint64_t*>(v.b_ptr); for (uint32_t i = 0; i < n; ++i) out[i] = pa[i] & ~pb[i]; return; }
    if (v.width <= 8) out[0] = *static_cast<const uint8_t*>(v.ptr);
    else if (v.width <= 16) { uint16_t x; std::memcpy(&x, v.ptr, 2); out[0] = x; }
    else if (v.width <= 32) { uint32_t x; std::memcpy(&x, v.ptr, 4); out[0] = x; }
    else if (v.width <= 64) { uint64_t x; std::memcpy(&x, v.ptr, 8); out[0] = x; }
    else std::memcpy(out, v.ptr, nwords(v.width) * 8u);
}
inline uint64_t v_read64(const View& v) {
    if (v.b_ptr) return *static_cast<const uint64_t*>(v.ptr) & ~*static_cast<const uint64_t*>(v.b_ptr);
    if (v.width <= 8) return *static_cast<const uint8_t*>(v.ptr);
    uint64_t t[1]; if (v.width <= 64) { v_read(v, t); return t[0]; }
    uint64_t x; std::memcpy(&x, v.ptr, 8); return x;
}
inline void v_write(const View& v, const uint64_t* in) {
    if (v.dirty_w) g_dirty = true;
    if (v.b_ptr) {
        const uint32_t n = nwords(v.width); uint64_t* pa = static_cast<uint64_t*>(v.ptr); uint64_t* pb = static_cast<uint64_t*>(v.b_ptr);
        const uint64_t tm = (v.width % 64u) ? mask64(v.width % 64u) : ~0ULL;
        for (uint32_t i = 0; i < n; ++i) { pa[i] = in[i]; pb[i] = 0; }
        pa[n - 1] &= tm;
        return;
    }
    if (v.width <= 64) {
        const uint64_t x = in[0] & mask64(v.width);
        if (v.width <= 8) *static_cast<uint8_t*>(v.ptr) = static_cast<uint8_t>(x);
        else if (v.width <= 16) { uint16_t y = static_cast<uint16_t>(x); std::memcpy(v.ptr, &y, 2); }
        else if (v.width <= 32) { uint32_t y = static_cast<uint32_t>(x); std::memcpy(v.ptr, &y, 4); }
        else std::memcpy(v.ptr, &x, 8);
    } else {
        const uint32_t n = nwords(v.width);
        uint64_t* d = static_cast<uint64_t*>(v.ptr);
        for (uint32_t i = 0; i + 1 < n; ++i) d[i] = in[i];
        d[n - 1] = in[n - 1] & ((v.width % 64u) ? mask64(v.width % 64u) : ~0ULL);
    }
}

// Four-state access: a = value/X plane, b = unknown/Z plane (0=(0,0) 1=(1,0) Z=(0,1) X=(1,1)). Two-state signals read b = 0.
inline void v_read_ab(const View& v, uint64_t* a, uint64_t* b) {
    const uint32_t n = nwords(v.width);
    if (!v.b_ptr) { v_read(v, a); for (uint32_t i = 0; i < n; ++i) b[i] = 0; return; }
    std::memcpy(a, v.ptr, n * 8u); std::memcpy(b, v.b_ptr, n * 8u);
}
// Small fixed-size plane buffers keep common (<= 512-bit) accesses off the heap.
struct Planes {
    uint64_t sa[8] = {}, sb[8] = {};
    std::vector<uint64_t> ha, hb;
    uint64_t* a; uint64_t* b;
    explicit Planes(uint32_t n) { if (n <= 8) { a = sa; b = sb; } else { ha.assign(n, 0); hb.assign(n, 0); a = ha.data(); b = hb.data(); } }
};
inline void v_write_ab(const View& v, const uint64_t* a, const uint64_t* b) {
    if (v.dirty_w) g_dirty = true;
    const uint32_t n = nwords(v.width);
    if (!v.b_ptr) { Planes t(n); for (uint32_t i = 0; i < n; ++i) t.a[i] = a[i] & ~b[i]; v_write(v, t.a); return; }
    const uint64_t tm = (v.width % 64u) ? mask64(v.width % 64u) : ~0ULL;
    uint64_t* pa = static_cast<uint64_t*>(v.ptr); uint64_t* pb = static_cast<uint64_t*>(v.b_ptr);
    for (uint32_t i = 0; i < n; ++i) { pa[i] = a[i]; pb[i] = b[i]; }
    pa[n - 1] &= tm; pb[n - 1] &= tm;
}
inline View view_of(const SigDesc& s) { View v; v.ptr = s.ptr; v.width = s.width; v.sgn = s.sgn; v.b_ptr = s.b_ptr; v.dirty_w = s.dirty_w; return v; }

// ---------------------------------------------------------------------------------------------------------------
// $display / $write formatting (IEEE 1800 subset: %d %u %x %h %b %o %c %s %t %m %%, widths, bare arguments)
// ---------------------------------------------------------------------------------------------------------------
struct FmtArg {
    enum Kind { S, R, U, W } k = U;
    const char* s = nullptr; std::string r; uint64_t u = 0; const uint64_t* p = nullptr; uint32_t w = 0; bool sg = false;
    static FmtArg str(const char* x) { FmtArg a; a.k = S; a.s = x; return a; }
    static FmtArg raw_str(std::string x) { FmtArg a; a.k = R; a.r = std::move(x); return a; }
    static FmtArg u64(uint64_t v, uint32_t w, bool sg) { FmtArg a; a.k = U; a.u = v; a.w = w; a.sg = sg; return a; }
    static FmtArg wide(const uint64_t* p, uint32_t w, bool sg) { FmtArg a; a.k = W; a.p = p; a.w = w; a.sg = sg; return a; }
};
inline std::string fmt_unescape(const char* s) {
    std::string o;
    for (; *s; ++s) {
        if (*s == '\\' && s[1]) {
            ++s;
            switch (*s) { case 'n': o += '\n'; break; case 't': o += '\t'; break; case '\\': o += '\\'; break; case '"': o += '"'; break; case 'r': o += '\r'; break; default: o += '\\'; o += *s; }
        } else o += *s;
    }
    return o;
}
inline std::string fmt_digits(const FmtArg& a, char spec, bool minw, int width) {
    const uint32_t w = a.w ? a.w : 1;
    std::vector<uint64_t> v((w + 63) / 64, 0);
    if (a.k == FmtArg::U) v[0] = a.u; else for (size_t i = 0; i < v.size(); ++i) v[i] = a.p[i];
    if (w % 64) v.back() &= (1ULL << (w % 64)) - 1ULL;
    std::string r;
    if (spec == 'd' || spec == 'u') {
        bool neg = false;
        if (spec == 'd' && a.sg && ((v[(w - 1) / 64] >> ((w - 1) % 64)) & 1ULL)) {
            neg = true; uint64_t carry = 1;
            for (auto& x : v) { uint64_t nx = ~x + carry; carry = (carry && nx == 0) ? 1 : 0; x = nx; }
            if (w % 64) v.back() &= (1ULL << (w % 64)) - 1ULL;
        }
        std::vector<uint64_t> t = v;
        for (;;) {
            bool zero = true; unsigned __int128 rem = 0;
            for (size_t i = t.size(); i-- > 0;) { unsigned __int128 cur = (rem << 64) | t[i]; t[i] = static_cast<uint64_t>(cur / 10); rem = cur % 10; if (t[i]) zero = false; }
            r.insert(r.begin(), static_cast<char>('0' + static_cast<int>(rem)));
            if (zero) break;
        }
        if (neg) r.insert(r.begin(), '-');
        size_t maxd = static_cast<size_t>(w * 0.30103) + 1 + (spec == 'd' && a.sg ? 1 : 0);
        size_t tgt = minw ? 0 : (width > 0 ? static_cast<size_t>(width) : maxd);
        if (r.size() < tgt) r.insert(0, tgt - r.size(), ' ');
        return r;
    }
    const int bits = spec == 'b' ? 1 : spec == 'o' ? 3 : 4;
    const char* dig = "0123456789abcdef";
    size_t nd = (w + bits - 1) / bits;
    for (size_t d = 0; d < nd; ++d) {
        uint32_t lo = static_cast<uint32_t>(d * bits); unsigned x = 0;
        for (int b = 0; b < bits; ++b) { uint32_t bi = lo + b; if (bi < w && ((v[bi / 64] >> (bi % 64)) & 1ULL)) x |= 1u << b; }
        r.insert(r.begin(), dig[x]);
    }
    if (minw) { size_t i = 0; while (i + 1 < r.size() && r[i] == '0') ++i; r.erase(0, i); }
    else if (width > 0 && r.size() < static_cast<size_t>(width)) r.insert(0, static_cast<size_t>(width) - r.size(), '0');
    return r;
}
inline void sv_print(bool nl, char radix, std::initializer_list<FmtArg> list, uint64_t now = 0) {
    std::vector<FmtArg> args(list);
    std::string out;
    size_t i = 0;
    auto bare = [&](const FmtArg& a) {
        if (a.k == FmtArg::S) out += fmt_unescape(a.s);
        else if (a.k == FmtArg::R) out += a.r;
        else out += fmt_digits(a, radix, radix != 'd', 0);
    };
    if (!args.empty() && args[0].k == FmtArg::S) {
        const std::string f = fmt_unescape(args[0].s);
        i = 1;
        for (size_t c = 0; c < f.size(); ++c) {
            if (f[c] != '%') { out += f[c]; continue; }
            ++c; if (c >= f.size()) break;
            if (f[c] == '%') { out += '%'; continue; }
            bool minw = false; int width = 0;
            if (f[c] == '0') { minw = true; ++c; }
            while (c < f.size() && f[c] >= '0' && f[c] <= '9') { width = width * 10 + (f[c] - '0'); ++c; }
            if (c >= f.size()) break;
            char sp = static_cast<char>(std::tolower(static_cast<unsigned char>(f[c])));
            if (sp == 'm') { out += "TOP"; continue; }
            if (i >= args.size()) { continue; }
            const FmtArg& a = args[i++];
            if (sp == 'h') sp = 'x';
            switch (sp) {
                case 'd': case 'u': case 'x': case 'b': case 'o':
                    if (a.k == FmtArg::S) out += fmt_unescape(a.s); else if (a.k == FmtArg::R) out += a.r; else out += fmt_digits(a, sp, minw, width);
                    break;
                case 't': { FmtArg t = FmtArg::u64(a.k == FmtArg::S ? now : a.u, 64, false); out += fmt_digits(t, 'd', true, 0); break; }
                case 'c': out += static_cast<char>(a.k == FmtArg::S ? a.s[0] : a.k == FmtArg::R ? (a.r.empty() ? '\0' : a.r[0]) : (a.u & 0xff)); break;
                case 's':
                    if (a.k == FmtArg::S) out += fmt_unescape(a.s);
                    else if (a.k == FmtArg::R) out += a.r;
                    else { const uint32_t nb = (a.w + 7) / 8; for (uint32_t bI = nb; bI-- > 0;) { uint64_t word = a.k == FmtArg::U ? a.u : a.p[bI / 8]; char ch = static_cast<char>((word >> ((bI % 8) * 8)) & 0xff); if (ch) out += ch; } }
                    break;
                case 'f': case 'g': case 'e': {
                    const double dv = std::bit_cast<double>(a.u);
                    out += (sp == 'f') ? std::format("{:f}", dv) : (sp == 'e') ? std::format("{:e}", dv) : std::format("{:g}", dv);
                    break;
                }
                default: out += "%"; out += f[c]; break;
            }
        }
    }
    for (; i < args.size(); ++i) { if (i > 0 && !out.empty() && args[i].k != FmtArg::S) out += ' '; bare(args[i]); }
    if (nl) out += '\n';
    std::fwrite(out.data(), 1, out.size(), stdout);
}

// ---------------------------------------------------------------------------------------------------------------
inline uint64_t sv_popcnt(uint64_t x) { return static_cast<uint64_t>(std::popcount(x)); }
inline uint64_t sv_clog2(uint64_t x) { return x <= 1ULL ? 0ULL : static_cast<uint64_t>(std::bit_width(x - 1ULL)); }
inline std::mt19937_64& sv_rng() { static std::mt19937_64 rng(0x9e3779b97f4a7c15ULL); return rng; }
inline void sv_srandom(uint64_t seed) { sv_rng().seed(seed); }
inline uint64_t sv_rand() { return sv_rng()(); }
inline uint64_t sv_urandom_range(uint64_t hi, uint64_t lo) {
    if (lo > hi) std::swap(lo, hi);
    return std::uniform_int_distribution<uint64_t>(lo, hi)(sv_rng());
}
inline int64_t sv_dist_uniform(int64_t lo, int64_t hi) {
    if (lo > hi) std::swap(lo, hi);
    return std::uniform_int_distribution<int64_t>(lo, hi)(sv_rng());
}
inline int64_t sv_dist_normal(double mean, double stddev) {
    return static_cast<int64_t>(std::llround(std::normal_distribution<double>(mean, stddev > 0.0 ? stddev : 1.0)(sv_rng())));
}
inline int64_t sv_dist_poisson(double mean) {
    return static_cast<int64_t>(std::poisson_distribution<int64_t>(mean > 0.0 ? mean : 1.0)(sv_rng()));
}
inline int64_t sv_dist_exponential(double mean) {
    return static_cast<int64_t>(std::llround(std::exponential_distribution<double>(mean > 0.0 ? 1.0 / mean : 1.0)(sv_rng())));
}
inline int64_t sv_dist_chi_square(double dof) {
    return static_cast<int64_t>(std::llround(std::chi_squared_distribution<double>(dof > 0.0 ? dof : 1.0)(sv_rng())));
}
inline int64_t sv_dist_t(double dof) {
    return static_cast<int64_t>(std::llround(std::student_t_distribution<double>(dof > 0.0 ? dof : 1.0)(sv_rng())));
}
inline uint64_t sv_rtoi(uint64_t bits) {
    const double d = std::bit_cast<double>(bits);
    return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(d))) & 0xffffffffULL;
}
inline uint64_t sv_itor(int64_t v) { return std::bit_cast<uint64_t>(static_cast<double>(v)); }

// Fast <charconv>-backed SV packed-string / std::string conversion helpers
inline std::string sv_u64_to_str(uint64_t v) {
    std::string s;
    for (int i = 7; i >= 0; --i) {
        const char ch = static_cast<char>((v >> (i * 8)) & 0xffu);
        if (ch) s.push_back(ch);
    }
    return s;
}
inline uint64_t sv_str_to_u64(std::string_view s) {
    uint64_t v = 0;
    const size_t start = s.size() > 8 ? s.size() - 8 : 0;
    for (size_t i = start; i < s.size(); ++i) v = (v << 8) | static_cast<uint8_t>(s[i]);
    return v;
}
inline int64_t sv_str_parse_int(std::string_view s, int base) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    std::string clean;
    clean.reserve(s.size());
    for (char c : s) if (c != '_') clean.push_back(c);
    int64_t val = 0;
    std::from_chars(clean.data(), clean.data() + clean.size(), val, base);
    return val;
}
inline int64_t sv_str_atoi(uint64_t v) { return sv_str_parse_int(sv_u64_to_str(v), 10); }
inline int64_t sv_str_atohex(uint64_t v) { return sv_str_parse_int(sv_u64_to_str(v), 16); }
inline int64_t sv_str_atobin(uint64_t v) { return sv_str_parse_int(sv_u64_to_str(v), 2); }
inline int64_t sv_str_atooct(uint64_t v) { return sv_str_parse_int(sv_u64_to_str(v), 8); }
inline int64_t sv_str_atoi(std::string_view s) { return sv_str_parse_int(s, 10); }
inline int64_t sv_str_atohex(std::string_view s) { return sv_str_parse_int(s, 16); }
inline int64_t sv_str_atobin(std::string_view s) { return sv_str_parse_int(s, 2); }
inline int64_t sv_str_atooct(std::string_view s) { return sv_str_parse_int(s, 8); }
inline uint64_t sv_str_atoreal(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    std::string clean;
    for (char c : s) if (c != '_') clean.push_back(c);
    double val = 0.0;
    std::from_chars(clean.data(), clean.data() + clean.size(), val);
    return std::bit_cast<uint64_t>(val);
}
inline std::string sv_str_toupper_s(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}
inline std::string sv_str_tolower_s(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}
inline std::string sv_str_substr_s(std::string_view s, int64_t i, int64_t j) {
    if (i < 0 || j < i || static_cast<size_t>(j) >= s.size()) return {};
    return std::string(s.substr(static_cast<size_t>(i), static_cast<size_t>(j - i + 1)));
}
inline uint64_t sv_str_getc_s(std::string_view s, int64_t i) {
    if (i < 0 || static_cast<size_t>(i) >= s.size()) return 0ULL;
    return static_cast<uint8_t>(s[static_cast<size_t>(i)]);
}
inline void sv_str_putc_s(std::string& s, int64_t i, uint64_t c) {
    if (i >= 0 && static_cast<size_t>(i) < s.size() && (c & 0xffu) != 0) s[static_cast<size_t>(i)] = static_cast<char>(c & 0xffu);
}
inline void sv_str_itoa_s(std::string& s, int64_t v) { s = std::format("{}", v); }
inline void sv_str_hextoa_s(std::string& s, uint64_t v) { s = std::format("{:x}", v); }
inline void sv_str_octtoa_s(std::string& s, uint64_t v) { s = std::format("{:o}", v); }
inline void sv_str_bintoa_s(std::string& s, uint64_t v) { s = std::format("{:b}", v); }
inline void sv_str_realtoa_s(std::string& s, uint64_t bits) { s = std::format("{:g}", std::bit_cast<double>(bits)); }
inline std::string sv_str_rep_s(std::string_view s, uint64_t n) {
    std::string out; out.reserve(s.size() * static_cast<size_t>(n));
    for (uint64_t i = 0; i < n; ++i) out.append(s);
    return out;
}
inline int64_t sv_str_compare(std::string_view a, std::string_view b) {
    const int c = a.compare(b);
    return c < 0 ? -1 : c > 0 ? 1 : 0;
}
inline int64_t sv_str_icompare(std::string_view a, std::string_view b) {
    const int c = sv_str_tolower_s(std::string(a)).compare(sv_str_tolower_s(std::string(b)));
    return c < 0 ? -1 : c > 0 ? 1 : 0;
}
inline uint64_t sv_str_toupper(uint64_t v) { return sv_str_to_u64(sv_str_toupper_s(sv_u64_to_str(v))); }
inline uint64_t sv_str_tolower(uint64_t v) { return sv_str_to_u64(sv_str_tolower_s(sv_u64_to_str(v))); }
inline uint64_t sv_str_substr(uint64_t v, int64_t i, int64_t j) { return sv_str_to_u64(sv_str_substr_s(sv_u64_to_str(v), i, j)); }
inline int64_t sv_str_compare(uint64_t a, uint64_t b) { return sv_str_compare(sv_u64_to_str(a), sv_u64_to_str(b)); }
inline int64_t sv_str_icompare(uint64_t a, uint64_t b) { return sv_str_icompare(sv_u64_to_str(a), sv_u64_to_str(b)); }
inline std::string sv_format_str(std::initializer_list<FmtArg> list, uint64_t now = 0) {
    std::vector<FmtArg> args(list);
    std::string out;
    size_t i = 0;
    if (!args.empty() && args[0].k == FmtArg::S) {
        const std::string f = fmt_unescape(args[0].s);
        i = 1;
        for (size_t c = 0; c < f.size(); ++c) {
            if (f[c] != '%') { out += f[c]; continue; }
            if (c + 1 < f.size() && f[c + 1] == '%') { out += '%'; ++c; continue; }
            bool zpad = false; int minw = -1;
            if (c + 1 < f.size() && f[c + 1] == '0') { zpad = true; ++c; minw = 0; }
            while (c + 1 < f.size() && std::isdigit(static_cast<unsigned char>(f[c + 1]))) {
                minw = (minw < 0 ? 0 : minw) * 10 + (f[++c] - '0');
            }
            if (c + 1 >= f.size()) break;
            const char sp = static_cast<char>(std::tolower(static_cast<unsigned char>(f[++c])));
            if (sp == 't') { out += std::format("{}", now); continue; }
            if (sp == 'm') { out += "top"; continue; }
            if (i >= args.size()) continue;
            const FmtArg& a = args[i++];
            if (sp == 's') {
                if (a.k == FmtArg::S) out += fmt_unescape(a.s);
                else if (a.k == FmtArg::R) out += a.r;
                else out += sv_u64_to_str(a.u);
            } else if (sp == 'c') {
                out += static_cast<char>(a.k == FmtArg::S ? a.s[0] : a.k == FmtArg::R ? (a.r.empty() ? '\0' : a.r[0]) : (a.u & 0xffu));
            } else if (sp == 'd' || sp == 'h' || sp == 'x' || sp == 'b' || sp == 'o') {
                out += fmt_digits(a, sp == 'x' ? 'h' : sp, zpad, minw);
            } else if (sp == 'f' || sp == 'g' || sp == 'e') {
                const double dv = std::bit_cast<double>(a.u);
                out += (sp == 'f') ? std::format("{:f}", dv) : (sp == 'e') ? std::format("{:e}", dv) : std::format("{:g}", dv);
            } else {
                out += std::format("{}", a.u);
            }
        }
    }
    while (i < args.size()) {
        const FmtArg& a = args[i++];
        if (a.k == FmtArg::S) out += fmt_unescape(a.s);
        else if (a.k == FmtArg::R) out += a.r;
        else out += fmt_digits(a, 'd', false, 0);
    }
    return out;
}
inline uint64_t sv_sformatf_u64(std::initializer_list<FmtArg> list, uint64_t now = 0) {
    return sv_str_to_u64(sv_format_str(list, now));
}
// SVA runtime: clocked sequence/property matcher (concurrent assertions). One Prop per assert/assume/cover property.
// ---------------------------------------------------------------------------------------------------------------
namespace sva {
struct Step { int dmin = 0, dmax = 0, leaf = 0, rmin = 1, rmax = 1; };
struct Thread { uint16_t s = 0; int d = 0; int rep = 0; bool fresh = true; };
struct Seq { std::vector<Step> steps; };
struct Group { std::vector<Thread> th; };
struct Prop {
    int kind = 0;  // 0 assert, 1 assume, 2 cover
    std::string name;
    std::vector<std::function<bool()>> leaf;
    std::function<bool()> disable;
    bool has_ante = false, nonoverlap = false, neg = false;
    Seq ante, cons;
    std::vector<Thread> ante_th;
    std::vector<Group> groups, pending;
    uint64_t passes = 0, fails = 0;

    // Advances the threads of `q` by one clock tick; returns the number of sequence matches completed at this tick.
    int advance(const Seq& q, std::vector<Thread>& th) {
        std::vector<Thread> out;
        std::vector<Thread> work = th;
        int matches = 0;
        while (!work.empty()) {
            Thread t = work.back(); work.pop_back();
            const Step& st = q.steps[t.s];
            bool evalNow;
            if (t.rep > 0) evalNow = true;
            else {
                if (!t.fresh) ++t.d;
                if (t.d > st.dmax) continue;
                evalNow = t.d >= st.dmin;
            }
            t.fresh = false;
            if (!evalNow) { out.push_back(t); continue; }
            const bool v = leaf[static_cast<size_t>(st.leaf)]();
            if (!v) { if (t.rep == 0 && t.d < st.dmax) out.push_back(t); continue; }
            const int rep = t.rep + 1;
            if (rep >= st.rmin) {
                if (static_cast<size_t>(t.s) + 1 == q.steps.size()) ++matches;
                else {
                    Thread nt; nt.s = static_cast<uint16_t>(t.s + 1); nt.d = 0; nt.rep = 0;
                    if (q.steps[nt.s].dmin == 0) { nt.fresh = true; work.push_back(nt); }
                    else { nt.fresh = false; out.push_back(nt); }
                }
            }
            if (rep < st.rmax) { Thread rt = t; rt.rep = rep; rt.d = 0; out.push_back(rt); }
        }
        th.swap(out);
        return matches;
    }
    static Group fresh_group() { Group g; Thread t; t.fresh = true; g.th.push_back(t); return g; }
    // One clock tick on sampled values. Returns true if the property failed at this tick.
    bool tick() {
        if (disable && disable()) { ante_th.clear(); groups.clear(); pending.clear(); return false; }
        for (auto& g : pending) groups.push_back(std::move(g));
        pending.clear();
        if (has_ante) {
            Thread t; t.fresh = true; ante_th.push_back(t);
            const int m = advance(ante, ante_th);
            for (int i = 0; i < m; ++i) (nonoverlap ? pending : groups).push_back(fresh_group());
        } else groups.push_back(fresh_group());
        bool failed = false;
        std::vector<Group> keep;
        for (auto& g : groups) {
            const int m = advance(cons, g.th);
            if (m > 0) { if (neg) { ++fails; failed = true; } else ++passes; continue; }
            if (g.th.empty()) { if (neg) ++passes; else { ++fails; failed = true; } continue; }
            keep.push_back(std::move(g));
        }
        groups.swap(keep);
        return failed;
    }
};
}  // namespace sva

enum HK { HK_SCOPE, HK_SIG, HK_ARR, HK_WORD, HK_RANGE, HK_DIM, HK_ITER, HK_CB };

struct H {
    using TimerHeap = heapforge::static_indexed_heap<H*, uint64_t, 4096, 4, true>;
    int kind = HK_SIG;
    int32_t a = 0;      // scope / sig / arr index
    int64_t b = 0;      // word element index or range value
    bool dyn = false;   // user-owned (must be freed)
    // iterator
    std::vector<H*> items; size_t cursor = 0;
    // callback
    s_cb_data cb{}; s_vpi_time cbt{}; s_vpi_value cbv{}; bool active = true; uint64_t fire = 0;
    std::vector<uint64_t> snap; std::string snap_str; uint32_t seq = 0; vpiHandle obj_user = nullptr;
    TimerHeap::handle_type heap_h{}; bool in_heap = false;
};

struct Runtime {
    static Runtime& instance() { static Runtime r; return r; }

    VerilatedContext* ctx = nullptr;
    std::function<void()> eval_fn;
    const void* owner = nullptr;
    std::string product = "VeloSim";
    std::vector<ScopeDesc> scopes;
    std::vector<SigDesc> sigs;
    std::vector<ArrDesc> arrs;
    std::unordered_map<std::string, int32_t> sig_names;
    std::unordered_map<std::string, int32_t> arr_names;
    std::unordered_map<std::string, int32_t> scope_names;
    std::vector<std::unique_ptr<H>> sig_h, scope_h, arr_h;
    std::unordered_map<H*, std::unique_ptr<H>> dyn;
    std::unordered_set<const H*> canon;
    std::vector<H*> cbs;
    heapforge::ownership_domain timer_domain;
    H::TimerHeap timer_heap{timer_domain};
    struct Pend { View v; std::vector<uint64_t> a, b; int32_t sig_idx = -1; std::string str_val; bool has_str = false; };
    std::vector<Pend> pending;
    std::string err, sbuf;
    std::vector<s_vpi_vecval> vbuf;
    uint32_t cb_seq = 0;
    s_vpi_error_info einfo{};

    // Referencing every exported entry point from code that always runs keeps the linker from dropping them,
    // so a host (e.g. a native VPI client) can find them with GetProcAddress/dlsym on the executable.
    static void keep_exports();
    void attach(VerilatedContext* c, std::function<void()> ev, const void* who, const char* prod) {
        keep_exports();
        if (owner && owner != who) detach(owner);
        ctx = c ? c : Verilated::defaultContextp();
        eval_fn = std::move(ev);
        owner = who;
        product = prod ? prod : "VeloSim";
        scopes.clear(); sigs.clear(); arrs.clear(); sig_names.clear(); arr_names.clear(); scope_names.clear();
        sig_h.clear(); scope_h.clear(); arr_h.clear(); word_h.clear(); canon.clear(); dyn.clear(); cbs.clear(); pending.clear(); err.clear();
    }
    void detach(const void* who) {
        if (owner != who) return;
        owner = nullptr; eval_fn = nullptr; dyn.clear(); cbs.clear(); pending.clear(); static_cast<void>(timer_heap.try_clear());
        sig_h.clear(); scope_h.clear(); arr_h.clear(); word_h.clear(); canon.clear(); sigs.clear(); arrs.clear(); scopes.clear();
        sig_names.clear(); arr_names.clear(); scope_names.clear();
    }
    int32_t add_scope(const char* name, const char* def, int32_t parent, bool is_pkg = false) {
        ScopeDesc s; s.name = name; s.def = def; s.parent = parent; s.is_pkg = is_pkg;
        s.full = parent < 0 ? s.name : scopes[static_cast<size_t>(parent)].full + "." + s.name;
        scopes.push_back(s);
        auto h = std::make_unique<H>(); h->kind = HK_SCOPE; h->a = static_cast<int32_t>(scopes.size() - 1);
        canon.insert(h.get());
        scope_h.push_back(std::move(h));
        const int32_t id = static_cast<int32_t>(scopes.size() - 1);
        scope_names.emplace(s.full, id); scope_names.emplace("TOP." + s.full, id);
        if (parent < 0) scope_names.emplace("TOP", id);
        return id;
    }
    void add_sig(int32_t scope, const char* name, void* ptr, uint32_t width, int32_t dir, bool sgn, int32_t left = INT32_MIN, int32_t right = 0, bool has_range = false, void* b_ptr = nullptr, bool dirty_w = false) {
        SigDesc s; s.name = name; s.scope = scope; s.ptr = ptr; s.width = width; s.dir = dir; s.sgn = sgn; s.b_ptr = b_ptr; s.dirty_w = dirty_w;
        if (left == INT32_MIN) { s.left = static_cast<int32_t>(width) - 1; s.right = 0; s.has_range = width > 1; }
        else { s.left = left; s.right = right; s.has_range = has_range; }
        s.full = scopes[static_cast<size_t>(scope)].full + "." + s.name;
        sigs.push_back(s);
        auto h = std::make_unique<H>(); h->kind = HK_SIG; h->a = static_cast<int32_t>(sigs.size() - 1);
        canon.insert(h.get());
        sig_h.push_back(std::move(h));
        const int32_t id = static_cast<int32_t>(sigs.size() - 1);
        sig_names.emplace(s.full, id); sig_names.emplace("TOP." + s.full, id);
        if (scope == 0) { sig_names.emplace("TOP." + s.name, id); sig_names.emplace(s.name, id); }
    }
    // Elaborated module parameters are exposed as read-only vpiParameter objects backed by runtime-owned storage.
    std::deque<std::vector<uint64_t>> pstore;
    void add_param(int32_t scope, const char* name, uint64_t value, uint32_t width, bool sgn) {
        pstore.emplace_back(std::max<uint32_t>(1u, nwords(width)), 0ULL);
        pstore.back()[0] = value;
        add_sig(scope, name, pstore.back().data(), width, 0, sgn);
        sigs.back().is_param = true;
    }
    void add_arr(int32_t scope, const char* name, void* base, uint32_t ew, uint32_t stride, int64_t lo, int64_t depth, bool sgn, uint32_t b_offset = 0) {
        ArrDesc a; a.name = name; a.scope = scope; a.base = base; a.ew = ew; a.stride = stride; a.lo = lo; a.depth = depth; a.sgn = sgn; a.b_offset = b_offset;
        a.full = scopes[static_cast<size_t>(scope)].full + "." + a.name;
        arrs.push_back(a);
        auto h = std::make_unique<H>(); h->kind = HK_ARR; h->a = static_cast<int32_t>(arrs.size() - 1);
        canon.insert(h.get());
        arr_h.push_back(std::move(h));
        const int32_t id = static_cast<int32_t>(arrs.size() - 1);
        arr_names.emplace(a.full, id); arr_names.emplace("TOP." + a.full, id);
        if (scope == 0) { arr_names.emplace("TOP." + a.name, id); arr_names.emplace(a.name, id); }
    }

    // Array words are canonical: the same (array, element) always yields the same handle.
    std::unordered_map<uint64_t, std::unique_ptr<H>> word_h;
    H* word(int32_t arr, int64_t k) {
        const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(arr)) << 32) ^ static_cast<uint64_t>(k);
        auto it = word_h.find(key);
        if (it != word_h.end()) return it->second.get();
        auto h = std::make_unique<H>(); h->kind = HK_WORD; h->a = arr; h->b = k;
        H* p = h.get(); canon.insert(p); word_h.emplace(key, std::move(h)); return p;
    }
    H* make(int kind, int32_t a, int64_t b) {
        auto h = std::make_unique<H>(); h->kind = kind; h->a = a; h->b = b; h->dyn = true;
        H* p = h.get(); dyn.emplace(p, std::move(h)); return p;
    }
    H* find(vpiHandle v) {
        H* p = reinterpret_cast<H*>(v);
        if (!p) return nullptr;
        if (canon.count(p) || dyn.count(p)) return p;
        return nullptr;
    }
    View view(H* h) {
        View v;
        if (h->kind == HK_SIG) { const SigDesc& s = sigs[static_cast<size_t>(h->a)]; v.ptr = s.ptr; v.width = s.width; v.sgn = s.sgn; v.b_ptr = s.b_ptr; v.dirty_w = s.dirty_w; }
        else if (h->kind == HK_WORD) { const ArrDesc& a = arrs[static_cast<size_t>(h->a)]; v.ptr = static_cast<char*>(a.base) + static_cast<size_t>(h->b) * a.stride; v.width = a.ew; v.sgn = a.sgn; v.dirty_w = true; if (a.b_offset) v.b_ptr = static_cast<char*>(v.ptr) + a.b_offset; }
        return v;
    }
    uint64_t now() const { return ctx ? ctx->time() : 0; }
};

inline void set_err(const char* m) { Runtime::instance().err = m; }

// ---- value formatting ----
inline unsigned bit_of(const uint64_t* w, uint32_t i) { return static_cast<unsigned>((w[i >> 6] >> (i & 63)) & 1ULL); }
inline char ab_char(unsigned a, unsigned b) { return b ? (a ? 'x' : 'z') : (a ? '1' : '0'); }

inline std::string fmt_radix(const uint64_t* a, const uint64_t* b, uint32_t width, int bitsPer) {
    std::string out;
    const int digits = static_cast<int>((width + bitsPer - 1) / bitsPer);
    for (int d = digits - 1; d >= 0; --d) {
        unsigned v = 0; int total = 0, nx = 0, nz = 0;
        for (int bit = 0; bit < bitsPer; ++bit) {
            const uint32_t pos = static_cast<uint32_t>(d * bitsPer + bit);
            if (pos >= width) continue;
            ++total;
            const unsigned ba = bit_of(a, pos), bb = bit_of(b, pos);
            if (bb) { if (ba) ++nx; else ++nz; } else v |= ba << bit;
        }
        const int nu = nx + nz;
        if (nu == 0) out += "0123456789abcdef"[v];
        else if (nu == total) out += nz == 0 ? 'x' : nx == 0 ? 'z' : 'X';
        else out += nx ? 'X' : 'Z';
    }
    return out;
}
inline std::string fmt_dec(const std::vector<uint64_t>& in, uint32_t width, bool sgn) {
    // 32-bit limbs keep the long division portable (no 128-bit integer required).
    const uint32_t n = (width + 31u) / 32u;
    std::vector<uint32_t> w(n);
    for (uint32_t i = 0; i < n; ++i) w[i] = static_cast<uint32_t>(in[i >> 1] >> ((i & 1u) * 32u));
    bool neg = false;
    if (sgn && ((w[(width - 1) >> 5] >> ((width - 1) & 31)) & 1u)) {
        neg = true;
        uint64_t carry = 1;
        for (uint32_t i = 0; i < n; ++i) { const uint64_t x = static_cast<uint64_t>(~w[i]) + carry; w[i] = static_cast<uint32_t>(x); carry = x >> 32; }
        if (width % 32u) w[n - 1] &= static_cast<uint32_t>((1ULL << (width % 32u)) - 1ULL);
    }
    std::string s;
    for (;;) {
        bool zero = true; uint64_t rem = 0;
        for (uint32_t i = n; i-- > 0;) {
            const uint64_t cur = (rem << 32) | w[i];
            w[i] = static_cast<uint32_t>(cur / 1000000000ULL); rem = cur % 1000000000ULL;
            if (w[i]) zero = false;
        }
        char buf[16];
        if (zero) { std::snprintf(buf, sizeof buf, "%llu", static_cast<unsigned long long>(rem)); s = std::string(buf) + s; break; }
        std::snprintf(buf, sizeof buf, "%09llu", static_cast<unsigned long long>(rem)); s = std::string(buf) + s;
    }
    return neg ? "-" + s : s;
}

inline void get_value(const View& v, p_vpi_value val) {
    Runtime& rt = Runtime::instance();
    const uint32_t n = nwords(v.width);
    Planes P(n);
    uint64_t* const a = P.a; uint64_t* const b = P.b;
    v_read_ab(v, a, b);
    switch (val->format) {
        case vpiBinStrVal: {
            rt.sbuf.assign(v.width, '0');
            for (uint32_t i = 0; i < v.width; ++i) rt.sbuf[v.width - 1 - i] = ab_char(bit_of(a, i), bit_of(b, i));
            val->value.str = rt.sbuf.data(); break;
        }
        case vpiOctStrVal: rt.sbuf = fmt_radix(a, b, v.width, 3); val->value.str = rt.sbuf.data(); break;
        case vpiHexStrVal: rt.sbuf = fmt_radix(a, b, v.width, 4); val->value.str = rt.sbuf.data(); break;
        case vpiDecStrVal: {
            uint32_t nx = 0, nz = 0;
            for (uint32_t i = 0; i < v.width; ++i) if (bit_of(b, i)) { if (bit_of(a, i)) ++nx; else ++nz; }
            if (nx + nz) rt.sbuf = (nx + nz == v.width) ? (nz == 0 ? "x" : nx == 0 ? "z" : "X") : (nx ? "X" : "Z");
            else rt.sbuf = fmt_dec(std::vector<uint64_t>(a, a + n), v.width, v.sgn);
            val->value.str = rt.sbuf.data(); break;
        }
        case vpiIntVal: {
            uint32_t x = static_cast<uint32_t>(a[0] & ~b[0]);
            if (v.sgn && v.width < 32 && (((a[0] & ~b[0]) >> (v.width - 1)) & 1ULL)) x |= ~0u << v.width;
            val->value.integer = static_cast<PLI_INT32>(x); break;
        }
        case vpiScalarVal: val->value.scalar = (b[0] & 1ULL) ? ((a[0] & 1ULL) ? vpiX : vpiZ) : ((a[0] & 1ULL) ? vpi1 : vpi0); break;
        case vpiVectorVal: {
            const uint32_t nv = (v.width + 31u) / 32u;
            rt.vbuf.assign(nv, s_vpi_vecval{0, 0});
            for (uint32_t i = 0; i < nv; ++i) {
                rt.vbuf[i].aval = static_cast<PLI_INT32>(static_cast<uint32_t>(a[i >> 1] >> ((i & 1u) * 32u)));
                rt.vbuf[i].bval = static_cast<PLI_INT32>(static_cast<uint32_t>(b[i >> 1] >> ((i & 1u) * 32u)));
            }
            val->value.vector = rt.vbuf.data(); break;
        }
        case vpiStringVal: {
            rt.sbuf.clear();
            const uint32_t nb = (v.width + 7u) / 8u;
            for (uint32_t i = nb; i-- > 0;) { const char ch = static_cast<char>((a[i >> 3] >> ((i & 7u) * 8u)) & 0xffu); if (ch) rt.sbuf += ch; }
            val->value.str = rt.sbuf.data(); break;
        }
        case vpiSuppressVal: break;
        default: set_err("unsupported VPI value format");
    }
}

inline int digit_of(char c) { if (c >= '0' && c <= '9') return c - '0'; if (c >= 'a' && c <= 'f') return c - 'a' + 10; if (c >= 'A' && c <= 'F') return c - 'A' + 10; return -1; }

inline bool put_value(const View& v, p_vpi_value val) {
    const uint32_t n = nwords(v.width);
    const uint32_t nn = std::max<uint32_t>(n, 1u);
    Planes P(nn);
    uint64_t* const a = P.a; uint64_t* const b = P.b;
    auto setbit = [&](uint32_t pos, unsigned av, unsigned bv) {
        if (pos >= v.width) return;
        if (av) a[pos >> 6] |= 1ULL << (pos & 63);
        if (bv) b[pos >> 6] |= 1ULL << (pos & 63);
    };
    switch (val->format) {
        case vpiStringVal: {
            const char* s = val->value.str; if (!s) { set_err("null string"); return false; }
            const size_t len = std::strlen(s);
            for (size_t i = 0; i < len; ++i) {
                const size_t bytepos = len - 1 - i;
                if (bytepos * 8 >= v.width) continue;
                a[bytepos >> 3] |= static_cast<uint64_t>(static_cast<unsigned char>(s[i])) << ((bytepos & 7u) * 8u);
            }
            break;
        }
        case vpiBinStrVal: {
            const char* s = val->value.str; if (!s) { set_err("null binary string"); return false; }
            const size_t len = std::strlen(s);
            for (size_t i = 0; i < len; ++i) {
                const char c = s[len - 1 - i]; const uint32_t pos = static_cast<uint32_t>(i);
                if (c == '1') setbit(pos, 1, 0);
                else if (c == 'x' || c == 'X') setbit(pos, 1, 1);
                else if (c == 'z' || c == 'Z') setbit(pos, 0, 1);
                else if (c != '0') { set_err("invalid binary digit"); return false; }
            }
            break;
        }
        case vpiOctStrVal: case vpiHexStrVal: {
            const int bp = val->format == vpiOctStrVal ? 3 : 4; const char* s = val->value.str; if (!s) { set_err("null radix string"); return false; }
            const size_t len = std::strlen(s);
            for (size_t i = 0; i < len; ++i) {
                const char c = s[len - 1 - i];
                const bool ux = (c == 'x' || c == 'X'), uz = (c == 'z' || c == 'Z');
                const int d = (ux || uz) ? 0 : digit_of(c);
                if (d < 0 || d >= (1 << bp)) { set_err("invalid radix digit"); return false; }
                for (int bit = 0; bit < bp; ++bit) {
                    const uint32_t pos = static_cast<uint32_t>(i * static_cast<size_t>(bp) + static_cast<size_t>(bit));
                    if (ux) setbit(pos, 1, 1); else if (uz) setbit(pos, 0, 1); else if ((d >> bit) & 1) setbit(pos, 1, 0);
                }
            }
            break;
        }
        case vpiDecStrVal: {
            const char* s = val->value.str; if (!s || !*s) { set_err("empty decimal string"); return false; }
            if (s[1] == '\0' && (s[0] == 'x' || s[0] == 'X' || s[0] == 'z' || s[0] == 'Z')) {
                const bool ux = (s[0] == 'x' || s[0] == 'X');
                for (uint32_t i = 0; i < v.width; ++i) setbit(i, ux ? 1 : 0, 1);
                break;
            }
            if (v.width <= 64) {
                const size_t slen = std::strlen(s);
                if (s[0] == '-') {
                    int64_t iv = 0;
                    auto [ptr, ec] = std::from_chars(s, s + slen, iv, 10);
                    if (ec == std::errc{} && ptr == s + slen) { a[0] = static_cast<uint64_t>(iv); break; }
                } else {
                    uint64_t uv = 0;
                    auto [ptr, ec] = std::from_chars(s, s + slen, uv, 10);
                    if (ec == std::errc{} && ptr == s + slen) { a[0] = uv; break; }
                }
            }
            bool neg = false; if (*s == '-') { neg = true; ++s; }
            for (; *s; ++s) {
                if (*s < '0' || *s > '9') { set_err("invalid decimal digit"); return false; }
                uint64_t carry = static_cast<uint64_t>(*s - '0');
                for (uint32_t i = 0; i < nn; ++i) {
                    const uint64_t lo = (a[i] & 0xFFFFFFFFULL) * 10u + carry;
                    const uint64_t hi = (a[i] >> 32) * 10u + (lo >> 32);
                    a[i] = (hi << 32) | (lo & 0xFFFFFFFFULL); carry = hi >> 32;
                }
            }
            if (neg) { uint64_t carry = 1; for (uint32_t i = 0; i < nn; ++i) { a[i] = ~a[i] + carry; carry = (carry && a[i] == 0) ? 1 : 0; } }
            break;
        }
        case vpiIntVal: {
            const int64_t x = val->value.integer;
            a[0] = static_cast<uint64_t>(x);
            if (x < 0) for (uint32_t i = 1; i < nn; ++i) a[i] = ~0ULL;
            break;
        }
        case vpiScalarVal: {
            const int s = val->value.scalar;
            if (s == vpi1) setbit(0, 1, 0); else if (s == vpiX) setbit(0, 1, 1); else if (s == vpiZ) setbit(0, 0, 1);
            break;
        }
        case vpiVectorVal: {
            if (!val->value.vector) { set_err("null vector"); return false; }
            for (uint32_t i = 0; i < (v.width + 31u) / 32u; ++i) {
                const uint64_t av = static_cast<uint32_t>(val->value.vector[i].aval), bv = static_cast<uint32_t>(val->value.vector[i].bval);
                a[i >> 1] |= av << ((i & 1u) * 32u);
                b[i >> 1] |= bv << ((i & 1u) * 32u);
            }
            break;
        }
        default: set_err("unsupported VPI deposit format"); return false;
    }
    v_write_ab(v, a, b);
    return true;
}
inline void fill_cb_value(H* h) {
    Runtime& rt = Runtime::instance();
    if (h->cb.time) { h->cbt.type = vpiSimTime; const uint64_t t = rt.now(); h->cbt.high = static_cast<PLI_UINT32>(t >> 32); h->cbt.low = static_cast<PLI_UINT32>(t); h->cbt.real = static_cast<double>(t); }
    if (h->cb.value && h->cb.obj) { View v = rt.view(reinterpret_cast<H*>(h->cb.obj)); get_value(v, &h->cbv); }
}
inline void invoke_cb(H* h) {
    fill_cb_value(h);
    s_cb_data d = h->cb;
    if (d.time) d.time = &h->cbt;
    if (d.value) d.value = &h->cbv;
    if (d.cb_rtn) d.cb_rtn(&d);
}

} // namespace vsim_rt

// ---------------------------------------------------------------------------------------------------------------
// VPI C API
// ---------------------------------------------------------------------------------------------------------------
extern "C" {

inline VS_VPI_EXPORT vpiHandle vpi_handle_by_name(PLI_BYTE8* name, vpiHandle scope) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    if (!name) { set_err("null VPI name"); return nullptr; }
    std::string n = name;
    std::string prefix;
    if (scope) {
        H* sh = rt.find(scope);
        if (!sh || sh->kind != HK_SCOPE) { set_err("module scope required"); return nullptr; }
        prefix = rt.scopes[static_cast<size_t>(sh->a)].full + ".";
    }
    for (const std::string& cand : {prefix + n, n, "TOP." + prefix + n}) {
        auto s = rt.sig_names.find(cand); if (s != rt.sig_names.end()) return reinterpret_cast<vpiHandle>(rt.sig_h[static_cast<size_t>(s->second)].get());
        auto a = rt.arr_names.find(cand); if (a != rt.arr_names.end()) return reinterpret_cast<vpiHandle>(rt.arr_h[static_cast<size_t>(a->second)].get());
        auto m = rt.scope_names.find(cand); if (m != rt.scope_names.end()) return reinterpret_cast<vpiHandle>(rt.scope_h[static_cast<size_t>(m->second)].get());
    }
    return nullptr;
}

inline VS_VPI_EXPORT vpiHandle vpi_handle_by_index(vpiHandle object, PLI_INT32 index) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* h = rt.find(object);
    if (!h) { set_err("invalid handle"); return nullptr; }
    if (h->kind == HK_ARR) {
        const ArrDesc& a = rt.arrs[static_cast<size_t>(h->a)];
        const int64_t k = static_cast<int64_t>(index) - a.lo;
        if (k < 0 || k >= a.depth) return nullptr;
        return reinterpret_cast<vpiHandle>(rt.word(h->a, k));
    }
    return nullptr;
}

inline VS_VPI_EXPORT vpiHandle vpi_handle(PLI_INT32 relation, vpiHandle object) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* h = rt.find(object);
    if (!h) { set_err("invalid handle"); return nullptr; }
    if (relation == vpiScope || relation == vpiModule) {
        int32_t sc = -1;
        if (h->kind == HK_SIG) sc = rt.sigs[static_cast<size_t>(h->a)].scope;
        else if (h->kind == HK_ARR || h->kind == HK_WORD) sc = rt.arrs[static_cast<size_t>(h->a)].scope;
        else if (h->kind == HK_SCOPE) sc = rt.scopes[static_cast<size_t>(h->a)].parent;
        return sc < 0 ? nullptr : reinterpret_cast<vpiHandle>(rt.scope_h[static_cast<size_t>(sc)].get());
    }
    if (relation == vpiLeftRange || relation == vpiRightRange) {
        if (h->kind == HK_DIM) {
            const SigDesc& s = rt.sigs[static_cast<size_t>(h->a)];
            if (h->b < 0 || static_cast<size_t>(h->b) >= s.packed_ranges.size()) return nullptr;
            const auto& pr = s.packed_ranges[static_cast<size_t>(h->b)];
            return reinterpret_cast<vpiHandle>(rt.make(HK_RANGE, 0, relation == vpiLeftRange ? pr.first : pr.second));
        }
        if (h->kind == HK_SIG) {
            const SigDesc& s = rt.sigs[static_cast<size_t>(h->a)];
            if (!s.has_range && s.width <= 1) return nullptr;
            return reinterpret_cast<vpiHandle>(rt.make(HK_RANGE, 0, relation == vpiLeftRange ? s.left : s.right));
        }
        if (h->kind == HK_ARR) {
            const ArrDesc& a = rt.arrs[static_cast<size_t>(h->a)];
            return reinterpret_cast<vpiHandle>(rt.make(HK_RANGE, 0, a.left != INT64_MIN ? (relation == vpiLeftRange ? a.left : a.right) : (relation == vpiLeftRange ? a.lo + a.depth - 1 : a.lo)));
        }
        if (h->kind == HK_WORD) {
            const ArrDesc& a = rt.arrs[static_cast<size_t>(h->a)];
            if (a.ew <= 1) return nullptr;
            return reinterpret_cast<vpiHandle>(rt.make(HK_RANGE, 0, relation == vpiLeftRange ? static_cast<int64_t>(a.ew) - 1 : 0));
        }
        return nullptr;
    }
    if (relation == vpiLowConn && h->kind == HK_SIG) return object;
    set_err("unsupported VPI relation");
    return nullptr;
}

inline VS_VPI_EXPORT vpiHandle vpi_iterate(PLI_INT32 kind, vpiHandle scope) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    std::vector<H*> items;
    if (!scope) {
        if (kind != vpiModule && kind != vpiInstance && kind != vpiPackage) return nullptr;
        if (kind != vpiPackage && !rt.scope_h.empty()) items.push_back(rt.scope_h[0].get());
        if (kind != vpiModule) for (size_t i = 0; i < rt.scopes.size(); ++i) if (rt.scopes[i].is_pkg) items.push_back(rt.scope_h[i].get());
    } else {
        H* h = rt.find(scope);
        if (h && h->kind == HK_ARR && kind == vpiMemoryWord) {
            const ArrDesc& ad = rt.arrs[static_cast<size_t>(h->a)];
            for (int64_t k = 0; k < ad.depth && k < (int64_t{1} << 20); ++k) items.push_back(rt.word(h->a, k));
            if (items.empty()) return nullptr;
            H* it = rt.make(HK_ITER, 0, 0); it->items = std::move(items);
            return reinterpret_cast<vpiHandle>(it);
        }
        if (h && h->kind == HK_SIG && kind == vpiRange) {
            const SigDesc& sd = rt.sigs[static_cast<size_t>(h->a)];
            if (sd.packed_ranges.size() > 1) {
                for (size_t d = 0; d < sd.packed_ranges.size(); ++d) items.push_back(rt.make(HK_DIM, h->a, static_cast<int64_t>(d)));
            } else {
                if (!sd.has_range && sd.width <= 1) return nullptr;
                items.push_back(h);  // the signal handle answers vpiLeftRange / vpiRightRange
            }
            H* it = rt.make(HK_ITER, 0, 0); it->items = std::move(items);
            return reinterpret_cast<vpiHandle>(it);
        }
        if (h && h->kind == HK_ARR && kind == vpiRange) {
            items.push_back(h);
            H* it = rt.make(HK_ITER, 0, 0); it->items = std::move(items);
            return reinterpret_cast<vpiHandle>(it);
        }
        if (!h || h->kind != HK_SCOPE) return nullptr;
        const int32_t sc = h->a;
        if (kind == vpiModule || kind == vpiInstance || kind == 92) { for (size_t i = 0; i < rt.scopes.size(); ++i) if (rt.scopes[i].parent == sc) items.push_back(rt.scope_h[i].get()); }
        else if (kind == vpiReg || kind == vpiNet || kind == vpiPort || kind == 100) {
            for (size_t i = 0; i < rt.sigs.size(); ++i) if (rt.sigs[i].scope == sc && !rt.sigs[i].is_param && (kind != vpiPort || rt.sigs[i].dir != 0)) items.push_back(rt.sig_h[i].get());
        } else if (kind == vpiParameter) {
            for (size_t i = 0; i < rt.sigs.size(); ++i) if (rt.sigs[i].scope == sc && rt.sigs[i].is_param) items.push_back(rt.sig_h[i].get());
        } else if (kind == vpiMemory || kind == 116) { for (size_t i = 0; i < rt.arrs.size(); ++i) if (rt.arrs[i].scope == sc) items.push_back(rt.arr_h[i].get()); }
        else return nullptr;
    }
    if (items.empty()) return nullptr;
    H* it = rt.make(HK_ITER, 0, 0); it->items = std::move(items);
    return reinterpret_cast<vpiHandle>(it);
}

inline VS_VPI_EXPORT vpiHandle vpi_scan(vpiHandle iterator) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* h = rt.find(iterator);
    if (!h || h->kind != HK_ITER) { set_err("iterator required"); return nullptr; }
    if (h->cursor >= h->items.size()) { rt.dyn.erase(h); return nullptr; }
    return reinterpret_cast<vpiHandle>(h->items[h->cursor++]);
}

inline VS_VPI_EXPORT PLI_INT32 vpi_free_object(vpiHandle object) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* h = rt.find(object);
    if (!h) { set_err("invalid or released VPI handle"); return 0; }
    if (h->dyn) {
        if (h->kind == HK_CB) { h->active = false; rt.cbs.erase(std::remove(rt.cbs.begin(), rt.cbs.end(), h), rt.cbs.end()); }
        rt.dyn.erase(h);
    }
    return 1;
}

inline VS_VPI_EXPORT PLI_INT32 vpi_compare_objects(vpiHandle l, vpiHandle r) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* a = rt.find(l); H* b = rt.find(r);
    if (!a || !b) { set_err("invalid handle"); return 0; }
    return (a == b) || (a->kind == b->kind && a->a == b->a && a->b == b->b && a->kind != HK_ITER && a->kind != HK_CB);
}

inline VS_VPI_EXPORT PLI_INT32 vpi_get(PLI_INT32 prop, vpiHandle object) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    if (prop == vpiTimePrecision && !object) return rt.ctx ? rt.ctx->timeprecision() : -12;
    H* h = rt.find(object);
    if (!h) { set_err("invalid handle"); return 0; }
    switch (prop) {
        case vpiType:
            switch (h->kind) { case HK_SCOPE: return rt.scopes[static_cast<size_t>(h->a)].is_pkg ? vpiPackage : vpiModule; case HK_SIG: { const SigDesc& sd = rt.sigs[static_cast<size_t>(h->a)]; return sd.is_param ? vpiParameter : sd.kind == 1 ? vpiRealVar : sd.kind == 2 ? vpiStringVar : vpiReg; } case HK_ARR: return vpiMemory; case HK_WORD: return vpiMemoryWord; case HK_RANGE: return vpiConstant; case HK_ITER: return vpiIterator; default: return vpiCallback; }
        case vpiConstType: if (h->kind == HK_SIG && rt.sigs[static_cast<size_t>(h->a)].is_param) return vpiDecConst; return h->kind == HK_RANGE ? vpiIntConst : 0;
        case vpiTopModule: return h->kind == HK_SCOPE && rt.scopes[static_cast<size_t>(h->a)].parent < 0 && !rt.scopes[static_cast<size_t>(h->a)].is_pkg;
        case vpiSize:
            if (h->kind == HK_SIG) return static_cast<PLI_INT32>(rt.sigs[static_cast<size_t>(h->a)].width);
            if (h->kind == HK_ARR) return static_cast<PLI_INT32>(rt.arrs[static_cast<size_t>(h->a)].depth);
            if (h->kind == HK_WORD) return static_cast<PLI_INT32>(rt.arrs[static_cast<size_t>(h->a)].ew);
            if (h->kind == HK_RANGE) return 32;
            return 0;
        case vpiDirection: return h->kind == HK_SIG ? rt.sigs[static_cast<size_t>(h->a)].dir : 0;
        case vpiSigned: if (h->kind == HK_SIG || h->kind == HK_WORD) return rt.view(h).sgn; return 0;
        case vpiScalar: if (h->kind == HK_SIG || h->kind == HK_WORD) return rt.view(h).width == 1; return 0;
        case vpiVector: if (h->kind == HK_SIG || h->kind == HK_WORD) return rt.view(h).width > 1; return 0;
        default: return 0;
    }
}

inline VS_VPI_EXPORT PLI_BYTE8* vpi_get_str(PLI_INT32 prop, vpiHandle object) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* h = rt.find(object);
    if (!h) { set_err("invalid handle"); return nullptr; }
    std::string name, full, def;
    switch (h->kind) {
        case HK_SCOPE: { const ScopeDesc& s = rt.scopes[static_cast<size_t>(h->a)]; name = s.name; full = s.full; def = s.def; break; }
        case HK_SIG: { const SigDesc& s = rt.sigs[static_cast<size_t>(h->a)]; name = s.name; full = s.full; break; }
        case HK_ARR: { const ArrDesc& s = rt.arrs[static_cast<size_t>(h->a)]; name = s.name; full = s.full; break; }
        case HK_WORD: { const ArrDesc& s = rt.arrs[static_cast<size_t>(h->a)]; const std::string ix = "[" + std::to_string(s.lo + h->b) + "]"; name = s.name + ix; full = s.full + ix; break; }
        default: set_err("named object required"); return nullptr;
    }
    switch (prop) {
        case vpiName: rt.sbuf = name; break;
        case vpiFullName: rt.sbuf = full; break;
        case vpiDefName: rt.sbuf = def.empty() ? name : def; break;
        case vpiType: rt.sbuf = h->kind == HK_SCOPE ? "vpiModule" : h->kind == HK_ARR ? "vpiMemory" : "vpiReg"; break;
        case vpiFile: case vpiDefFile: rt.sbuf = ""; break;
        default: set_err("unsupported VPI string property"); return nullptr;
    }
    return rt.sbuf.data();
}

inline VS_VPI_EXPORT void vpi_get_value(vpiHandle object, p_vpi_value value) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    if (!value) { set_err("null VPI value"); return; }
    H* h = rt.find(object);
    if (!h) { set_err("invalid handle"); return; }
    if (h->kind == HK_RANGE) { if (value->format == vpiIntVal) value->value.integer = static_cast<PLI_INT32>(h->b); else set_err("range supports vpiIntVal"); return; }
    if (h->kind != HK_SIG && h->kind != HK_WORD) { set_err("signal handle required"); return; }
    if (h->kind == HK_SIG && rt.sigs[static_cast<size_t>(h->a)].kind == 1 && value->format == vpiRealVal) { uint64_t bits = v_read64(rt.view(h)); double d; std::memcpy(&d, &bits, 8); value->value.real = d; return; }
    if (h->kind == HK_SIG && rt.sigs[static_cast<size_t>(h->a)].kind == 2) {
        const SigDesc& sd = rt.sigs[static_cast<size_t>(h->a)];
        const std::string& cur = sd.str_ptr ? *sd.str_ptr : (sd.has_str ? sd.str_val : sv_u64_to_str(v_read64(rt.view(h))));
        if (value->format == vpiStringVal) { rt.sbuf = cur; value->value.str = rt.sbuf.data(); return; }
        uint64_t u = sv_str_to_u64(cur);
        View tv{&u, 64, false, nullptr, false};
        get_value(tv, value);
        return;
    }
    get_value(rt.view(h), value);
}

inline VS_VPI_EXPORT vpiHandle vpi_put_value(vpiHandle object, p_vpi_value value, p_vpi_time time, PLI_INT32 flags) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    (void)time;
    if (!value) { set_err("null VPI value"); return nullptr; }
    H* h = rt.find(object);
    if (!h || (h->kind != HK_SIG && h->kind != HK_WORD)) { set_err("signal handle required"); return nullptr; }
    View v = rt.view(h);
    if (h->kind == HK_SIG && rt.sigs[static_cast<size_t>(h->a)].kind == 1 && value->format == vpiRealVal) {
        if (flags == vpiReleaseFlag) return nullptr;
        uint64_t bits = 0; std::memcpy(&bits, &value->value.real, 8);
        if (flags == vpiInertialDelay) { Runtime::Pend pd; pd.a.assign(2, 0); pd.b.assign(2, 0); pd.a[0] = bits; pd.v = v; rt.pending.push_back(std::move(pd)); return nullptr; }
        v_write(v, &bits); return nullptr;
    }
    if (h->kind == HK_SIG && rt.sigs[static_cast<size_t>(h->a)].kind == 2 && rt.sigs[static_cast<size_t>(h->a)].str_ptr) {
        SigDesc& sd = rt.sigs[static_cast<size_t>(h->a)];
        if (flags == vpiReleaseFlag) { sd.forced = false; return nullptr; }
        if (sd.is_param) { set_err("cannot write a parameter"); return nullptr; }
        std::string ns = (value->format == vpiStringVal && value->value.str) ? std::string(value->value.str) : std::string();
        if (flags == vpiInertialDelay) {
            Runtime::Pend pd; pd.sig_idx = h->a; pd.str_val = std::move(ns); pd.has_str = true;
            rt.pending.push_back(std::move(pd));
            return nullptr;
        }
        if (flags != vpiNoDelay && flags != vpiForceFlag) { set_err("unsupported VPI put flag"); return nullptr; }
        if (flags == vpiNoDelay && sd.forced) return nullptr;
        if (flags == vpiForceFlag) { sd.forced = true; sd.str_val = ns; sd.has_str = true; }
        *sd.str_ptr = std::move(ns);
        return nullptr;
    }
    if (h->kind == HK_SIG && rt.sigs[static_cast<size_t>(h->a)].is_param) { set_err("cannot write a parameter"); return nullptr; }
    if (flags == vpiReleaseFlag) {
        if (h->kind == HK_SIG) rt.sigs[static_cast<size_t>(h->a)].forced = false;
        return nullptr;
    }
    if (flags == vpiInertialDelay) {
        // Parse into scratch planes so errors surface now; the words are committed by VerilatedVpi::doInertialPuts().
        const uint32_t n = nwords(v.width);
        Runtime::Pend pd; pd.a.assign(n + 1, 0); pd.b.assign(n + 1, 0);
        View sv; sv.ptr = pd.a.data(); sv.b_ptr = pd.b.data(); sv.width = v.width; sv.sgn = v.sgn;
        if (!put_value(sv, value)) return nullptr;
        pd.v = v;
        if (h->kind == HK_SIG) {
            pd.sig_idx = h->a;
            if (rt.sigs[static_cast<size_t>(h->a)].kind == 2 && value->format == vpiStringVal && value->value.str) {
                pd.str_val = value->value.str;
                pd.has_str = true;
            }
        }
        rt.pending.push_back(std::move(pd));
        return nullptr;
    }
    if (flags != vpiNoDelay && flags != vpiForceFlag) { set_err("unsupported VPI put flag"); return nullptr; }
    if (h->kind == HK_SIG) {
        SigDesc& sd = rt.sigs[static_cast<size_t>(h->a)];
        if (flags == vpiNoDelay && sd.forced) return nullptr;
        if (sd.kind == 2 && value->format == vpiStringVal && value->value.str) {
            sd.str_val = value->value.str;
            sd.has_str = true;
        }
        if (flags == vpiForceFlag) {
            const uint32_t n = nwords(v.width);
            sd.force_a.assign(n + 1, 0); sd.force_b.assign(n + 1, 0);
            View sv; sv.ptr = sd.force_a.data(); sv.b_ptr = sd.force_b.data(); sv.width = v.width; sv.sgn = v.sgn;
            if (!put_value(sv, value)) return nullptr;
            sd.forced = true;
            v_write_ab(v, sd.force_a.data(), sd.force_b.data());
            return nullptr;
        }
    }
    put_value(v, value);
    return nullptr;
}

inline VS_VPI_EXPORT void vpi_get_time(vpiHandle object, p_vpi_time t) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    (void)object;
    if (!t) { set_err("null time"); return; }
    const uint64_t n = rt.now();
    if (t->type == vpiSimTime) { t->high = static_cast<PLI_UINT32>(n >> 32); t->low = static_cast<PLI_UINT32>(n); t->real = 0; }
    else if (t->type == vpiScaledRealTime) { t->real = static_cast<double>(n); }
    else set_err("unsupported time type");
}

inline VS_VPI_EXPORT vpiHandle vpi_register_cb(p_cb_data data) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    if (!data || !data->cb_rtn) { set_err("callback routine required"); return nullptr; }
    switch (data->reason) {
        case cbValueChange: case cbReadWriteSynch: case cbReadOnlySynch: case cbNextSimTime: case cbAfterDelay: case cbStartOfSimulation: case cbEndOfSimulation: break;
        default: set_err("unsupported callback reason"); return nullptr;
    }
    H* obj = nullptr;
    if (data->reason == cbValueChange) {
        obj = rt.find(data->obj);
        if (!obj || (obj->kind != HK_SIG && obj->kind != HK_WORD)) { set_err("value-change callback requires a signal"); return nullptr; }
    }
    H* h = rt.make(HK_CB, 0, 0);
    h->cb = *data; h->cb.obj = reinterpret_cast<vpiHandle>(obj);
    if (data->value) { h->cbv = *data->value; h->cb.value = &h->cbv; }
    if (data->time) { h->cbt = *data->time; h->cb.time = &h->cbt; }
    h->seq = rt.cb_seq++;
    if (data->reason == cbAfterDelay) {
        if (!data->time) { set_err("cbAfterDelay requires a delay"); rt.dyn.erase(h); return nullptr; }
        h->fire = rt.now() + ((static_cast<uint64_t>(data->time->high) << 32) | data->time->low);
        if (rt.timer_heap.try_push(h, h->fire, h->heap_h) == heapforge::status::ok) {
            h->in_heap = true;
            return reinterpret_cast<vpiHandle>(h);
        }
    }
    if (data->reason == cbValueChange) {
        if (obj->kind == HK_SIG && rt.sigs[static_cast<size_t>(obj->a)].kind == 2 && rt.sigs[static_cast<size_t>(obj->a)].str_ptr) {
            h->snap_str = *rt.sigs[static_cast<size_t>(obj->a)].str_ptr;
        } else {
            View v = rt.view(obj); const uint32_t sn = nwords(v.width); h->snap.assign(2u * sn, 0); v_read_ab(v, h->snap.data(), h->snap.data() + sn);
        }
    }
    rt.cbs.push_back(h);
    return reinterpret_cast<vpiHandle>(h);
}

inline VS_VPI_EXPORT PLI_INT32 vpi_remove_cb(vpiHandle object) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* h = rt.find(object);
    if (!h || h->kind != HK_CB) { set_err("callback handle required"); return 0; }
    h->active = false;
    if (h->in_heap) {
        static_cast<void>(rt.timer_heap.try_erase(h->heap_h));
        h->in_heap = false;
    } else {
        rt.cbs.erase(std::remove(rt.cbs.begin(), rt.cbs.end(), h), rt.cbs.end());
    }
    rt.dyn.erase(h);
    return 1;
}

inline VS_VPI_EXPORT PLI_INT32 vpi_chk_error(p_vpi_error_info info) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance();
    if (rt.err.empty()) return 0;
    if (info) { rt.einfo = {vpiRun, vpiError, rt.err.data(), const_cast<char*>("VeloSim"), const_cast<char*>("VS_VPI"), nullptr, 0}; *info = rt.einfo; }
    return vpiError;
}

inline VS_VPI_EXPORT PLI_INT32 vpi_control(PLI_INT32 operation, ...) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    if (operation != vpiFinish) { set_err("only vpiFinish supported"); return 0; }
    if (rt.ctx) rt.ctx->gotFinish(true);
    return 1;
}

inline VS_VPI_EXPORT PLI_INT32 vpi_printf(PLI_BYTE8* fmt, ...) {
    va_list ap; va_start(ap, fmt); const int n = std::vfprintf(stdout, fmt, ap); va_end(ap); return n;
}

inline VS_VPI_EXPORT PLI_INT32 vpi_get_vlog_info(p_vpi_vlog_info info) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    if (!info) { set_err("null info"); return 0; }
    static char version[] = "1.0";
    info->product = rt.product.data(); info->version = version;
    info->argc = rt.ctx ? rt.ctx->argc() : 0; info->argv = rt.ctx ? rt.ctx->argv() : nullptr;
    return 1;
}

// ---------------------------------------------------------------------------------------------------------------
// Fast direct C ABI: no handles, no strings, no allocation. Signal ids are stable for the model's lifetime.
// ---------------------------------------------------------------------------------------------------------------
inline VS_VPI_EXPORT uint32_t velosim_fast_abi_version(void) { return 1u; }
inline VS_VPI_EXPORT uint32_t velosim_fast_signal_count(void) { return static_cast<uint32_t>(vsim_rt::Runtime::instance().sigs.size()); }
inline VS_VPI_EXPORT int32_t velosim_fast_find(const char* name) {
    auto& rt = vsim_rt::Runtime::instance();
    if (!name) return -1;
    auto it = rt.sig_names.find(name);
    return it == rt.sig_names.end() ? -1 : it->second;
}
inline VS_VPI_EXPORT int32_t velosim_fast_info(uint32_t id, uint32_t* width, int32_t* dir, int32_t* is_signed) {
    auto& rt = vsim_rt::Runtime::instance();
    if (id >= rt.sigs.size()) return -1;
    const auto& s = rt.sigs[id];
    if (width) *width = s.width;
    if (dir) *dir = s.dir;
    if (is_signed) *is_signed = s.sgn ? 1 : 0;
    return 0;
}
inline VS_VPI_EXPORT uint64_t velosim_fast_read_u64(uint32_t id) {
    auto& rt = vsim_rt::Runtime::instance();
    if (id >= rt.sigs.size()) return 0;
    const auto& s = rt.sigs[id];
    return vsim_rt::v_read64(vsim_rt::view_of(s));
}
inline VS_VPI_EXPORT int32_t velosim_fast_write_u64(uint32_t id, uint64_t val) {
    auto& rt = vsim_rt::Runtime::instance();
    if (id >= rt.sigs.size()) return -1;
    const auto& s = rt.sigs[id];
    std::vector<uint64_t> w(vsim_rt::nwords(s.width), 0); w[0] = val;
    vsim_rt::v_write(vsim_rt::view_of(s), w.data());
    return 0;
}
inline VS_VPI_EXPORT int32_t velosim_fast_read_batch_u32(const uint32_t* ids, uint32_t* vals, uint32_t count) {
    auto& rt = vsim_rt::Runtime::instance();
    for (uint32_t i = 0; i < count; ++i) if (ids[i] >= rt.sigs.size()) return -1;
    for (uint32_t i = 0; i < count; ++i) { const auto& s = rt.sigs[ids[i]]; vals[i] = static_cast<uint32_t>(vsim_rt::v_read64(vsim_rt::view_of(s))); }
    return 0;
}
inline VS_VPI_EXPORT int32_t velosim_fast_write_batch_u32(const uint32_t* ids, const uint32_t* vals, uint32_t count) {
    auto& rt = vsim_rt::Runtime::instance();
    for (uint32_t i = 0; i < count; ++i) if (ids[i] >= rt.sigs.size()) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        const auto& s = rt.sigs[ids[i]];
        if (s.width <= 32) { uint64_t w = vals[i]; vsim_rt::v_write(vsim_rt::view_of(s), &w); }
        else { std::vector<uint64_t> w(vsim_rt::nwords(s.width), 0); w[0] = vals[i]; vsim_rt::v_write(vsim_rt::view_of(s), w.data()); }
    }
    return 0;
}
inline VS_VPI_EXPORT int32_t velosim_fast_read_planes(uint32_t id, uint8_t* buf, uint32_t len) {
    auto& rt = vsim_rt::Runtime::instance();
    if (id >= rt.sigs.size() || !buf) return 1;
    const auto& s = rt.sigs[id];
    const uint32_t n = (s.width + 7u) / 8u;
    if (len != 3u * n) return 1;
    const uint32_t nw = vsim_rt::nwords(s.width);
    std::vector<uint64_t> a(nw), b(nw);
    vsim_rt::v_read_ab(vsim_rt::view_of(s), a.data(), b.data());
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t av = static_cast<uint8_t>(a[i >> 3] >> ((i & 7u) * 8u)), bv = static_cast<uint8_t>(b[i >> 3] >> ((i & 7u) * 8u));
        buf[i] = static_cast<uint8_t>(av & ~bv); buf[n + i] = bv; buf[2u * n + i] = static_cast<uint8_t>(bv & ~av);
    }
    return 0;
}
inline VS_VPI_EXPORT int32_t velosim_fast_write_planes(uint32_t id, const uint8_t* buf, uint32_t len) {
    auto& rt = vsim_rt::Runtime::instance();
    if (id >= rt.sigs.size() || !buf) return 1;
    const auto& s = rt.sigs[id];
    const uint32_t n = (s.width + 7u) / 8u;
    if (len != 3u * n) return 1;
    const uint32_t nw = vsim_rt::nwords(s.width);
    std::vector<uint64_t> a(nw, 0), b(nw, 0);
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t val = buf[i], unk = buf[n + i], z = buf[2u * n + i];
        if (!s.b_ptr) { if (unk || z) return 3; }
        else if ((val & unk) || (z & static_cast<uint8_t>(~unk))) return 1;
        a[i >> 3] |= static_cast<uint64_t>(static_cast<uint8_t>(val | (unk & static_cast<uint8_t>(~z)))) << ((i & 7u) * 8u);
        b[i >> 3] |= static_cast<uint64_t>(unk) << ((i & 7u) * 8u);
    }
    vsim_rt::v_write_ab(vsim_rt::view_of(s), a.data(), b.data());
    return 0;
}
inline VS_VPI_EXPORT void velosim_fast_eval(void) { auto& rt = vsim_rt::Runtime::instance(); if (rt.eval_fn) rt.eval_fn(); }
inline VS_VPI_EXPORT int32_t velosim_fast_step_cycles(uint32_t clk_id, uint64_t cycles) {
    auto& rt = vsim_rt::Runtime::instance();
    if (clk_id >= rt.sigs.size() || !rt.eval_fn || rt.sigs[clk_id].width != 1) return -1;
    if (rt.sigs[clk_id].b_ptr) {
        const vsim_rt::View v = vsim_rt::view_of(rt.sigs[clk_id]);
        for (uint64_t i = 0; i < cycles; ++i) { const uint64_t lo = 0, hi = 1; vsim_rt::v_write(v, &lo); rt.eval_fn(); vsim_rt::v_write(v, &hi); rt.eval_fn(); }
        return 0;
    }
    uint8_t* clk = static_cast<uint8_t*>(rt.sigs[clk_id].ptr);
    for (uint64_t i = 0; i < cycles; ++i) { *clk = 0; rt.eval_fn(); *clk = 1; rt.eval_fn(); }
    return 0;
}
} // extern "C"

inline void vsim_rt::Runtime::keep_exports() {
    static const void* const keep[] = {
        reinterpret_cast<const void*>(&vpi_handle_by_name), reinterpret_cast<const void*>(&vpi_handle_by_index), reinterpret_cast<const void*>(&vpi_handle),
        reinterpret_cast<const void*>(&vpi_iterate), reinterpret_cast<const void*>(&vpi_scan), reinterpret_cast<const void*>(&vpi_free_object),
        reinterpret_cast<const void*>(&vpi_compare_objects), reinterpret_cast<const void*>(&vpi_get), reinterpret_cast<const void*>(&vpi_get_str),
        reinterpret_cast<const void*>(&vpi_get_value), reinterpret_cast<const void*>(&vpi_put_value), reinterpret_cast<const void*>(&vpi_get_time),
        reinterpret_cast<const void*>(&vpi_register_cb), reinterpret_cast<const void*>(&vpi_remove_cb), reinterpret_cast<const void*>(&vpi_chk_error),
        reinterpret_cast<const void*>(&vpi_control), reinterpret_cast<const void*>(&vpi_printf), reinterpret_cast<const void*>(&vpi_get_vlog_info),
        reinterpret_cast<const void*>(&velosim_fast_abi_version), reinterpret_cast<const void*>(&velosim_fast_signal_count),
        reinterpret_cast<const void*>(&velosim_fast_find), reinterpret_cast<const void*>(&velosim_fast_info), reinterpret_cast<const void*>(&velosim_fast_read_u64),
        reinterpret_cast<const void*>(&velosim_fast_write_u64), reinterpret_cast<const void*>(&velosim_fast_read_batch_u32),
        reinterpret_cast<const void*>(&velosim_fast_write_batch_u32), reinterpret_cast<const void*>(&velosim_fast_read_planes),
        reinterpret_cast<const void*>(&velosim_fast_write_planes), reinterpret_cast<const void*>(&velosim_fast_eval),
        reinterpret_cast<const void*>(&velosim_fast_step_cycles)};
    static const void* const* volatile sink = keep;
    (void)sink;
}

// ---------------------------------------------------------------------------------------------------------------
// VerilatedVpi: callback dispatch used by Verilator-style simulation loops
// ---------------------------------------------------------------------------------------------------------------
struct VerilatedVpi {
    static bool callCbs(uint32_t reason) {
        using namespace vsim_rt; Runtime& rt = Runtime::instance();
        std::vector<H*> due;
        for (H* h : rt.cbs) if (h->active && static_cast<uint32_t>(h->cb.reason) == reason) due.push_back(h);
        bool any = false;
        for (H* h : due) { if (!rt.dyn.count(h) || !h->active) continue; h->active = false; invoke_cb(h); any = true; }
        sweep();
        return any;
    }
    static void callTimedCbs() {
        using namespace vsim_rt; Runtime& rt = Runtime::instance();
        const uint64_t now = rt.now();
        std::vector<H*> due;
        H* th = nullptr; uint64_t td = 0;
        while (rt.timer_heap.try_peek(th, td) == heapforge::status::ok && td <= now) {
            if (rt.timer_heap.try_pop(th, td) != heapforge::status::ok) break;
            if (th) { th->in_heap = false; if (th->active) due.push_back(th); }
        }
        bool any_overflow = false;
        for (H* h : rt.cbs) if (h->active && h->cb.reason == cbAfterDelay && h->fire <= now) { due.push_back(h); any_overflow = true; }
        if (any_overflow) std::sort(due.begin(), due.end(), [](H* a, H* b) { return a->fire != b->fire ? a->fire < b->fire : a->seq < b->seq; });
        for (H* h : due) { if (!rt.dyn.count(h) || !h->active) continue; h->active = false; invoke_cb(h); }
        sweep();
    }
    static bool callValueCbs() {
        using namespace vsim_rt; Runtime& rt = Runtime::instance();
        bool any = false;
        std::vector<H*> watch;
        for (H* h : rt.cbs) if (h->active && h->cb.reason == cbValueChange) watch.push_back(h);
        std::vector<uint64_t> cur;
        for (H* h : watch) {
            if (!rt.dyn.count(h) || !h->active) continue;
            H* obj = reinterpret_cast<H*>(h->cb.obj);
            if (obj && obj->kind == HK_SIG && rt.sigs[static_cast<size_t>(obj->a)].kind == 2 && rt.sigs[static_cast<size_t>(obj->a)].str_ptr) {
                const std::string& cs = *rt.sigs[static_cast<size_t>(obj->a)].str_ptr;
                if (cs != h->snap_str) { h->snap_str = cs; invoke_cb(h); any = true; }
                continue;
            }
            View v = rt.view(obj);
            const uint32_t sn = nwords(v.width);
            cur.assign(2u * sn, 0);
            v_read_ab(v, cur.data(), cur.data() + sn);
            if (cur != h->snap) { h->snap = cur; invoke_cb(h); any = true; }
        }
        return any;
    }
    static uint64_t cbNextDeadline() {
        using namespace vsim_rt; Runtime& rt = Runtime::instance();
        uint64_t best = std::numeric_limits<uint64_t>::max();
        H* th = nullptr; uint64_t td = 0;
        if (rt.timer_heap.try_peek(th, td) == heapforge::status::ok) best = td;
        for (H* h : rt.cbs) {
            if (!h->active) continue;
            if (h->cb.reason == cbAfterDelay) best = std::min(best, h->fire);
            else if (h->cb.reason == cbNextSimTime) best = std::min(best, rt.now() + 1);
        }
        return best;
    }
    static void doInertialPuts() {
        using namespace vsim_rt; Runtime& rt = Runtime::instance();
        auto q = std::move(rt.pending); rt.pending.clear();
        for (auto& p : q) {
            if (p.sig_idx >= 0 && static_cast<size_t>(p.sig_idx) < rt.sigs.size()) {
                SigDesc& sd = rt.sigs[static_cast<size_t>(p.sig_idx)];
                if (sd.forced) continue;
                if (p.has_str) {
                    if (sd.str_ptr) { *sd.str_ptr = p.str_val; continue; }
                    sd.str_val = p.str_val; sd.has_str = true;
                }
            }
            v_write_ab(p.v, p.a.data(), p.b.data());
        }
        for (auto& sd : rt.sigs) {
            if (sd.forced && sd.ptr && !sd.force_a.empty()) {
                View fv{sd.ptr, sd.width, sd.sgn, sd.b_ptr, sd.dirty_w};
                v_write_ab(fv, sd.force_a.data(), sd.force_b.data());
            }
        }
    }
private:
    static void sweep() {
        using namespace vsim_rt; Runtime& rt = Runtime::instance();
        // Inactive callbacks stay owned by the runtime until freed; drop them from the dispatch list.
        std::vector<H*> keep;
        for (H* h : rt.cbs) if (h->active) keep.push_back(h);
        rt.cbs.swap(keep);
    }
};

// ---------------------------------------------------------------------------------------------------------------
// VCD tracing (VerilatedVcdC / VerilatedFstC are the same writer; FST output is written as VCD)
// ---------------------------------------------------------------------------------------------------------------
class VerilatedVcdC {
public:
    VerilatedVcdC() = default;
    ~VerilatedVcdC() { close(); }
    VerilatedVcdC(const VerilatedVcdC&) = delete;
    VerilatedVcdC& operator=(const VerilatedVcdC&) = delete;
    void attach(vsim_rt::Runtime* rt) { rt_ = rt; }
    void open(const char* path) { close(); f_ = std::fopen(path, "wb"); header_ = false; }
    bool isOpen() const { return f_ != nullptr; }
    void set_time_unit(const char*) {}
    void set_time_resolution(const char*) {}
    void spTrace(void*) {}
    void flush() { if (f_) std::fflush(f_); }
    void dump(uint64_t t) {
        if (!f_ || !rt_) return;
        if (!header_) write_header();
        std::fprintf(f_, "#%llu\n", static_cast<unsigned long long>(t));
        std::vector<uint64_t> cur;
        for (size_t i = 0; i < rt_->sigs.size(); ++i) {
            const auto& s = rt_->sigs[i];
            const uint32_t n = vsim_rt::nwords(s.width);
            cur.assign(2u * n, 0);
            vsim_rt::v_read_ab(vsim_rt::view_of(s), cur.data(), cur.data() + n);
            if (!first_ && cur == prev_[i]) continue;
            prev_[i] = cur;
            emit(i, cur, s.width);
        }
        first_ = false;
    }
    void close() { if (f_) { std::fclose(f_); f_ = nullptr; } header_ = false; first_ = true; }
private:
    static std::string ident(size_t i) { std::string s; do { s += static_cast<char>(33 + i % 94); i /= 94; } while (i); return s; }
    void emit(size_t i, const std::vector<uint64_t>& ab, uint32_t width) {
        const uint32_t n = vsim_rt::nwords(width);
        const uint64_t* a = ab.data(); const uint64_t* b = ab.data() + n;
        if (width == 1) { std::fprintf(f_, "%c%s\n", vsim_rt::ab_char(vsim_rt::bit_of(a, 0), vsim_rt::bit_of(b, 0)), ident(i).c_str()); return; }
        std::string bits;
        bool started = false;
        for (uint32_t k = width; k-- > 0;) {
            const char c = vsim_rt::ab_char(vsim_rt::bit_of(a, k), vsim_rt::bit_of(b, k));
            if (c != '0') started = true;
            if (started) bits += c;
        }
        if (bits.empty()) bits = "0";
        std::fprintf(f_, "b%s %s\n", bits.c_str(), ident(i).c_str());
    }
    void scope(int32_t sc) {
        const auto& s = rt_->scopes[static_cast<size_t>(sc)];
        std::fprintf(f_, "$scope module %s $end\n", s.name.c_str());
        for (size_t i = 0; i < rt_->sigs.size(); ++i) {
            const auto& g = rt_->sigs[i];
            if (g.scope != sc) continue;
            if (g.width == 1 && !g.has_range) std::fprintf(f_, "$var wire 1 %s %s $end\n", ident(i).c_str(), g.name.c_str());
            else std::fprintf(f_, "$var wire %u %s %s [%d:%d] $end\n", g.width, ident(i).c_str(), g.name.c_str(), g.left, g.right);
        }
        for (size_t k = 0; k < rt_->scopes.size(); ++k) if (rt_->scopes[k].parent == sc) scope(static_cast<int32_t>(k));
        std::fprintf(f_, "$upscope $end\n");
    }
    void write_header() {
        std::fprintf(f_, "$version VeloSim $end\n$timescale 1ps $end\n");
        if (!rt_->scopes.empty()) scope(0);
        std::fprintf(f_, "$enddefinitions $end\n");
        prev_.assign(rt_->sigs.size(), std::vector<uint64_t>());
        header_ = true; first_ = true;
    }
    FILE* f_ = nullptr;
    vsim_rt::Runtime* rt_ = nullptr;
    bool header_ = false, first_ = true;
    std::vector<std::vector<uint64_t>> prev_;
};using VerilatedFstC = VerilatedVcdC;
