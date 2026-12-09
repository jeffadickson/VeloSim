// velosim_verilated.hpp - Verilator-compatible runtime for velosim_cc models.
// Provides VerilatedContext / Verilated / VerilatedVpi / VerilatedVcdC, an IEEE 1364/1800 VPI subset that reads and
// writes live model memory (arbitrary widths), and a zero-overhead "fast" C ABI (velosim_fast_*).
// Self-contained C++20; works with Clang, GCC and MSVC. Do not edit: emitted by velosim_cc.
#pragma once
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#if defined(_WIN32)
#define VS_VPI_EXPORT __declspec(dllexport)
#else
#define VS_VPI_EXPORT __attribute__((visibility("default")))
#endif

#ifndef VPI_USER_H
#define VPI_USER_H
typedef int32_t PLI_INT32;
typedef uint32_t PLI_UINT32;
typedef char PLI_BYTE8;
typedef PLI_UINT32* vpiHandle;
typedef struct t_vpi_time { PLI_INT32 type; PLI_UINT32 high, low; double real; } s_vpi_time, *p_vpi_time;
typedef struct t_vpi_vecval { PLI_INT32 aval, bval; } s_vpi_vecval, *p_vpi_vecval;
struct t_vpi_strengthval;
typedef struct t_vpi_value {
    PLI_INT32 format;
    union { PLI_BYTE8* str; PLI_INT32 scalar; PLI_INT32 integer; double real; p_vpi_time time; p_vpi_vecval vector; struct t_vpi_strengthval* strength; PLI_BYTE8* misc; } value;
} s_vpi_value, *p_vpi_value;
typedef struct t_cb_data { PLI_INT32 reason; PLI_INT32 (*cb_rtn)(struct t_cb_data*); vpiHandle obj; p_vpi_time time; p_vpi_value value; PLI_INT32 index; PLI_BYTE8* user_data; } s_cb_data, *p_cb_data;
typedef struct t_vpi_error_info { PLI_INT32 state, level; PLI_BYTE8 *message, *product, *code, *file; PLI_INT32 line; } s_vpi_error_info, *p_vpi_error_info;
typedef struct t_vpi_vlog_info { PLI_INT32 argc; PLI_BYTE8** argv; PLI_BYTE8 *product, *version; } s_vpi_vlog_info, *p_vpi_vlog_info;
#define vpiType 1
#define vpiName 2
#define vpiFullName 3
#define vpiSize 4
#define vpiFile 5
#define vpiTopModule 7
#define vpiDefName 9
#define vpiTimePrecision 12
#define vpiDefFile 15
#define vpiScalar 17
#define vpiVector 18
#define vpiDirection 20
#define vpiSigned 65
#define vpiLeftRange 79
#define vpiLowConn 80
#define vpiRightRange 83
#define vpiRange 83
#define vpiGenScope 134
#define vpiPackage 600
#define vpiRegArray 116
#define vpiNetArray 114
#define vpiIntegerVar 25
#define vpiRealVar 47
#define vpiStringVar 616
#define vpiAutomatic 50
#define vpiScope 84
#define vpiIterator 27
#define vpiMemory 29
#define vpiMemoryWord 30
#define vpiModule 32
#define vpiNamedBegin 33
#define vpiNet 36
#define vpiParameter 41
#define vpiPort 44
#define vpiReg 48
#define vpiCallback 107
#define vpiConstant 7
#define vpiConstType 720
#define vpiDecConst 1
#define vpiRealConst 2
#define vpiBinaryConst 3
#define vpiOctConst 4
#define vpiHexConst 5
#define vpiStringConst 6
#define vpiIntConst 7
#define vpiInput 1
#define vpiOutput 2
#define vpiInout 3
#define vpiNoDirection 5
#define vpiBinStrVal 1
#define vpiOctStrVal 2
#define vpiDecStrVal 3
#define vpiHexStrVal 4
#define vpiScalarVal 5
#define vpiIntVal 6
#define vpiVectorVal 9
#define vpiSuppressVal 13
#define vpiNoDelay 1
#define vpiInertialDelay 2
#define vpiForceFlag 5
#define vpiReleaseFlag 6
#define vpi0 0
#define vpi1 1
#define vpiZ 2
#define vpiX 3
#define vpiScaledRealTime 1
#define vpiSimTime 2
#define vpiSuppressTime 3
#define vpiRun 3
#define vpiError 3
#define vpiFinish 67
#define cbValueChange 1
#define cbReadWriteSynch 6
#define cbReadOnlySynch 7
#define cbNextSimTime 8
#define cbAfterDelay 9
#define cbStartOfSimulation 11
#define cbEndOfSimulation 12
#endif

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

struct ScopeDesc { std::string name, full, def; int32_t parent = -1; };
struct SigDesc { std::string name, full; int32_t scope = 0; void* ptr = nullptr; uint32_t width = 1; int32_t dir = 0, left = 0, right = 0; bool sgn = false, has_range = false; };
struct ArrDesc { std::string name, full; int32_t scope = 0; void* base = nullptr; uint32_t ew = 1, stride = 1; int64_t lo = 0, depth = 0; bool sgn = false; };

struct View { void* ptr = nullptr; uint32_t width = 1; bool sgn = false; };

inline uint32_t nwords(uint32_t w) { return (w + 63u) >> 6; }
inline uint64_t mask64(uint32_t w) { return w >= 64u ? ~0ULL : ((1ULL << w) - 1ULL); }
inline uint32_t stride_of(uint32_t w) { return w <= 8 ? 1u : w <= 16 ? 2u : w <= 32 ? 4u : w <= 64 ? 8u : nwords(w) * 8u; }

inline void v_read(const View& v, uint64_t* out) {
    if (v.width <= 8) out[0] = *static_cast<const uint8_t*>(v.ptr);
    else if (v.width <= 16) { uint16_t x; std::memcpy(&x, v.ptr, 2); out[0] = x; }
    else if (v.width <= 32) { uint32_t x; std::memcpy(&x, v.ptr, 4); out[0] = x; }
    else if (v.width <= 64) { uint64_t x; std::memcpy(&x, v.ptr, 8); out[0] = x; }
    else std::memcpy(out, v.ptr, nwords(v.width) * 8u);
}
inline uint64_t v_read64(const View& v) {
    if (v.width <= 8) return *static_cast<const uint8_t*>(v.ptr);
    uint64_t t[1]; if (v.width <= 64) { v_read(v, t); return t[0]; }
    uint64_t x; std::memcpy(&x, v.ptr, 8); return x;
}
inline void v_write(const View& v, const uint64_t* in) {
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

enum HK { HK_SCOPE, HK_SIG, HK_ARR, HK_WORD, HK_RANGE, HK_ITER, HK_CB };

struct H {
    int kind = HK_SIG;
    int32_t a = 0;      // scope / sig / arr index
    int64_t b = 0;      // word element index or range value
    bool dyn = false;   // user-owned (must be freed)
    // iterator
    std::vector<H*> items; size_t cursor = 0;
    // callback
    s_cb_data cb{}; s_vpi_time cbt{}; s_vpi_value cbv{}; bool active = true; uint64_t fire = 0;
    std::vector<uint64_t> snap; uint32_t seq = 0; vpiHandle obj_user = nullptr;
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
    std::vector<std::pair<View, std::vector<uint64_t>>> pending;
    std::string err, sbuf;
    std::vector<s_vpi_vecval> vbuf;
    uint32_t cb_seq = 0;
    s_vpi_error_info einfo{};

    void attach(VerilatedContext* c, std::function<void()> ev, const void* who, const char* prod) {
        if (owner && owner != who) detach(owner);
        ctx = c ? c : Verilated::defaultContextp();
        eval_fn = std::move(ev);
        owner = who;
        product = prod ? prod : "VeloSim";
        scopes.clear(); sigs.clear(); arrs.clear(); sig_names.clear(); arr_names.clear(); scope_names.clear();
        sig_h.clear(); scope_h.clear(); arr_h.clear(); canon.clear(); dyn.clear(); cbs.clear(); pending.clear(); err.clear();
    }
    void detach(const void* who) {
        if (owner != who) return;
        owner = nullptr; eval_fn = nullptr; dyn.clear(); cbs.clear(); pending.clear();
        sig_h.clear(); scope_h.clear(); arr_h.clear(); canon.clear(); sigs.clear(); arrs.clear(); scopes.clear();
        sig_names.clear(); arr_names.clear(); scope_names.clear();
    }
    int32_t add_scope(const char* name, const char* def, int32_t parent) {
        ScopeDesc s; s.name = name; s.def = def; s.parent = parent;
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
    void add_sig(int32_t scope, const char* name, void* ptr, uint32_t width, int32_t dir, bool sgn, int32_t left = INT32_MIN, int32_t right = 0, bool has_range = false) {
        SigDesc s; s.name = name; s.scope = scope; s.ptr = ptr; s.width = width; s.dir = dir; s.sgn = sgn;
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
    void add_arr(int32_t scope, const char* name, void* base, uint32_t ew, uint32_t stride, int64_t lo, int64_t depth, bool sgn) {
        ArrDesc a; a.name = name; a.scope = scope; a.base = base; a.ew = ew; a.stride = stride; a.lo = lo; a.depth = depth; a.sgn = sgn;
        a.full = scopes[static_cast<size_t>(scope)].full + "." + a.name;
        arrs.push_back(a);
        auto h = std::make_unique<H>(); h->kind = HK_ARR; h->a = static_cast<int32_t>(arrs.size() - 1);
        canon.insert(h.get());
        arr_h.push_back(std::move(h));
        const int32_t id = static_cast<int32_t>(arrs.size() - 1);
        arr_names.emplace(a.full, id); arr_names.emplace("TOP." + a.full, id);
        if (scope == 0) { arr_names.emplace("TOP." + a.name, id); arr_names.emplace(a.name, id); }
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
        if (h->kind == HK_SIG) { const SigDesc& s = sigs[static_cast<size_t>(h->a)]; v.ptr = s.ptr; v.width = s.width; v.sgn = s.sgn; }
        else if (h->kind == HK_WORD) { const ArrDesc& a = arrs[static_cast<size_t>(h->a)]; v.ptr = static_cast<char*>(a.base) + static_cast<size_t>(h->b) * a.stride; v.width = a.ew; v.sgn = a.sgn; }
        return v;
    }
    uint64_t now() const { return ctx ? ctx->time() : 0; }
};

inline void set_err(const char* m) { Runtime::instance().err = m; }

// ---- value formatting ----
inline std::string fmt_radix(const uint64_t* w, uint32_t width, int bitsPer) {
    std::string out;
    const int digits = static_cast<int>((width + bitsPer - 1) / bitsPer);
    for (int d = digits - 1; d >= 0; --d) {
        unsigned v = 0;
        for (int b = 0; b < bitsPer; ++b) {
            const uint32_t pos = static_cast<uint32_t>(d * bitsPer + b);
            if (pos < width) v |= static_cast<unsigned>((w[pos >> 6] >> (pos & 63)) & 1ULL) << b;
        }
        out += "0123456789abcdef"[v];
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
    std::vector<uint64_t> w(n);
    v_read(v, w.data());
    switch (val->format) {
        case vpiBinStrVal: {
            rt.sbuf.assign(v.width, '0');
            for (uint32_t i = 0; i < v.width; ++i) if ((w[i >> 6] >> (i & 63)) & 1ULL) rt.sbuf[v.width - 1 - i] = '1';
            val->value.str = rt.sbuf.data(); break;
        }
        case vpiOctStrVal: rt.sbuf = fmt_radix(w.data(), v.width, 3); val->value.str = rt.sbuf.data(); break;
        case vpiHexStrVal: rt.sbuf = fmt_radix(w.data(), v.width, 4); val->value.str = rt.sbuf.data(); break;
        case vpiDecStrVal: rt.sbuf = fmt_dec(w, v.width, v.sgn); val->value.str = rt.sbuf.data(); break;
        case vpiIntVal: {
            uint32_t x = static_cast<uint32_t>(w[0]);
            if (v.sgn && v.width < 32 && ((w[0] >> (v.width - 1)) & 1ULL)) x |= ~0u << v.width;
            val->value.integer = static_cast<PLI_INT32>(x); break;
        }
        case vpiScalarVal: val->value.scalar = static_cast<PLI_INT32>(w[0] & 1ULL) ? vpi1 : vpi0; break;
        case vpiVectorVal: {
            const uint32_t nv = (v.width + 31u) / 32u;
            rt.vbuf.assign(nv, s_vpi_vecval{0, 0});
            for (uint32_t i = 0; i < nv; ++i) rt.vbuf[i].aval = static_cast<PLI_INT32>(static_cast<uint32_t>(w[i >> 1] >> ((i & 1u) * 32u)));
            val->value.vector = rt.vbuf.data(); break;
        }
        case vpiSuppressVal: break;
        default: set_err("unsupported VPI value format");
    }
}

inline int digit_of(char c) { if (c >= '0' && c <= '9') return c - '0'; if (c >= 'a' && c <= 'f') return c - 'a' + 10; if (c >= 'A' && c <= 'F') return c - 'A' + 10; return -1; }

inline bool put_value(const View& v, p_vpi_value val) {
    const uint32_t n = nwords(v.width);
    std::vector<uint64_t> w(std::max<uint32_t>(n, 1u), 0);
    auto setbit = [&](uint32_t pos) { if (pos < v.width) w[pos >> 6] |= 1ULL << (pos & 63); };
    switch (val->format) {
        case vpiBinStrVal: {
            const char* s = val->value.str; if (!s) { set_err("null binary string"); return false; }
            const size_t len = std::strlen(s);
            for (size_t i = 0; i < len; ++i) { const char c = s[len - 1 - i]; if (c == '1') setbit(static_cast<uint32_t>(i)); else if (c != '0' && c != 'x' && c != 'X' && c != 'z' && c != 'Z' && c != '_') { set_err("invalid binary digit"); return false; } }
            break;
        }
        case vpiOctStrVal: case vpiHexStrVal: {
            const int bp = val->format == vpiOctStrVal ? 3 : 4; const char* s = val->value.str; if (!s) { set_err("null radix string"); return false; }
            const size_t len = std::strlen(s);
            for (size_t i = 0; i < len; ++i) {
                const char c = s[len - 1 - i]; const int d = (c == 'x' || c == 'X' || c == 'z' || c == 'Z') ? 0 : digit_of(c);
                if (d < 0 || d >= (1 << bp)) { set_err("invalid radix digit"); return false; }
                for (int b = 0; b < bp; ++b) if ((d >> b) & 1) setbit(static_cast<uint32_t>(i * static_cast<size_t>(bp) + static_cast<size_t>(b)));
            }
            break;
        }
        case vpiDecStrVal: {
            const char* s = val->value.str; if (!s || !*s) { set_err("empty decimal string"); return false; }
            bool neg = false; if (*s == '-') { neg = true; ++s; }
            for (; *s; ++s) {
                if (*s < '0' || *s > '9') { set_err("invalid decimal digit"); return false; }
                uint64_t carry = static_cast<uint64_t>(*s - '0');
                for (uint32_t i = 0; i < w.size(); ++i) {
                    const uint64_t lo = (w[i] & 0xFFFFFFFFULL) * 10u + carry;
                    const uint64_t hi = (w[i] >> 32) * 10u + (lo >> 32);
                    w[i] = (hi << 32) | (lo & 0xFFFFFFFFULL); carry = hi >> 32;
                }
            }
            if (neg) { uint64_t carry = 1; for (uint32_t i = 0; i < w.size(); ++i) { w[i] = ~w[i] + carry; carry = (carry && w[i] == 0) ? 1 : 0; } }
            break;
        }
        case vpiIntVal: {
            const int64_t x = val->value.integer;
            w[0] = static_cast<uint64_t>(x);
            if (x < 0) for (uint32_t i = 1; i < w.size(); ++i) w[i] = ~0ULL;
            break;
        }
        case vpiScalarVal: { const int s = val->value.scalar; if (s == vpi1) w[0] = 1; break; }
        case vpiVectorVal: {
            if (!val->value.vector) { set_err("null vector"); return false; }
            for (uint32_t i = 0; i < (v.width + 31u) / 32u; ++i) {
                const uint64_t a = static_cast<uint32_t>(val->value.vector[i].aval), b = static_cast<uint32_t>(val->value.vector[i].bval);
                w[i >> 1] |= (a & ~b & 0xFFFFFFFFULL) << ((i & 1u) * 32u);
            }
            break;
        }
        default: set_err("unsupported VPI deposit format"); return false;
    }
    v_write(v, w.data());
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
        return reinterpret_cast<vpiHandle>(rt.make(HK_WORD, h->a, k));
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
        if (h->kind == HK_SIG) {
            const SigDesc& s = rt.sigs[static_cast<size_t>(h->a)];
            if (!s.has_range && s.width <= 1) return nullptr;
            return reinterpret_cast<vpiHandle>(rt.make(HK_RANGE, 0, relation == vpiLeftRange ? s.left : s.right));
        }
        if (h->kind == HK_ARR) {
            const ArrDesc& a = rt.arrs[static_cast<size_t>(h->a)];
            return reinterpret_cast<vpiHandle>(rt.make(HK_RANGE, 0, relation == vpiLeftRange ? a.lo + a.depth - 1 : a.lo));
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
        if (kind != vpiModule) return nullptr;
        if (!rt.scope_h.empty()) items.push_back(rt.scope_h[0].get());
    } else {
        H* h = rt.find(scope);
        if (!h || h->kind != HK_SCOPE) return nullptr;
        const int32_t sc = h->a;
        if (kind == vpiModule) { for (size_t i = 0; i < rt.scopes.size(); ++i) if (rt.scopes[i].parent == sc) items.push_back(rt.scope_h[i].get()); }
        else if (kind == vpiReg || kind == vpiNet || kind == vpiPort) {
            for (size_t i = 0; i < rt.sigs.size(); ++i) if (rt.sigs[i].scope == sc && (kind != vpiPort || rt.sigs[i].dir != 0)) items.push_back(rt.sig_h[i].get());
        } else if (kind == vpiMemory) { for (size_t i = 0; i < rt.arrs.size(); ++i) if (rt.arrs[i].scope == sc) items.push_back(rt.arr_h[i].get()); }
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
            switch (h->kind) { case HK_SCOPE: return vpiModule; case HK_SIG: return rt.sigs[static_cast<size_t>(h->a)].dir ? vpiPort : vpiReg; case HK_ARR: return vpiMemory; case HK_WORD: return vpiMemoryWord; case HK_RANGE: return vpiConstant; case HK_ITER: return vpiIterator; default: return vpiCallback; }
        case vpiConstType: return h->kind == HK_RANGE ? vpiIntConst : 0;
        case vpiTopModule: return h->kind == HK_SCOPE && rt.scopes[static_cast<size_t>(h->a)].parent < 0;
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
    get_value(rt.view(h), value);
}

inline VS_VPI_EXPORT vpiHandle vpi_put_value(vpiHandle object, p_vpi_value value, p_vpi_time time, PLI_INT32 flags) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    (void)time;
    if (!value) { set_err("null VPI value"); return nullptr; }
    H* h = rt.find(object);
    if (!h || (h->kind != HK_SIG && h->kind != HK_WORD)) { set_err("signal handle required"); return nullptr; }
    View v = rt.view(h);
    if (flags == vpiReleaseFlag) return nullptr;
    if (flags == vpiInertialDelay) {
        // Parse into scratch limb storage so errors surface now; the words are committed by VerilatedVpi::doInertialPuts().
        std::vector<uint64_t> scratch(nwords(v.width) + 1, 0);
        View sv; sv.ptr = scratch.data(); sv.width = v.width; sv.sgn = v.sgn;
        if (!put_value(sv, value)) return nullptr;
        std::vector<uint64_t> words(nwords(v.width), 0);
        v_read(sv, words.data());
        rt.pending.emplace_back(v, std::move(words));
        return nullptr;
    }
    if (flags != vpiNoDelay && flags != vpiForceFlag) { set_err("unsupported VPI put flag"); return nullptr; }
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
    }
    if (data->reason == cbValueChange) { View v = rt.view(obj); h->snap.assign(nwords(v.width), 0); v_read(v, h->snap.data()); }
    rt.cbs.push_back(h);
    return reinterpret_cast<vpiHandle>(h);
}

inline VS_VPI_EXPORT PLI_INT32 vpi_remove_cb(vpiHandle object) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* h = rt.find(object);
    if (!h || h->kind != HK_CB) { set_err("callback handle required"); return 0; }
    h->active = false;
    rt.cbs.erase(std::remove(rt.cbs.begin(), rt.cbs.end(), h), rt.cbs.end());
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
    return vsim_rt::v_read64(vsim_rt::View{s.ptr, s.width, s.sgn});
}
inline VS_VPI_EXPORT int32_t velosim_fast_write_u64(uint32_t id, uint64_t val) {
    auto& rt = vsim_rt::Runtime::instance();
    if (id >= rt.sigs.size()) return -1;
    const auto& s = rt.sigs[id];
    std::vector<uint64_t> w(vsim_rt::nwords(s.width), 0); w[0] = val;
    vsim_rt::v_write(vsim_rt::View{s.ptr, s.width, s.sgn}, w.data());
    return 0;
}
inline VS_VPI_EXPORT int32_t velosim_fast_read_batch_u32(const uint32_t* ids, uint32_t* vals, uint32_t count) {
    auto& rt = vsim_rt::Runtime::instance();
    for (uint32_t i = 0; i < count; ++i) if (ids[i] >= rt.sigs.size()) return -1;
    for (uint32_t i = 0; i < count; ++i) { const auto& s = rt.sigs[ids[i]]; vals[i] = static_cast<uint32_t>(vsim_rt::v_read64(vsim_rt::View{s.ptr, s.width, s.sgn})); }
    return 0;
}
inline VS_VPI_EXPORT int32_t velosim_fast_write_batch_u32(const uint32_t* ids, const uint32_t* vals, uint32_t count) {
    auto& rt = vsim_rt::Runtime::instance();
    for (uint32_t i = 0; i < count; ++i) if (ids[i] >= rt.sigs.size()) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        const auto& s = rt.sigs[ids[i]];
        if (s.width <= 32) { uint64_t w = vals[i]; vsim_rt::v_write(vsim_rt::View{s.ptr, s.width, s.sgn}, &w); }
        else { std::vector<uint64_t> w(vsim_rt::nwords(s.width), 0); w[0] = vals[i]; vsim_rt::v_write(vsim_rt::View{s.ptr, s.width, s.sgn}, w.data()); }
    }
    return 0;
}
inline VS_VPI_EXPORT int32_t velosim_fast_read_planes(uint32_t id, uint8_t* buf, uint32_t len) {
    auto& rt = vsim_rt::Runtime::instance();
    if (id >= rt.sigs.size() || !buf) return 1;
    const auto& s = rt.sigs[id];
    const uint32_t n = (s.width + 7u) / 8u;
    if (len != 3u * n) return 1;
    std::vector<uint64_t> w(vsim_rt::nwords(s.width));
    vsim_rt::v_read(vsim_rt::View{s.ptr, s.width, s.sgn}, w.data());
    for (uint32_t i = 0; i < n; ++i) buf[i] = static_cast<uint8_t>(w[i >> 3] >> ((i & 7u) * 8u));
    std::memset(buf + n, 0, 2u * n);
    return 0;
}
inline VS_VPI_EXPORT int32_t velosim_fast_write_planes(uint32_t id, const uint8_t* buf, uint32_t len) {
    auto& rt = vsim_rt::Runtime::instance();
    if (id >= rt.sigs.size() || !buf) return 1;
    const auto& s = rt.sigs[id];
    const uint32_t n = (s.width + 7u) / 8u;
    if (len != 3u * n) return 1;
    for (uint32_t i = 0; i < 2u * n; ++i) if (buf[n + i]) return 3;
    std::vector<uint64_t> w(vsim_rt::nwords(s.width), 0);
    for (uint32_t i = 0; i < n; ++i) w[i >> 3] |= static_cast<uint64_t>(buf[i]) << ((i & 7u) * 8u);
    vsim_rt::v_write(vsim_rt::View{s.ptr, s.width, s.sgn}, w.data());
    return 0;
}
inline VS_VPI_EXPORT void velosim_fast_eval(void) { auto& rt = vsim_rt::Runtime::instance(); if (rt.eval_fn) rt.eval_fn(); }
inline VS_VPI_EXPORT int32_t velosim_fast_step_cycles(uint32_t clk_id, uint64_t cycles) {
    auto& rt = vsim_rt::Runtime::instance();
    if (clk_id >= rt.sigs.size() || !rt.eval_fn || rt.sigs[clk_id].width != 1) return -1;
    uint8_t* clk = static_cast<uint8_t*>(rt.sigs[clk_id].ptr);
    for (uint64_t i = 0; i < cycles; ++i) { *clk = 0; rt.eval_fn(); *clk = 1; rt.eval_fn(); }
    return 0;
}

} // extern "C"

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
        std::vector<H*> due;
        for (H* h : rt.cbs) if (h->active && h->cb.reason == cbAfterDelay && h->fire <= rt.now()) due.push_back(h);
        std::sort(due.begin(), due.end(), [](H* a, H* b) { return a->fire != b->fire ? a->fire < b->fire : a->seq < b->seq; });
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
            View v = rt.view(reinterpret_cast<H*>(h->cb.obj));
            cur.assign(nwords(v.width), 0);
            v_read(v, cur.data());
            if (cur != h->snap) { h->snap = cur; invoke_cb(h); any = true; }
        }
        return any;
    }
    static uint64_t cbNextDeadline() {
        using namespace vsim_rt; Runtime& rt = Runtime::instance();
        uint64_t best = std::numeric_limits<uint64_t>::max();
        for (H* h : rt.cbs) if (h->active && h->cb.reason == cbAfterDelay) best = std::min(best, h->fire);
        return best;
    }
    static void doInertialPuts() {
        using namespace vsim_rt; Runtime& rt = Runtime::instance();
        auto q = std::move(rt.pending); rt.pending.clear();
        for (auto& [v, w] : q) v_write(v, w.data());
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
            cur.assign(vsim_rt::nwords(s.width), 0);
            vsim_rt::v_read(vsim_rt::View{s.ptr, s.width, s.sgn}, cur.data());
            if (!first_ && cur == prev_[i]) continue;
            prev_[i] = cur;
            emit(i, cur, s.width);
        }
        first_ = false;
    }
    void close() { if (f_) { std::fclose(f_); f_ = nullptr; } header_ = false; first_ = true; }
private:
    static std::string ident(size_t i) { std::string s; do { s += static_cast<char>(33 + i % 94); i /= 94; } while (i); return s; }
    void emit(size_t i, const std::vector<uint64_t>& w, uint32_t width) {
        if (width == 1) { std::fprintf(f_, "%c%s\n", (w[0] & 1ULL) ? '1' : '0', ident(i).c_str()); return; }
        std::string bits;
        bool started = false;
        for (uint32_t b = width; b-- > 0;) {
            const bool one = (w[b >> 6] >> (b & 63)) & 1ULL;
            if (one) started = true;
            if (started) bits += one ? '1' : '0';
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
};
using VerilatedFstC = VerilatedVcdC;
