// velosim_verilated.hpp - Verilator-compatible runtime for velosim_cc models.
// Provides VerilatedContext / Verilated / VerilatedVpi / VerilatedVcdC, an IEEE 1364/1800 VPI subset that reads and
// writes live model memory (arbitrary widths), and a zero-overhead "fast" C ABI (velosim_fast_*).
// Self-contained C++26; works with Clang, GCC and MSVC. Do not edit: emitted by velosim_cc.
#pragma once
// Also by name: velosim_build precompiles a copy of this file.
#ifndef VELOSIM_VERILATED_HPP
#define VELOSIM_VERILATED_HPP
#include <algorithm>
#include <atomic>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cinttypes>
#include <cstring>
#include <cerrno>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <format>
#include <initializer_list>
#include <functional>
#include <limits>
#include <locale>
#include <map>
#include <memory>
#include <optional>
#include <numeric>
#include <random>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#ifndef _WIN32
#include <sys/wait.h>
#endif

#if defined(__cplusplus) && __cplusplus >= 202002L
#include <coroutine>
#endif

#include "velosim_simd.hpp"

#if defined(__clang__)
// SystemVerilog rounds the result of every operator on reals. Without this, a processor that can multiply and add in one step
// rounds once for both, and a model would print other numbers on ARM than on x86-64.
#pragma STDC FP_CONTRACT OFF
#endif

#if defined(_WIN32)
#define VS_VPI_EXPORT __declspec(dllexport)
#define VS_DPI_EXPORT __declspec(dllexport)
#else
#define VS_VPI_EXPORT __attribute__((visibility("default")))
// Only user C code may call an export, so the model's own unit has to emit it unasked.
#define VS_DPI_EXPORT __attribute__((visibility("default"), used))
#endif

#include "velosim_files.hpp"
#include "velosim_log.hpp"
#include "velosim_vpi_decls.h"
#include "svdpi.h"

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


#ifndef VSIM_VERILATOR_SCALAR_TYPEDEFS
#define VSIM_VERILATOR_SCALAR_TYPEDEFS
using CData = uint8_t;
using SData = uint16_t;
using IData = uint32_t;
using QData = uint64_t;
using WData = uint32_t;
using EData = uint32_t;
using vluint8_t = uint8_t;
using vluint16_t = uint16_t;
using vluint32_t = uint32_t;
using vluint64_t = uint64_t;
#endif

// Wide values in the text of a $c call, which sees them as arrays of 32-bit words.
class WDataInP {
  const EData* data_;
public:
  explicit WDataInP(const EData* data) : data_(data) {}
  static WDataInP external(const EData* data) { return WDataInP(data); }
  EData operator[](size_t i) const { return data_[i]; }
};

namespace vsim_rt {
// Copy a value between C++ code and a variable of W bits.
template <unsigned W, class T, class A> void c_load(T& to, const A& from) {
  if constexpr (std::is_same_v<T, A>) {
    to = from;
  } else if constexpr (requires { to.w[0]; to.norm(); }) {
    to = T{};
    if constexpr (std::is_arithmetic_v<A>) to.w[0] = static_cast<uint64_t>(from);
    else for (unsigned i = 0; i < (W + 31) / 32; ++i) to.w[i / 2] |= static_cast<uint64_t>(from[i]) << (i % 2 * 32);
    to.norm();
  } else {
    to = static_cast<T>(static_cast<uint64_t>(from) & (W < 64 ? (uint64_t{1} << (W % 64)) - 1 : ~uint64_t{0}));
  }
}
template <unsigned W, class T, class A> void c_store(A&& to, const T& from) {
  if constexpr (std::is_same_v<std::remove_reference_t<A>, T>) {
    to = from;
  } else if constexpr (requires { from.w[0]; }) {
    for (unsigned i = 0; i < (W + 31) / 32; ++i) to[i] = static_cast<EData>(from.w[i / 2] >> (i % 2 * 32));
  } else {
    to = static_cast<std::remove_reference_t<A>>(from);
  }
}
} // namespace vsim_rt

template <class T> void VL_ASSIGN_W(int bits, T& to, const WDataInP& from) {
  T value{};
  for (int i = 0; i < (bits + 31) / 32; ++i) value.w[i / 2] |= static_cast<uint64_t>(from[static_cast<size_t>(i)]) << (i % 2 * 32);
  value.norm();
  to = value;
}

// ---------------------------------------------------------------------------------------------------------------
// Coverage data
// ---------------------------------------------------------------------------------------------------------------
namespace vsim_rt {
/// One coverage point of a generated model. The key is a list of \001<name>\002<value> fields, already escaped.
struct CoveragePoint { const char* key; const char* hier; };

/// Counts the changes since the last call, for the bits in `mask`: two counters for each, rising and falling.
inline void cover_toggles(uint32_t* hits, uint64_t now, uint64_t& last, uint64_t mask) {
    uint64_t changed = (now ^ last) & mask;
    if (!changed) return;
    last = now;
    const bool from_zero = (mask & (mask + 1)) == 0; // Most signals have all of their bits counted
    for (; changed; changed &= changed - 1) {
        const int place = std::countr_zero(changed);
        const size_t point = static_cast<size_t>(from_zero ? place : std::popcount(mask & ((uint64_t{1} << place) - 1)));
        ++hits[2 * point + (~now >> place & 1)];
    }
}
}

/// Owns the hit counters of every model in a context, so that data can still be written after a model is gone.
class VerilatedCovContext {
public:
    explicit VerilatedCovContext(const std::string& file) : file_(file) {}
    /// Registers `count` points and returns their zeroed counters.
    uint32_t* add(const vsim_rt::CoveragePoint* points, size_t count) {
        auto& group = groups_.emplace_back();
        for (size_t i = 0; i < count; ++i) group.text.emplace_back(points[i].key, points[i].hier);
        group.hits.assign(count, 0u);
        return group.hits.data();
    }
    void filename(const std::string& file) { file_ = file; }
    void forcePerInstance(bool flag) { per_instance_ = flag; }
    void zero() { for (auto& g : groups_) std::fill(g.hits.begin(), g.hits.end(), 0u); }
    void clear() { groups_.clear(); }
    void write() { write(file_); }
    void write(const std::string& name) {
        // Instances of one module share a line in the file unless the design asked for a line each.
        std::map<std::string, std::pair<std::string, uint64_t>> lines;
        for (const auto& g : groups_) for (size_t i = 0; i < g.text.size(); ++i) {
            const auto& [key, hier] = g.text[i];
            const bool own = per_instance_ && !hier.empty();
            auto [it, fresh] = lines.try_emplace(own ? key + "\001h\002" + hier : key, own ? std::string() : hier, 0);
            if (!fresh && !own) it->second.first = common(it->second.first, hier);
            it->second.second += g.hits[i];
        }
        std::string text = "# SystemC::Coverage-3\n";
        for (const auto& [key, value] : lines) {
            text += "C '" + key;
            if (!value.first.empty()) text += "\001h\002" + value.first;
            text += "' " + std::to_string(value.second) + '\n';
        }
        vsim_log::report(vsim_log::write_file(name, text, {vsim_log::Level::error, "%Error: Can't write '" + name + "'\n"}));
    }
private:
    struct Group {
        std::vector<std::pair<std::string, std::string>> text;
        std::vector<uint32_t> hits;
    };
    // The shared start and end of two scope names, with '*' for what differs.
    static std::string common(const std::string& a, const std::string& b) {
        if (a == b || a.empty()) return b;
        if (b.empty()) return a;
        const size_t least = std::min(a.size(), b.size());
        size_t head = 0, tail = 0;
        while (head < least && a[head] == b[head]) ++head;
        while (head + tail + 1 < least && a[a.size() - 1 - tail] == b[b.size() - 1 - tail]) ++tail;
        return a.substr(0, head) + "*" + a.substr(a.size() - tail);
    }
    std::deque<Group> groups_;
    std::string file_;
    bool per_instance_ = false;
};

// ---------------------------------------------------------------------------------------------------------------
// Verilated context
// ---------------------------------------------------------------------------------------------------------------
class VerilatedScope;
class VerilatedScopeNameMap;

// The state behind $assertcontrol and its relatives (IEEE 1800-2023 20.11). A mask has one
// bit for each assertion type of Table 20-6, repeated for assert, cover and assume.
struct VsimAssertControl {
    enum : uint32_t { CONCURRENT = 1, IMMEDIATE = 2, OBSERVED = 4, FINAL = 8, UNIQUE = 32, UNIQUE0 = 64, PRIORITY = 128 };
    static constexpr uint32_t all = 0xffffff;
    uint32_t on = all, pass_on = all, vacuous_on = all, fail_on = all, locked = 0;
    uint64_t kill_seq = 0;  // changes when concurrent assertions must drop their attempts

    bool enabled(uint32_t mask = CONCURRENT) const { return on & mask; }
    bool pass(uint32_t mask) const { return pass_on & mask; }
    bool vacuous(uint32_t mask) const { return vacuous_on & mask; }
    bool fail(uint32_t mask) const { return fail_on & mask; }
    // Applies a control type of Table 20-5. Returns false when there is no such type.
    bool control(int64_t type, int64_t types = 255, int64_t directives = 7) {
        uint32_t mask = 0;
        for (int d = 0; d < 3; ++d)
            if (directives >> d & 1) mask |= static_cast<uint32_t>(types & 255) << (8 * d);
        const uint32_t open = mask & ~locked;
        switch (type) {
            case 1: locked |= mask; break;
            case 2: locked &= ~mask; break;
            case 3: on |= open; break;
            case 4: on &= ~open; break;
            case 5: on &= ~open; if (open & (CONCURRENT * 0x10101)) ++kill_seq; break;
            case 6: pass_on |= open; vacuous_on |= open; break;
            case 7: pass_on &= ~open; vacuous_on &= ~open; break;
            case 8: fail_on |= open; break;
            case 9: fail_on &= ~open; break;
            case 10: pass_on |= open; break;
            case 11: vacuous_on &= ~open; break;
            default: return false;
        }
        return true;
    }
};

namespace vsim_rt {
inline uint64_t run_seed = 0; // From +verilator+seed+ or randSeed(), or 0 if none was given
// Where the generator of the static process number `place` of a module instance starts
inline uint64_t process_seed(uint64_t place) { return 0x9e3779b97f4a7c15ULL * (place + 1) + 0xbf58476d1ce4e5b9ULL * run_seed; }
// Random numbers drawn outside a process that has its own
inline std::mt19937_64& shared_rng() {
    static std::mt19937_64 rng(process_seed(0));
    return rng;
}
} // namespace vsim_rt
class VerilatedContext {
public:
    VerilatedContext() { newest_here() = this; newest().store(this, std::memory_order_release); }
    ~VerilatedContext() {
        if (newest_here() == this) newest_here() = nullptr;
        VerilatedContext* self = this;
        newest().compare_exchange_strong(self, nullptr);
    }
    static VerilatedContext*& newest_here() { thread_local VerilatedContext* c = nullptr; return c; }
    static std::atomic<VerilatedContext*>& newest() { static std::atomic<VerilatedContext*> c{nullptr}; return c; }
    VerilatedContext(const VerilatedContext&) = delete;
    VerilatedContext& operator=(const VerilatedContext&) = delete;
    void commandArgs(int argc, const char* const* argv) {
        args_.clear();
        for (int i = 0; i < argc; ++i) args_.emplace_back(argv[i] ? argv[i] : "");
        argv_.clear();
        for (auto& s : args_) {
            argv_.push_back(s.data());
            // Only consume complete decimal values. Partial parses would
            // make a mistyped replay silently use a different seed.
            auto parse=[&](std::string_view prefix,int hi,auto set) {
                if (s.compare(0,prefix.size(),prefix)!=0) return;
                auto* end=s.data()+s.size();
                unsigned value=0;
                auto result=std::from_chars(s.data()+prefix.size(),end,value);
                if (result.ec!=std::errc{} || result.ptr!=end || value>static_cast<unsigned>(hi)) {
                    vsim_log::error("VSIM_RESET_ARGUMENT: invalid %s\n",s.c_str());
                    recordError();
                } else set(static_cast<int>(value));
            };
            parse("+verilator+rand+reset+",2,[&](int value){randReset(value);});
            parse("+verilator+seed+",std::numeric_limits<int>::max(),[&](int value){randSeed(value);});
            if (constexpr std::string_view cover="+verilator+coverage+file+"; s.starts_with(cover)) coverageFilename(s.substr(cover.size()));
        }
        argv_.push_back(nullptr);
    }
    void commandArgs(int argc, char** argv) { commandArgs(argc, const_cast<const char* const*>(argv)); }
    // $test$plusargs: true if some "+<prefix>..." argument is present.
    bool testPlusarg(const char* prefix) const {
        const std::string want = std::string("+") + prefix;
        for (const auto& a : args_) if (a.compare(0, want.size(), want) == 0) return true;
        return false;
    }
    bool testPlusarg(const std::string& prefix) const { return testPlusarg(prefix.c_str()); }
    // $value$plusargs (IEEE 1800-2023 21.6): matches the first "+<prefix><value>" argument
    // against user_string containing a single conversion specifier after literal/%% prefix.
    bool valuePlusarg(const std::string& user_string, std::string& val_out, std::string& spec_out) const {
        std::string prefix;
        size_t i = 0;
        bool found = false;
        while (i < user_string.size()) {
            if (user_string[i] == '%') {
                if (i + 1 < user_string.size() && user_string[i + 1] == '%') {
                    prefix.push_back('%');
                    i += 2;
                    continue;
                }
                ++i;
                while (i < user_string.size() && std::isdigit(static_cast<unsigned char>(user_string[i]))) ++i;
                if (i >= user_string.size()) return false;
                const char sp = static_cast<char>(std::tolower(static_cast<unsigned char>(user_string[i])));
                spec_out.assign(1, '%');
                spec_out.push_back(sp);
                found = true;
                break;
            }
            prefix.push_back(user_string[i++]);
        }
        if (!found) return false;
        const std::string want = "+" + prefix;
        for (const auto& a : args_) {
            if (a.compare(0, want.size(), want) == 0) {
                val_out = a.substr(want.size());
                return true;
            }
        }
        return false;
    }
    /// Coverage data of the models in this context, written on request to coverageFilename().
    VerilatedCovContext* coveragep() {
        if (!coverage_) coverage_ = std::make_unique<VerilatedCovContext>(coverage_path_);
        return coverage_.get();
    }
    const std::string& coverageFilename() const { return coverage_path_; }
    void coverageFilename(const std::string& path) {
        coverage_path_ = path;
        if (coverage_) coverage_->filename(path);
    }
    uint64_t time() const { return time_; }
    void time(uint64_t t) { time_ = t; }
    void timeInc(uint64_t d) { time_ += d; }
    bool gotFinish() const { return finish_; }
    void gotFinish(bool v) { finish_ = v; }
    // A recoverable $error records failure without requesting termination.
    bool gotError() const { return error_; }
    void gotError(bool v) { error_ = v; }
    int errorCount() const { return errors_; }
    void errorCount(int count) { errors_ = count; }
    void errorCountInc() { if (errors_ < std::numeric_limits<int>::max()) ++errors_; }
    void recordError() { gotError(true); errorCountInc(); }
    // Record the HDL request separately from host-owned trace handles.
    void requestDumpFile(const std::string& path) {
        if (dump_requested_) {
            vsim_log::message(vsim_log::Level::error, "VSIM_DUMPFILE_AFTER_DUMPVARS\n");
            recordError();
        } else dump_path_ = path;
    }
    void requestDumpVars() { dump_requested_ = true; }
    const char* dumpPath() const { return dump_requested_ ? dump_path_.c_str() : nullptr; }
    void traceEverOn(bool v) { trace_on_ = v; }
    bool traceEverOn() const { return trace_on_; }
    int timeprecision() const { return prec_; }
    void timeprecision(int p) { prec_ = p; }
    int timeunit() const { return unit_; }
    void timeunit(int p) { unit_ = p; }
    // The reset stream is context-local, independent of procedural RNGs.
    void randReset(int mode) {
        if (mode<0 || mode>2) { recordError(); return; }
        reset_mode_=mode;
    }
    int randReset() const { return reset_mode_; }
    void randSeed(int seed) {
        if (seed<0) { recordError(); return; }
        if (!seed) {
            std::random_device entropy;
            seed=std::uniform_int_distribution<int>(1,std::numeric_limits<int>::max())(entropy);
        }
        reset_seed_=seed;
        reset_rng_.reset();
        vsim_rt::run_seed=static_cast<uint64_t>(seed);
        vsim_rt::shared_rng().seed(vsim_rt::process_seed(0));
    }
    int randSeed() const { return reset_seed_; }
    // Produce low bits in the target storage width, including width 64.
    uint64_t resetBits(unsigned width) {
        if (width==0 || width>64) { recordError(); return 0; }
        if (!reset_mode_) return 0;
        uint64_t mask=~uint64_t{0}>>(64-width);
        if (reset_mode_==1) return mask;
        if (!reset_rng_) reset_rng_=std::make_unique<std::mt19937_64>(reset_seed_);
        return (*reset_rng_)() & mask;
    }
    void debug(int) {}
    void threads(unsigned) {} // The number of threads is chosen when the model is generated.
    void calcUnusedSigs(bool) {}
    // The standalone API retains recoverable task errors. A driver
    // implementing Verilator's default assertion policy opts into a
    // fatal cast error. The model owns termination and error accounting.
    void fatalOnCastFailure(bool enabled) { halt_cast_ = enabled; }
    bool reportCastFailure(std::string_view file, unsigned line, const char* scope) const {
        if (!halt_cast_) {
            vsim_log::error("VSIM_CAST_FAILED %.*s:%u incompatible cast source\n",
                         static_cast<int>(file.size()), file.data(), line);
            return false;
        }
        const auto leaf = file.substr(file.find_last_of("/\\") + 1);
        vsim_log::printf("[%llu] %%Error: %.*s:%u: Assertion failed in %s: '$cast' failed.\n",
                    static_cast<unsigned long long>(time()), static_cast<int>(leaf.size()), leaf.data(), line, scope);
        vsim_log::printf("%%Error: %.*s:%u: Verilog $stop\nAborting...\n",
                    static_cast<int>(file.size()), file.data(), line);
        std::fflush(stdout);
        return true;
    }
    void qualifierViolation(const char* kind, const char* stmt, std::string_view file, unsigned line, const char* scope, bool stop = true) const {
        const auto leaf = file.substr(file.find_last_of("/\\") + 1);
        vsim_log::printf("[%llu] %%Error: %.*s:%u: Assertion failed in %s: '%s %s' statement violated\n",
                    static_cast<unsigned long long>(time()), static_cast<int>(leaf.size()), leaf.data(), line,
                    scope ? scope : "", kind ? kind : "unique", stmt ? stmt : "if");
        if (stop) {
            vsim_log::printf("%%Error: %.*s:%u: Verilog $stop\nAborting...\n",
                        static_cast<int>(file.size()), file.data(), line);
        }
        std::fflush(stdout);
    }
    void qualifierCaseMultiViolation(const char* kind, std::string_view file, unsigned line, const char* scope, uint32_t width, uint64_t val, bool stop = true) const {
        const auto leaf = file.substr(file.find_last_of("/\\") + 1);
        const char* k = kind ? kind : "unique";
        const bool is_synth = (std::strncmp(k, "synthesis", 9) == 0);
        vsim_log::printf("[%llu] %%Error: %.*s:%u: Assertion failed in %s: %s%s, but multiple matches found",
                    static_cast<unsigned long long>(time()), static_cast<int>(leaf.size()), leaf.data(), line,
                    scope ? scope : "", k, is_synth ? "" : " case");
        // A string selector has no width and no value to show.
        if (width) vsim_log::printf(" for '%u'h%llx'", width, static_cast<unsigned long long>(val));
        vsim_log::printf("\n");
        if (stop) {
            vsim_log::printf("%%Error: %.*s:%u: Verilog $stop\nAborting...\n",
                        static_cast<int>(file.size()), file.data(), line);
        }
        std::fflush(stdout);
    }
    void qualifierCaseNoneViolation(const char* kind, std::string_view file, unsigned line, const char* scope, uint32_t width, uint64_t val, bool stop = true) const {
        const auto leaf = file.substr(file.find_last_of("/\\") + 1);
        const char* k = kind ? kind : "unique";
        if (std::strncmp(k, "synthesis", 9) == 0) {
            vsim_log::printf("[%llu] %%Error: %.*s:%u: Assertion failed in %s: %s, but non-match found",
                        static_cast<unsigned long long>(time()), static_cast<int>(leaf.size()), leaf.data(), line,
                        scope ? scope : "", k);
            if (width) vsim_log::printf(" for '%u'h%llx'", width, static_cast<unsigned long long>(val));
            vsim_log::printf("\n");
        } else if (std::strcmp(k, "priority") == 0) {
            vsim_log::printf("[%llu] %%Error: %.*s:%u: Assertion failed in %s: priority case, but non-match found",
                        static_cast<unsigned long long>(time()), static_cast<int>(leaf.size()), leaf.data(), line,
                        scope ? scope : "");
            if (width) vsim_log::printf(" for '%u'h%llx'", width, static_cast<unsigned long long>(val));
            vsim_log::printf("\n");
        } else {
            vsim_log::printf("[%llu] %%Error: %.*s:%u: Assertion failed in %s: %s case, but none matched\n",
                        static_cast<unsigned long long>(time()), static_cast<int>(leaf.size()), leaf.data(), line,
                        scope ? scope : "", k);
        }
        if (stop) {
            vsim_log::printf("%%Error: %.*s:%u: Verilog $stop\nAborting...\n",
                        static_cast<int>(file.size()), file.data(), line);
        }
        std::fflush(stdout);
    }
    void fatalOnError(bool) {}
    // Whether a VPI call that fails ends the simulation (velosim_vpi_objects.hpp). Off, the application has to check.
    void fatalOnVpiError(bool enabled) { fatal_vpi_ = enabled; }
    bool fatalOnVpiError() const { return fatal_vpi_; }
    void scopesDump() const;
    const VerilatedScope* scopeFind(const char* name) const;
    const VerilatedScopeNameMap* scopeNameMap();
    void errorLimit(int) {}
    VsimAssertControl& assertions() { return assertions_; }
    void assertOn(bool enabled) { assertions_.control(enabled ? 3 : 4); }
    bool assertOn() const { return assertions_.enabled(); }
    void assertKill() { assertions_.control(5); }
    uint64_t assertKillSeq() const { return assertions_.kill_seq; }
    void assertControl(int64_t type, int64_t types = 255, int64_t directives = 7) {
        if (!assertions_.control(type, types, directives))
            vsim_log::printf("%%Warning: Bad $assertcontrol control_type '%lld' (IEEE 1800-2023 Table 20-5)\n",
                        static_cast<long long>(type));
    }
    int argc() const { return static_cast<int>(args_.size()); }
    char** argv() { return argv_.empty() ? nullptr : argv_.data(); }
private:
    uint64_t time_ = 0;
    bool finish_ = false, trace_on_ = false;
    bool dump_requested_ = false;
    std::string dump_path_ = "dump.vcd";
    bool error_ = false;
    bool halt_cast_ = false;
    VsimAssertControl assertions_;
    bool fatal_vpi_ = true;
    int errors_ = 0;
    int unit_ = -9, prec_ = -12;
    int reset_mode_=0, reset_seed_=1;
    std::unique_ptr<std::mt19937_64> reset_rng_;
    std::string coverage_path_ = "coverage.dat";
    std::unique_ptr<VerilatedCovContext> coverage_;
    std::vector<std::string> args_;
    std::vector<char*> argv_;
};

struct Verilated {
    static VerilatedContext* defaultContextp() { static VerilatedContext ctx; return &ctx; }
    // A model or call that names no context uses the one that this thread, or else the program, created last.
    static VerilatedContext* threadContextp() {
        if (auto* c = VerilatedContext::newest_here()) return c;
        if (auto* c = VerilatedContext::newest().load(std::memory_order_acquire)) return c;
        return defaultContextp();
    }
    static VerilatedContext* lastContextp() { return threadContextp(); }
    static void commandArgs(int argc, const char* const* argv) { threadContextp()->commandArgs(argc, argv); }
    static void commandArgs(int argc, char** argv) { threadContextp()->commandArgs(argc, argv); }
    static bool gotFinish() { return threadContextp()->gotFinish(); }
    static void gotFinish(bool v) { threadContextp()->gotFinish(v); }
    static bool gotError() { return threadContextp()->gotError(); }
    static void gotError(bool v) { threadContextp()->gotError(v); }
    static bool assertOn() { return threadContextp()->assertOn(); }
    static void assertOn(bool flag) { threadContextp()->assertOn(flag); }
    static void assertKill() { threadContextp()->assertKill(); }
    static uint64_t assertKillSeq() { return threadContextp()->assertKillSeq(); }
    static void assertControl(int64_t type) { threadContextp()->assertControl(type); }
    static void traceEverOn(bool v) { threadContextp()->traceEverOn(v); }
    static void randReset(int mode) { threadContextp()->randReset(mode); }
    static int randReset() { return threadContextp()->randReset(); }
    static void randSeed(int seed) { threadContextp()->randSeed(seed); }
    static int randSeed() { return threadContextp()->randSeed(); }
    static void debug(int) {}
    static void mkdir(const char*) {}
    static void runFlushCallbacks() {}
    static void runExitCallbacks() {}
    static void fatalOnVpiError(bool v) { threadContextp()->fatalOnVpiError(v); }
    static bool fatalOnVpiError() { return threadContextp()->fatalOnVpiError(); }
    static uint64_t time() { return threadContextp()->time(); }
    static void scopesDump(); // Lists the DPI scopes on stdout.
    // Verilator's view of the model. Defined with the VPI objects, which hold its description.
    static const VerilatedScope* dpiScope();
    static const VerilatedScope* scopeFind(const char* name);
    static const VerilatedScopeNameMap* scopeNameMap();
    static void internalsDump() { scopesDump(); }
};

// ---- small utilities that applications written for Verilator use ----
#ifndef VL_PRINTF
#define VL_PRINTF std::printf
#define VL_SNPRINTF std::snprintf
#define VL_VPRINTF std::vprintf
#define VL_STRINGIFY(x) VL_STRINGIFY2(x)
#define VL_STRINGIFY2(x) #x
#define VL_LIKELY(x) __builtin_expect(!!(x), 1)
#define VL_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define VL_DEBUG_IF(...) do {} while (0)
#define VL_DO_DANGLING(statement, pointer) do { do { statement; } while (0); (pointer) = nullptr; } while (0)
#endif
inline uint64_t vl_time_stamp64() { return Verilated::time(); }
[[noreturn]] inline void vl_fatal(const char* file, int line, const char*, const char* message) {
    vsim_log::printf("%%Error: %s%s%d: %s\n", file ? file : "", file && *file ? ":" : "", line, message);
    vsim_log::printf("Aborting...\n");
    std::fflush(nullptr);
    std::_Exit(1);
}
[[noreturn]] inline void vl_stop(const char* file, int line, const char* scope) { vl_fatal(file, line, scope, "Verilog $stop"); }

// ---------------------------------------------------------------------------------------------------------------
// Signal registry (live model memory)
// ---------------------------------------------------------------------------------------------------------------
namespace vsim_rt {

struct ScopeDesc { std::string name, full, def; int32_t parent = -1; bool is_pkg = false; int32_t timeunit = -12, timeprec = -12; };
struct SigDesc { std::string name, full; int32_t scope = 0; void* ptr = nullptr; uint32_t width = 1; int32_t dir = 0, left = 0, right = 0; bool sgn = false, has_range = false; void* b_ptr = nullptr; bool dirty_w = false; bool is_param = false; bool traceable = true; int kind = 0; std::string* str_ptr = nullptr; std::string str_val; bool has_str = false; bool forced = false; std::vector<uint64_t> force_a, force_b; std::vector<std::pair<int32_t, int32_t>> packed_ranges; };
struct ArrDesc { std::string name, full; int32_t scope = 0; void* base = nullptr; uint32_t ew = 1, stride = 1; int64_t lo = 0, depth = 0; int64_t left = INT64_MIN, right = 0; bool sgn = false; uint32_t b_offset = 0; int kind = 0; std::vector<std::pair<int64_t, int64_t>> bounds; };

struct View { void* ptr = nullptr; uint32_t width = 1; bool sgn = false; void* b_ptr = nullptr; bool dirty_w = false; };
// Counts host writes to signals that a model does not track as inputs. Each model compares it with the count it last
// saw, and recalculates its combinational logic when they differ.
inline uint64_t g_host_writes = 1;

// The value the design itself stored: forced bits come from `base`, the others from the visible value.
template <class T, class M> T host_unforced(const T& shown, const M& forced, const T& base) {
    if constexpr (requires { shown.w; }) {
        T r = shown;
        for (size_t i = 0; i < std::size(r.w); ++i) r.w[i] = (shown.w[i] & ~forced.w[i]) | (base.w[i] & forced.w[i]);
        return r;
    } else return static_cast<T>((static_cast<uint64_t>(shown) & ~static_cast<uint64_t>(forced)) | (static_cast<uint64_t>(base) & static_cast<uint64_t>(forced)));
}
// `shown` was just assigned continuously. If the assignment gave the same value as before, what the host wrote stays.
template <class T> void host_hold(T& shown, const T& before, std::optional<T>& driven) {
    if (driven && *driven == shown) shown = before;
    else driven = shown;
}
// The host drove a new value into an input that the design forces: remember it and keep showing the forced one.
template <class T, class M> void host_drive(T& shown, const M& forced, const M& value, T& base) {
    if constexpr (requires { shown.w; }) {
        for (size_t i = 0; i < std::size(shown.w); ++i) host_drive(shown.w[i], forced.w[i], value.w[i], base.w[i]);
    } else {
        const uint64_t x = shown, m = forced, v = value;
        if (!((x ^ v) & m)) return;
        base = static_cast<T>(x);
        shown = static_cast<T>((x & ~m) | (v & m));
    }
}
// Applies force controls that the host wrote. `on` holds the enables applied last time. Returns 1 if the visible value
// or the set of forced bits changed, plus 2 if bits were released.
template <class T, class M> unsigned host_force(T& shown, M& forced, M& value, T& base, const T& enable, const T& wanted, T& on) {
    if constexpr (requires { shown.w; }) {
        unsigned r = 0;
        for (size_t i = 0; i < std::size(shown.w); ++i) r |= host_force(shown.w[i], forced.w[i], value.w[i], base.w[i], enable.w[i], wanted.w[i], on.w[i]);
        return r;
    } else {
        const uint64_t en = enable, was = on, x = shown, fresh = en & ~was, released = was & ~en;
        if (!en && !was) return 0;
        const uint64_t b = (static_cast<uint64_t>(base) & ~fresh) | (x & fresh);
        const uint64_t next = (((x & ~released) | (b & released)) & ~en) | (static_cast<uint64_t>(wanted) & en);
        base = static_cast<T>(b);
        shown = static_cast<T>(next);
        forced = static_cast<M>((static_cast<uint64_t>(forced) & ~released) | en);
        value = static_cast<M>((static_cast<uint64_t>(value) & ~en) | (static_cast<uint64_t>(wanted) & en));
        on = static_cast<T>(en);
        return (next != x || fresh || released ? 1u : 0u) | (released ? 2u : 0u);
    }
}
// A C++ integer can be wider than the input it is stored in.
template <class T> void host_input(const T& value, uint64_t mask, const char* name) {
    if (!(static_cast<uint64_t>(value) & ~mask)) return;
    std::fflush(stdout);
    vsim_log::error("%%Error: unknown:0: Testbench C set input '%s' to value that overflows what the signal's width can fit\nAborting...\n", name);
    std::exit(1);
}
// Nested subscripts, each from the lowest index of its dimension, over an array stored as one row.
template <class T, size_t N, size_t... Rest> struct HostArray {
    T* data;
    decltype(auto) operator[](size_t i) const {
        if constexpr (sizeof...(Rest) == 0) return (data[i]);
        else return HostArray<T, Rest...>{data + i * (Rest * ...)};
    }
};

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
    if (v.dirty_w) ++g_host_writes;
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
    if (v.dirty_w) ++g_host_writes;
    const uint32_t n = nwords(v.width);
    if (!v.b_ptr) { Planes t(n); for (uint32_t i = 0; i < n; ++i) t.a[i] = a[i] & ~b[i]; v_write(v, t.a); return; }
    const uint64_t tm = (v.width % 64u) ? mask64(v.width % 64u) : ~0ULL;
    uint64_t* pa = static_cast<uint64_t*>(v.ptr); uint64_t* pb = static_cast<uint64_t*>(v.b_ptr);
    for (uint32_t i = 0; i < n; ++i) { pa[i] = a[i]; pb[i] = b[i]; }
    pa[n - 1] &= tm; pb[n - 1] &= tm;
}
// A deposit can only displace forced values in the words it touched.
// The whole-net path also serves queued writes, whose count is unused.
template<size_t N>
inline void restore_forced_words(uint64_t (&dst)[N], const uint64_t* mask, const uint64_t* held,
                                 int64_t bit, uint32_t count) {
    const size_t first = bit < 0 ? 0 : static_cast<size_t>(bit / 64);
    const size_t end = bit < 0 ? N : static_cast<size_t>((bit + count + 63) / 64);
    for (size_t i = first; i < end; ++i)
        dst[i] = (dst[i] & ~mask[i]) | (held[i] & mask[i]);
}

inline View view_of(const SigDesc& s) { View v; v.ptr = s.ptr; v.width = s.width; v.sgn = s.sgn; v.b_ptr = s.b_ptr; v.dirty_w = s.dirty_w; return v; }

// ---------------------------------------------------------------------------------------------------------------
// $display / $write formatting (IEEE 1800 subset: %d %u %x %h %b %o %c %s %t %m %%, widths, bare arguments)
// ---------------------------------------------------------------------------------------------------------------
// An invalid index into an array of record elements reads the default value and drops the write
// (IEEE 1800-2023 7.4.5). Both see this spare element, which starts from the default each time.
template <class T> inline T& spare_element() {
    thread_local T spare{};
    spare = T{};
    return spare;
}

template <class C> inline auto& record_element(C&& c, int64_t i, [[maybe_unused]] bool append = false) {
    using Element = std::remove_reference_t<decltype(c[0])>;
    const auto at = static_cast<uint64_t>(i);
    if (at < c.size()) return static_cast<Element&>(c[static_cast<size_t>(at)]);
    if constexpr (requires { c.emplace_back(); }) {
        if (append && at == c.size()) return static_cast<Element&>(c.emplace_back());
    }
    return static_cast<Element&>(spare_element<std::remove_const_t<Element>>());
}

// Whether a store to these indexes of a new, empty element would store something.
template <class T> constexpr bool fits_new() { return true; }
template <class T, class... Rest> constexpr bool fits_new(int64_t i, Rest... rest) {
    if constexpr (requires { std::tuple_size<T>::value; })
        return i >= 0 && static_cast<uint64_t>(i) < std::tuple_size<T>::value && fits_new<typename T::value_type>(rest...);
    else if constexpr (requires(T& t) { t.emplace_front(); }) return i == 0 && fits_new<typename T::value_type>(rest...);
    else return false;
}
// An element of an array in an array, for a store. The next element of a queue is appended, but only for a store
// whose other indexes are valid.
template <class C, class... Rest> inline auto& grown_element(C& c, int64_t i, Rest... rest) {
    const auto at = static_cast<uint64_t>(i);
    bool found = at < c.size();
    if constexpr (requires { c.emplace_front(); }) {
        if (at == c.size() && fits_new<typename C::value_type>(rest...)) {
            c.emplace_back();
            found = true;
        }
    }
    if constexpr (sizeof...(rest) == 0) {
        using Element = std::remove_reference_t<decltype(c[0])>;
        return found ? static_cast<Element&>(c[static_cast<size_t>(at)]) : static_cast<Element&>(spare_element<Element>());
    } else {
        using Element = std::remove_reference_t<decltype(grown_element(c[0], rest...))>;
        return found ? static_cast<Element&>(grown_element(c[static_cast<size_t>(at)], rest...)) : static_cast<Element&>(spare_element<Element>());
    }
}

template <class C, class K> inline auto& record_entry(C&& c, const K& key) {
    using Element = std::remove_reference_t<decltype((c.find(key)->second))>;
    const auto it = c.find(key);
    return it != c.end() ? static_cast<Element&>(it->second)
                         : static_cast<Element&>(spare_element<std::remove_const_t<Element>>());
}

inline std::string& sv_modname_ref() { static std::string n = "top"; return n; }
inline const std::string& sv_modname() { return sv_modname_ref(); }
struct FmtArg {
    enum Kind { S, R, U, W, LogicBits } k = U;
    const char* s = nullptr; std::string r; uint64_t u = 0; const uint64_t* p = nullptr; uint32_t w = 0; bool sg = false;
    // A typed string gets quotes under %p. Already rendered containers,
    // diagnostic text and format strings must remain verbatim.
    bool quote_pattern = false;
    // Numeric handles can carry a separate snapshot for assignment-pattern
    // formatting. The payload is never substituted for a numeric conversion.
    bool has_object_pattern() const { return (k==U || k==W || k==LogicBits) && !r.empty(); }
    static FmtArg string_value(std::string x) {
        auto a = raw_str(std::move(x));
        a.quote_pattern = true;
        return a;
    }
    // Generated format and scope strings have static storage duration.
    const char* scope = nullptr;
    const char* lib_scope = nullptr;
    FmtArg with_lib(const char* l) && { lib_scope = l; return std::move(*this); }
    const char* enum_name = nullptr; // Static literal, empty for an unnamed enum value.
    bool real_value = false; // %p needs the source type as well as its bit pattern.
    // Verilator's live packed formatter retains a final blank for a
    // zero-valued %0s. Its constant formatter emits the empty string.
    bool runtime_packed = false;
    FmtArg live_number() && {
        runtime_packed = true;
        return std::move(*this);
    }
    static FmtArg real_bits(uint64_t bits) {
        auto arg = u64(bits, 64, true);
        arg.real_value = true;
        return arg;
    }
    static FmtArg str(const char* x, const char* path = nullptr) {
        FmtArg a; a.k = S; a.s = x; a.scope = path; return a;
    }
    // Literal data already passed through the SV lexer. Keep its byte
    // extent, including embedded zeros. Format templates use str() instead.
    template<size_t N> static FmtArg literal(const char (&bytes)[N]) {
        auto arg = str(bytes);
        arg.w = static_cast<uint32_t>((N == 1 ? 1 : N - 1) * 8);
        return arg;
    }
    // Every string literal of a display task may hold format specifications (21.2.1).
    bool is_format = false;
    FmtArg as_format(const char* path = nullptr, const char* lib = nullptr) && {
        is_format = true; scope = path; lib_scope = lib; return std::move(*this);
    }
    static FmtArg raw_str(std::string x) { FmtArg a; a.k = R; a.r = std::move(x); return a; }
    static FmtArg u64(uint64_t v, uint32_t w, bool sg) { FmtArg a; a.k = U; a.u = v; a.w = w; a.sg = sg; return a; }
    static FmtArg wide(const uint64_t* p, uint32_t w, bool sg) { FmtArg a; a.k = W; a.p = p; a.w = w; a.sg = sg; return a; }
    // Wide payloads store the least significant word first. The scalar
    // slot is unused for them, including for %c and time conversions.
    uint64_t low_word() const { return k == W ? p[0] : u; }
    // Owning wide value (copies the words) for expressions that cannot hold a temporary.
    std::vector<uint64_t> own;
    static FmtArg wide_own(const uint64_t* p, uint32_t w, bool sg) {
        FmtArg a; a.k = W; a.w = w; a.sg = sg; a.own.assign(p, p + (w + 63) / 64); a.p = a.own.data(); return a;
    }
    // A literal with X or Z bits in a two-state model: the data plane, then the unknown plane.
    static FmtArg unknown(std::vector<uint64_t> planes, uint32_t w, bool sg) {
        FmtArg a; a.k = LogicBits; a.w = w; a.sg = sg; a.own = std::move(planes); a.p = a.own.data(); a.two_state = true; return a;
    }
    // The value that every other expression of a two-state model reads: X and Z are 0.
    FmtArg known() const {
        const size_t words = own.size() / 2;
        std::vector<uint64_t> bits(words);
        for (size_t i = 0; i < words; ++i) bits[i] = own[i] & ~own[words + i];
        return w <= 64 ? u64(bits[0], w, sg) : wide_own(bits.data(), w, sg);
    }
    bool two_state = false;
    FmtArg() = default;
    FmtArg(const FmtArg& o) : k(o.k), s(o.s), r(o.r), u(o.u), p(o.p), w(o.w), sg(o.sg), quote_pattern(o.quote_pattern), is_format(o.is_format), scope(o.scope), lib_scope(o.lib_scope), enum_name(o.enum_name), real_value(o.real_value), runtime_packed(o.runtime_packed), own(o.own), two_state(o.two_state) { if (!own.empty()) p = own.data(); }
    FmtArg(FmtArg&& o) noexcept : k(o.k), s(o.s), r(std::move(o.r)), u(o.u), p(o.p), w(o.w), sg(o.sg), quote_pattern(o.quote_pattern), is_format(o.is_format), scope(o.scope), lib_scope(o.lib_scope), enum_name(o.enum_name), real_value(o.real_value), runtime_packed(o.runtime_packed), own(std::move(o.own)), two_state(o.two_state) { if (!own.empty()) p = own.data(); }
    FmtArg& operator=(const FmtArg& o) { if (this != &o) { k = o.k; s = o.s; r = o.r; u = o.u; w = o.w; sg = o.sg; quote_pattern = o.quote_pattern; is_format = o.is_format; scope = o.scope; lib_scope = o.lib_scope; enum_name = o.enum_name; real_value = o.real_value; runtime_packed = o.runtime_packed; own = o.own; two_state = o.two_state; p = own.empty() ? o.p : own.data(); } return *this; }
    FmtArg& operator=(FmtArg&& o) noexcept { k = o.k; s = o.s; r = std::move(o.r); u = o.u; w = o.w; sg = o.sg; quote_pattern = o.quote_pattern; is_format = o.is_format; scope = o.scope; lib_scope = o.lib_scope; enum_name = o.enum_name; real_value = o.real_value; runtime_packed = o.runtime_packed; own = std::move(o.own); two_state = o.two_state; p = own.empty() ? o.p : own.data(); return *this; }
};
// Keep the logic type dependent so two-state users need no Lv header.
// Copy unknown planes only when needed. Known data keeps the ordinary path.
template <template<unsigned> class Logic, unsigned Width>
FmtArg fmt_logic(const Logic<Width>& value, bool is_signed) {
    if (value.has_unknown()) {
        auto a = FmtArg::wide_own(value.a, Width, is_signed);
        a.k = FmtArg::LogicBits;
        a.own.insert(a.own.end(), value.b, value.b + (Width + 63) / 64);
        a.p = a.own.data();
        return a;
    }
    if constexpr (Width <= 64) return FmtArg::u64(value.a[0], Width, is_signed);
    return FmtArg::wide_own(value.a, Width, is_signed);
}
// %s renders packed bytes most significant first. Only an explicit
// minimal width skips leading zero bytes. Internal zeros occupy spaces.
// Keep this separate from the packed-to-string cast, which discards zeros.
inline void append_string_field(std::string& out, const FmtArg& a, bool minimal, int width, bool left) {
    const size_t start = out.size();
    if (a.k == FmtArg::R) {
        out += a.r;
    } else if (a.k == FmtArg::S && !a.w) {
        out += a.s;
    } else {
        const bool literal = a.k == FmtArg::S;
        const size_t bytes = (a.w + 7) / 8;
        for (size_t i = bytes; i-- > 0;) {
            const char ch = literal ? a.s[bytes - 1 - i] :
                static_cast<char>(((a.k == FmtArg::U ? a.u : a.p[i / 8]) >> (8 * (i % 8))) & 255);
            if (!ch && minimal && out.size() == start) continue;
            out += ch ? ch : ' ';
        }
    }
    if (minimal && a.runtime_packed && out.size() == start) out += ' ';
    const size_t used = out.size() - start;
    if (width > 0 && static_cast<size_t>(width) > used)
        out.insert(left ? out.size() : start, static_cast<size_t>(width) - used, ' ');
}
struct SvDesignTime { int unit = -9, prec = -12; };
inline SvDesignTime& sv_design_time() { static SvDesignTime d; return d; }
struct SvTimeFmt { int tick_exp = -12; bool set = false; int units = 0; int prec = 0; std::string suffix; int minw = 20; };
inline SvTimeFmt& sv_timefmt() { static SvTimeFmt t; return t; }
inline std::string sv_time_field(std::string r, int width) {
    const auto& T = sv_timefmt();
    r += T.suffix;
    const int mw = width >= 0 ? width : T.minw;
    if (static_cast<int>(r.size()) < mw) r.insert(0, static_cast<size_t>(mw) - r.size(), ' ');
    return r;
}
// Formats a decimal number of ticks. Text has no size limit, and a scaled time can need more than 64 bits.
inline std::string sv_fmt_time(std::string ticks, int width) {
    const auto& T = sv_timefmt();
    // The model may own a context distinct from the default context.
    const int shift = -T.units + T.prec + T.tick_exp;
    if (shift < 0) ticks.resize(ticks.size() - std::min(ticks.size(), static_cast<size_t>(-shift)));
    else if (ticks != "0") ticks.append(static_cast<size_t>(shift), '0');
    const size_t prec = static_cast<size_t>(std::max(T.prec, 0));
    if (ticks.size() <= prec) ticks.insert(0, prec + 1 - ticks.size(), '0');
    if (prec) ticks.insert(ticks.size() - prec, 1, '.');
    return sv_time_field(std::move(ticks), width);
}
inline std::string sv_fmt_time(uint64_t ticks, int width) { return sv_fmt_time(std::to_string(ticks), width); }
// Adds a digit to the width or precision of a format. A field is at most 16 million columns wide.
inline int sv_field_digit(int so_far, char digit) { return std::min(so_far * 10 + (digit - '0'), 1 << 24); }
// printf for a real number, whatever its length: 1e300 with %f has 308 characters.
inline std::string sv_real_text(const char* spec, double value) {
    char buf[512];
    const int n = std::snprintf(buf, sizeof buf, spec, value);
    if (n < 0) return {};
    if (static_cast<size_t>(n) < sizeof buf) return std::string(buf, static_cast<size_t>(n));
    std::string s(static_cast<size_t>(n) + 1, '\0');
    std::snprintf(s.data(), s.size(), spec, value);
    s.pop_back();
    return s;
}
// %f / %e / %g with optional field width and precision (`%6.3f`, `%.2e`, `%10g`), C printf semantics.
inline std::string fmt_real(double dv, char sp, int width, int prec, bool left = false, bool zeros = false) {
    if (std::isnan(dv) || std::isinf(dv)) {
        // portable spelling (the MSVC CRT prints "-nan(ind)"): inf / -inf / nan / -nan, aligned in the width
        std::string s = std::isnan(dv) ? (std::signbit(dv) ? "-nan" : "nan") : (dv < 0 ? "-inf" : "inf");
        if (width > static_cast<int>(s.size())) s.insert(left ? s.size() : 0, static_cast<size_t>(width) - s.size(), ' ');
        return s;
    }
    std::string spec = "%";
    if (width > 0) spec += (left ? "-" : zeros ? "0" : "") + std::to_string(width);
    if (prec >= 0) spec += "." + std::to_string(prec);
    spec += sp;
    return sv_real_text(spec.c_str(), dv);
}
// %t with a real argument, which keeps its fraction when $timeformat shows one. `scale` is the number of ticks per unit.
inline std::string fmt_real_time(double units, uint64_t scale, bool minw, int width) {
    if (!std::isfinite(units)) return fmt_real(units, 'f', width, 0);
    const auto& T = sv_timefmt();
    const int exponent = T.tick_exp - T.units;
    // Powers of ten are combined first, so that the value is rounded only once.
    const double ticks = static_cast<double>(scale);
    const double shown = !T.set ? std::round(units * ticks) : exponent < 0 ? units * ticks / std::pow(10.0, -exponent) : units * (ticks * std::pow(10.0, exponent));
    const std::string text = sv_real_text(("%." + std::to_string(T.set ? std::clamp(T.prec, 0, 100) : 0) + "f").c_str(), shown);
    if (T.set) return sv_time_field(text, minw ? 0 : (width > 0 ? width : -1));
    std::string r = text;
    const size_t columns = minw ? 0 : static_cast<size_t>(width > 0 ? width : 20);
    if (r.size() < columns) r.insert(0, columns - r.size(), ' ');
    return r;
}
// X/Z values use the owning buffer for both planes. The first half is
// the data plane and the second half is the unknown mask. Indexing the
// vector keeps copies and moves independent of temporary Lv lifetimes.
inline bool shows_unknown(char spec) {
    return spec == 'b' || spec == 'o' || spec == 'h' || spec == 'x' || spec == 'd' || spec == 'u' || spec == 'z' || spec == 'v';
}
inline void check_logic_spec(const FmtArg& a, char spec) {
    if (a.k == FmtArg::LogicBits && !shows_unknown(spec) && spec != 'p' && spec != 't') {
        vsim_log::error("VSIM_UNSUPPORTED four-state X/Z conversion %%%c\n", spec);
        std::exit(1);
    }
}

// A signed field reserves one column for the sign and needs enough
// digits for its most negative magnitude, 2^(width-1).
inline size_t decimal_columns(uint32_t width, bool is_signed) {
    const auto magnitude = width - (is_signed && width != 0);
    return static_cast<size_t>(magnitude * 0.30102999566398119521) + 1 + is_signed;
}

// A field narrower than the value drops its leading zeros, never other digits.
inline void trim_to_field(std::string& digits, int width) {
    if (width <= 0) return;
    size_t zeros = 0;
    while (digits.size() - zeros > static_cast<size_t>(width) && digits[zeros] == '0') ++zeros;
    digits.erase(0, zeros);
}

inline std::string fmt_unknown_digits(const FmtArg& a, char spec, bool minimal, int width, bool left = false) {
    check_logic_spec(a, spec);
    const uint32_t words = (a.w + 63) / 64;
    const bool decimal = spec == 'd';
    const uint32_t group = decimal ? a.w : spec == 'b' ? 1 : spec == 'o' ? 3 : 4;
    std::string result;
    // A partial top digit contains only actual bits. A homogeneous X or
    // Z group is lowercase. Mixed groups are uppercase, with X dominant.
    for (uint32_t digit = (a.w + group - 1) / group; digit-- > 0;) {
        uint32_t x = 0, z = 0, value = 0;
        const uint32_t offset = digit * group;
        const uint32_t count = std::min(group, a.w - offset);
        for (uint32_t bit = 0; bit < count; ++bit) {
            const uint32_t i = offset + bit;
            const uint64_t mask = uint64_t{1} << (i % 64);
            const bool data = (a.own[i / 64] & mask) != 0;
            if (a.own[words + i / 64] & mask) {
                if (data) ++x;
                else ++z;
            } else if (data && !decimal) value |= 1u << bit;
        }
        result += x ? (x == count ? 'x' : 'X') : z ? (z == count ? 'z' : 'Z')
                                                       : "0123456789abcdef"[value];
    }
    if (minimal || left) {
        const auto start = result.find_first_not_of('0');
        if (start != std::string::npos) result.erase(0, start);
        else if (!result.empty()) result.erase(0, result.size() - 1);
    } else if (!decimal) {
        trim_to_field(result, width);
    }
    const size_t target = width > 0 ? static_cast<size_t>(width)
        : decimal && !minimal && !left ? decimal_columns(a.w, a.sg) : 0;
    if (result.size() < target) {
        if (left) result.append(target - result.size(), ' ');
        else result.insert(0, target - result.size(), minimal && !decimal ? '0' : ' ');
    }
    return result;
}

inline std::string fmt_digits(const FmtArg& a, char spec, bool minw, int width, bool left = false) {
    if (a.k == FmtArg::LogicBits) return fmt_unknown_digits(a, spec, minw, width, left);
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
        size_t maxd = decimal_columns(w, spec == 'd' && a.sg);
        // %0d requests minimal digits, while %04d requests at least
        // four columns with zeroes following any leading minus sign.
        // %-d names no field to fill, so it is minimal too.
        size_t tgt = width > 0 ? static_cast<size_t>(width) : (minw || left ? 0 : maxd);
        if (r.size() < tgt) {
            if (left) r.append(tgt - r.size(), ' ');
            else r.insert(minw && neg ? 1 : 0, tgt - r.size(), minw ? '0' : ' ');
        }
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
    if (minw || left) { size_t i = 0; while (i + 1 < r.size() && r[i] == '0') ++i; r.erase(0, i); }
    else trim_to_field(r, width);
    if (width > 0 && r.size() < static_cast<size_t>(width)) {
        if (left) r.append(static_cast<size_t>(width) - r.size(), ' ');
        else r.insert(0, static_cast<size_t>(width) - r.size(), '0');
    }
    return r;
}
// Verilator pattern output uses unpadded hexadecimal integral entries
// and quoted string entries. The original value is never a format string.
inline std::string enum_text(const FmtArg& a, char spec, int width, bool left, bool minimal) {
    // %0p keeps a valid mnemonic. An unnamed encoding instead uses
    // the same minimal hexadecimal pattern as an ordinary integer.
    std::string result = *a.enum_name ? a.enum_name :
        spec == 'p' && minimal ? "'h" + fmt_digits(a, 'h', true, 0) : fmt_digits(a, 'd', true, 0);
    if (spec == 's' && width > static_cast<int>(result.size()))
        result.insert(left ? result.size() : 0, static_cast<size_t>(width) - result.size(), ' ');
    return result;
}
inline std::string pattern_hex(const FmtArg& value) {
    return "'h" + fmt_digits(value, 'h', true, 0);
}
// Up to 64 bits of a packed value, least significant word first.
inline uint64_t word_bits(const uint64_t* words, uint32_t low, uint32_t width) {
    const uint32_t at = low / 64, shift = low % 64;
    uint64_t value = words[at] >> shift;
    if (shift && at < (low + width - 1) / 64) value |= words[at + 1] << (64 - shift);
    return width < 64 ? value & ((uint64_t{1} << width) - 1) : value;
}
// One member of a structure stored as plain bits.
inline std::string pattern_bits(const uint64_t* words, uint32_t low, uint32_t width) {
    if (width <= 64) return pattern_hex(FmtArg::u64(word_bits(words, low, width), width, false));
    std::vector<uint64_t> value;
    for (uint32_t i = 0; i < width; i += 64) value.push_back(word_bits(words, low + i, std::min(width - i, 64u)));
    return pattern_hex(FmtArg::wide(value.data(), width, false));
}
inline std::string pattern_string(const std::string& value) {
    return "\"" + value + "\"";
}
// String leaves are indivisible even though std::string has iterators.
inline std::string sequence_pattern(const std::string& value, uint32_t) {
    return pattern_string(value);
}
// Recurse on actual container storage, preserving empty and singleton
// boundaries. The generator supplies the packed width of integral leaves.
// The operand of %f, %e or %g. An integral one is converted, as in an assignment to a real variable.
inline double fmt_real_operand(const FmtArg& a) {
    if (a.real_value || (a.k != FmtArg::U && a.k != FmtArg::W)) return std::bit_cast<double>(a.u);
    return std::strtod(fmt_digits(a, 'd', true, 0).c_str(), nullptr);
}
template<class T>
std::string sequence_pattern(const T& value, uint32_t width) {
    if constexpr (requires { value.begin(); }) {
        std::string text = "'{";
        bool first = true;
        for (const auto& item : value) {
            if (!first) text += ", ";
            text += sequence_pattern(item, width);
            first = false;
        }
        return text + "}";
    } else if constexpr (requires { value.w; }) {
        return pattern_hex(FmtArg::wide(value.w, width, false));
    } else {
        return pattern_hex(FmtArg::u64(static_cast<uint64_t>(value), width, false));
    }
}

// Round integer time to the nearest source unit without overflowing at the
// upper end of the host tick range. Generated scales are positive powers of ten.
inline uint64_t sv_time_units(uint64_t ticks, uint64_t scale) {
    return ticks / scale + (ticks % scale >= (scale + 1) / 2);
}
inline uint64_t sv_real_to_u64(double d);
inline void fmt_append_uz(std::string& out, const FmtArg& a, bool is_4state) {
    const uint32_t lbits = a.w ? a.w : 32u;
    const uint32_t nchunks = (lbits + 31u) / 32u;
    const size_t nwords = (a.w + 63u) / 64u;
    out.reserve(out.size() + static_cast<size_t>(nchunks) * (is_4state ? 8u : 4u));
    for (uint32_t ci = 0; ci < nchunks; ++ci) {
        uint64_t aw = 0, bw = 0;
        if (a.k == FmtArg::LogicBits) {
            const size_t wi = ci / 2u;
            if (wi < nwords) {
                aw = a.p[wi] >> ((ci & 1u) * 32u);
                bw = a.p[nwords + wi] >> ((ci & 1u) * 32u);
            }
        } else if (a.k == FmtArg::W) {
            const size_t wi = ci / 2u;
            if (wi < nwords) aw = a.p[wi] >> ((ci & 1u) * 32u);
        } else if (a.k == FmtArg::U) {
            aw = ci == 0 ? a.u : (ci == 1 ? (a.u >> 32u) : 0ULL);
        }
        const uint32_t rem = lbits - ci * 32u;
        const uint32_t m = rem >= 32u ? 0xffffffffu : ((1u << rem) - 1u);
        const uint32_t av = is_4state ? (static_cast<uint32_t>(aw) & m)
                                      : (static_cast<uint32_t>(aw & ~bw) & m);
        out.push_back(static_cast<char>(av & 0xffu));
        out.push_back(static_cast<char>((av >> 8u) & 0xffu));
        out.push_back(static_cast<char>((av >> 16u) & 0xffu));
        out.push_back(static_cast<char>((av >> 24u) & 0xffu));
        if (is_4state) {
            const uint32_t bv = static_cast<uint32_t>(bw) & m;
            out.push_back(static_cast<char>(bv & 0xffu));
            out.push_back(static_cast<char>((bv >> 8u) & 0xffu));
            out.push_back(static_cast<char>((bv >> 16u) & 0xffu));
            out.push_back(static_cast<char>((bv >> 24u) & 0xffu));
        }
    }
}
// A number under %d, %h, %o or %b, in $display and in $sformatf alike.
inline void append_number(std::string& out, const FmtArg& a, char spec, bool minw, int width, bool left) {
    if (!a.real_value) { out += fmt_digits(a, spec, minw, width, left); return; }
    const double dv = std::bit_cast<double>(a.u);
    // The automatic field of a decimal real is that of a 64-bit value.
    const bool use64 = spec == 'd' || std::abs(dv) >= 2147483648.0;
    out += fmt_digits(FmtArg::u64(sv_real_to_u64(dv), use64 ? 64u : 32u, true), spec, minw, width, left);
}
// %v prints a strength and a value for each bit. IEEE 1800-2023 21.2.1.5 defines it
// for scalars. The bits of a vector are each followed by a blank, as in Verilator.
inline void append_strengths(std::string& out, const FmtArg& a) {
    const uint32_t bits = a.w ? a.w : 1u;
    const size_t words = (bits + 63u) / 64u;
    for (uint32_t bit = bits; bit-- > 0;) {
        const size_t word = bit / 64u;
        const uint64_t data = a.k == FmtArg::U ? (word ? 0 : a.u) : a.p ? a.p[word] : 0;
        const uint64_t unknown = a.k == FmtArg::LogicBits ? a.p[words + word] : 0;
        const bool set = (data >> (bit % 64u)) & 1u;
        if ((unknown >> (bit % 64u)) & 1u) out += set ? "StX" : "HiZ";
        else out += set ? "St1" : "St0";
        if (bits > 1u) out.push_back(' ');
    }
}
// Blanks after the text that starts at `start`, up to the field of a left-justified time.
inline void pad_time_right(std::string& out, size_t start, bool minw, int width) {
    const int field = width > 0 ? width : minw ? 0 : sv_timefmt().minw;
    if (const size_t used = out.size() - start; field > 0 && used < static_cast<size_t>(field)) out.append(static_cast<size_t>(field) - used, ' ');
}
inline bool& sv_autoflush_flag() { static bool f = false; return f; }
inline std::string sv_print_s(bool nl, char radix, std::initializer_list<FmtArg> list, uint64_t now = 0, uint64_t scale = 1) {
    std::vector<FmtArg> args(list);
    std::string out;
    size_t i = 0;
    auto bare = [&](const FmtArg& a) {
        if (a.k == FmtArg::S) out += a.s;
        else if (a.k == FmtArg::R) out += a.r;
        else if (a.real_value) out += fmt_real(std::bit_cast<double>(a.u), 'g', 0, -1);
        // Bare operands use their declared width. Only explicit %0
        // conversions request minimal digits.
        else out += fmt_digits(a, radix, false, 0);
    };
    auto format = [&](const FmtArg& text) {
        const std::string f = text.s;
        for (size_t c = 0; c < f.size(); ++c) {
            if (f[c] != '%') { out += f[c]; continue; }
            ++c; if (c >= f.size()) break;
            if (f[c] == '%') { out += '%'; continue; }
            const bool left = f[c] == '-';
            if (left && ++c >= f.size()) break;
            bool minw = false; int width = 0;
            if (f[c] == '0') { minw = true; ++c; }
            while (c < f.size() && f[c] >= '0' && f[c] <= '9') { width = sv_field_digit(width, f[c]); ++c; }
            int prec = -1;
            if (c < f.size() && f[c] == '.') { ++c; prec = 0; while (c < f.size() && f[c] >= '0' && f[c] <= '9') { prec = sv_field_digit(prec, f[c]); ++c; } }
            if (c >= f.size()) break;
            char sp = static_cast<char>(std::tolower(static_cast<unsigned char>(f[c])));
            if (sp == 'm') { if (text.scope) out += text.scope; else out += sv_modname(); continue; }
            if (sp == 'l' || sp == 'L') { if (text.lib_scope) out += text.lib_scope; else out += "work." + sv_modname().substr(sv_modname().find('.') + 1); continue; }
            if (i >= args.size()) { continue; }
            if (args[i].two_state && !shows_unknown(sp)) args[i] = args[i].known();
            const FmtArg& a = args[i++];
            check_logic_spec(a, sp);
            if (sp == 't' && a.k == FmtArg::LogicBits) {
                out += fmt_unknown_digits(a, 'd', minw, width > 0 ? width : minw || left ? 0 : 20, left);
                continue;
            }
            if (a.enum_name && (sp == 's' || sp == 'p')) {
                out += enum_text(a, sp, width, left, minw);
                continue;
            }
            if (sp == 'p' && a.quote_pattern) { out += pattern_string(a.r); continue; }
            if (sp == 'h') sp = 'x';
            if (sp == 'p') {
                if (a.has_object_pattern()) out += a.r;
                else if (a.real_value) out += fmt_real(std::bit_cast<double>(a.u), 'g', width, prec);
                else if (a.k == FmtArg::S) out += a.s;
                else if (a.k == FmtArg::R) out += a.r;
                else out += minw ? pattern_hex(a) : fmt_digits(a, 'd', true, 0);
                continue;
            }
            switch (sp) {
                case 'p': case 'd': case 'x': case 'b': case 'o':
                    if (a.k == FmtArg::S) out += a.s;
                    else if (a.k == FmtArg::R) out += a.r;
                    else append_number(out, a, sp, minw, width, left);
                    break;
                case 'v': append_strengths(out, a); break;
                case 'u': case 'z': {
                    fmt_append_uz(out, a, sp == 'z');
                    break;
                }
                case 't': {
                    if (left) {
                        const size_t start = out.size();
                        const uint64_t ticks = a.k == FmtArg::S ? now : a.low_word() * scale;
                        if (a.real_value) out += fmt_real_time(std::bit_cast<double>(a.u), scale, true, 0);
                        else out += sv_timefmt().set ? sv_fmt_time(ticks, 0) : std::to_string(ticks);
                        pad_time_right(out, start, minw, width);
                        break;
                    }
                    if (width > 0) minw = false;  // A time is padded with blanks, also in %03t.
                    if (a.real_value) { out += fmt_real_time(std::bit_cast<double>(a.u), scale, minw, width); break; }
                    const uint64_t ticks = a.k == FmtArg::S ? now : a.low_word() * scale;
                    const int field = minw ? 0 : (width > 0 ? width : -1);
                    if (a.k != FmtArg::S && scale && ticks / scale != a.low_word()) {
                        // Past 64 bits. A scale is a power of ten, so scaling appends zeros.
                        std::string digits = std::to_string(a.low_word());
                        for (uint64_t s = scale; s >= 10; s /= 10) digits += '0';
                        out += sv_timefmt().set ? sv_fmt_time(std::move(digits), field) : digits;
                    } else if (sv_timefmt().set) out += sv_fmt_time(ticks, field);
                    else out += fmt_digits(FmtArg::u64(ticks, 64, false), 'd', minw, width);
                    break;
                }
                case 'c': out += static_cast<char>(a.k == FmtArg::S ? a.s[0] : a.k == FmtArg::R ? (a.r.empty() ? '\0' : a.r[0]) : (a.low_word() & 0xff)); break;
                case 's':
                    append_string_field(out, a, minw && width == 0, width, left);
                    break;
                case 'f': case 'g': case 'e': {
                    out += fmt_real(fmt_real_operand(a), sp, width, prec, left, minw);
                    break;
                }
                default: out += "%"; out += f[c]; break;
            }
        }
    };
    // Adjacent arguments supply their own padding. No extra separator.
    while (i < args.size()) {
        const FmtArg& a = args[i++];
        if (a.is_format || (i == 1 && a.k == FmtArg::S)) format(a);
        else bare(a);
    }
    if (nl) out += '\n';
    return out;
}
inline void sv_print(bool nl, char radix, std::initializer_list<FmtArg> list, uint64_t now = 0, uint64_t scale = 1) {
#ifdef VELOSIM_ON_GPU // Nobody can read it there, and the code to write numbers is larger than most designs.
    (void)nl, (void)radix, (void)list, (void)now, (void)scale;
#else
    const std::string out = sv_print_s(nl, radix, list, now, scale);
    vsim_log::print(out, now);
    if (sv_autoflush_flag()) std::fflush(stdout);
#endif
}

// ---------------------------------------------------------------------------------------------------------------
// File I/O ($fopen/$fclose/$fwrite/$fscanf/...), string<->packed helpers, $strobe/$monitor postponed region.
// FD values have bit 31 set (0x80000000|slot; slots 0/1/2 = stdin/stdout/stderr). MCDs (no-mode $fopen) are single bits 1..30
// (bit 0 = stdout).
// ---------------------------------------------------------------------------------------------------------------
inline uint32_t sv_u32(int64_t v) { return static_cast<uint32_t>(v); }
inline int sv_getc(FILE* f) {
    int c = std::fgetc(f);
    if (c == '\r') { const int d = std::fgetc(f); if (d == '\n') return '\n'; if (d != EOF) std::ungetc(d, f); }
    return c;
}
struct SvFiles {
    std::vector<FILE*> fd;
    FILE* mcd[31] = {};
    int last_errno = 0;
    SvFiles() : fd{stdin, stdout, stderr} {}
};
inline SvFiles& sv_files() { static SvFiles f; return f; }
inline FILE* sv_fp(uint32_t fd) {
    if (!(fd & 0x80000000u)) return nullptr;
    const uint32_t i = fd & 0x7fffffffu;
    auto& F = sv_files();
    return i < F.fd.size() ? F.fd[i] : nullptr;
}
// Icarus file extension returns status, unlike C fputc which returns the byte.
inline int64_t sv_fputc(int64_t value, uint32_t fd) {
    FILE* file = sv_fp(fd);
    return !file || std::fputc(static_cast<unsigned char>(value), file) == EOF ? -1 : 0;
}
inline std::string sv_simparam_str(const std::string& name, const char* path, const char* module,
                                   bool supplied, const std::string& fallback) {
    if (name == "analysis_name" || name == "analysis_type") return "N/A";
    if (name == "instance" || name == "path") return path;
    if (name == "module") return module;
    if (name == "cwd") {
        std::error_code error;
        const auto dir = std::filesystem::current_path(error);
        if (!error) return dir.string();
    }
    if (supplied) return fallback;
    std::fprintf(stderr, "Unknown $simparam$str parameter '%s'\n", name.c_str());
    Verilated::threadContextp()->recordError();
    return {};
}
inline double sv_simparam(const std::string& name, double unit, double precision, bool supplied, double fallback) {
    if (name == "timeUnit") return unit;
    if (name == "timePrecision") return precision;
    if (name == "CPUWordSize") return sizeof(void*) * 8;
    // Digital simulation has no analog solver.
    if (name == "gmin" || name == "iteration" || name == "shrink" || name == "sourceScaleFactor" ||
        name == "imax" || name == "imelt" || name == "tnom") return 0.0;
    if (supplied) return fallback;
    std::fprintf(stderr, "Unknown $simparam parameter '%s'\n", name.c_str());
    Verilated::threadContextp()->recordError();
    return 0.0;
}
inline uint32_t sv_fopen(const std::string& name, const std::string& mode, bool has_mode) {
    auto& F = sv_files();
    if (!has_mode) {
        for (int b = 1; b <= 30; ++b) {
            if (F.mcd[b]) continue;
            FILE* f = std::fopen(name.c_str(), "wb");
            if (!f) { F.last_errno = errno; return 0; }
            F.mcd[b] = f;
            return 1u << b;
        }
        return 0;
    }
    std::string m2 = mode; if (m2.find('b') == std::string::npos) m2.insert(m2.empty() ? 0 : 1, "b");
    FILE* f = std::fopen(name.c_str(), m2.c_str());
    if (!f && !mode.empty() && mode[0] == 'r') {
        std::error_code ec;
        if (std::filesystem::is_directory(name, ec)) f = std::fopen("NUL", "r");  // POSIX allows opening a directory read-only
    }
    if (!f) { F.last_errno = errno; return 0; }
    size_t slot = 3;
    while (slot < F.fd.size() && F.fd[slot]) ++slot;
    if (slot == F.fd.size()) F.fd.push_back(nullptr);
    F.fd[slot] = f;
    return 0x80000000u | static_cast<uint32_t>(slot);
}
inline void sv_fclose(uint32_t fd) {
    auto& F = sv_files();
    if (fd & 0x80000000u) {
        const uint32_t i = fd & 0x7fffffffu;
        if (i >= 3 && i < F.fd.size() && F.fd[i]) { std::fclose(F.fd[i]); F.fd[i] = nullptr; }
        return;
    }
    for (int b = 1; b <= 30; ++b)
        if ((fd >> b) & 1u && F.mcd[b]) { std::fclose(F.mcd[b]); F.mcd[b] = nullptr; }
}
inline void sv_fflush(uint32_t fd, bool all) {
    auto& F = sv_files();
    if (all) {
        std::fflush(nullptr);
        return;
    }
    if (fd & 0x80000000u) { if (FILE* f = sv_fp(fd)) std::fflush(f); return; }
    if (fd & 1u) std::fflush(stdout);
    for (int b = 1; b <= 30; ++b) if (((fd >> b) & 1u) && F.mcd[b]) std::fflush(F.mcd[b]);
}
inline void sv_fwrite(uint32_t fd, const std::string& s) {
    auto& F = sv_files();
    const bool flush = sv_autoflush_flag();
    if (fd & 0x80000000u) {
        const uint32_t i = fd & 0x7fffffffu;
        if (i == 0) return;
        if (FILE* f = sv_fp(fd)) {
            if (i == 1) vsim_log::print(s);
            else std::fwrite(s.data(), 1, s.size(), f);
            if (flush) std::fflush(f);
        }
        return;
    }
    if (fd & 1u) {
        vsim_log::print(s);
        if (flush) std::fflush(stdout);
    }
    for (int b = 1; b <= 30; ++b) {
        if (((fd >> b) & 1u) && F.mcd[b]) {
            std::fwrite(s.data(), 1, s.size(), F.mcd[b]);
            if (flush) std::fflush(F.mcd[b]);
        }
    }
}
inline int64_t sv_feof(uint32_t fd) {
    FILE* f = sv_fp(fd);
    return (!f || std::feof(f)) ? 1 : 0;
}
inline int64_t sv_fgetc(uint32_t fd) {
    FILE* f = sv_fp(fd);
    if (!f) return -1;
    const int c = sv_getc(f);
    return c == EOF ? -1 : c;
}
inline int64_t sv_ungetc(int64_t c, uint32_t fd) {
    FILE* f = sv_fp(fd);
    if (!f) return -1;
    return std::ungetc(static_cast<int>(c & 0xff), f) == EOF ? -1 : 0;
}
// Reads up to and including '\n', at most maxb bytes (0 = unlimited).
inline std::string sv_fgets(uint32_t fd, size_t maxb) {
    std::string s;
    FILE* f = sv_fp(fd);
    if (!f) return s;
    int c;
    while ((maxb == 0 || s.size() < maxb) && (c = sv_getc(f)) != EOF) {
        s.push_back(static_cast<char>(c));
        if (c == '\n') break;
    }
    return s;
}
inline int64_t sv_ftell(uint32_t fd) {
    FILE* f = sv_fp(fd);
    if (!f) return -1;
    const long p = std::ftell(f);
    return p < 0 ? -1 : p;
}
inline int64_t sv_fseek(uint32_t fd, int64_t off, int64_t whence) {
    FILE* f = sv_fp(fd);
    if (!f) return -1;
    if (whence == 1) {  // text-mode streams cannot SEEK_CUR with an offset; convert to SEEK_SET
        const long p = std::ftell(f);
        if (p < 0) return -1;
        return std::fseek(f, p + static_cast<long>(off), SEEK_SET) == 0 ? 0 : -1;
    }
    return std::fseek(f, static_cast<long>(off), whence == 2 ? SEEK_END : SEEK_SET) == 0 ? 0 : -1;
}
inline int64_t sv_rewind(uint32_t fd) {
    FILE* f = sv_fp(fd);
    if (!f) return -1;
    std::rewind(f);
    return 0;
}
inline int64_t sv_ferror(uint32_t fd, std::string& msg) {
    FILE* f = sv_fp(fd);
    if (f && !std::ferror(f)) { msg.clear(); return 0; }
    const int e = sv_files().last_errno;
    msg = e ? std::strerror(e) : std::string();
    return e;
}
// Right-aligned (SV packed-string) <-> words conversions for any width.
inline void sv_str_to_words(const std::string& s, uint64_t* w, unsigned bits) {
    const unsigned nw = (bits + 63) / 64;
    for (unsigned i = 0; i < nw; ++i) w[i] = 0;
    // The high byte may be partial, e.g. the ninth byte of a 65-bit cast.
    const size_t cap = bits / 8 + (bits % 8 != 0);
    const size_t n = std::min(s.size(), cap);
    for (size_t k = 0; k < n; ++k) {
        const size_t byte = n - 1 - k;  // byte index from LSB
        w[byte / 8] |= static_cast<uint64_t>(static_cast<uint8_t>(s[s.size() - 1 - byte])) << ((byte % 8) * 8);
    }
    if (bits % 64) w[nw - 1] &= (uint64_t{1} << (bits % 64)) - 1;
}
inline std::string sv_words_to_str(const uint64_t* w, unsigned bits) {
    std::string s;
    const unsigned nb = (bits + 7) / 8;
    for (unsigned b = nb; b-- > 0;) {
        const char ch = static_cast<char>((w[b / 8] >> ((b % 8) * 8)) & 0xffu);
        if (ch) s.push_back(ch);
    }
    return s;
}
template <class T> inline T sv_str_to_wide(const std::string& s, unsigned bits) { T r; sv_str_to_words(s, r.w, bits); r.norm(); return r; }

// ---- $fscanf / $sscanf ----
struct ScanSrc {
    FILE* f = nullptr; const std::string* s = nullptr; size_t pos = 0;
    int get() { if (f) return sv_getc(f); return pos < s->size() ? static_cast<unsigned char>((*s)[pos++]) : -1; }
    int get_raw() { if (f) return std::fgetc(f); return pos < s->size() ? static_cast<unsigned char>((*s)[pos++]) : -1; }
    void unget(int c) { if (c < 0) return; if (f) std::ungetc(c, f); else if (pos) --pos; }
};
struct ScanOut { bool set = false; char kind = 0; std::vector<uint64_t> w, unknown; std::string str; double d = 0; };
inline int sv_scan(ScanSrc& in, const std::string& fmt, const std::vector<uint32_t>& widths, std::vector<ScanOut>& outs, bool four_state = false) {
    int count = 0; size_t argi = 0; bool eof = false;
    auto skipws = [&]() { int c; while ((c = in.get()) >= 0 && std::isspace(c)) {} if (c < 0) eof = true; in.unget(c); return c >= 0; };
    for (size_t i = 0; i < fmt.size(); ++i) {
        const char fc = fmt[i];
        if (std::isspace(static_cast<unsigned char>(fc))) { skipws(); eof = false; continue; }
        if (fc != '%') {
            const int ch = in.get();
            if (ch != static_cast<unsigned char>(fc)) { if (ch < 0) eof = true; in.unget(ch); goto done; }
            continue;
        }
        if (++i >= fmt.size()) break;
        bool suppress = false;
        if (fmt[i] == '*') { suppress = true; ++i; }
        size_t width = 0; bool hasw = false;
        while (i < fmt.size() && std::isdigit(static_cast<unsigned char>(fmt[i]))) { width = std::min<size_t>(width * 10 + (fmt[i] - '0'), 1u << 24); hasw = true; ++i; }
        if (i >= fmt.size()) break;
        const char sp = static_cast<char>(std::tolower(static_cast<unsigned char>(fmt[i])));
        if (sp == '%') { const int ch = in.get(); if (ch != '%') { in.unget(ch); goto done; } continue; }
        ScanOut o; o.kind = sp;
        const uint32_t bits = (argi < widths.size()) ? widths[argi] : 0;
        const size_t lim = hasw ? width : static_cast<size_t>(-1);
        if (sp == 'c') {
            const int ch = in.get();
            if (ch < 0) { eof = true; goto done; }
            o.str.assign(1, static_cast<char>(ch)); o.w.assign(1, static_cast<uint64_t>(ch));
        } else if (sp == 'u' || sp == 'z') {
            const uint32_t obits = bits ? bits : 32u;
            const uint32_t total_bytes = (obits + 7u) / 8u;
            const size_t nw = std::max<size_t>(1, (obits + 63u) / 64u);
            o.w.assign(nw, 0);
            uint32_t rem_bytes = total_bytes;
            uint32_t chunk = 0;
            while (rem_bytes > 0) {
                const uint32_t abytes = std::min<uint32_t>(4u, rem_bytes);
                for (uint32_t b = 0; b < abytes; ++b) {
                    const int ch = in.get_raw();
                    if (ch < 0) { eof = true; goto done; }
                    const uint32_t bit = chunk * 32u + b * 8u;
                    o.w[bit / 64u] |= static_cast<uint64_t>(static_cast<unsigned char>(ch)) << (bit % 64u);
                }
                const uint32_t skip = (sp == 'z' ? 8u : 4u) - abytes;
                for (uint32_t b = 0; b < skip; ++b) {
                    if (in.get_raw() < 0) { eof = true; goto done; }
                }
                rem_bytes -= abytes;
                ++chunk;
            }
            if (obits % 64u) o.w.back() &= (1ULL << (obits % 64u)) - 1ULL;
        } else if (sp == 'd' || sp == 'b' || sp == 'o' || sp == 'x' || sp == 'h') {
            const unsigned base = sp == 'b' ? 2 : sp == 'o' ? 8 : (sp == 'x' || sp == 'h') ? 16 : 10;
            if (!skipws()) goto done;
            bool neg = false; size_t used = 0, nd = 0;
            const auto digit = [](int c) { return c == '_' ? -2 : c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
            const size_t nw = std::max<size_t>(1, (bits + 63) / 64);
            o.w.assign(nw, 0);
            int c = in.get();
            if (base == 10 && (c == '-' || c == '+') && used < lim) { neg = (c == '-'); ++used; c = in.get(); }
            double dv = 0;
            if (four_state) o.unknown.assign(nw, 0);
            // An x sets both planes, a z only the second. A decimal number is wholly unknown or not at all.
            const auto unknown = [&](int d) { return four_state && (d == 'x' || d == 'X' || d == 'z' || d == 'Z' || d == '?'); };
            const auto shift_in = [&](std::vector<uint64_t>& plane, unsigned low) {
                unsigned __int128 carry = low;
                for (uint64_t& word : plane) { const unsigned __int128 p = static_cast<unsigned __int128>(word) * base + carry; word = static_cast<uint64_t>(p); carry = p >> 64; }
            };
            if (base == 10 && used < lim && !neg && unknown(c)) {
                o.w.assign(nw, c == 'x' || c == 'X' ? ~0ULL : 0);
                o.unknown.assign(nw, ~0ULL);
                ++nd;
                c = in.get();
            } else while (c >= 0 && used < lim) {
                if (base != 10 && unknown(c)) {
                    // As in a literal, an x or z in front fills the bits before it (5.7.1).
                    if (nd == 0) {
                        o.w.assign(nw, c == 'x' || c == 'X' ? ~0ULL : 0);
                        o.unknown.assign(nw, ~0ULL);
                    }
                    ++used;
                    ++nd;
                    shift_in(o.w, c == 'x' || c == 'X' ? base - 1 : 0);
                    shift_in(o.unknown, base - 1);
                    c = in.get();
                    continue;
                }
                const int dg = digit(c);
                if (dg == -1 || (dg >= 0 && static_cast<unsigned>(dg) >= base)) break;
                ++used;
                if (dg >= 0) {
                    ++nd;
                    shift_in(o.w, static_cast<unsigned>(dg));
                    if (four_state) shift_in(o.unknown, 0);
                    dv = dv * base + dg;
                }
                c = in.get();
            }
            in.unget(c);
            if (!nd) { if (c < 0) eof = true; goto done; }
            if (neg) { uint64_t carry = 1; for (size_t k = 0; k < nw; ++k) { const uint64_t v = ~o.w[k] + carry; carry = (carry && v == 0) ? 1 : 0; o.w[k] = v; } dv = -dv; }
            if (bits && bits % 64) o.w.back() &= (1ULL << (bits % 64)) - 1ULL;
            o.d = dv;
        } else if (sp == 's') {
            if (!skipws()) goto done;
            int c;
            while ((c = in.get()) >= 0 && !std::isspace(c) && o.str.size() < lim) o.str.push_back(static_cast<char>(c));
            in.unget(c);
            if (o.str.empty()) goto done;
        } else if (sp == 'e' || sp == 'f' || sp == 'g' || sp == 't') {
            if (!skipws()) goto done;
            std::string tok; int c;
            while ((c = in.get()) >= 0 && tok.size() < lim && (std::isdigit(c) || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E')) tok.push_back(static_cast<char>(c));
            in.unget(c);
            if (tok.empty()) goto done;
            o.d = std::strtod(tok.c_str(), nullptr);
        } else goto done;
        if (!suppress) {
            o.set = true;
            if (argi < outs.size()) outs[argi] = std::move(o);
            ++argi; ++count;
        }
    }
done:
    return (count == 0 && eof) ? -1 : count;
}
// ScanOut -> storage helpers (target width in bits)
inline uint64_t sv_so_u64(const ScanOut& o, unsigned bits) {
    uint64_t v;
    if (o.kind == 's') { v = 0; sv_str_to_words(o.str, &v, 64); }
    else v = o.w.empty() ? 0 : o.w[0];
    return bits >= 64 ? v : (v & ((1ULL << bits) - 1ULL));
}
template <class T> inline T sv_so_wide(const ScanOut& o, unsigned bits) {
    T r;
    if (o.kind == 's') sv_str_to_words(o.str, r.w, bits);
    else for (size_t k = 0; k < o.w.size() && k * 64 < bits; ++k) r.w[k] = o.w[k];
    r.norm();
    return r;
}
// The same for a four-state target.
template <class Logic> inline Logic sv_str_logic(const std::string& s) {
    Logic r;
    sv_str_to_words(s, r.a, Logic::N * 64);
    r.norm();
    return r;
}
template <class Logic> inline Logic sv_so_logic(const ScanOut& o) {
    if (o.kind == 's') return sv_str_logic<Logic>(o.str);
    Logic r;
    for (size_t k = 0; k < Logic::N; ++k) {
        if (k < o.w.size()) r.a[k] = o.w[k];
        if (k < o.unknown.size()) r.b[k] = o.unknown[k];
    }
    r.norm();
    return r;
}
inline std::string sv_so_str(const ScanOut& o) {
    if (o.kind == 's' || o.kind == 'c') return o.str;
    return std::to_string(o.w.empty() ? 0ULL : o.w[0]);
}
inline uint64_t sv_so_real(const ScanOut& o) {
    double d = (o.kind == 'e' || o.kind == 'f' || o.kind == 'g' || o.kind == 'd' || o.kind == 't') ? o.d : static_cast<double>(o.w.empty() ? 0 : o.w[0]);
    if (o.kind == 't') {
        // value is in $timeformat units; result is in the design time precision
        const int fu = sv_timefmt().set ? sv_timefmt().units : sv_design_time().prec;
        d = std::round(d * std::pow(10.0, fu - sv_design_time().unit));
    }
    return std::bit_cast<uint64_t>(d);
}

inline uint64_t sv_pack64(const std::string& s, unsigned bits) {
    uint64_t v = 0; sv_str_to_words(s, &v, 64);
    return bits >= 64 ? v : (v & ((1ULL << bits) - 1ULL));
}
// $fread: raw bytes into an array (or scalar), first byte into the most-significant byte of each element.
template <class Set>
inline uint64_t sv_fread(unsigned width, int64_t lsb, int64_t size, uint32_t fd, bool has_start, int64_t start, bool has_count, int64_t count, Set set) {
    FILE* f = sv_fp(fd);
    if (!f) return 0;
    if (!has_start) start = lsb;
    const int64_t avail = size - (start - lsb);
    if (!has_count || count > avail) count = avail;
    if (count <= 0 || start < lsb) return 0;
    uint64_t nread = 0; int64_t elems = 0;
    const int start_shift = static_cast<int>((width - 1) & ~7u);
    int shift = start_shift;
    while (true) {
        const int c = std::fgetc(f);
        if (c == EOF) break;
        set(elems + start - lsb, shift, c, shift == start_shift);
        ++nread; shift -= 8;
        if (shift < 0) { shift = start_shift; if (++elems >= count) break; }
    }
    return nread;
}
// Stores the elements that the text of a memory file gives. `fn` is its name, for messages. set(storage_index, words) stores one element. lo = lowest array index (storage index 0).
// With a third parameter, set also gets the words that tell which bits are x or z.
template <class Set>
[[nodiscard]] inline vsim_log::Done load_memory(const std::string& fn, const std::string& txt, bool hex, unsigned width, int64_t lo, int64_t depth, bool has_start, int64_t start, bool has_finish, int64_t finish, Set& set, VerilatedContext* ctx) {
    // Report the zero-based record number used by the compatibility CLI.
    // Reject malformed digits before invoking the model's storage callback.
    size_t line = 0;
    auto error = [&](const char* what) {
        return vsim_log::Done::err(vsim_log::Level::error, "%Error: " + fn + ":" + std::to_string(line) + ": " + what + "\nAborting...\n");
    };
    int64_t addr = has_start ? start : lo;
    const int step = has_finish && finish < addr ? -1 : 1;
    bool sparse = false, reached = false, overflow = false;
    size_t i = 0;
    while (i < txt.size()) {
        const char c = txt[i];
        if (std::isspace(static_cast<unsigned char>(c))) { line += c == '\n'; ++i; continue; }
        if (c == '#' || txt.compare(i, 2, "//") == 0) {
            while (i < txt.size() && txt[i] != '\n') ++i;
            continue;
        }
        if (txt.compare(i, 2, "/*") == 0) {
            i += 2;
            while (i < txt.size() && txt.compare(i, 2, "*/") != 0) line += txt[i++] == '\n';
            if (i == txt.size()) return error("$readmem unterminated comment");
            i += 2;
            continue;
        }
        const bool address = c == '@';
        if (address) ++i;
        const size_t begin = i;
        uint64_t a = 0;
        bool any = false;
        while (i < txt.size()) {
            const unsigned char d = txt[i];
            if (std::isspace(d) || d == '/' || d == '#') break;
            ++i;
            if (d == '_') continue;
            any = true;
            if (d == 'x' || d == 'X' || d == 'z' || d == 'Z' || d == '?') {
                if (address) return error("$readmem address contains 4-state characters");
                continue;
            }
            if (!std::isxdigit(d)) return error("$readmem invalid character");
            const unsigned v = std::isdigit(d) ? d - '0' : std::tolower(d) - 'a' + 10;
            if (address) {
                if (a > (uint64_t(INT64_MAX) - v) / 16) return error("$readmem address overflow");
                a = a * 16 + v;
            } else if (!hex && v > 1) return error("$readmemb (binary) file contains hex characters");
        }
        if (!any) return error("$readmem missing digits");
        if (address) {
            addr = static_cast<int64_t>(a);
            sparse = true;
            overflow = false;
            continue;
        }
        // Compare in unsigned arithmetic so even extreme declared bounds
        // cannot overflow an intermediate signed subtraction.
        const auto offset = uint64_t(addr) - uint64_t(lo);
        if (overflow || depth <= 0 || addr < lo || offset >= uint64_t(depth))
            return error("$readmem file address beyond bounds of array");
        if (has_finish && (step > 0 ? addr > finish : addr < finish)) break;
        constexpr bool four_state = std::is_invocable_v<Set, int64_t, const std::vector<uint64_t>&, const std::vector<uint64_t>&>;
        std::vector<uint64_t> w((size_t(width) + 63) / 64, 0), unknown(four_state ? w.size() : 0, 0);
        const unsigned bpd = hex ? 4 : 1;
        size_t bit = 0;
        for (size_t k = i; k-- > begin && bit < width;) {
            const unsigned char d = txt[k];
            if (d == '_') continue;
            // Validated four-state digits honor +verilator+rand+reset+N via ctx.
            const bool known = std::isxdigit(d);
            unsigned v = std::isdigit(d) ? d - '0' : known ? std::tolower(d) - 'a' + 10
                       : four_state ? (d == 'x' || d == 'X' ? ~0u : 0u) : (ctx ? static_cast<unsigned>(ctx->resetBits(bpd)) : 0u);
            for (unsigned b = 0; b < bpd && bit < width; ++b, ++bit) {
                if ((v >> b) & 1u) w[bit / 64] |= 1ULL << (bit % 64);
                if (four_state && !known) unknown[bit / 64] |= 1ULL << (bit % 64);
            }
        }
        if constexpr (four_state) set(static_cast<int64_t>(offset), w, unknown);
        else set(static_cast<int64_t>(offset), w);
        if (has_finish && addr == finish) { reached = true; break; }
        overflow = step > 0 ? addr == INT64_MAX : addr == INT64_MIN;
        if (!overflow) addr += step;
    }
    if (has_finish && !sparse && !reached)
        return vsim_log::Done::err(vsim_log::Level::warning, "%Warning: " + fn + ":" + std::to_string(line) + ": $readmem file ended before specified final address (IEEE 1800-2023 21.4)\n");
    return vsim_log::done();
}
// $readmemh/$readmemb. False if the simulation has to end. A missing file is only a warning.
template <class Set>
inline bool sv_readmem(const std::string& fn, bool hex, unsigned width, int64_t lo, int64_t depth, bool has_start, int64_t start, bool has_finish, int64_t finish, Set set, VerilatedContext* ctx = nullptr) {
    return vsim_log::settle(vsim_log::read_file(fn, {vsim_log::Level::warning, "%Warning: " + fn + ":0: $readmem file not found\n"})
        .bind([&](const std::string& text) { return load_memory(fn, text, hex, width, lo, depth, has_start, start, has_finish, finish, set, ctx); }));
}
// What $writememh and $writememb end with.
inline void sv_store_memory(const std::string& fn, const std::string& text) {
    vsim_log::report(vsim_log::write_file(fn, text, {vsim_log::Level::warning, "%Warning: $writemem file not writable: " + fn + "\n"}));
}
template <class Get>
inline void sv_writemem(const std::string& fn, bool hex, unsigned width, int64_t lo, int64_t depth, bool has_start, int64_t start, bool has_finish, int64_t finish, Get get) {
    std::string text;
    const int64_t a0 = has_start ? start : lo;
    const int64_t a1 = has_finish ? finish : lo + depth - 1;
    for (int64_t a = a0; a <= a1; ++a) {
        if (a < lo || a >= lo + depth) continue;
        const auto got = get(a - lo); // Words, or two sets of words with x and z
        std::vector<uint64_t> w, unknown;
        if constexpr (std::is_same_v<decltype(got), const std::vector<uint64_t>>) w = got;
        else std::tie(w, unknown) = got;
        std::string line;
        const unsigned nd = hex ? (width + 3) / 4 : width, bpd = hex ? 4 : 1;
        for (unsigned d = nd; d-- > 0;) {
            unsigned v = 0, u = 0, all = 0;
            for (unsigned b = 0; b < bpd; ++b) {
                const unsigned bit = d * bpd + b;
                if (bit >= width) continue;
                all |= 1u << b;
                if ((w[bit / 64] >> (bit % 64)) & 1ULL) v |= 1u << b;
                if (!unknown.empty() && ((unknown[bit / 64] >> (bit % 64)) & 1ULL)) u |= 1u << b;
            }
            // Capital letters stand for a digit that is only partly unknown (21.2.1.4).
            if (!u) line += "0123456789abcdef"[v];
            else if (u & v) line += (u & v) == all ? 'x' : 'X';
            else line += u == all ? 'z' : 'Z';
        }
        text += line + '\n';
    }
    sv_store_memory(fn, text);
}
inline std::string sv_timescale_str(int p) {
    // p = power of ten in seconds (-12 = 1ps) -> "1ps". Magnitudes are 1/10/100 of the unit at 3-decade steps.
    static const char* const un[] = {"s", "ms", "us", "ns", "ps", "fs"};
    if (p > 0) return p == 1 ? "10s" : "100s";
    const int e = p < -15 ? 15 : -p;
    const int g = e / 3, r = e % 3;
    return std::string(r == 0 ? "1" : r == 1 ? "100" : "10") + un[r == 0 ? g : std::min(g + 1, 5)];
}
// The controls of models that have no context of their own.
inline VsimAssertControl& sv_assertions() { static VsimAssertControl control; return control; }
inline void sv_assert_control(int64_t type, int64_t types = 255, int64_t directives = 7) {
    if (sv_assertions().control(type, types, directives)) return;
    vsim_log::warning("%%Warning: Bad $assertcontrol control_type '%lld' (IEEE 1800-2023 Table 20-5)\n",
                 static_cast<long long>(type));
}
inline int64_t sv_system(const std::string& cmd) {
    std::fflush(nullptr);
    const int r = std::system(cmd.c_str());
#ifndef _WIN32
    return r < 0 ? -1 : (WIFEXITED(r) ? static_cast<int64_t>(WEXITSTATUS(r)) : static_cast<int64_t>(r));
#else
    return r >= 0 ? static_cast<int64_t>(r >> 8) : static_cast<int64_t>(r);
#endif
}

// ---- $strobe / $monitor (postponed region, flushed at the end of each eval) ----
struct SvMon {
    uint32_t fd;
    std::function<void(SvMon&, uint64_t)> sample;
    std::vector<FmtArg> last;
    bool first = true;
};

// Compare argument values before formatting. A conversion such as %c can
// conceal changes, and a borrowed wide signal may change in place.
inline void sv_monitor_sample(SvMon& m, uint64_t now, uint64_t scale, char radix,
                              std::initializer_list<FmtArg> args,
                              std::initializer_list<size_t> time_args) {
    bool changed = m.first;
    size_t i = 0;
    for (const auto& a : args) {
        const auto index = i++;
        if (std::find(time_args.begin(), time_args.end(), index) != time_args.end()) continue;
        if (m.last.size() <= index) m.last.resize(index + 1);
        auto& old = m.last[index];
        // Constant format strings cannot change within a registration.
        if (a.k == FmtArg::S) continue;
        if (a.k == FmtArg::W || a.k == FmtArg::LogicBits) {
            const size_t words = ((a.w + 63) / 64) * (a.k == FmtArg::LogicBits ? 2 : 1);
            if (old.k == a.k && old.own.size() == words &&
                std::equal(old.own.begin(), old.own.end(), a.p)) continue;
            old = a;
            if (old.own.empty()) {
                old.own.assign(a.p, a.p + words);
                old.p = old.own.data();
            }
        } else {
            if (old.k == a.k && old.u == a.u && old.r == a.r) continue;
            old = a;
        }
        changed = true;
    }
    m.first = false;
    if (changed) sv_fwrite(m.fd, sv_print_s(true, radix, args, now, scale));
}
struct SvPost {
    std::vector<std::function<void()>> strobes;
    std::vector<SvMon> mons;
    bool mon_on = true;
};
inline SvPost& sv_post() { static SvPost p; return p; }
inline void sv_strobe(std::function<void()> f) { sv_post().strobes.push_back(std::move(f)); }
inline void sv_monitor(uint32_t fd, std::function<void(SvMon&, uint64_t)> sample) {
    auto& P = sv_post();
    for (auto& m : P.mons) if (m.fd == fd) {
        m = SvMon{fd, std::move(sample), {}, true};
        return;
    }
    P.mons.push_back(SvMon{fd, std::move(sample), {}, true});
}
inline void sv_monitor_on(bool on) {
    auto& P = sv_post();
    if (on && !P.mon_on) for (auto& m : P.mons) m.first = true;
    P.mon_on = on;
}
inline void sv_post_flush(uint64_t now) {
    auto& P = sv_post();
    if (!P.strobes.empty()) {
        auto s = std::move(P.strobes);
        P.strobes.clear();
        for (auto& f : s) f();
    }
    if (!P.mon_on) return;
    for (auto& m : P.mons) m.sample(m, now);
}

// ---------------------------------------------------------------------------------------------------------------
inline uint64_t sv_popcnt(uint64_t x) { return static_cast<uint64_t>(std::popcount(x)); }
inline uint64_t sv_clog2(uint64_t x) { return x <= 1ULL ? 0ULL : static_cast<uint64_t>(std::bit_width(x - 1ULL)); }
// Clears the bits [low, low + count) of a mask of `width` bits; the range may lie partly or wholly outside it.
template <class Mask> [[gnu::noinline]] inline void drop_bits(Mask& mask, int64_t width, int64_t low, int64_t count) {
    const int64_t from = std::max<int64_t>(low, 0), to = std::min(low + count, width);
    if (from >= to) return;
    if (from == 0 && to == width) mask = {};
    else if constexpr (std::is_same_v<Mask, uint64_t>) mask &= ~(((1ULL << (to - from)) - 1) << from);
    else for (int64_t bit = from; bit < to; bit = (bit | 63) + 1) {
        const int64_t above = std::min<int64_t>((bit | 63) + 1, to) - bit;
        mask.w[bit / 64] &= ~((above == 64 ? ~0ULL : (1ULL << above) - 1) << (bit % 64));
    }
}
template <class Wide> inline uint64_t sv_clog2_wide(const Wide& x) {
    for (size_t i = sizeof(x.w) / sizeof(x.w[0]); i-- > 0;)
        if (x.w[i]) return 64ULL * i + static_cast<uint64_t>(std::bit_width(x.w[i])) - (x.popcnt() == 1U ? 1ULL : 0ULL);
    return 0ULL;
}
// One disjoint, inclusive dist item, evaluated in the original field's
// numeric domain. Both signed and unsigned 32-bit endpoints fit in int64_t.
// Uniform draw over (z == x || z == y) for contiguous signed int
// domains. Disabled fields have already been intersected with live state.
// One rectangle per equality, with the diagonal owned only by the first.
// A branch bit and a rank avoid summing two counts as large as 2^64.
struct EqualRange { int64_t lo, hi; };
inline bool draw_equal_choice(std::mt19937_64& rng, EqualRange z, EqualRange x, EqualRange y,
                              int64_t& next_z, int64_t& next_x, int64_t& next_y) {
    const auto valid=[](EqualRange r) {
        return r.lo>=-2147483648LL && r.hi<=2147483647LL && r.lo<=r.hi;
    };
    if (!valid(z) || !valid(x) || !valid(y)) return false;
    const auto overlap=[&](EqualRange r) {
        return EqualRange{std::max(z.lo,r.lo),std::min(z.hi,r.hi)};
    };
    const auto a=overlap(x), b=overlap(y);
    if (a.lo>a.hi && b.lo>b.hi) return false;
    const auto width=[](EqualRange r){ return uint64_t(r.hi-r.lo+1); };
    // Inclusive last rank. Even two full-width factors fit without overflow.
    const auto last=[&](EqualRange common, EqualRange free) -> uint64_t {
        if (common.lo>common.hi) return 0;
        return (width(common)-1)*width(free)+(width(free)-1);
    };
    const auto left=last(a,y), right=last(b,x);
    std::uniform_int_distribution<uint64_t> rank(0,std::max(left,right));
    for (;;) {
        const bool second=(rng()&1)!=0;
        const auto shared=second ? b : a;
        const auto k=rank(rng);
        if (shared.lo>shared.hi || k>(second ? right : left)) continue;
        const auto other=second ? x : y;
        const int64_t v=shared.lo+int64_t(k/width(other));
        const int64_t w=other.lo+int64_t(k%width(other));
        if (second && v==w) continue;
        next_z=v;
        next_x=second ? w : v;
        next_y=second ? v : w;
        return true;
    }
}

struct DistItem {
    int64_t lo, hi, weight;
    bool per_range; // :/ shares the weight across the range, := repeats it per value.
};

enum class DistStatus { selected, no_mass, invalid, overlap, overflow };

// Choose a weighted item and then a uniform integer within it. Integer mass
// avoids rounding small weights to zero. Leave output and stream intact on
// rejection. The caller decides how its mode handles an all-zero list.
inline DistStatus draw_dist(std::mt19937_64& rng, std::initializer_list<DistItem> items,
                            int64_t& output) {
    if (!items.size()) return DistStatus::invalid;
    auto mass = [](const DistItem& item) {
        const auto span = static_cast<uint64_t>(item.hi - item.lo + 1);
        return static_cast<uint64_t>(item.weight) * (item.per_range ? 1 : span);
    };
    uint64_t total = 0;
    for (auto it = items.begin(); it != items.end(); ++it) {
        if (it->lo < INT32_MIN || it->hi > UINT32_MAX || it->hi < it->lo ||
            it->weight < 0 || it->weight > UINT32_MAX) return DistStatus::invalid;
        for (auto prev = items.begin(); prev != it; ++prev)
            if (prev->lo <= it->hi && it->lo <= prev->hi) return DistStatus::overlap;
        const auto span = static_cast<uint64_t>(it->hi - it->lo + 1);
        if (!it->per_range && span > (uint64_t{1} << 32)) return DistStatus::invalid;
        const auto add = mass(*it);
        if (add > UINT64_MAX - total) return DistStatus::overflow;
        total += add;
    }
    if (!total) return DistStatus::no_mass;
    auto rank = std::uniform_int_distribution<uint64_t>(0, total - 1)(rng);
    // Each subtraction maintains rank < the mass of the remaining suffix.
    auto it = items.begin();
    while (rank >= mass(*it)) {
        rank -= mass(*it);
        ++it;
    }
    output = std::uniform_int_distribution<int64_t>(it->lo, it->hi)(rng);
    return DistStatus::selected;
}

// Immediate SV initial blocks bind a process engine for the duration of
// the call tree. Restore the previous model on exceptions and nested eval.
inline thread_local std::mt19937_64* active_process_rng = nullptr;
class ProcessRngScope {
    std::mt19937_64* previous_;
public:
    explicit ProcessRngScope(std::mt19937_64& engine) noexcept
        : previous_(active_process_rng) { active_process_rng = &engine; }
    ProcessRngScope(const ProcessRngScope&) = delete;
    ProcessRngScope& operator=(const ProcessRngScope&) = delete;
    ~ProcessRngScope() { active_process_rng = previous_; }
};
// The elements of an array from the last one to the first.
template <class C> struct Reversed {
    C& of;
    auto begin() const { return of.rbegin(); }
    auto end() const { return of.rend(); }
};
template <class C> Reversed<C> reversed(C& of) { return {of}; }

inline std::mt19937_64& sv_rng() {
    return active_process_rng ? *active_process_rng : shared_rng();
}
inline void sv_srandom(uint64_t seed) { sv_rng().seed(seed); }
// Legacy MT19937 uses the original 69069 initialization. The last word
// stores the next index plus one, so a zeroed model has no initialized stream.
using MtiStream = std::array<uint32_t, 625>;
inline uint32_t sv_mti_random(MtiStream& state, uint32_t seed = 0x1ca1ca1cu) {
    auto& cursor = state[624];
    if (!cursor || seed != 0x1ca1ca1cu) {
        state[0] = seed == 0x1ca1ca1cu ? 4357u : seed;
        for (unsigned i = 1; i < 624; ++i) state[i] = state[i-1] * 69069u;
        cursor = 625;
    }
    if (cursor == 625) {
        for (unsigned i = 0; i < 624; ++i) {
            const uint32_t pair = (state[i] & 0x80000000u) | (state[(i+1)%624] & 0x7fffffffu);
            state[i] = state[(i+397)%624] ^ (pair >> 1) ^ ((pair & 1) ? 0x9908b0dfu : 0u);
        }
        cursor = 1;
    }
    uint32_t value = state[cursor++ - 1];
    value ^= value >> 11;
    value ^= (value << 7) & 0x9d2c5680u;
    value ^= (value << 15) & 0xefc60000u;
    return value ^ (value >> 18);
}
// Unlike $dist_uniform, the legacy function ignores its seed and excludes high.
inline uint32_t sv_mti_uniform(MtiStream& state, int32_t low, int32_t high) {
    if (high <= low) return static_cast<uint32_t>(low);
    return static_cast<uint32_t>(low) + sv_mti_random(state) % (static_cast<uint32_t>(high) - static_cast<uint32_t>(low));
}
inline uint64_t sv_rand() { return sv_rng()(); }
inline uint64_t sv_urandom_range(uint64_t hi, uint64_t lo) {
    if (lo > hi) std::swap(lo, hi);
    return std::uniform_int_distribution<uint64_t>(lo, hi)(sv_rng());
}
// IEEE 1364 rtl_dist_* algorithms (seed-exact, matches Verilator's verilated_probdist.cpp). Seed is in/out.
inline double dbase_uniform(uint32_t& seed, int32_t start, int32_t end) {
    const double d = 0.00000011920928955078125;
    if (seed == 0) seed = 259341593u;
    double a, b;
    if (start >= end) { a = 0.0; b = 2147483647.0; } else { a = static_cast<double>(start); b = static_cast<double>(end); }
    seed = 69069u * seed + 1u;
    uint32_t st = (seed >> 9) | 0x3f800000u;
    float fl; std::memcpy(&fl, &st, sizeof fl);
    double c = static_cast<double>(fl);
    c = c + (c * d);
    return ((b - a) * (c - 1.0)) + a;
}
inline double dbase_normal(uint32_t& seed, int32_t mean, int32_t dev) {
    double v1 = 0.0, v2 = 0.0, s = 1.0;
    while (s >= 1.0 || s == 0.0) { v1 = dbase_uniform(seed, -1, 1); v2 = dbase_uniform(seed, -1, 1); s = v1 * v1 + v2 * v2; }
    s = v1 * std::sqrt(-2.0 * std::log(s) / s);
    return s * static_cast<double>(dev) + static_cast<double>(mean);
}
inline double dbase_exponential(uint32_t& seed, int32_t mean) {
    double n = dbase_uniform(seed, 0, 1);
    if (n != 0) n = -std::log(n) * mean;
    return n;
}
inline double dbase_chi_square(uint32_t& seed, int32_t df) {
    double x = 0.0;
    if (df % 2) { x = dbase_normal(seed, 0, 1); x = x * x; }
    for (int32_t k = 2; k <= df; k += 2) x = x + 2 * dbase_exponential(seed, 1);
    return x;
}
inline int32_t dist_round(double r) { if (r >= 0) return static_cast<int32_t>(r + 0.5); r = -r; return -static_cast<int32_t>(r + 0.5); }
inline int32_t dist_chi_square(uint32_t& s, int32_t df) { return df <= 0 ? 0 : dist_round(dbase_chi_square(s, df)); }
inline int32_t dist_erlang(uint32_t& s, int32_t k, int32_t mean) {
    if (k <= 0) return 0;
    double x = 1.0;
    for (int32_t i = 1; i <= k; ++i) x = x * dbase_uniform(s, 0, 1);
    return dist_round(-static_cast<double>(mean) * std::log(x) / static_cast<double>(k));
}
inline int32_t dist_exponential(uint32_t& s, int32_t mean) { return mean <= 0 ? 0 : dist_round(dbase_exponential(s, mean)); }
inline int32_t dist_normal(uint32_t& s, int32_t mean, int32_t sd) { return dist_round(dbase_normal(s, mean, sd)); }
inline int32_t dist_poisson(uint32_t& s, int32_t mean) {
    if (mean <= 0) return 0;
    int32_t i = 0;
    const double p = std::exp(-static_cast<double>(mean));
    double q = dbase_uniform(s, 0, 1);
    while (p < q) { ++i; q = dbase_uniform(s, 0, 1) * q; }
    return i;
}
inline int32_t dist_t(uint32_t& s, int32_t df) {
    if (df <= 0) return 0;
    const double chi2 = dbase_chi_square(s, df);
    const double root = std::sqrt(chi2 / static_cast<double>(df));
    return dist_round(dbase_normal(s, 0, 1) / root);
}
inline int32_t dist_uniform(uint32_t& s, int32_t start, int32_t end) {
    if (start >= end) return start;
    int32_t i;
    if (end != std::numeric_limits<int32_t>::max()) {
        ++end;
        const double r = dbase_uniform(s, start, end);
        i = r >= 0 ? static_cast<int32_t>(r) : static_cast<int32_t>(r - 1);
        if (i < start) i = start;
        if (i >= end) i = end - 1;
    } else if (start != std::numeric_limits<int32_t>::min()) {
        --start;
        const double r = dbase_uniform(s, start, end) + 1.0;
        i = r >= 0 ? static_cast<int32_t>(r) : static_cast<int32_t>(r - 1);
        if (i <= start) i = start + 1;
        if (i > end) i = end;
    } else {
        double r = (dbase_uniform(s, start, end) + 2147483648.0) / 4294967295.0;
        r = r * 4294967296.0 - 2147483648.0;
        i = r >= 0 ? static_cast<int32_t>(r) : static_cast<int32_t>(r - 1);
    }
    return i;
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
// real -> integral by value, rounding half away from zero; the low 64 bits of the two's-complement result even when
// the value is outside int64 (IEEE 1800 6.12.2: the vector receives the integer, truncated to its width).
inline uint64_t sv_real_to_u64(double d) {
    if (std::isnan(d) || std::isinf(d)) return 0;
    double a = std::round(std::fabs(d));
    uint64_t m;
    if (a < 9223372036854775808.0) m = static_cast<uint64_t>(a);
    else m = static_cast<uint64_t>(std::fmod(a, 18446744073709551616.0));
    return d < 0 ? (0ULL - m) : m;
}
// $rtoi drops the fraction. A number that doesn't fit an integer keeps its low 32 bits, as other conversions do.
inline uint64_t sv_rtoi(uint64_t bits) { return sv_real_to_u64(std::trunc(std::bit_cast<double>(bits))) & 0xffffffffULL; }
inline uint64_t sv_itor(int64_t v) { return std::bit_cast<uint64_t>(static_cast<double>(v)); }
inline uint32_t sv_shortreal_to_bits(double d) { return std::bit_cast<uint32_t>(static_cast<float>(d)); }
inline double sv_bits_to_shortreal(uint32_t b) { return static_cast<double>(std::bit_cast<float>(b)); }

struct VBitStream {
    std::vector<uint8_t> bits;
    size_t size() const { return bits.size(); }
    void push_u64(uint64_t v, uint32_t w) {
        for (uint32_t i = w; i-- > 0;)
            bits.push_back(i < 64u ? static_cast<uint8_t>((v >> i) & 1ULL) : 0u);
    }
    void push_words(const uint64_t* words, uint32_t w) {
        if (!words) {
            for (uint32_t i = 0; i < w; ++i) bits.push_back(0u);
            return;
        }
        for (uint32_t i = w; i-- > 0;)
            bits.push_back(static_cast<uint8_t>((words[i >> 6] >> (i & 63u)) & 1ULL));
    }
    void push_str(std::string_view s) {
        for (unsigned char ch : s) push_u64(ch, 8u);
    }
    void reverse_slices(uint32_t slice_w) {
        const size_t n = bits.size();
        if (slice_w == 0u || slice_w >= n) return;
        std::vector<uint8_t> out;
        out.reserve(n);
        size_t rem = n;
        while (rem > 0) {
            const size_t chunk = std::min<size_t>(slice_w, rem);
            const size_t lo = rem - chunk;
            out.insert(out.end(), bits.begin() + static_cast<std::ptrdiff_t>(lo),
                       bits.begin() + static_cast<std::ptrdiff_t>(rem));
            rem = lo;
        }
        bits = std::move(out);
    }
    uint64_t pop_u64(uint32_t w, size_t& pos) const {
        uint64_t v = 0;
        const uint32_t take = std::min<uint32_t>(w, 64u);
        for (uint32_t k = 0; k < w; ++k) {
            const uint64_t b = (pos < bits.size()) ? static_cast<uint64_t>(bits[pos] & 1u) : 0ULL;
            ++pos;
            if (w - 1u - k < take) v = (v << 1) | b;
        }
        return v;
    }
    // The whole stream as one unsigned number.
    FmtArg number() const {
        std::vector<uint64_t> words(std::max<size_t>((bits.size() + 63) / 64, 1));
        size_t pos = 0;
        const auto w = static_cast<uint32_t>(bits.size());
        pop_words(words.data(), w, pos);
        return w <= 64 ? FmtArg::u64(words[0], std::max(w, 1u), false) : FmtArg::wide_own(words.data(), w, false);
    }
    // The shorter stream is extended with zeros on the left, like any unsigned operand.
    bool same_number(const VBitStream& other) const {
        const auto& longer = bits.size() >= other.bits.size() ? bits : other.bits;
        const auto& shorter = bits.size() >= other.bits.size() ? other.bits : bits;
        const auto split = longer.end() - static_cast<std::ptrdiff_t>(shorter.size());
        return std::none_of(longer.begin(), split, [](uint8_t b) { return b != 0; }) && std::equal(shorter.begin(), shorter.end(), split);
    }
    void pop_words(uint64_t* words, uint32_t w, size_t& pos) const {
        const uint32_t nw = (w + 63u) >> 6;
        std::fill_n(words, nw, 0ULL);
        for (uint32_t k = 0; k < w; ++k) {
            const uint64_t b = (pos < bits.size()) ? static_cast<uint64_t>(bits[pos] & 1u) : 0ULL;
            ++pos;
            if (b) {
                const uint32_t bit = w - 1u - k;
                words[bit >> 6] |= (1ULL << (bit & 63u));
            }
        }
    }
};

struct VAnyVal {
    std::variant<std::monostate, uint64_t, std::string, std::shared_ptr<void>, double> v;
    VAnyVal() = default;
    VAnyVal(uint64_t x) : v(x) {}
    VAnyVal(int64_t x) : v(static_cast<uint64_t>(x)) {}
    VAnyVal(uint32_t x) : v(static_cast<uint64_t>(x)) {}
    VAnyVal(int32_t x) : v(static_cast<uint64_t>(static_cast<uint32_t>(x))) {}
    VAnyVal(double d) : v(d) {}
    VAnyVal(std::string s) : v(std::move(s)) {}
    template <typename T> VAnyVal(std::shared_ptr<T> p) : v(std::static_pointer_cast<void>(std::move(p))) {}
    VAnyVal(std::nullptr_t) : v(std::shared_ptr<void>{}) {}
    uint64_t as_u64() const {
        if (auto* p = std::get_if<uint64_t>(&v)) return *p;
        if (auto* d = std::get_if<double>(&v)) return std::bit_cast<uint64_t>(*d);
        return 0ULL;
    }
    double as_double() const {
        if (auto* d = std::get_if<double>(&v)) return *d;
        if (auto* p = std::get_if<uint64_t>(&v)) return static_cast<double>(*p);
        return 0.0;
    }
    std::string as_str() const {
        if (auto* s = std::get_if<std::string>(&v)) return *s;
        return {};
    }
    template <typename T> std::shared_ptr<T> as_ptr() const {
        if (auto* sp = std::get_if<std::shared_ptr<void>>(&v)) return std::static_pointer_cast<T>(*sp);
        return {};
    }
};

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
// The number at the start of a text, or 0.
inline double sv_parse_real(const std::string& text) {
    double val = 0.0;
#if defined(__cpp_lib_to_chars)
    // Microsoft's library sets infinity when the number is too large, others leave the value alone.
    if (std::from_chars(text.data(), text.data() + text.size(), val).ec != std::errc{}) val = 0.0;
#else
    // Older versions of libc++, the library of macOS, have std::from_chars for integers only.
    size_t at = 0;
    const auto digits = [&] {
        const size_t start = at;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9') ++at;
        return at - start;
    };
    if (at < text.size() && text[at] == '-') ++at;
    size_t found = digits();
    if (at < text.size() && text[at] == '.') ++at, found += digits();
    if (!found) return 0.0;
    size_t end = at;
    if (at < text.size() && (text[at] == 'e' || text[at] == 'E')) {
        ++at;
        if (at < text.size() && (text[at] == '+' || text[at] == '-')) ++at;
        if (digits()) end = at;
    }
    // A stream and not strtod, which depends on the locale that the program has set.
    std::istringstream in(text.substr(0, end));
    in.imbue(std::locale::classic());
    if (!(in >> val)) val = 0.0;
#endif
    return val;
}
inline uint64_t sv_str_atoreal(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    std::string clean;
    for (char c : s) if (c != '_') clean.push_back(c);
    return std::bit_cast<uint64_t>(sv_parse_real(clean));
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
inline std::string sv_format_str(std::initializer_list<FmtArg> list, [[maybe_unused]] uint64_t now = 0, uint64_t scale = 0) {
    std::vector<FmtArg> args(list);
    std::string out;
    size_t i = 0;
    if (!args.empty() && (args[0].k == FmtArg::S || args[0].k == FmtArg::R)) {
        const std::string f = args[0].k == FmtArg::S ? std::string(args[0].s) : args[0].r;
        i = 1;
        for (size_t c = 0; c < f.size(); ++c) {
            if (f[c] != '%') { out += f[c]; continue; }
            if (c + 1 < f.size() && f[c + 1] == '%') { out += '%'; ++c; continue; }
            const bool left = c + 1 < f.size() && f[c + 1] == '-';
            if (left) ++c;
            bool zpad = false; int minw = -1;
            if (c + 1 < f.size() && f[c + 1] == '0') { zpad = true; ++c; minw = 0; }
            while (c + 1 < f.size() && std::isdigit(static_cast<unsigned char>(f[c + 1]))) {
                minw = sv_field_digit(std::max(minw, 0), f[++c]);
            }
            int prec = -1;
            if (c + 1 < f.size() && f[c + 1] == '.') { ++c; prec = 0; while (c + 1 < f.size() && std::isdigit(static_cast<unsigned char>(f[c + 1]))) prec = sv_field_digit(prec, f[++c]); }
            if (c + 1 >= f.size()) break;
            const char sp = static_cast<char>(std::tolower(static_cast<unsigned char>(f[++c])));
            if (sp == 'm') { if (args[0].scope) out += args[0].scope; else out += sv_modname(); continue; }
            if (sp == 'l' || sp == 'L') { if (args[0].lib_scope) out += args[0].lib_scope; else out += "work." + sv_modname().substr(sv_modname().find('.') + 1); continue; }
            if (i >= args.size()) continue;
            if (args[i].two_state && !shows_unknown(sp)) args[i] = args[i].known();
            const FmtArg& a = args[i++];
            check_logic_spec(a, sp);
            if (a.enum_name && (sp == 's' || sp == 'p')) {
                out += enum_text(a, sp, minw, left, zpad);
                continue;
            }
            if (sp == 't') {
                if (a.k == FmtArg::LogicBits) {
                    out += fmt_unknown_digits(a, 'd', zpad && minw == 0, minw > 0 ? minw : zpad || left ? 0 : 20, left);
                    continue;
                }
                if (a.k == FmtArg::S || a.k == FmtArg::R) {
                    vsim_log::message(vsim_log::Level::error, "VSIM_UNSUPPORTED string formatting %t requires an integral value\n");
                    std::exit(1);
                }
                // The argument is in time units of the scope, and %t shows it in those of $timeformat, at first the smallest precision (20.4.3).
                uint64_t unit = scale ? scale : 1;
                if (!scale) for (int at = sv_design_time().prec; at < sv_design_time().unit; ++at) unit *= 10;
                if (minw > 0) zpad = false;  // A time is padded with blanks, also in %03t.
                const size_t start = out.size();
                const int field = zpad || left ? 0 : minw;
                if (a.real_value) out += fmt_real_time(std::bit_cast<double>(a.u), unit, zpad || left, field);
                else if (sv_timefmt().set) out += sv_fmt_time(a.low_word() * unit, field);
                else out += fmt_digits(FmtArg::u64(a.low_word() * unit, 64, false), 'd', zpad || left, std::max(field, 0));
                if (left) pad_time_right(out, start, zpad, minw);
                continue;
            }
            if (sp == 'p' && a.quote_pattern) { out += pattern_string(a.r); continue; }
            if (sp == 's') {
                append_string_field(out, a, zpad && minw == 0, minw, left);
            } else if (sp == 'c') {
                out += static_cast<char>(a.k == FmtArg::S ? a.s[0] : a.k == FmtArg::R ? (a.r.empty() ? '\0' : a.r[0]) : (a.low_word() & 0xffu));
            } else if (sp == 'p' || sp == 'd' || sp == 'u' || sp == 'z' || sp == 'h' || sp == 'x' || sp == 'b' || sp == 'o') {
                if (a.k == FmtArg::R && (sp == 'x' || sp == 'h' || sp == 'o' || sp == 'b')) {
                    // string argument in a numeric radix: the bytes as a packed value
                    const char* dg = "0123456789abcdef";
                    for (unsigned char ch : a.r) { if (sp == 'b') { for (int q = 7; q >= 0; --q) out += ((ch >> q) & 1) ? '1' : '0'; } else if (sp == 'o') { out += static_cast<char>('0' + ((ch >> 6) & 3)); out += static_cast<char>('0' + ((ch >> 3) & 7)); out += static_cast<char>('0' + (ch & 7)); } else { out += dg[ch >> 4]; out += dg[ch & 15]; } }
                }
                else if (a.k == FmtArg::R) out += a.r;
                else if (sp == 'u' || sp == 'z') fmt_append_uz(out, a, sp == 'z');
                else if (sp == 'p' && a.has_object_pattern()) out += a.r;
                else if (sp == 'p' && a.real_value) out += fmt_real(std::bit_cast<double>(a.u), 'g', 0, -1);
                else if (sp == 'p') out += zpad ? pattern_hex(a) : fmt_digits(a, 'd', true, 0);
                else append_number(out, a, sp == 'x' ? 'h' : sp, zpad, minw < 0 ? 0 : minw, left);
            } else if (sp == 'v') {
                append_strengths(out, a);
            } else if (sp == 'f' || sp == 'g' || sp == 'e') {
                out += fmt_real(fmt_real_operand(a), sp, minw, prec, left, zpad);
            } else {
                out += std::format("{}", a.u);
            }
        }
    }
    while (i < args.size()) {
        const FmtArg& a = args[i++];
        if (a.k == FmtArg::S) out += a.s;
        else if (a.k == FmtArg::R) out += a.r;
        else out += fmt_digits(a, 'd', false, 0);
    }
    return out;
}
inline uint64_t sv_sformatf_u64(std::initializer_list<FmtArg> list, uint64_t now = 0) {
    return sv_str_to_u64(sv_format_str(list, now));
}
inline uint64_t sv_tri_pull_u64(uint32_t width, bool pull_high) {
    const uint64_t mask = (width >= 64) ? ~0ULL : ((1ULL << width) - 1ULL);
    return pull_high ? mask : 0ULL;
}
inline uint64_t sv_tri_resolve_u64(uint32_t width, bool pull_high, std::initializer_list<std::pair<uint64_t, uint64_t>> drivers) {
    const uint64_t mask = (width >= 64) ? ~0ULL : ((1ULL << width) - 1ULL);
    uint64_t driven_mask = 0ULL, res = 0ULL;
    for (auto [val, en] : drivers) {
        driven_mask |= en;
        res |= (val & en);
    }
    const uint64_t pull = pull_high ? mask : 0ULL;
    return ((res & driven_mask) | (pull & ~driven_mask)) & mask;
}
struct StrengthDriver {
    uint64_t val = 0ULL;
    uint64_t valid_mask = 0ULL;
    uint8_t s0 = 0;
    uint8_t s1 = 0;
};
inline int sv_strength_rank(uint8_t vpi_s) noexcept {
    switch (vpi_s) {
        case 1: return 0;   // highz
        case 2: return 1;   // small
        case 4: return 2;   // medium
        case 8: return 3;   // weak
        case 16: return 4;  // large
        case 32: return 5;  // pull
        case 64: return 6;  // strong
        case 128: return 7; // supply
        default: return 6;  // unspecified defaults to strong
    }
}
inline uint64_t sv_strength_resolve_u64(std::initializer_list<StrengthDriver> drivers,
                                        uint32_t width, bool pull_high = false) {
    const uint64_t mask = (width >= 64) ? ~0ULL : ((1ULL << width) - 1ULL);
    uint64_t out = 0ULL;
    for (uint32_t k = 0; k < width && k < 64u; ++k) {
        const uint64_t bm = 1ULL << k;
        int best_r = -1;
        bool has0 = false, has1 = false;
        for (const auto& d : drivers) {
            if ((d.valid_mask & bm) == 0ULL) continue;
            const bool bit = (d.val & bm) != 0ULL;
            const int r = sv_strength_rank(bit ? d.s1 : d.s0);
            if (r == 0) continue; // highz does not drive
            if (r > best_r) {
                best_r = r;
                has0 = !bit;
                has1 = bit;
            } else if (r == best_r) {
                if (bit) has1 = true;
                else has0 = true;
            }
        }
        if (best_r < 0) {
            if (pull_high) out |= bm;
        } else if (has1) {
            out |= bm;
        }
        // Equal-strength 0/1 conflict matches sv_tri_resolve_u64 two-state OR resolution (Verilator V3Tristate).
    }
    return out & mask;
}
// SVA runtime: clocked sequence/property matcher (concurrent assertions). One Prop per assert/assume/cover property.
// ---------------------------------------------------------------------------------------------------------------
namespace sva {
// The code generator writes $ as this bound. Counters past the lower bound then stop, so
// a long wait never ends the attempt and equal waits share one thread.
inline constexpr int kUnbounded = 1 << 28;
struct Step { int dmin = 0, dmax = 0, leaf = 0, rmin = 1, rmax = 1; bool terminal = false; int rep_kind = 0; int match_fn = -1; };
struct Thread {
    uint16_t s = 0; int d = 0; int rep = 0; bool fresh = true; bool nonconsec = false; std::vector<uint64_t> locals;
    bool operator==(const Thread&) const = default;
};
struct Seq {
    std::vector<Step> steps;
    // A normal linear sequence starts at zero. Composed sequences may
    // have additional alternatives with their own terminal markers.
    std::vector<uint16_t> alternatives;
    void begin(std::vector<Thread>& threads, const std::vector<uint64_t>& init_l = {}) const {
        Thread t0; t0.locals = init_l; threads.push_back(std::move(t0));
        for (auto index : alternatives) {
            Thread ti; ti.s = index; ti.locals = init_l;
            threads.push_back(std::move(ti));
        }
    }
};
// One evaluation attempt whose antecedent may match more than once. Every match starts
// its own consequent, but the attempt has a single result (IEEE 1800 16.12.7).
struct Attempt {
    std::vector<Thread> ante;
    uint64_t count = 1;    // attempts in this same state
    uint64_t open = 0;     // consequents still being evaluated
    bool matched = false;
    bool decided = false;
};
struct Group {
    std::shared_ptr<Attempt> attempt;
    std::vector<Thread> th;
    std::vector<Thread> th2;
    bool m1 = false;
    bool m2 = false;
    std::vector<uint64_t> locals;
};
struct Abort {
    bool accept = false;
    bool sync = false;
    std::function<bool()> cond;
};
struct Prop {
    int kind = 0;  // 0 assert, 1 assume, 2 cover
    std::string name;
    std::vector<std::function<bool(const std::vector<uint64_t>&)>> leaf;
    std::vector<uint64_t> init_locals;
    std::vector<std::function<void(std::vector<uint64_t>&)>> match_fns;
    // Read by check_disable() and observe_disable(), never by tick().
    std::function<bool()> disable;
    std::function<bool()> accept_cond;
    std::function<bool()> reject_cond;
    std::vector<Abort> aborts;
    std::function<bool()> enabled;
    bool has_ante = false, nonoverlap = false, neg = false, followed_by = false, sync_abort = false;
    bool ante_isolate = false, has_and_rhs = false;
    bool every_match = false; // cover sequence: an attempt can match more than once
    Seq ante, cons, cons2;
    std::vector<Thread> ante_th;
    std::vector<std::shared_ptr<Attempt>> attempts;
    std::vector<Group> groups, pending;
    // Whether an implication without a match counts as a pass. That is set only for a property with a pass action,
    // which runs then too, unless $assertvacuousoff switched it off (IEEE 1800-2023 16.12.7, 20.11).
    bool counts_vacuous = false;
    bool waits = false; // In a Boolean |=> Boolean, the second one is due at the next tick.
    // In a property that the model checks in place: one bit for each attempt, and those past the start of ##[n:$].
    uint64_t open = 0, late = 0;
    uint64_t passes = 0, fails = 0;

    void kill() {
        waits = false;
        open = late = 0;
        ante_th.clear();
        attempts.clear();
        groups.clear();
        pending.clear();
    }

    // The number of attempts that have no result yet.
    uint64_t active() const {
        uint64_t n = waits + ante_th.size(); // One thread there is one attempt.
        for (const auto& a : attempts) if (!a->decided) n += a->count;
        for (const auto* list : {&groups, &pending})
            for (const auto& g : *list) n += !g.attempt;
        return n;
    }
    // Ends the attempts when the disable condition is true at a clock tick. This runs after the
    // updates of that step, or before the nonblocking ones with --early-disable-iff. It also
    // takes back the results that tick() has just counted.
    void check_disable(uint64_t passes_done, uint64_t fails_done) {
        if ((!active() && passes == passes_done && fails == fails_done) || !disable()) return;
        kill();
        passes = passes_done;
        fails = fails_done;
    }
    // A disable condition that is true only between two clock ticks also ends the attempts.
    void observe_disable() {
        if (active() && disable()) kill();
    }
    // Records the truth of the property for `count` attempts. Returns true on a failure.
    bool finish(bool holds, uint64_t count = 1) {
        (holds != neg ? passes : fails) += count;
        return holds == neg;
    }
    // The abort condition that is true at this tick decides the property, also one with `not` in it. The outer one wins.
    std::optional<bool> abort_result() const {
        for (const auto& ab : aborts) if (ab.cond && ab.cond()) return ab.accept;
        if (aborts.empty() && accept_cond && accept_cond()) return true;
        if (aborts.empty() && reject_cond && reject_cond()) return false;
        return std::nullopt;
    }
    // Records `count` attempts whose antecedent never matched. The implication holds, so `not` of it fails.
    bool finish_vacuous(uint64_t count) {
        if (!count) return false;
        const bool holds = abort_result().value_or(!neg);
        if (!holds) fails += count;
        else if (counts_vacuous) passes += count;
        return !holds;
    }
    // Records the result of one consequent.
    bool finish(const Group& g, bool holds) {
        if (!g.attempt) return finish(holds);
        Attempt& a = *g.attempt;
        --a.open;
        if (a.decided) return false;
        // An implication needs every consequent to hold, a followed-by needs one.
        const bool last = a.ante.empty() && !a.open;
        a.decided = holds == followed_by || last;
        return a.decided && finish(holds, a.count);
    }
    bool advance_attempts(bool start_new) {
        if (start_new) {
            auto a = std::make_shared<Attempt>();
            ante.begin(a->ante, init_locals);
            attempts.push_back(std::move(a));
        }
        bool failed = false;
        std::vector<std::shared_ptr<Attempt>> keep;
        for (auto& a : attempts) {
            if (a->decided) continue;
            if (!a->ante.empty()) {
                std::vector<std::vector<uint64_t>> locals;
                advance(ante, a->ante, &locals);
                for (const auto& l : locals) {
                    (nonoverlap ? pending : groups).push_back(fresh_group(l));
                    (nonoverlap ? pending : groups).back().attempt = a;
                    a->matched = true;
                    ++a->open;
                }
                if (a->ante.empty() && !a->open) {
                    failed |= followed_by || a->matched ? finish(!followed_by, a->count) : finish_vacuous(a->count);
                    continue;
                }
            }
            // Attempts that wait for the same thing share one entry.
            if (!a->open) {
                auto same = std::find_if(keep.begin(), keep.end(), [&](const auto& b) {
                    return !b->open && b->matched == a->matched && b->ante == a->ante; });
                if (same != keep.end()) { (*same)->count += a->count; continue; }
            }
            keep.push_back(std::move(a));
        }
        attempts.swap(keep);
        std::erase_if(attempts, [](const auto& a) { return a->decided; });
        return failed;
    }

    // Advances the threads of `q` by one clock tick; returns the number of sequence matches completed at this tick.
    int advance(const Seq& q, std::vector<Thread>& th, std::vector<std::vector<uint64_t>>* matched_locals = nullptr) {
        std::vector<Thread> out;
        std::vector<Thread> work = th;
        auto push_uniq = [](std::vector<Thread>& vec, const Thread& x) {
            for (const auto& y : vec)
                if (y == x) return;
            vec.push_back(x);
        };
        auto apply_match = [&](const Thread& src, int mfn) -> std::vector<uint64_t> {
            std::vector<uint64_t> ml = src.locals;
            if (mfn >= 0 && static_cast<size_t>(mfn) < match_fns.size() && match_fns[static_cast<size_t>(mfn)])
                match_fns[static_cast<size_t>(mfn)](ml);
            return ml;
        };
        int matches = 0;
        while (!work.empty()) {
            Thread t = std::move(work.back()); work.pop_back();
            const Step& st = q.steps[t.s];
            const bool is_last = st.terminal || static_cast<size_t>(t.s) + 1 == q.steps.size();
            if (st.rep_kind != 0) {
                if (!t.nonconsec) {
                    if (!t.fresh) ++t.d;
                    if (t.d > st.dmax) continue;
                    if (st.dmax >= kUnbounded && t.d > st.dmin) t.d = st.dmin;
                    const bool evalNow = t.d >= st.dmin;
                    t.fresh = false;
                    if (!evalNow) { push_uniq(out, t); continue; }
                    if (t.d < st.dmax) push_uniq(out, t);
                } else {
                    t.fresh = false;
                }
                const bool v = leaf[static_cast<size_t>(st.leaf)](t.locals);
                if (v) {
                    const int rep = st.rmax >= kUnbounded ? std::min(t.rep + 1, std::max(st.rmin, 1)) : t.rep + 1;
                    if (rep <= st.rmax) {
                        if (rep >= st.rmin) {
                            auto ml = apply_match(t, st.match_fn);
                            if (is_last) { ++matches; if (matched_locals) matched_locals->push_back(std::move(ml)); }
                            else {
                                Thread nt; nt.s = static_cast<uint16_t>(t.s + 1); nt.d = 0; nt.rep = 0; nt.locals = std::move(ml);
                                if (q.steps[nt.s].dmin == 0) { nt.fresh = true; work.push_back(std::move(nt)); }
                                else { nt.fresh = false; push_uniq(out, nt); }
                            }
                        }
                        if (rep < st.rmax || st.rep_kind == 2) {
                            Thread rt; rt.s = t.s; rt.d = 0; rt.rep = rep; rt.fresh = false; rt.nonconsec = true; rt.locals = t.locals;
                            push_uniq(out, rt);
                        }
                    }
                } else {
                    if (st.rep_kind == 2 && t.rep >= st.rmin) {
                        auto ml = apply_match(t, st.match_fn);
                        if (is_last) { ++matches; if (matched_locals) matched_locals->push_back(std::move(ml)); }
                        else {
                            Thread nt; nt.s = static_cast<uint16_t>(t.s + 1); nt.d = 0; nt.rep = 0; nt.locals = std::move(ml);
                            if (q.steps[nt.s].dmin == 0) { nt.fresh = true; work.push_back(std::move(nt)); }
                            else { nt.fresh = false; push_uniq(out, nt); }
                        }
                    }
                    if (t.rep < st.rmax || (st.rep_kind == 2 && t.rep <= st.rmax)) {
                        Thread rt; rt.s = t.s; rt.d = 0; rt.rep = t.rep; rt.fresh = false; rt.nonconsec = true; rt.locals = t.locals;
                        push_uniq(out, rt);
                    }
                }
                continue;
            }
            bool evalNow;
            if (t.rep > 0) evalNow = true;
            else {
                if (!t.fresh) ++t.d;
                if (t.d > st.dmax) continue;
                if (st.dmax >= kUnbounded && t.d > st.dmin) t.d = st.dmin;
                evalNow = t.d >= st.dmin;
            }
            t.fresh = false;
            if (!evalNow) { push_uniq(out, t); continue; }
            const bool v = leaf[static_cast<size_t>(st.leaf)](t.locals);
            // A match now does not consume later legal delay choices.
            if (t.rep == 0 && t.d < st.dmax) push_uniq(out, t);
            if (!v) continue;
            const int rep = st.rmax >= kUnbounded ? std::min(t.rep + 1, std::max(st.rmin, 1)) : t.rep + 1;
            if (rep >= st.rmin) {
                auto ml = apply_match(t, st.match_fn);
                if (is_last) { ++matches; if (matched_locals) matched_locals->push_back(std::move(ml)); }
                else {
                    Thread nt; nt.s = static_cast<uint16_t>(t.s + 1); nt.d = 0; nt.rep = 0; nt.locals = std::move(ml);
                    if (q.steps[nt.s].dmin == 0) { nt.fresh = true; work.push_back(std::move(nt)); }
                    else { nt.fresh = false; push_uniq(out, nt); }
                }
            }
            if (rep < st.rmax) { Thread rt = t; rt.rep = rep; rt.d = 0; push_uniq(out, rt); }
        }
        th.swap(out);
        return matches;
    }
    Group fresh_group(const std::vector<uint64_t>& lvars) const {
        Group g;
        g.locals = lvars;
        cons.begin(g.th, lvars);
        if (has_and_rhs) cons2.begin(g.th2, lvars);
        return g;
    }
    // As tick(), but the user's action for a pass or a failure may be switched off.
    bool tick(bool pass_action, bool fail_action, bool vacuous_action) {
        const uint64_t p = passes, f = fails;
        const bool counts = std::exchange(counts_vacuous, counts_vacuous && vacuous_action);
        const bool failed = tick();
        counts_vacuous = counts;
        if (!pass_action) passes = p;
        if (!fail_action) fails = f;
        return failed && fail_action;
    }
    // Whether the sequence is one Boolean, checked at the tick where the sequence begins.
    static bool boolean(const Seq& q) {
        if (q.steps.size() != 1 || !q.alternatives.empty()) return false;
        const Step& s = q.steps[0];
        return !s.dmin && !s.dmax && s.rmin == 1 && s.rmax == 1 && !s.rep_kind && s.match_fn < 0;
    }
    // Ends the `n_act` open attempts if an abort condition is true at this tick.
    bool aborted(uint64_t n_act, bool& failed) {
        const auto holds = abort_result();
        if (!holds) return false;
        (*holds ? passes : fails) += n_act;
        failed |= !*holds;
        kill();
        return true;
    }
    // For properties that the model checks in place.
    template<class Disable> void check_disable(uint64_t passes_done, uint64_t fails_done, Disable&& disabled) {
        if ((!open && !late && passes == passes_done && fails == fails_done) || !disabled()) return;
        open = late = 0;
        passes = passes_done;
        fails = fails_done;
    }
    template<class Disable> void observe_disable(Disable&& disabled) {
        if ((open || late) && disabled()) open = late = 0;
    }
    // tick() for a property that is a Boolean, or one Boolean that implies another. It needs no threads.
    bool tick_boolean() {
        bool due = std::exchange(waits, false), failed = false;
        if (!enabled || enabled()) {
            if (!has_ante) due = true;
            else if (leaf[static_cast<size_t>(ante.steps[0].leaf)](init_locals)) (nonoverlap ? waits : due) = true;
            else failed = finish_vacuous(1);
        }
        const uint64_t n_act = uint64_t{due} + waits;
        if (!n_act || aborted(n_act, failed)) return failed;
        if (due) failed |= finish(leaf[static_cast<size_t>(cons.steps[0].leaf)](init_locals));
        return failed;
    }
    // One clock tick on sampled values. Returns true if the property failed at this tick.
    bool tick() {
        if (!followed_by && !ante_isolate && !has_and_rhs && !every_match && boolean(cons) && (!has_ante || boolean(ante)))
            return tick_boolean();
        for (auto& g : pending) groups.push_back(std::move(g));
        pending.clear();
        const bool start_new = !enabled || enabled();
        bool failed = false;
        if (has_ante) {
            if (followed_by || ante_isolate) {
                failed = advance_attempts(start_new);
            } else {
                if (start_new) ante.begin(ante_th, init_locals);
                if (!ante_th.empty()) {
                    std::vector<std::vector<uint64_t>> mlocs;
                    // Every step has a fixed length here, so an attempt is one thread that matches, goes on or ends.
                    const size_t open_before = ante_th.size();
                    advance(ante, ante_th, &mlocs);
                    failed = finish_vacuous(open_before - ante_th.size() - mlocs.size());
                    for (auto& ml : mlocs) (nonoverlap ? pending : groups).push_back(fresh_group(ml));
                }
            }
        } else if (start_new) {
            groups.push_back(fresh_group(init_locals));
        }
        const uint64_t n_act = active();
        if (n_act > 0 && aborted(n_act, failed)) return failed;
        std::vector<Group> keep;
        for (auto& g : groups) {
            if (g.attempt && g.attempt->decided) continue;
            bool holds, over;
            if (has_and_rhs) {
                if (!g.m1 && !g.th.empty()) g.m1 = advance(cons, g.th) > 0;
                if (!g.m2 && !g.th2.empty()) g.m2 = advance(cons2, g.th2) > 0;
                holds = g.m1 && g.m2;
                over = (!g.m1 && g.th.empty()) || (!g.m2 && g.th2.empty());
            } else {
                const int matches = advance(cons, g.th);
                if (every_match) {
                    passes += static_cast<uint64_t>(matches);
                    if (!g.th.empty()) keep.push_back(std::move(g));
                    continue;
                }
                holds = matches > 0;
                over = g.th.empty();
            }
            if (holds || over) failed |= finish(g, holds);
            else keep.push_back(std::move(g));
        }
        groups.swap(keep);
        return failed;
    }
};
// A property with property operators inside other ones (IEEE 1800-2023 16.12). Every clock
// tick starts an attempt. The part of the property that is still open after a tick is a
// property itself, so an attempt is the number of that rest and equal rests share a counter.
class Formula {
public:
    enum Op : uint8_t { False, True, Vacuous, Leaf, Not, And, Or, Iff, Implies, Next, Always, Eventually, Until };
    static constexpr int kFalse = 0, kTrue = 1, kVacuous = 2;

    uint64_t passes = 0, fails = 0;
    bool counts_vacuous = false; // As in Prop
    int root = kTrue;

    Formula() { for (Op op : {False, True, Vacuous}) make({op, {}, 0, 0, false, false}); }

    int leaf(int index) { return make({Leaf, {}, index, 0, false, false}); }
    int negate(int a) {
        if (a <= kVacuous) return a == kFalse ? kTrue : kFalse;
        return nodes_[a].op == Not ? nodes_[a].kids[0] : make({Not, {a}, 0, 0, false, false});
    }
    int both(int a, int b) { return combine(And, a, b); }
    int either(int a, int b) { return combine(Or, a, b); }
    int same(int a, int b) {
        if (a == b) return kTrue;
        if (a > b) std::swap(a, b);
        if (a <= kVacuous) return a == kFalse ? negate(b) : b <= kVacuous ? (b == kFalse ? kFalse : kTrue) : b;
        return make({Iff, {a, b}, 0, 0, false, false});
    }
    // A match of the antecedent of |-> or |=>. Without any match the result is vacuous.
    int when(int a, int b) {
        if (a <= kVacuous) return a == kFalse ? kVacuous : b;
        return b == kTrue ? kTrue : make({Implies, {a, b}, 0, 0, false, false});
    }
    int next(int ticks, int a, bool strong) { return make({Next, {a}, ticks, 0, strong, false}); }
    int always(int lo, int hi, int a, bool strong) { return make({Always, {a}, lo, hi, strong, false}); }
    int eventually(int lo, int hi, int a, bool strong) { return make({Eventually, {a}, lo, hi, strong, false}); }
    int until(int a, int b, bool strong, bool with) { return make({Until, {a, b}, 0, 0, strong, with}); }

    // `value` holds the sampled leaves of this tick. Returns whether an attempt has ended.
    bool tick(const bool* value) {
        done_.assign(nodes_.size(), -1);
        const uint64_t before = passes + fails;
        if (open_.empty()) {
            // Most attempts end in the tick that starts them.
            const int left = step(root, value);
            if (left <= kVacuous) {
                fails += left == kFalse;
                passes += left == kTrue || (left == kVacuous && counts_vacuous);
                return passes + fails != before;
            }
            open_[left] = 1;
            if (nodes_.size() > 65536) collect();
            return false;
        }
        std::map<int, uint64_t> open;
        ++open_[root];
        for (const auto& [rest, count] : open_) {
            const int left = step(rest, value);
            if (left == kFalse) fails += count;
            else if (left > kVacuous) open[left] += count;
            else if (left == kTrue || counts_vacuous) passes += count;
        }
        open_ = std::move(open);
        if (nodes_.size() > 65536) collect();
        return passes + fails != before;
    }
    void clear() { open_.clear(); }
    // The clock never ticks again. A strong operator that still waits fails (16.12.2).
    uint64_t finish() {
        uint64_t failed = 0;
        for (const auto& [rest, count] : open_) if (!holds_at_end(rest)) failed += count;
        open_.clear();
        fails += failed;
        return failed;
    }

private:
    struct Node {
        Op op; std::vector<int> kids; int lo, hi; bool strong, with;
        auto operator<=>(const Node&) const = default;
    };
    std::vector<Node> nodes_;
    std::map<Node, int> index_;
    std::map<int, uint64_t> open_;
    std::vector<int> done_; // What step() gave for each node in this tick.

    int make(Node node) {
        const auto [at, added] = index_.try_emplace(std::move(node), static_cast<int>(nodes_.size()));
        if (added) nodes_.push_back(at->first);
        return at->second;
    }
    int combine(Op op, int a, int b) {
        const bool conjunction = op == And;
        std::vector<int> kids;
        bool vacuous = false, holds = false;
        for (int part : {a, b}) {
            if (part == kFalse) { if (conjunction) return kFalse; continue; }
            if (part <= kVacuous) {
                if (!conjunction && part == kTrue) return kTrue;
                (part == kTrue ? holds : vacuous) = true;
                continue;
            }
            if (nodes_[part].op == op) kids.insert(kids.end(), nodes_[part].kids.begin(), nodes_[part].kids.end());
            else kids.push_back(part);
        }
        if (!conjunction && vacuous) return kVacuous;
        std::ranges::sort(kids);
        kids.erase(std::ranges::unique(kids).begin(), kids.end());
        if (kids.empty()) return !conjunction ? kFalse : holds || !vacuous ? kTrue : kVacuous;
        return kids.size() == 1 ? kids[0] : make({op, std::move(kids), 0, 0, false, false});
    }
    static int later(int bound) { return bound == kUnbounded ? bound : bound - 1; }
    int step(int id, const bool* value) {
        if (id <= kVacuous) return id;
        if (id < static_cast<int>(done_.size()) && done_[id] >= 0) return done_[id];
        if (nodes_[id].op == Leaf) return value[nodes_[id].lo] ? kTrue : kFalse;
        if (nodes_[id].op == Implies) {
            const int then = nodes_[id].kids[1], a = step(nodes_[id].kids[0], value);
            const int result = a == kFalse ? kVacuous : when(a, step(then, value));
            if (id < static_cast<int>(done_.size())) done_[id] = result;
            return result;
        }
        const Node n = nodes_[id]; // A copy, because step() can add nodes.
        int result = kFalse;
        switch (n.op) {
            case Not: result = negate(step(n.kids[0], value)); break;
            case And:
            case Or:
                result = step(n.kids[0], value);
                for (size_t i = 1; i < n.kids.size(); ++i) result = combine(n.op, result, step(n.kids[i], value));
                break;
            case Iff: { const int a = step(n.kids[0], value); result = same(a, step(n.kids[1], value)); break; }
            case Next: result = n.lo ? next(n.lo - 1, n.kids[0], n.strong) : step(n.kids[0], value); break;
            case Always:
                if (n.lo) { result = always(n.lo - 1, later(n.hi), n.kids[0], n.strong); break; }
                result = step(n.kids[0], value);
                if (n.hi) result = both(result, always(0, later(n.hi), n.kids[0], n.strong));
                break;
            case Eventually:
                if (n.lo) { result = eventually(n.lo - 1, later(n.hi), n.kids[0], n.strong); break; }
                result = step(n.kids[0], value);
                if (n.hi) result = either(result, eventually(0, later(n.hi), n.kids[0], n.strong));
                break;
            case Until: {
                const int a = step(n.kids[0], value), b = step(n.kids[1], value);
                result = n.with ? both(a, either(b, id)) : either(b, both(a, id));
                break;
            }
            default: break;
        }
        if (id < static_cast<int>(done_.size())) done_[id] = result;
        return result;
    }
    bool holds_at_end(int id) const {
        const Node& n = nodes_[id];
        const auto kid = [&](int i) { return holds_at_end(n.kids[i]); };
        switch (n.op) {
            case False: return false;
            case Not: return !kid(0);
            case And: return std::ranges::all_of(n.kids, [&](int k) { return holds_at_end(k); });
            case Or: return std::ranges::any_of(n.kids, [&](int k) { return holds_at_end(k); });
            case Iff: return kid(0) == kid(1);
            case Implies: return !kid(0) || kid(1);
            case Next: case Always: case Eventually: case Until: return !n.strong;
            default: return true;
        }
    }
    // Keeps only the rests that some attempt still has.
    void collect() {
        Formula kept;
        std::vector<int> moved(nodes_.size(), -1);
        const auto move = [&](const auto& self, int id) -> int {
            if (moved[id] < 0) {
                Node n = nodes_[id];
                for (int& kid : n.kids) kid = self(self, kid);
                if (n.op == And || n.op == Or || n.op == Iff) std::ranges::sort(n.kids);
                moved[id] = kept.make(std::move(n));
            }
            return moved[id];
        };
        kept.root = move(move, root);
        for (const auto& [rest, count] : open_) kept.open_[move(move, rest)] += count;
        root = kept.root;
        nodes_ = std::move(kept.nodes_);
        index_ = std::move(kept.index_);
        open_ = std::move(kept.open_);
    }
};
}  // namespace sva

enum HK { HK_SCOPE, HK_SIG, HK_ARR, HK_WORD, HK_NET_BIT, HK_ROW, HK_RANGE, HK_DIM, HK_ITER, HK_CB };

struct H {
    using TimerHeap = heapforge::static_indexed_heap<H*, uint64_t, 4096, 4, true>;
    int kind = HK_SIG;
    int32_t a = 0;      // scope / sig / arr index
    int64_t b = 0;      // word element index or range value
    // A packed selection retains the declared path and a storage interval.
    H* parent = nullptr;
    uint32_t depth = 0, width = 1;
    int32_t index = 0;
    bool dyn = false;   // user-owned (must be freed)
    // iterator
    std::vector<H*> items; size_t cursor = 0;
    // callback
    s_cb_data cb{}; s_vpi_time cbt{}; s_vpi_value cbv{}; bool active = true;
    uint8_t snap_bit = 0; // Selected bit in A/B encoding, independent of the parent width.
    uint64_t fire = 0;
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
    std::set<int32_t> dump_roots; // Scopes named by $dumpvars. Empty means the whole design.
    std::string model_name; // Host-chosen name of the C++ model, or empty.
    std::vector<SigDesc> sigs;
    // Only numeric variable forces have saved planes to replay. IDs survive
    // sigs growth. Keep registration order for aliases sharing storage.
    std::vector<int32_t> forced_vars;
    void force_variable(int32_t id, const uint64_t* a, const uint64_t* b) {
        auto& sd = sigs[static_cast<size_t>(id)];
        const auto n = nwords(sd.width);
        sd.force_a.assign(a, a + n);
        sd.force_b.assign(b, b + n);
        if (!sd.forced) {
            forced_vars.insert(std::lower_bound(forced_vars.begin(), forced_vars.end(), id), id);
            sd.forced = true;
        }
        v_write_ab(view_of(sd), sd.force_a.data(), sd.force_b.data());
    }
    void release_variable(int32_t id) {
        auto& sd = sigs[static_cast<size_t>(id)];
        if (!sd.forced) return;
        const auto it = std::lower_bound(forced_vars.begin(), forced_vars.end(), id);
        if (it != forced_vars.end() && *it == id) forced_vars.erase(it);
        sd.forced = false;
    }

    // The model mask owns both SV and VPI forces on tracked nets. Never
    // replay a second host snapshot over a later SV replacement or release.
    // A negative offset denotes the whole net. Key by storage for aliases.
    struct NetForce {
        std::function<void(int, int64_t, uint32_t)> apply;
        // The unmasked four-state path writes directly to the visible net.
        // Save its last driven value before the first host force replaces it.
        std::function<void()> capture;
    };
    std::unordered_map<void*, NetForce> net_forces;
    std::map<std::tuple<int32_t, uint32_t, uint32_t>, std::unique_ptr<H>> selections;
    static size_t rank(const SigDesc& s) { return s.packed_ranges.empty() ? 1 : s.packed_ranges.size(); }
    static std::pair<int32_t, int32_t> axis(const SigDesc& s, size_t d) {
        return s.packed_ranges.empty() ? std::pair{s.left, s.right} : s.packed_ranges[d];
    }
    H* select_net(H* h, std::span<const int32_t> indices) {
        if (!h || (h->kind != HK_SIG && h->kind != HK_ROW)) return nullptr;
        const auto& s = sigs[static_cast<size_t>(h->a)];
        if (!s.has_range || indices.size() > rank(s) - h->depth || !net_forces.contains(s.ptr)) return nullptr;
        // Each selected element covers the product of the remaining axes.
        // Verify the entire shape before returning even a partial handle.
        uint32_t width = h->depth ? h->width : s.width;
        uint32_t offset = h->depth ? static_cast<uint32_t>(h->b) : 0;
        if (!h->depth) {
            int64_t remaining = width;
            for (size_t d = 0; d < rank(s); ++d) {
                const auto [left, right] = axis(s, d);
                const auto extent = std::abs(int64_t(left) - right) + 1;
                if (remaining % extent) return nullptr;
                remaining /= extent;
            }
            if (remaining != 1) return nullptr;
        }
        for (int32_t index : indices) {
            const auto [left, right] = axis(s, h->depth);
            const int64_t extent = std::abs(int64_t(left) - right) + 1;
            const int64_t digit = left >= right ? int64_t(index) - right : int64_t(right) - index;
            if (digit < 0 || digit >= extent) return nullptr;
            width /= extent;
            offset += digit * width;
            auto& child = selections[{h->a, h->depth + 1, offset}];
            if (!child) {
                child = std::make_unique<H>();
                child->depth = h->depth + 1;
                child->kind = child->depth == rank(s) ? HK_NET_BIT : HK_ROW;
                child->parent = h; child->index = index;
                child->a = h->a; child->b = offset; child->width = width;
                canon.insert(child.get());
            }
            h = child.get();
        }
        return h;
    }
    // Narrow two-state storage can be as
    // small as a byte. Wide values and both four-state planes use words.
    uint8_t read_net_bit(const H* h) const {
        const View v = view_of(sigs[static_cast<size_t>(h->a)]);
        const auto bit = static_cast<uint32_t>(h->b);
        if (!v.b_ptr && v.width <= 64) return (v_read64(v) >> bit) & 1;
        const auto plane = [bit](const void* base) {
            uint64_t word;
            std::memcpy(&word, static_cast<const char*>(base) + (bit / 64) * sizeof(word), sizeof(word));
            return (word >> (bit % 64)) & 1;
        };
        return static_cast<uint8_t>(plane(v.ptr) | (v.b_ptr ? plane(v.b_ptr) << 1 : 0));
    }
    // Merge at commit time so adjacent and overlapping queued deposits
    // see earlier writes. Input planes are independent of the destination.
    static void write_interval(const View& v, uint32_t to, const uint64_t* a, const uint64_t* b, uint32_t count) {
        if (!v.b_ptr && v.width <= 64) {
            const uint64_t mask = mask64(count) << to;
            const uint64_t merged = (v_read64(v) & ~mask) | (((a[0] & ~b[0]) << to) & mask);
            v_write(v, &merged);
            return;
        }
        if (v.dirty_w) ++g_host_writes;
        auto* dst_a = static_cast<uint64_t*>(v.ptr);
        auto* dst_b = static_cast<uint64_t*>(v.b_ptr);
        uint32_t from = 0;
        while (count) {
            const uint32_t n = std::min({count, 64u - to % 64, 64u - from % 64});
            const uint64_t mask = mask64(n) << (to % 64);
            const auto chunk = [&](const uint64_t* src) {
                return ((src[from / 64] >> (from % 64)) << (to % 64)) & mask;
            };
            const uint64_t av = chunk(a), bv = chunk(b);
            const auto i = to / 64;
            dst_a[i] = (dst_a[i] & ~mask) | (dst_b ? av : av & ~bv);
            if (dst_b) dst_b[i] = (dst_b[i] & ~mask) | bv;
            to += n; from += n; count -= n;
        }
    }
    // Wide two-state storage and each four-state plane contain whole
    // words. Only fetch a carry word if the selected bits extend into it.
    static void read_row_plane(uint64_t* dst, const void* base, uint32_t bit, uint32_t width) {
        const auto* src = static_cast<const char*>(base) + (bit / 64) * sizeof(uint64_t);
        const uint32_t shift = bit % 64;
        const uint32_t n = nwords(width);
        if (!shift) {
            std::memcpy(dst, src, n * sizeof(uint64_t));
        } else {
            uint64_t word;
            std::memcpy(&word, src, sizeof(word));
            for (uint32_t i = 0; i < n; ++i) {
                dst[i] = word >> shift;
                if (width - 64 * i > 64 - shift) {
                    src += sizeof(word);
                    std::memcpy(&word, src, sizeof(word));
                    dst[i] |= word << (64 - shift);
                }
            }
        }
        if (width % 64) dst[n - 1] &= mask64(width % 64);
    }
    void read_row(const H* h, uint64_t* a, uint64_t* b) const {
        const auto v = view_of(sigs[static_cast<size_t>(h->a)]);
        const auto bit = static_cast<uint32_t>(h->b);
        if (!v.b_ptr && v.width <= 64) {
            // Narrow parents can occupy as little as a byte.
            a[0] = (v_read64(v) >> bit) & mask64(h->width);
            b[0] = 0;
            return;
        }
        read_row_plane(a, v.ptr, bit, h->width);
        if (v.b_ptr) read_row_plane(b, v.b_ptr, bit, h->width);
        else std::fill_n(b, nwords(h->width), 0);
    }
    void snapshot(H* obj, std::vector<uint64_t>& out) {
        const bool row = obj->kind == HK_ROW;
        const View v = row ? View{} : view(obj);
        const uint32_t n = nwords(row ? obj->width : v.width);
        out.assign(2u * n, 0);
        if (row) read_row(obj, out.data(), out.data() + n);
        else v_read_ab(v, out.data(), out.data() + n);
    }
    void write_value(const View& v, const uint64_t* a, const uint64_t* b, int64_t bit, int flags, uint32_t count) {
        if (bit < 0) v_write_ab(v, a, b);
        else write_interval(v, static_cast<uint32_t>(bit), a, b, count);
        if (!net_forces.empty())
            if (auto it = net_forces.find(v.ptr); it != net_forces.end()) it->second.apply(flags, bit, count);
    }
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
    struct Pend {
        View v;
        int64_t bit = -1;
        uint32_t count = 0;
        size_t offset = 0;
        int32_t sig_idx = -1;
        std::string str_val;
        bool has_str = false;
    };
    // Offsets remain valid when subsequent deposits grow either vector.
    // Numeric values own two consecutive planes of nwords(count) each.
    struct PendingBatch {
        std::vector<Pend> writes;
        std::vector<uint64_t> words;
    } pending;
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
        ctx = c ? c : Verilated::threadContextp();
        eval_fn = std::move(ev);
        owner = who;
        product = prod ? prod : "VeloSim";
        forced_vars.clear(); selections.clear(); net_forces.clear(); scopes.clear(); sigs.clear(); arrs.clear(); sig_names.clear(); arr_names.clear(); scope_names.clear();
        // The heap holds raw pointers into dyn, including callbacks registered before any model attached.
        static_cast<void>(timer_heap.try_clear());
        sig_h.clear(); scope_h.clear(); arr_h.clear(); word_h.clear(); canon.clear(); dyn.clear(); cbs.clear(); pending = {}; err.clear();
    }
    void detach(const void* who) {
        if (owner != who) return;
        owner = nullptr; ctx = nullptr; eval_fn = nullptr; model_name.clear(); dump_roots.clear(); dyn.clear(); cbs.clear(); pending = {}; static_cast<void>(timer_heap.try_clear());
        sig_h.clear(); scope_h.clear(); arr_h.clear(); word_h.clear(); canon.clear(); sigs.clear(); arrs.clear(); scopes.clear();
        forced_vars.clear(); selections.clear(); net_forces.clear(); sig_names.clear(); arr_names.clear(); scope_names.clear();
    }
    int32_t add_scope(const char* name, const char* def, int32_t parent, bool is_pkg = false, int32_t timeunit = INT32_MIN, int32_t timeprec = INT32_MIN) {
        ScopeDesc s; s.name = name; s.def = def; s.parent = parent; s.is_pkg = is_pkg;
        s.timeunit = (timeunit == INT32_MIN) ? (ctx ? ctx->timeunit() : -12) : timeunit;
        s.timeprec = (timeprec == INT32_MIN) ? (ctx ? ctx->timeprecision() : -12) : timeprec;
        s.full = parent < 0 ? s.name : scopes[static_cast<size_t>(parent)].full + "." + s.name;
        scopes.push_back(s);
        auto h = std::make_unique<H>(); h->kind = HK_SCOPE; h->a = static_cast<int32_t>(scopes.size() - 1);
        canon.insert(h.get());
        scope_h.push_back(std::move(h));
        const int32_t id = static_cast<int32_t>(scopes.size() - 1);
        scope_names.emplace(s.full, id); scope_names.emplace("TOP." + s.full, id); scope_names.emplace("top." + s.full, id);
        if (parent < 0) { scope_names.emplace("TOP", id); scope_names.emplace("top", id); }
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
    // Cancel a callback and destroy it, unlinking it from whichever queue still points at it.
    void drop_cb(H* h) {
        h->active = false;
        if (h->in_heap) {
            static_cast<void>(timer_heap.try_erase(h->heap_h));
            h->in_heap = false;
        } else {
            cbs.erase(std::remove(cbs.begin(), cbs.end(), h), cbs.end());
        }
        dyn.erase(h);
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

inline void get_bit_value(uint8_t bits, p_vpi_value value) {
    uint64_t a = bits & 1, b = bits >> 1;
    get_value(View{&a, 1, false, &b}, value);
}

inline int digit_of(char c) { if (c >= '0' && c <= '9') return c - '0'; if (c >= 'a' && c <= 'f') return c - 'a' + 10; if (c >= 'A' && c <= 'F') return c - 'A' + 10; return -1; }

// Decode into zeroed planes. The commit path masks the final word.
inline bool decode_value(uint32_t width, p_vpi_value val, uint64_t* a, uint64_t* b) {
    const uint32_t nn = std::max<uint32_t>(nwords(width), 1u);
    auto setbit = [&](uint32_t pos, unsigned av, unsigned bv) {
        if (pos >= width) return;
        if (av) a[pos >> 6] |= 1ULL << (pos & 63);
        if (bv) b[pos >> 6] |= 1ULL << (pos & 63);
    };
    switch (val->format) {
        case vpiStringVal: {
            const char* s = val->value.str; if (!s) { set_err("null string"); return false; }
            const size_t len = std::strlen(s);
            for (size_t i = 0; i < len; ++i) {
                const size_t bytepos = len - 1 - i;
                if (bytepos * 8 >= width) continue;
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
                for (uint32_t i = 0; i < width; ++i) setbit(i, ux ? 1 : 0, 1);
                break;
            }
            if (width <= 64) {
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
            for (uint32_t i = 0; i < (width + 31u) / 32u; ++i) {
                const uint64_t av = static_cast<uint32_t>(val->value.vector[i].aval), bv = static_cast<uint32_t>(val->value.vector[i].bval);
                a[i >> 1] |= av << ((i & 1u) * 32u);
                b[i >> 1] |= bv << ((i & 1u) * 32u);
            }
            break;
        }
        default: set_err("unsupported VPI deposit format"); return false;
    }
    return true;
}
inline bool put_value(const View& v, p_vpi_value val) {
    Planes data(nwords(v.width));
    if (!decode_value(v.width, val, data.a, data.b)) return false;
    v_write_ab(v, data.a, data.b);
    return true;
}
inline void queue_value(Runtime::PendingBatch& batch, Runtime::Pend& pd, p_vpi_value val) {
    const auto n = std::max<uint32_t>(nwords(pd.count), 1u);
    pd.offset = batch.words.size();
    batch.words.resize(pd.offset + 2u * n);
    auto* a = batch.words.data() + pd.offset;
    // Report bad input immediately without leaving a partially queued write.
    if (!decode_value(pd.count, val, a, a + n)) {
        batch.words.resize(pd.offset);
        return;
    }
    batch.writes.push_back(std::move(pd));
}
inline void fill_cb_value(H* h) {
    Runtime& rt = Runtime::instance();
    if (h->cb.time) { h->cbt.type = vpiSimTime; const uint64_t t = rt.now(); h->cbt.high = static_cast<PLI_UINT32>(t >> 32); h->cbt.low = static_cast<PLI_UINT32>(t); h->cbt.real = static_cast<double>(t); }
    if (h->cb.value && h->cb.obj) {
        H* obj = reinterpret_cast<H*>(h->cb.obj);
        if (obj->kind == HK_NET_BIT) get_bit_value(h->snap_bit, &h->cbv);
        else if (obj->kind == HK_ROW)
            get_value(View{h->snap.data(), obj->width, false, h->snap.data() + nwords(obj->width)}, &h->cbv);
        else get_value(rt.view(obj), &h->cbv);
    }
}
inline void invoke_cb(H* h) {
    fill_cb_value(h);
    s_cb_data d = h->cb;
    if (d.time) d.time = &h->cbt;
    if (d.value) d.value = &h->cbv;
    if (d.cb_rtn) d.cb_rtn(&d);
}

#if defined(__cplusplus) && __cplusplus >= 202002L
struct VModelExit {};

struct VProc;
struct VDelaySched;
struct VForkSyncState;
struct VCoroSlot;

inline thread_local std::shared_ptr<VProc> g_active_vproc;

// A suspended coroutine and the process it belongs to. Every wait needs one, so the counts are
// plain integers (a process never leaves the thread that evaluates its model) and a released slot
// goes back to its process for the next wait.
struct VCoroSlot {
    std::coroutine_handle<> coro{};
    std::shared_ptr<VProc> proc;
    uint32_t strong = 1;
    uint32_t weak = 1;  // weak references, plus one held by all strong references together
    // For a loop that only waits for the same event again, such as `repeat (10) @(posedge clk);`: does what the
    // coroutine would do between two waits, and tells whether it waits again. Then it needn't be resumed.
    // The second argument tells whether another process has run since this last looked for changes.
    bool (*stays)(void*, bool) = nullptr;
    void* loop = nullptr; // Lives in the suspended coroutine
};

struct VSlotRef {
    VCoroSlot* p = nullptr;

    VSlotRef() = default;
    VSlotRef(const VSlotRef& o) noexcept : p(o.p) { if (p) ++p->strong; }
    VSlotRef(VSlotRef&& o) noexcept : p(std::exchange(o.p, nullptr)) {}
    VSlotRef& operator=(VSlotRef o) noexcept { std::swap(p, o.p); return *this; }
    ~VSlotRef() { reset(); }

    inline static VSlotRef make(std::coroutine_handle<> c, std::shared_ptr<VProc> proc);
    // Gives up the slot, whose coroutine is taken already, and returns its process.
    inline std::shared_ptr<VProc> retire() noexcept;
    void reset() noexcept {
        if (!p) return;
        auto* s = std::exchange(p, nullptr);
        if (--s->strong == 0) release(s);
    }
    VCoroSlot* get() const noexcept { return p; }
    VCoroSlot* operator->() const noexcept { return p; }
    explicit operator bool() const noexcept { return p != nullptr; }

private:
    // Kept out of line, so that dropping an empty reference costs a single test.
    [[gnu::noinline]] inline static void release(VCoroSlot* s) noexcept;
};

struct VSlotWeakRef {
    VCoroSlot* p = nullptr;

    VSlotWeakRef() = default;
    VSlotWeakRef(const VSlotWeakRef&) = delete;
    VSlotWeakRef& operator=(const VSlotWeakRef&) = delete;
    ~VSlotWeakRef() { reset(); }

    VSlotWeakRef& operator=(const VSlotRef& o) noexcept {
        if (p == o.p) return *this;
        reset();
        p = o.p;
        if (p) ++p->weak;
        return *this;
    }
    void reset() noexcept {
        if (auto* s = std::exchange(p, nullptr); s && --s->weak == 0) delete s;
    }
    VSlotRef lock() const noexcept {
        VSlotRef ref;
        if (p && p->strong) { ref.p = p; ++p->strong; }
        return ref;
    }
};

// What a process can change that combinational logic reads: nothing, only the clocks a
// model keeps a short settle path for, or anything. A model compares the counts with the
// ones it saw when it last settled, so it settles again only after something ran that matters.
// TOUCH_STARTED: a process that never waits. Only its start runs it, and marks what reads its variables.
enum VTouch : uint8_t { TOUCH_NONE = 0, TOUCH_CLOCK = 1, TOUCH_ANY = 2, TOUCH_STARTED = 4 };
struct VTouches {
    uint64_t count = 0; // both counts, the one for TOUCH_ANY in the upper half
    uint8_t running = TOUCH_NONE; // the process that runs now, which may have written already
    void add(uint8_t touch) { count += static_cast<uint64_t>(touch >> 1 & 1) << 32 | (touch & 1u); }
    // What differs between two counts. A carry out of the lower half only settles too much.
    static bool any(uint64_t moved) { return moved >> 32 != 0; }
    static bool clock(uint64_t moved) { return static_cast<uint32_t>(moved) != 0; }
};
inline thread_local VTouches g_touches;

// Copies registers of a size known here in place, because a call to memcpy costs more than most copies.
template<class T> inline void copy_registers(T& to, const T& from) {
#if defined(__has_builtin)
#if __has_builtin(__builtin_memcpy_inline)
    if constexpr (std::is_trivially_copyable_v<T> && sizeof(T) <= 1024) {
        __builtin_memcpy_inline(&to, &from, sizeof(T));
        return;
    }
#endif
#endif
    to = from;
}

// Whether two values are the same, where a NaN equals itself. Logic that feeds itself has settled when a pass leaves
// the same values behind.
template<class T> struct Elements { static constexpr bool value = false; };
template<class U, size_t N> struct Elements<std::array<U, N>> { static constexpr bool value = true; using type = U; };
template<class U, class A> struct Elements<std::vector<U, A>> { static constexpr bool value = true; using type = U; };
template<class T> constexpr bool can_compare() {
    if constexpr (Elements<T>::value) return can_compare<typename Elements<T>::type>();
    else return std::is_copy_constructible_v<T> && requires(const T& a) { static_cast<bool>(a == a); };
}
template<class T> inline bool same(const T& a, const T& b) {
    if constexpr (Elements<T>::value) return std::ranges::equal(a, b, [](const auto& x, const auto& y) { return same(x, y); });
    else if constexpr (std::is_floating_point_v<T>) return a == b || (a != a && b != b);
    else return static_cast<bool>(a == b);
}

// A copy of these values. Those that can't be compared, such as structures with objects, are left out. A design may
// have thousands, so nothing here nests by their number, as std::tuple and fold expressions do.
template<class U> using KeptCopy = std::conditional_t<can_compare<U>(), U, std::monostate>;
template<size_t Index, class U> struct KeptValue {
    KeptCopy<U> was;
    explicit KeptValue(const U& value) : was(copy(value)) {}
    static KeptCopy<U> copy(const U& value) {
        if constexpr (can_compare<U>()) return value;
        else return {};
    }
    bool same(const U& now) const {
        if constexpr (can_compare<U>()) return vsim_rt::same(was, now);
        else return true;
    }
};
template<class Indexes, class... T> class KeptValues;
template<size_t... Index, class... T> class KeptValues<std::index_sequence<Index...>, T...> : KeptValue<Index, T>... {
public:
    explicit KeptValues(const T&... values) : KeptValue<Index, T>(values)... {}
    bool same(const T&... now) const {
        const bool equal[] = {true, static_cast<const KeptValue<Index, T>&>(*this).same(now)...};
        return std::ranges::find(equal, false) == std::end(equal);
    }
};
template<class... T> inline auto keep_values(const T&... values) { return std::make_unique<KeptValues<std::index_sequence_for<T...>, T...>>(values...); }

// Runs code that is rarely needed, without a trace of it in the function around it.
template<class Code> [[gnu::noinline, gnu::cold]] auto out_of_line(const Code& code) { return code(); }

// A clock for short times, in ticks of any length.
inline uint64_t cpu_ticks() {
#if defined(__x86_64__) && !defined(_MSC_VER)
    return __builtin_ia32_rdtsc();
#elif defined(__aarch64__) && !defined(_MSC_VER)
    uint64_t ticks;
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(ticks));
    return ticks;
#else
    return static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
#endif
}

// Chooses between two versions of the settled logic with the same results: one looks for changes and skips what
// has none, the other goes by the clocks alone. Now and then it times both in turns and keeps the faster one.
class SettleTimer {
    static constexpr uint32_t Unmeasured = 4, Measured = 32; // Steps
    static constexpr size_t Turns = 8;
    uint32_t steps_ = 0, next_ = 64, pause_ = 512, from_ = 0;
    size_t turn_ = Turns;
    bool timing_ = false, checks_ = true;
    uint64_t start_ = 0, start_time_ = 0;
    std::array<double, Turns> times_{}; // With and without checks in turns
    // VELOSIM_SETTLE=checked or =plain keeps every model on that version, so that two runs do the same work.
    const std::string_view pinned_ = [] {
        const char* const name = std::getenv("VELOSIM_SETTLE");
        return std::string_view(name ? name : "");
    }();

    void begin_turn() {
        checks_ = turn_ % 2 == 0;
        timing_ = false;
        next_ = steps_ + Unmeasured; // The first steps after a change are slower
    }
    static double middle(const std::array<double, Turns>& times, size_t first) {
        std::array<double, Turns / 2> sorted;
        for (size_t i = 0; i < sorted.size(); ++i) sorted[i] = times[first + 2 * i];
        std::sort(sorted.begin(), sorted.end());
        return sorted[Turns / 4 - 1] + sorted[Turns / 4];
    }

public:
    // After each step, with the simulated time. `may_change` tells whether the version can change here. Returns whether
    // to check from now on.
    bool step(bool may_change, uint64_t now) {
        ++steps_;
        if (steps_ < next_ || !may_change) return checks_;
        if (pinned_ == "checked" || pinned_ == "plain") {
            next_ = std::numeric_limits<uint32_t>::max();
            return checks_ = pinned_ == "checked";
        }
#ifdef VELOSIM_CHECK_SETTLE
        next_ = steps_ + 64;
        checks_ = !checks_;
#else
        if (turn_ == Turns) {
            turn_ = 0;
            begin_turn();
        } else if (!timing_) {
            timing_ = true;
            from_ = steps_;
            next_ = steps_ + Measured;
            start_time_ = now;
            start_ = cpu_ticks();
        } else {
            // The versions may take a different number of steps for one clock, so compare by simulated time.
            times_[turn_] = static_cast<double>(cpu_ticks() - start_) / static_cast<double>(now > start_time_ ? now - start_time_ : steps_ - from_);
            if (++turn_ < Turns) begin_turn();
            else {
                checks_ = middle(times_, 0) < middle(times_, 1);
                next_ = steps_ + pause_;
                pause_ = std::min<uint32_t>(pause_ * 4, 32768);
            }
        }
#endif
        return checks_;
    }
};

// Puts the forced bits back into a field that something may have stored to.
template<class T> inline void put_forced(const void* field, uint64_t bits, uint64_t value) {
    T& at = *static_cast<T*>(const_cast<void*>(field));
    at = static_cast<T>((static_cast<uint64_t>(at) & ~bits) | (value & bits));
}

// Puts the forced bits back into the words of a wide variable that a store of `count` bits at `lo` has reached.
template<class T> inline void hold_forced(T& value, const T& mask, const T& forced, int64_t lo = 0, int64_t count = static_cast<int64_t>(sizeof(T) * 8)) {
    constexpr int64_t words = static_cast<int64_t>(std::size(T{}.w));
    if (lo >= words * 64 || lo + count <= 0) return;
    const int64_t last = std::min(words - 1, (lo + count - 1) / 64);
    for (int64_t i = std::max<int64_t>(lo, 0) / 64; i <= last; ++i) value.w[i] = (value.w[i] & ~mask.w[i]) | (forced.w[i] & mask.w[i]);
}

// Whether scheduled stores change any element of an array. Each is compared with the element's present value, so a change
// that a later store takes back counts too.
template<class Queue, class Array> inline bool stores_change(const Queue& stores, const Array& array) {
    for (const auto& s : stores) {
        if constexpr (requires { s.over(array[s.idx]); }) { // to a part of a wide element
            if (!(array[s.idx] == s.over(array[s.idx]))) return true;
        } else if constexpr (requires { s.mask; }) {
            if ((static_cast<uint64_t>(array[s.idx]) & s.mask) != s.val) return true;
        } else if (!(array[s.idx] == s.val)) return true;
    }
    return false;
}

// Where a register lies in its struct, the first of its reader marks and what can update it.
struct RegisterAt { uint32_t at, size, first; uint64_t causes; };
struct ReaderMark { uint32_t word; uint64_t bits; };

// The number of a register. The highest one stands for none.
template<size_t Count> using RegisterNumber = std::conditional_t<(Count < 0xffff), uint16_t, uint32_t>;

// The register that each byte belongs to. Neighbors that share their marks count as one.
template<size_t Bytes, size_t Count> constexpr std::array<RegisterNumber<Count>, Bytes> register_owners(const RegisterAt (&regs)[Count]) {
    using Number = RegisterNumber<Count>;
    std::array<Number, Bytes> owner{};
    for (auto& o : owner) o = std::numeric_limits<Number>::max();
    Number group = 0;
    for (size_t r = 0; r + 1 < Count; ++r) {
        if (r == 0 || regs[r].first != regs[r - 1].first) group = static_cast<Number>(r);
        for (uint32_t b = 0; b < regs[r].size; ++b) owner[regs[r].at + b] = group;
    }
    return owner;
}

// Neighboring blocks of 64 bytes whose registers have the same causes.
struct RegisterBlocks { uint32_t from, to; uint64_t causes; };
template<size_t Bytes, size_t... Counts> constexpr std::array<RegisterBlocks, (Bytes + 63) / 64> register_causes(const RegisterAt (&... lists)[Counts]) {
    constexpr size_t blocks = (Bytes + 63) / 64;
    std::array<uint64_t, blocks> causes{};
    const auto add = [&](const RegisterAt* regs, size_t count) {
        for (size_t r = 0; r + 1 < count; ++r)
            for (size_t block = regs[r].at / 64; block * 64 < regs[r].at + regs[r].size; ++block) causes[block] |= regs[r].causes;
    };
    (add(lists, Counts), ...);
    std::array<RegisterBlocks, blocks> runs{};
    size_t n = 0;
    for (size_t block = 0; block < blocks; ++block) {
        if (block == 0 || causes[block] != causes[block - 1]) runs[n++] = {static_cast<uint32_t>(block), 0, causes[block]};
        runs[n - 1].to = static_cast<uint32_t>(block + 1);
    }
    return runs;
}

// One bit for each of 64 bytes that differ.
inline uint64_t differing_bytes(const unsigned char* a, const unsigned char* b) {
    using Bytes = vsim_simd::vec<unsigned char, 64>;
    return ~(vsim_simd::unchecked_load<Bytes>(a, 64) == vsim_simd::unchecked_load<Bytes>(b, 64)).to_ullong();
}

// The same for the end of a struct. Apart, because a compiler keeps less in registers around the loop over all blocks with it.
[[gnu::noinline]] inline uint64_t differing_last_bytes(const unsigned char* a, const unsigned char* b, size_t count) {
    unsigned char x[64]{}, y[64]{};
    std::memcpy(x, a, count);
    std::memcpy(y, b, count);
    return differing_bytes(x, y);
}

// Bytes of a block that belong to registers, the last byte of each owner's share, and all before it in that share.
struct RegisterBytes { uint64_t used, last, before; };
template<size_t Bytes, class Number> constexpr std::array<RegisterBytes, (Bytes + 63) / 64> register_bytes(const std::array<Number, Bytes>& owner) {
    constexpr Number none = std::numeric_limits<Number>::max();
    std::array<RegisterBytes, (Bytes + 63) / 64> blocks{};
    for (size_t start = 0; start < Bytes; start += 64) {
        auto& block = blocks[start / 64];
        Number next = none;
        for (size_t at = std::min(start + 64, Bytes); at-- > start;) {
            const uint64_t bit = uint64_t{1} << (at % 64);
            if (owner[at] != none) block.used |= bit;
            if (owner[at] != none && owner[at] != next) {
                block.last |= bit;
                next = owner[at];
            } else {
                block.before |= bit; // Also the padding inside a share
            }
        }
    }
    return blocks;
}

// The first marks of a register in place, since most have no more. The last one fills the rest.
struct FirstMarks { uint32_t word[3]; uint64_t bits[3]; uint32_t next, end; };
template<size_t Count, size_t Marks> constexpr std::array<FirstMarks, Count> first_marks(const RegisterAt (&regs)[Count], const ReaderMark (&marks)[Marks]) {
    std::array<FirstMarks, Count> all{};
    size_t next = Count - 1; // The first register after this one with other readers
    for (size_t r = Count - 1; r-- > 0;) {
        if (regs[r + 1].first != regs[r].first) next = r + 1;
        uint32_t m = regs[r].first;
        for (size_t i = 0; i < std::size(all[r].word); ++i) {
            all[r].word[i] = marks[m].word;
            all[r].bits[i] = marks[m].bits;
            m += m + 1 < regs[next].first || i + 1 == std::size(all[r].word);
        }
        all[r].next = m;
        all[r].end = regs[next].first;
    }
    return all;
}

// A block with registers that changed, one bit for each of them.
struct ChangedBlock { uint64_t bits; size_t at; };

// Bits of the registers of a block that `bytes` belong to. Adding ones before the last byte of a register carries into
// it if any of them differs.
inline uint64_t changed_registers(uint64_t bytes, const RegisterBytes& block) {
    bytes &= block.used;
    return (((bytes & ~block.last) + block.before) | bytes) & block.last;
}

// Goes through the bits of all changed blocks in one loop, without branches that depend on them.
template<class Number, size_t Bytes, size_t Count, size_t Marks>
inline void mark_readers(ChangedBlock* changed, size_t count, const std::array<Number, Bytes>& owner, const std::array<FirstMarks, Count>& firsts,
                         const ReaderMark (&marks)[Marks], uint64_t* run) {
    for (size_t n = 0; n < count;) {
        uint64_t& bits = changed[n].bits;
        const FirstMarks& f = firsts[owner[changed[n].at + static_cast<size_t>(std::countr_zero(bits))]];
        for (size_t i = 0; i < std::size(f.word); ++i) run[f.word[i]] |= f.bits[i];
        for (uint32_t m = f.next; m < f.end; ++m) run[marks[m].word] |= marks[m].bits;
        // Kept in memory, because compilers turn a choice between two values into a branch here.
        bits &= bits - 1;
        n += bits == 0;
    }
}

// Lists the blocks from `from` to `to` that differ between two structs. With Copy it also stores the new values of those.
template<bool Copy, typename Regs>
inline size_t list_changes(Regs& old_values, const Regs& new_values, size_t from, size_t to,
                           const std::array<RegisterBytes, (sizeof(Regs) + 63) / 64>& blocks, ChangedBlock* changed, size_t count) {
    auto* a = reinterpret_cast<unsigned char*>(&old_values);
    const auto* b = reinterpret_cast<const unsigned char*>(&new_values);
    for (size_t block = from; block < to; ++block) {
        const size_t at = block * 64;
        const uint64_t bytes = block < sizeof(Regs) / 64 ? differing_bytes(a + at, b + at) : differing_last_bytes(a + at, b + at, sizeof(Regs) - at);
        if constexpr (Copy)
            if (bytes) std::memcpy(a + at, b + at, std::min<size_t>(64, sizeof(Regs) - at));
        changed[count] = {changed_registers(bytes, blocks[block]), at};
        count += changed[count].bits != 0;
    }
    return count;
}

// Marks the readers of every register that differs between two structs. What changes is hard to predict, so this lists
// the blocks with changes first. It can store the new values too, for structs so large that copying all of them would
// take longer than everything else. Registers with all causes are those whose writer reports none, such as a latch that
// only another clocked process reads. They have to go over even if nothing was reported.
template<bool Copy = false, typename Regs, size_t Count, size_t Marks>
inline void mark_changed(Regs& old_values, const Regs& new_values, uint64_t fired,
                         const std::array<RegisterBlocks, (sizeof(Regs) + 63) / 64>& runs, const std::array<RegisterNumber<Count>, sizeof(Regs)>& owner,
                         const std::array<RegisterBytes, (sizeof(Regs) + 63) / 64>& blocks,
                         const std::array<FirstMarks, Count>& firsts, const ReaderMark (&marks)[Marks], uint64_t* run) {
    constexpr size_t total = (sizeof(Regs) + 63) / 64;
    ChangedBlock changed[total + 1];
    size_t count = 0;
    for (size_t n = 0; n < total && runs[n].to; ++n)
        if (runs[n].causes == ~uint64_t{0} || (fired & runs[n].causes)) count = list_changes<Copy>(old_values, new_values, runs[n].from, runs[n].to, blocks, changed, count);
    mark_readers(changed, count, owner, firsts, marks, run);
}

// The blocks with the registers of one group of clocked processes. Neighbors may share a block.
struct RegisterRange { uint32_t from, to; };

// A bit for each group, for a commit that has to look at all of them.
template<size_t Groups> constexpr std::array<uint64_t, (Groups + 63) / 64> all_groups() {
    std::array<uint64_t, (Groups + 63) / 64> bits{};
    for (size_t g = 0; g < Groups; ++g) bits[g / 64] |= uint64_t{1} << (g % 64);
    return bits;
}

// Commits the registers of the groups that ran, and marks the readers of those that change. A block goes over as a
// whole, so whichever group comes first to a shared one marks everything in it. If many groups ran, one pass through
// the blocks of all of them, which begin at `begin`, is faster. In a
// large struct that pass copies only what differs.
template<bool Large, typename Regs, size_t Groups, size_t Count, size_t Marks>
inline void commit_groups(Regs& old_values, const Regs& new_values, size_t begin, const RegisterRange (&groups)[Groups],
                          std::array<uint64_t, (Groups + 63) / 64>& ran, const std::array<RegisterNumber<Count>, sizeof(Regs)>& owner,
                          const std::array<RegisterBytes, (sizeof(Regs) + 63) / 64>& blocks, const std::array<FirstMarks, Count>& firsts,
                          const ReaderMark (&marks)[Marks], uint64_t* run) {
    static_assert(sizeof(Regs) % 64 == 0);
    auto* a = reinterpret_cast<unsigned char*>(&old_values);
    const auto* b = reinterpret_cast<const unsigned char*>(&new_values);
    ChangedBlock changed[sizeof(Regs) / 64 + 1];
    size_t count = 0, busy = 0;
    const auto commit = [&](size_t from, size_t to) {
        for (size_t block = from; block < to; ++block) {
            const size_t at = block * 64;
            changed[count] = {changed_registers(differing_bytes(a + at, b + at), blocks[block]), at};
            count += changed[count].bits != 0;
            std::memcpy(a + at, b + at, 64);
        }
    };
    for (uint64_t bits : ran) busy += static_cast<size_t>(std::popcount(bits));
    if (busy * 8 >= Groups) {
        if constexpr (Large) count = list_changes<true>(old_values, new_values, begin, sizeof(Regs) / 64, blocks, changed, count);
        else commit(begin, sizeof(Regs) / 64);
        ran = {};
    } else {
        for (size_t word = 0; word < ran.size(); ++word)
            for (uint64_t bits = std::exchange(ran[word], 0); bits; bits &= bits - 1) {
                const RegisterRange& group = groups[word * 64 + static_cast<size_t>(std::countr_zero(bits))];
                commit(group.from, group.to);
            }
    }
    mark_readers(changed, count, owner, firsts, marks, run);
}

struct VProc : std::enable_shared_from_this<VProc> {
    enum State : int { FINISHED = 0, RUNNING = 1, WAITING = 2, SUSPENDED = 3, KILLED = 4 };
    int state = RUNNING;
    bool is_scope_wrapper = false;
    VDelaySched* sched = nullptr;
    std::weak_ptr<VProc> parent;
    std::vector<std::shared_ptr<VProc>> children;
    std::vector<std::shared_ptr<VForkSyncState>> on_done_syncs;
    std::vector<VSlotRef> on_done_waiters;
    VSlotWeakRef suspended_slot;
    VSlotRef suspended_hold;
    std::unique_ptr<VCoroSlot> spare_slot;
    std::weak_ptr<void> sv_process_handle;
    std::mt19937_64 rng;
    bool done_notified = false;
    uint8_t touches = TOUCH_ANY;
    // How the function of a block that can be disabled ended, when it jumped out of the block.
    enum Jump : uint8_t { NONE = 0, BREAK, CONTINUE, RETURN };
    uint8_t jump = NONE;

    explicit VProc(uint64_t seed = process_seed(0)) : rng(seed) {}

    bool is_dead() const { return state == KILLED || state == FINISHED; }
    bool can_run() const { return state != KILLED && state != SUSPENDED; }

    bool has_live_descendant() const {
        for (const auto& c : children) {
            if (c && (!c->is_dead() || c->has_live_descendant())) return true;
        }
        return false;
    }

    static std::shared_ptr<VProc> spawn(const std::shared_ptr<VProc>& par, VDelaySched* s = nullptr,
                                        bool scope_wrapper = false) {
        VProc* owner = par && !scope_wrapper ? par->owner() : nullptr;
        auto p = owner ? std::make_shared<VProc>(owner->rng()) : std::make_shared<VProc>();
        p->is_scope_wrapper = scope_wrapper;
        p->sched = s ? s : (par ? par->sched : nullptr);
        if (par) {
            p->parent = par;
            std::erase_if(par->children, [](const std::shared_ptr<VProc>& c) {
                return !c || (c->is_dead() && !c->has_live_descendant());
            });
            par->children.push_back(p);
        }
        return p;
    }

    // The process that scope wrappers around this one belong to. Whoever holds the wrapper keeps
    // its parents alive for as long as the result is used.
    VProc* owner() noexcept {
        VProc* cur = this;
        while (cur->is_scope_wrapper) {
            auto par = cur->parent.lock();
            if (!par) break;
            cur = par.get();
        }
        return cur;
    }
    std::shared_ptr<VProc> process_owner() { return owner()->shared_from_this(); }

    static bool is_ancestor_or_eq(const VProc* anc, const VProc* desc) {
        if (!anc || !desc) return false;
        std::shared_ptr<const VProc> holder;
        const VProc* cur = desc;
        while (cur) {
            if (cur == anc) return true;
            holder = cur->parent.lock();
            cur = holder.get();
        }
        return false;
    }

    inline void notify_done();
    inline void finish();
    inline void kill_tree();

    void suspend() {
        if (!is_dead() && state != SUSPENDED) state = SUSPENDED;
    }
    inline void resume();

    struct SelfSuspendAwaitable {
        std::shared_ptr<VProc> self_proc;
        std::shared_ptr<VProc> leaf_proc;
        bool await_ready() const noexcept {
            return !self_proc || self_proc->is_dead() || self_proc->state != VProc::SUSPENDED;
        }
        inline bool await_suspend(std::coroutine_handle<> h);
        void await_resume() const noexcept {}
    };
    SelfSuspendAwaitable await_self_suspend(std::shared_ptr<VProc> leaf = nullptr) {
        return SelfSuspendAwaitable{shared_from_this(), std::move(leaf)};
    }

    struct DoneAwaitable {
        std::shared_ptr<VProc> target;
        std::shared_ptr<VProc> waiter;
        bool await_ready() const noexcept { return !target || target->is_dead(); }
        inline bool await_suspend(std::coroutine_handle<> h);
        void await_resume() const noexcept {}
    };
    DoneAwaitable await_done(std::shared_ptr<VProc> waiter) {
        return DoneAwaitable{shared_from_this(), std::move(waiter)};
    }

    void kill_children() {
        auto subs = std::move(children);
        children.clear();
        for (auto& c : subs) {
            if (c) c->kill_tree();
        }
    }

    void kill_fork_children_except(const VProc* active_leaf) {
        auto subs = std::move(children);
        children.clear();
        for (auto& c : subs) {
            if (!c) continue;
            if (c->is_scope_wrapper && is_ancestor_or_eq(c.get(), active_leaf)) {
                children.push_back(c);
                c->kill_fork_children_except(active_leaf);
            } else {
                c->kill_tree();
            }
        }
    }

    void collect_fork_children_except(const VProc* active_leaf,
                                      std::vector<std::shared_ptr<VProc>>& out) const {
        (void)active_leaf;
        for (const auto& c : children) {
            if (!c) continue;
            if (c->is_scope_wrapper) {
                c->collect_fork_children_except(active_leaf, out);
            } else if (!c->is_dead()) {
                out.push_back(c);
            }
        }
    }
};

// Runs its function when a block is left in any way.
template <class F> struct AtExit {
    F run;
    ~AtExit() { run(); }
};
template <class F> AtExit(F) -> AtExit<F>;

struct VProcActiveGuard {
    std::shared_ptr<VProc>& active;
    std::shared_ptr<VProc> prev;
    std::mt19937_64* prev_rng;
    uint8_t prev_touch;
    explicit VProcActiveGuard(std::shared_ptr<VProc> cur) noexcept
        : active(g_active_vproc), prev(std::move(active)), prev_rng(active_process_rng),
          prev_touch(g_touches.running) {
        g_touches.add(prev_touch);
        g_touches.running = cur ? cur->touches : static_cast<uint8_t>(TOUCH_ANY);
        active_process_rng = cur ? &cur->owner()->rng : nullptr;
        active = std::move(cur);
    }
    VProcActiveGuard(const VProcActiveGuard&) = delete;
    VProcActiveGuard& operator=(const VProcActiveGuard&) = delete;
    ~VProcActiveGuard() {
        g_touches.add(g_touches.running);
        g_touches.running = prev_touch;
        active = std::move(prev);
        active_process_rng = prev_rng;
    }
};

// One run of an always block. Between two runs its process waits for the next event.
struct VAlwaysGuard : VProcActiveGuard {
    VProc& process;
    explicit VAlwaysGuard(const std::shared_ptr<VProc>& cur) noexcept : VProcActiveGuard(cur), process(*cur) { process.state = VProc::RUNNING; }
    ~VAlwaysGuard() { if (process.state == VProc::RUNNING) process.state = VProc::WAITING; }
};

// The reference that a wait stores. A process that waits by plain pointer is about to return to
// whoever resumed it, so it can take the reference held for the active process instead of counting.
inline std::shared_ptr<VProc> wait_owner(std::shared_ptr<VProc>&& p) noexcept { return std::move(p); }
inline std::shared_ptr<VProc> wait_owner(VProc* p) {
    auto& active = g_active_vproc;
    if (active.get() == p) return std::move(active);
    return p ? p->shared_from_this() : nullptr;
}

struct VProcFinishGuard {
    std::shared_ptr<VProc> proc;
    ~VProcFinishGuard() { if (proc) proc->finish(); }
};

inline VSlotRef VSlotRef::make(std::coroutine_handle<> c, std::shared_ptr<VProc> proc) {
    VSlotRef ref;
    ref.p = proc && proc->spare_slot ? proc->spare_slot.release() : new VCoroSlot;
    ref.p->coro = c;
    ref.p->stays = nullptr;
    ref.p->proc = std::move(proc);
    return ref;
}

inline std::shared_ptr<VProc> VSlotRef::retire() noexcept {
    if (p->strong != 1 || p->weak != 1 || !p->proc || p->proc->spare_slot) {
        auto proc = p->proc;
        reset();
        return proc;
    }
    // The usual case: nothing else names the slot, so it and the reference change hands uncounted.
    auto proc = std::move(p->proc);
    proc->spare_slot.reset(std::exchange(p, nullptr));
    return proc;
}

inline void VSlotRef::release(VCoroSlot* s) noexcept {
    if (auto c = std::exchange(s->coro, nullptr)) c.destroy();
    // Dropping the process can free it, along with a slot it was just given back.
    auto proc = std::move(s->proc);
    if (--s->weak) return;
    if (proc && !proc->spare_slot) {
        s->strong = s->weak = 1;
        proc->spare_slot.reset(s);
    } else {
        delete s;
    }
}

inline bool VProc::SelfSuspendAwaitable::await_suspend(std::coroutine_handle<> h) {
    if (!self_proc || self_proc->is_dead() || self_proc->state != VProc::SUSPENDED) return false;
    auto holder = leaf_proc ? leaf_proc : self_proc;
    if (holder->state == VProc::KILLED) return false;
    auto sl = VSlotRef::make(h, holder);
    holder->suspended_slot = sl;
    self_proc->suspended_slot = sl;
    self_proc->suspended_hold = std::move(sl);
    return true;
}

inline bool VProc::DoneAwaitable::await_suspend(std::coroutine_handle<> h) {
    if (!target || target->is_dead() || (waiter && waiter->state == VProc::KILLED)) return false;
    auto sl = VSlotRef::make(h, waiter);
    if (waiter) {
        waiter->suspended_slot = sl;
        if (waiter->state != VProc::KILLED) waiter->state = VProc::WAITING;
    }
    target->on_done_waiters.push_back(std::move(sl));
    return true;
}

struct VCoroHandle {
    VSlotRef slot;

    VCoroHandle() = default;
    VCoroHandle(std::coroutine_handle<> c, std::shared_ptr<VProc> p) {
        if (c) {
            slot = VSlotRef::make(c, std::move(p));
            if (VProc* w = slot->proc.get()) {
                w->suspended_slot = slot;
                if (w->state != VProc::KILLED && w->state != VProc::SUSPENDED) w->state = VProc::WAITING;
            }
        }
    }
    VCoroHandle(VCoroHandle&&) noexcept = default;
    VCoroHandle& operator=(VCoroHandle&&) noexcept = default;
    VCoroHandle(const VCoroHandle&) = delete;
    VCoroHandle& operator=(const VCoroHandle&) = delete;
    ~VCoroHandle() = default;

    bool empty() const {
        return !slot || !slot->coro;
    }
    bool dead() const {
        return !slot || !slot->coro || (slot->proc && slot->proc->state == VProc::KILLED);
    }
    bool resume() {
        auto s = std::move(slot);
        if (!s || !s->coro) return false;
        if (VProc* p = s->proc.get()) {
            VProc* owner = p->owner();
            if (p->state == VProc::SUSPENDED || owner->state == VProc::SUSPENDED) {
                VProc* holder = owner->state == VProc::SUSPENDED ? owner : p;
                holder->suspended_hold = s;
                holder->suspended_slot = s;
                p->suspended_slot = s;
                return false;
            }
        }
        auto c = std::exchange(s->coro, nullptr);
        if (VProc* p = s->proc.get()) {
            if (p->suspended_slot.p == s.get()) p->suspended_slot.reset();
            if (p->state != VProc::KILLED) p->state = VProc::RUNNING;
        }
        VProcActiveGuard _active_guard{s.retire()};
        c.resume();
        return true;
    }

    // The same as the constructor and resume() for a process that waits again and again, without counting references.
    [[gnu::always_inline]] static VCoroHandle wait_again(std::coroutine_handle<> c, VProc* p) {
        auto& active = g_active_vproc;
        if (!p || active.get() != p || !p->spare_slot || p->state != VProc::RUNNING || p->suspended_slot.p) [[unlikely]]
            return VCoroHandle{c, wait_owner(p)};
        VCoroHandle h;
        VCoroSlot* s = h.slot.p = p->spare_slot.release();
        s->coro = c;
        s->stays = nullptr;
        s->proc.swap(active);
        ++s->weak;
        p->suspended_slot.p = s;
        p->state = VProc::WAITING;
        return h;
    }
    [[gnu::always_inline]] bool resume_waiting() {
        VCoroSlot* s = slot.p;
        VProc* p = s ? s->proc.get() : nullptr;
        if (!p || !s->coro || p->state != VProc::WAITING || p->is_scope_wrapper || p->spare_slot || p->suspended_slot.p != s || s->strong != 1 || s->weak != 2) [[unlikely]]
            return resume();
        auto c = std::exchange(s->coro, nullptr);
        p->suspended_slot.p = nullptr;
        --s->weak;
        p->state = VProc::RUNNING;
        p->spare_slot.reset(std::exchange(slot.p, nullptr));
        VProcActiveGuard _active_guard{std::move(s->proc)};
        c.resume();
        return true;
    }
};

// Waiters killed by `disable` or `disable fork` stay in the list they wait on until it next
// fires, which may be never. add() sweeps them out each time the list has doubled since the
// last sweep, so a list holds at most about twice its live waiters at constant average cost.
struct VWaitList {
    std::vector<VCoroHandle> items;
    size_t sweep_at = 64;

    void add(VCoroHandle&& h) {
        if (items.size() < sweep_at) {
            items.push_back(std::move(h));
            return;
        }
        std::vector<VCoroHandle> dead;
        auto first_dead = std::stable_partition(items.begin(), items.end(),
                                                [](const VCoroHandle& w) { return !w.dead(); });
        dead.assign(std::make_move_iterator(first_dead), std::make_move_iterator(items.end()));
        items.erase(first_dead, items.end());
        sweep_at = std::max<size_t>(64, items.size() * 2);
        items.push_back(std::move(h));
        // Releasing a waiter can run destructors that reach this list, so `dead` goes last.
    }
    bool empty() const noexcept { return items.empty(); }
    std::vector<VCoroHandle> take() noexcept { return std::exchange(items, {}); }

    // Moves the live waiters to the end of `to`. Both lists keep their storage.
    void move_live_to(std::vector<VCoroHandle>& to) {
        if (to.empty() && std::none_of(items.begin(), items.end(), [](const VCoroHandle& w) { return w.dead(); })) {
            items.swap(to);
            return;
        }
        std::vector<VCoroHandle> dead;
        for (auto& h : items) (h.dead() ? dead : to).push_back(std::move(h));
        items.clear();
    }
};

// Resumes everything queued so far. Processes queued meanwhile wait for the next call. The queue and
// the batch swap storage, so a steady simulation doesn't allocate here.
struct VResumeBatch {
    std::vector<VCoroHandle> storage;

    // Processes in a loop that only waits go back to `again`, if there is such a list.
    bool run(std::vector<VCoroHandle>& queue, VWaitList* again = nullptr) { return !queue.empty() && resume_all(queue, again); }

private:
    static bool stays(const VCoroHandle& h, bool changed) {
        const auto* s = h.slot.get();
        if (!s || !s->stays || !s->coro || !s->proc || s->proc->state != VProc::WAITING) return false;
        return s->proc->owner()->state != VProc::SUSPENDED && s->stays(s->loop, changed);
    }
    bool resume_all(std::vector<VCoroHandle>& queue, VWaitList* again) {
        if (queue.size() == 1) {
            VCoroHandle only = std::move(queue.front());
            queue.clear();
            if (!again || !stays(only, true)) return only.resume();
            again->add(std::move(only));
            return true;
        }
        auto batch = std::move(storage);
        batch.swap(queue);
        bool any = false, changed = true;
        for (auto& h : batch) {
            if (again && stays(h, changed)) {
                again->add(std::move(h));
                any = true;
                changed = false;
            } else {
                any |= h.resume();
                changed = true;
            }
        }
        batch.clear();
        if (batch.capacity() > storage.capacity()) storage.swap(batch);
        return any;
    }
};

struct VCoro {
    struct promise_type {
        std::coroutine_handle<> continuation{};
        VCoro* owner = nullptr;
        bool aborted = false;

        // A wide variable of a task is aligned beyond what the default allocation promises, and the compiler
        // places it by an offset in the frame. So the frame itself has to be aligned.
        static constexpr std::align_val_t frame_alignment{64};
        static void* operator new(size_t size) { return ::operator new(size, frame_alignment); }
        static void operator delete(void* frame) noexcept { ::operator delete(frame, frame_alignment); }

        VCoro get_return_object() { return VCoro{this}; }
        std::suspend_never initial_suspend() noexcept { return {}; }

        struct FinalAwaiter {
            bool await_ready() noexcept { return false; }
            std::coroutine_handle<> await_suspend(std::coroutine_handle<promise_type> h) noexcept {
                auto& p = h.promise();
                auto cont = std::exchange(p.continuation, nullptr);
                const bool ab = p.aborted;
                if (p.owner) {
                    p.owner->was_aborted = ab;
                    p.owner->promise = nullptr;
                    p.owner = nullptr;
                }
                h.destroy();
                if (ab) {
                    if (cont) cont.destroy();
                    return std::noop_coroutine();
                }
                return cont ? cont : std::noop_coroutine();
            }
            void await_resume() noexcept {}
        };
        FinalAwaiter final_suspend() noexcept { return {}; }

        void unhandled_exception() {
            try { throw; }
            catch (const VModelExit&) { aborted = true; }
        }
        void return_void() noexcept {}

        ~promise_type() {
            if (owner) {
                owner->was_aborted = aborted;
                owner->promise = nullptr;
                owner = nullptr;
            }
            if (continuation) continuation.destroy();
        }
    };

    promise_type* promise = nullptr;
    bool was_aborted = false;

    explicit VCoro(promise_type* p) : promise(p) {
        if (promise) promise->owner = this;
    }
    VCoro(VCoro&& other) noexcept
        : promise(std::exchange(other.promise, nullptr)), was_aborted(other.was_aborted) {
        if (promise) promise->owner = this;
    }
    VCoro(const VCoro&) = delete;
    VCoro& operator=(const VCoro&) = delete;
    VCoro& operator=(VCoro&&) = delete;
    ~VCoro() {
        if (promise) promise->owner = nullptr;
    }

    bool await_ready() const noexcept { return !promise; }
    void await_suspend(std::coroutine_handle<> h) noexcept {
        if (promise) promise->continuation = h;
    }
    void await_resume() const {
        if (was_aborted) throw VModelExit{};
    }
};

// Functions to run at a point in time without a process, such as a clock that inverts itself.
// A design has a few clocks at most and each one calls itself again, so every function has a place
// in a small array apart from the waiting processes and takes it again the next time.
struct VTimedCalls {
    using Call = void (*)(void*);

    // Deadline of the first function, or the largest time if there is none.
    uint64_t next_at() const noexcept { return at; }
    bool empty() const noexcept { return at == NEVER; }
    bool due(uint64_t now) const noexcept { return at <= now && at != NEVER; }
    // Whether the first function precedes an entry of the queue below. `turn` orders what is due at the same time.
    bool before(uint64_t deadline, uint64_t turn) const noexcept { return at < deadline || (at == deadline && places[next].turn < turn); }

    // `touches` says what the function does for a process. `turn` must be the latest one.
    void add(uint64_t deadline, uint64_t turn, Call call, void* self, uint8_t touches) {
        if (free == NONE) free = find_free();
        places[free] = {deadline, turn, call, self, touches};
        if (deadline < at) {
            at = deadline;
            next = free;
        }
        free = NONE;
        ++pending;
    }
    void run_first() {
        Place& first = places[next];
        const Call call = first.call;
        void* const self = first.self;
        const uint8_t touches = first.touches, outer = g_touches.running;
        first.at = at = NEVER;
        free = next;
        if (--pending) find_first();
        const bool counts = (outer | touches) != TOUCH_NONE;
        if (counts) {
            g_touches.add(outer);
            g_touches.running = touches;
        }
        call(self);
        if (counts) {
            g_touches.add(touches);
            g_touches.running = outer;
        }
    }

private:
    static constexpr uint64_t NEVER = ~0ULL;
    static constexpr size_t NONE = ~size_t{0};
    struct Place {
        uint64_t at = NEVER;
        uint64_t turn = 0;
        Call call = nullptr;
        void* self = nullptr;
        uint8_t touches = TOUCH_ANY;
    };
    std::vector<Place> places;
    uint64_t at = NEVER;
    size_t next = 0;
    size_t free = NONE;  // the place of the function that ran last
    size_t pending = 0;

    [[gnu::noinline]] void find_first() {
        uint64_t turn = 0;
        size_t i = 0;
        for (const Place& p : places) {
            if (p.at < at || (p.at == at && p.turn < turn)) {
                at = p.at;
                turn = p.turn;
                next = i;
            }
            ++i;
        }
    }
    [[gnu::noinline]] size_t find_free() {
        size_t i = 0;
        while (i < places.size() && places[i].at != NEVER) ++i;
        if (i == places.size()) places.emplace_back();
        return i;
    }
};

// A process that wakes at a point in time.
struct VTimed {
    VCoroHandle process;
    uint64_t turn = 0;

    bool empty() const noexcept { return !process.slot; }
    bool dead() const { return process.dead(); }
};

// Entries by deadline and then in the order they were added. The first one stays
// outside the map, so a design with one waiting process never touches the map.
struct VTimedQueue {
    bool empty() const noexcept { return first.empty() && rest.empty(); }
    size_t size() const noexcept { return rest.size() + (first.empty() ? 0 : 1); }
    // Deadline of the first entry, be it one of a killed process, or the largest time if there is none.
    uint64_t next_at() const noexcept { return at; }
    uint64_t next_turn() const noexcept { return first.empty() ? rest.begin()->second.turn : first.turn; }
    bool due(uint64_t now) const noexcept { return at <= now && !empty(); }
    // Whether exactly one entry is due, and the process of the first one lives.
    bool one_due(uint64_t now) const { return at <= now && (rest.empty() || rest.begin()->first > now) && !first.dead(); }
    bool first_lives() const { return !first.dead(); }

    void add(uint64_t deadline, VTimed&& h) {
        if (empty()) {
            at = deadline;
            first = std::move(h);
            return;
        }
        if (size() >= sweep_at) sweep();
        if (deadline >= at && !empty()) {
            insert(rest.upper_bound(deadline), deadline, std::move(h));
            return;
        }
        // The old first one still precedes everything in the map with the same deadline.
        if (!first.empty()) insert(rest.begin(), at, std::move(first));
        at = deadline;
        first = std::move(h);
    }

    VTimed pop() {
        VTimed h = std::move(first);
        if (h.empty()) {
            auto node = rest.extract(rest.begin());
            h = std::move(node.mapped());
            spare = std::move(node);
        }
        at = rest.empty() ? ~0ULL : rest.begin()->first;
        return h;
    }

    void prune_killed() {
        if (first.dead() && !empty()) drop_killed();
    }

    // Deadline of the first live entry, or the largest time if there is none.
    uint64_t next_live() const {
        if (!first.dead()) return at;
        for (const auto& [deadline, h] : rest) {
            if (!h.dead()) return deadline;
        }
        return ~0ULL;
    }

private:
    void drop_killed() {
        while (!empty() && (first.empty() ? rest.begin()->second : first).dead()) pop();
    }

    using Map = std::multimap<uint64_t, VTimed>;
    VTimed first;
    Map rest;
    uint64_t at = ~0ULL;
    Map::node_type spare;  // the last node taken out, for the next insertion
    size_t sweep_at = 64;

    void insert(Map::iterator before, uint64_t deadline, VTimed&& h) {
        if (spare.empty()) {
            rest.emplace_hint(before, deadline, std::move(h));
        } else {
            spare.key() = deadline;
            spare.mapped() = std::move(h);
            rest.insert(before, std::move(spare));
        }
    }

    // A killed `#delay` would otherwise hold its process until the deadline passes, so a loop that
    // disables a long timeout grows by one process per iteration. Same policy as VWaitList.
    void sweep() {
        std::vector<VTimed> dead;
        for (auto it = rest.begin(); it != rest.end();) {
            if (!it->second.dead()) { ++it; continue; }
            dead.push_back(std::move(it->second));
            it = rest.erase(it);
        }
        if (first.empty()) at = rest.empty() ? ~0ULL : rest.begin()->first;
        sweep_at = std::max<size_t>(64, size() * 2);
        // Releasing a waiter can run destructors that reach this queue, so `dead` goes last.
    }
};

struct VDelaySched {
    VTimedQueue timed;
    VTimedCalls calls;
    uint64_t turns = 0;  // of `timed` and `calls` together
    VResumeBatch batches;
    std::multimap<uint64_t, std::function<void()>> timed_events;
    std::vector<VCoroHandle> deferred;
    std::vector<VCoroHandle> zero_delay;
    std::vector<std::function<void()>> nba_events;
    struct VDynTrigger {
        std::function<bool()> poll;
        VCoroHandle waiter;
    };
    std::vector<VDynTrigger> dyn_trigs;
    std::vector<VCoroHandle> dyn_ready;
    // Set by whatever queues something to run at the present time, here or in a trigger of the model. The model
    // clears it when it finds every such queue empty, so between two events one test answers for all of them.
    bool busy = true;
    bool clearing = false;

    struct ActiveAwaitable {
        VDelaySched& sched;
        std::shared_ptr<VProc> proc;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if (sched.clearing || (proc && proc->state == VProc::KILLED)) {
                return false;
            }
            sched.busy = true;
            sched.deferred.emplace_back(h, std::move(proc));
            return true;
        }
        void await_resume() const noexcept {}
    };

    template <class Proc> struct DelayAwaitable {
        VDelaySched& sched;
        uint64_t deadline;
        bool is_zero;
        Proc proc;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if (sched.clearing || (proc && proc->state == VProc::KILLED)) {
                return false;
            }
            if (is_zero) {
                sched.busy = true;
                sched.zero_delay.emplace_back(h, wait_owner(std::move(proc)));
            } else if constexpr (std::is_pointer_v<Proc>) sched.timed.add(deadline, VTimed{VCoroHandle::wait_again(h, proc), sched.turns++});
            else sched.timed.add(deadline, VTimed{VCoroHandle{h, wait_owner(std::move(proc))}, sched.turns++});
            return true;
        }
        void await_resume() const noexcept {}
    };

    ActiveAwaitable defer_active(std::shared_ptr<VProc> p) {
        return ActiveAwaitable{*this, std::move(p)};
    }

    DelayAwaitable<std::shared_ptr<VProc>> delay(uint64_t now, uint64_t ticks, std::shared_ptr<VProc> p) {
        return {*this, now + ticks, ticks == 0, std::move(p)};
    }
    DelayAwaitable<VProc*> delay(uint64_t now, uint64_t ticks, VProc* p) {
        return {*this, now + ticks, ticks == 0, p};
    }

    // Calls fn(self) after `ticks` (more than 0), in turn with the processes that wake at that time.
    // To repeat, fn calls this again. The caller keeps `self` alive until then or until clear().
    void call_after(uint64_t now, uint64_t ticks, VTimedCalls::Call fn, void* self, uint8_t touches = TOUCH_ANY) {
        if (!clearing) calls.add(now + ticks, turns++, fn, self, touches);
    }

    void defer_handle(VCoroHandle&& h) {
        if (clearing || h.dead()) return;
        busy = true;
        deferred.emplace_back(std::move(h));
    }

    void enqueue_kill_unwind(std::coroutine_handle<> c, std::shared_ptr<VProc> p) {
        if (clearing || !c) {
            if (c) c.destroy();
            return;
        }
        VCoroHandle h;
        h.slot = VSlotRef::make(c, std::move(p));
        busy = true;
        deferred.emplace_back(std::move(h));
    }

    bool resume_deferred() { return batches.run(deferred); }

    bool resume_zero() { return batches.run(zero_delay); }

    bool resume_nba_events() {
        if (nba_events.empty()) return false;
        auto batch = std::move(nba_events);
        nba_events.clear();
        g_touches.add(TOUCH_ANY);
        for (auto& fn : batch) {
            if (fn) fn();
        }
        return true;
    }

    bool has_timed_at(uint64_t now) {
        timed.prune_killed();
        if (calls.due(now) || timed.due(now)) return true;
        return !timed_events.empty() && timed_events.begin()->first <= now;
    }

    bool resume_timed(uint64_t now) {
        timed.prune_killed();
        bool any = false;
        while (!timed_events.empty() && timed_events.begin()->first <= now) {
            auto it = timed_events.begin();
            auto fn = std::move(it->second);
            timed_events.erase(it);
            if (fn) { g_touches.add(TOUCH_ANY); fn(); any = true; }
        }
        for (;;) {
            const bool process = timed.due(now);
            if (calls.due(now) && (!process || calls.before(timed.next_at(), timed.next_turn()))) {
                calls.run_first();
                any = true;
            } else if (process) {
                any |= timed.pop().process.resume_waiting();
            } else {
                return any;
            }
        }
    }

    // Whether clocks are all that moves now: a function is due, and nothing else is due, queued or polled for a change.
    bool clock_alone(uint64_t now) const {
        return !busy && calls.next_at() <= now && timed.next_at() > now && dyn_trigs.empty() && timed_events.empty();
    }
    // After clock_alone().
    [[gnu::always_inline]] inline void run_clocks(uint64_t now) {
        calls.run_first();
        while (calls.next_at() <= now) [[unlikely]] calls.run_first();
    }

    // Whether one process that waited for this time is all that moves now.
    bool process_alone(uint64_t now) const {
        return !busy && timed.one_due(now) && calls.next_at() > now && dyn_trigs.empty() && timed_events.empty();
    }
    // After process_alone().
    [[gnu::always_inline]] inline void run_process() { timed.pop().process.resume_waiting(); }

    bool has_active() const {
        for (const auto& h : deferred) if (!h.empty()) return true;
        return false;
    }

    bool has_zero() const {
        for (const auto& h : zero_delay) if (!h.dead()) return true;
        return false;
    }

    uint64_t next_time(uint64_t now) const {
        if (!busy && timed_events.empty()) {
            if (calls.next_at() < timed.next_at()) return calls.next_at();
            if (timed.first_lives()) return timed.next_at();
        }
        return next_time_of_any(now);
    }
    uint64_t next_time_of_any(uint64_t now) const {
        if (busy && (has_active() || has_zero() || !nba_events.empty())) return now;
        uint64_t best = std::min(calls.next_at(), timed.next_live());
        if (!timed_events.empty()) best = std::min(best, timed_events.begin()->first);
        return best;
    }

    struct DynTriggerAwaitable {
        VDelaySched& s;
        std::shared_ptr<VProc> proc;
        std::function<bool()> poll;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if (s.clearing || (proc && proc->state == VProc::KILLED)) {
                return false;
            }
            s.dyn_trigs.push_back(VDynTrigger{std::move(poll), VCoroHandle{h, std::move(proc)}});
            return true;
        }
        void await_resume() const noexcept {}
    };

    DynTriggerAwaitable await_dyn_trigger(std::shared_ptr<VProc> p, std::function<bool()> poll) {
        return DynTriggerAwaitable{*this, std::move(p), std::move(poll)};
    }

    void check_dyn_triggers() {
        if (!dyn_trigs.empty()) poll_dyn_triggers();
    }

    void poll_dyn_triggers() {
        auto batch = std::move(dyn_trigs);
        dyn_trigs.clear();
        for (auto& dt : batch) {
            if (dt.waiter.dead()) continue;
            if (dt.poll && dt.poll()) {
                busy = true;
                dyn_ready.push_back(std::move(dt.waiter));
            } else if (!dt.waiter.dead()) {
                dyn_trigs.push_back(std::move(dt));
            }
        }
    }

    bool resume_dyn_triggers() { return batches.run(dyn_ready); }

    bool queues_empty() const { return deferred.empty() && zero_delay.empty() && dyn_ready.empty() && nba_events.empty(); }

    void clear() {
        clearing = true;
        for (;;) {
            if (deferred.empty() && zero_delay.empty() && timed.empty() && calls.empty() &&
                timed_events.empty() && nba_events.empty() &&
                dyn_trigs.empty() && dyn_ready.empty()) break;
            auto d = std::move(deferred); deferred.clear();
            auto z = std::move(zero_delay); zero_delay.clear();
            auto t = std::exchange(timed, {});
            calls = {};
            auto te = std::move(timed_events); timed_events.clear();
            auto ne = std::move(nba_events); nba_events.clear();
            auto dt = std::move(dyn_trigs); dyn_trigs.clear();
            auto dr = std::move(dyn_ready); dyn_ready.clear();
        }
        clearing = false;
    }
};

// The stores of `target <= #delay value;`, in the order in which they were made, one batch for each time they are due.
class LateStores {
public:
    using Put = void (*)(void* self, const std::byte* entry, std::vector<std::string>& texts);

    class Batch {
    public:
        template <class T> void add(Put put, const T& entry) {
            static_assert(std::is_trivially_copyable_v<T>);
            constexpr size_t size = (sizeof(T) + 7) & ~size_t{7};
            if (bytes_.size() - used_ < sizeof(Head) + size) bytes_.resize(2 * bytes_.size() + sizeof(Head) + size);
            const Head head{put, size};
            std::memcpy(bytes_.data() + used_, &head, sizeof head);
            std::memcpy(bytes_.data() + used_ + sizeof head, &entry, sizeof entry);
            used_ += sizeof head + size;
        }
        size_t keep(std::string text) {
            texts_.push_back(std::move(text));
            return texts_.size() - 1;
        }

    private:
        friend class LateStores;
        struct Head {
            Put put;
            size_t size;
        };
        uint64_t due_ = 0;
        size_t used_ = 0;
        std::vector<std::byte> bytes_;
        std::vector<std::string> texts_;
    };

    // The batch that is due in `ticks` (more than 0). A new one makes the scheduler call `fire` then.
    Batch& at(uint64_t now, uint64_t ticks, VDelaySched& sched, VTimedCalls::Call fire, void* self) {
        const uint64_t due = now + ticks;
        return last_ && last_->due_ == due ? *last_ : find(due, now, ticks, sched, fire, self);
    }

    // Makes the stores of the batch that is due first.
    void run(void* self) {
        if (open_.empty()) return;
        last_ = nullptr;
        std::unique_ptr<Batch> batch = std::move(open_.front());
        open_.erase(open_.begin());
        for (size_t p = 0; p < batch->used_;) {
            Batch::Head head;
            std::memcpy(&head, batch->bytes_.data() + p, sizeof head);
            p += sizeof head;
            head.put(self, batch->bytes_.data() + p, batch->texts_);
            p += head.size;
        }
        batch->used_ = 0;
        batch->texts_.clear();
        free_.push_back(std::move(batch));
    }

private:
    Batch& find(uint64_t due, uint64_t now, uint64_t ticks, VDelaySched& sched, VTimedCalls::Call fire, void* self) {
        size_t place = open_.size();
        while (place && open_[place - 1]->due_ > due) --place;
        if (place && open_[place - 1]->due_ == due) return *(last_ = open_[place - 1].get());
        std::unique_ptr<Batch> batch;
        if (free_.empty()) batch = std::make_unique<Batch>();
        else {
            batch = std::move(free_.back());
            free_.pop_back();
        }
        last_ = batch.get();
        last_->due_ = due;
        sched.call_after(now, ticks, fire, self, TOUCH_NONE);
        open_.insert(open_.begin() + static_cast<std::ptrdiff_t>(place), std::move(batch));
        return *last_;
    }

    std::vector<std::unique_ptr<Batch>> open_; // The one that is due first is in front
    std::vector<std::unique_ptr<Batch>> free_;
    Batch* last_ = nullptr; // The open batch that was asked for last
};

// Trivially copyable pointer+width view for SystemVerilog `ref` / `const ref`
// scalar task arguments across coroutine suspension boundaries.
struct VScalarRef {
    // Zero bytes with a non-null pointer denotes a call-local element view.
    struct View { VScalarRef (*resolve)(View*) noexcept; };
    // No scalar storage uses three bytes. Use that tag for a live window
    // into another scalar, which may itself be a forwarded reference.
    static constexpr size_t field_tag = 3;
    struct Field {
        uint64_t (*read)(const Field*);
        void (*write)(Field*, uint64_t);
    };
    void* ptr = nullptr;
    size_t bytes = 0;

    template <class T>
    static VScalarRef of(T& v) noexcept {
        return VScalarRef{const_cast<std::remove_cv_t<T>*>(&v), sizeof(T)};
    }

    uint64_t load() const noexcept {
        if (!ptr) return 0ULL;
        switch (bytes) {
            case 1: return static_cast<uint64_t>(*reinterpret_cast<const uint8_t*>(ptr));
            case 2: return static_cast<uint64_t>(*reinterpret_cast<const uint16_t*>(ptr));
            case 4: return static_cast<uint64_t>(*reinterpret_cast<const uint32_t*>(ptr));
            case 8: return *reinterpret_cast<const uint64_t*>(ptr);
            case field_tag: return static_cast<Field*>(ptr)->read(static_cast<Field*>(ptr));
            case 0: return static_cast<View*>(ptr)->resolve(static_cast<View*>(ptr)).load();
            default: return 0ULL;
        }
    }

    void store(uint64_t v) const noexcept {
        if (!ptr) return;
        switch (bytes) {
            case 1: *reinterpret_cast<uint8_t*>(ptr) = static_cast<uint8_t>(v); break;
            case 2: *reinterpret_cast<uint16_t*>(ptr) = static_cast<uint16_t>(v); break;
            case 4: *reinterpret_cast<uint32_t*>(ptr) = static_cast<uint32_t>(v); break;
            case 8: *reinterpret_cast<uint64_t*>(ptr) = v; break;
            case field_tag: static_cast<Field*>(ptr)->write(static_cast<Field*>(ptr), v); break;
            case 0: static_cast<View*>(ptr)->resolve(static_cast<View*>(ptr)).store(v); break;
            default: break;
        }
    }
};

// A wide formal uses the same call-local selector as a narrow one. Resolve
// after evaluating the RHS, since the RHS can itself move the element.
template<class T>
struct VWideRef {
    VScalarRef binding;
    struct Field {
        T (*read)(const Field*);
        void (*write)(Field*, const T&);
    };
    Field* field() const noexcept {
        return binding.bytes == VScalarRef::field_tag ? static_cast<Field*>(binding.ptr) : nullptr;
    }

    T* get() const noexcept {
        auto value = binding;
        if (value.ptr && !value.bytes) {
            auto* view = static_cast<VScalarRef::View*>(value.ptr);
            value = view->resolve(view);
        }
        return value.bytes == sizeof(T) ? static_cast<T*>(value.ptr) : nullptr;
    }
    T load() const {
        if (auto* f = field()) return f->read(f);
        if (auto* p = get()) return *p;
        return {};
    }
    void store(const T& value) const {
        if (auto* f = field()) f->write(f, value);
        else if (auto* p = get()) *p = value;
    }
    void set_u64(int64_t lo, unsigned width, uint64_t value) const {
        if (auto* p = get()) p->set_u64(lo, width, value);
        else if (field()) {
            auto part = load();
            part.set_u64(lo, width, value);
            store(part);
        }
    }
    template<class Part>
    void set_wide(int64_t lo, const Part& value) const {
        if (auto* p = get()) p->set_wide(lo, value);
        else if (field()) {
            auto part = load();
            part.set_wide(lo, value);
            store(part);
        }
    }
};

// A wide member is not necessarily aligned to a word. Read it from the
// live parent and limit every write to the declared width of the member.
template<unsigned W, class Parent, class T = decltype(std::declval<Parent>().load().template extract<W>(0))>
struct VWideField : VWideRef<T>::Field {
    using Field = typename VWideRef<T>::Field;
    Parent parent;
    int64_t lo;
    VWideField(Parent p, int64_t offset) : Field{read_field, write_field}, parent(p), lo(offset) {}
    VScalarRef ref() noexcept { return {static_cast<Field*>(this), VScalarRef::field_tag}; }
    static T read_field(const Field* base) {
        const auto& f = *static_cast<const VWideField*>(base);
        return f.parent.load().template extract<W>(f.lo);
    }
    static void write_field(Field* base, const T& value) {
        auto& f = *static_cast<VWideField*>(base);
        f.parent.set_wide(f.lo, value);
    }
};

// Keep the selector, never a copy of the containing word. A write through
// another alias between accesses must survive the read-modify-write.
template<class Parent>
struct VPackedField : VScalarRef::Field {
    Parent parent;
    int64_t lo;
    unsigned width;

    VPackedField(Parent p, int64_t offset, unsigned bits)
        : Field{read_field, write_field}, parent(p), lo(offset), width(bits) {}
    VScalarRef ref() noexcept { return {static_cast<Field*>(this), VScalarRef::field_tag}; }
    uint64_t mask() const { return width == 64 ? ~uint64_t{} : (uint64_t{1} << width) - 1; }
    static uint64_t read_field(const Field* base) {
        const auto& f = *static_cast<const VPackedField*>(base);
        if constexpr (std::is_same_v<Parent, VScalarRef>)
            return (f.parent.load() >> f.lo) & f.mask();
        else return f.parent.load().extract_u64(f.lo, f.width);
    }
    static void write_field(Field* base, uint64_t value) {
        auto& f = *static_cast<VPackedField*>(base);
        if constexpr (std::is_same_v<Parent, VScalarRef>) {
            const auto bits = f.mask() << f.lo;
            f.parent.store((f.parent.load() & ~bits) | ((value << f.lo) & bits));
        } else f.parent.set_u64(f.lo, f.width, value);
    }
};

// std::map preserves other nodes on insertion and deletion. Track the
// bound node until it is erased, even when its allocator reuses the slot.
template<class Map>
struct VMapRef : VScalarRef::View {
    using Key = typename Map::key_type;
    inline static thread_local VMapRef* top = nullptr;
    VMapRef* previous = top;
    Map& map;
    Key key;
    uintptr_t identity;
    VMapRef(Map& m, Key k)
        : View{resolve_entry}, map(m), key(std::move(k)), identity(reinterpret_cast<uintptr_t>(&m[key])) { top = this; }
    VMapRef(const VMapRef&) = delete;
    VMapRef& operator=(const VMapRef&) = delete;
    ~VMapRef() { top = previous; }
    static VScalarRef resolve_entry(View* base) noexcept {
        auto& v = *static_cast<VMapRef*>(base);
        if (v.identity) {
            auto it = v.map.find(v.key);
            if (it != v.map.end() && reinterpret_cast<uintptr_t>(&it->second) == v.identity)
                return VScalarRef::of(it->second);
            v.identity = 0;
        }
        return {};
    }
    VScalarRef ref() noexcept { return {static_cast<View*>(this), 0}; }
    static Map& retire(Map& m, const Key* key = nullptr) {
        if (!top) return m;
        auto it = key ? m.find(*key) : m.end();
        if (key && it == m.end()) return m;
        for (auto* v = top; v; v = v->previous)
            if (&v->map == &m && (!key || v->identity == reinterpret_cast<uintptr_t>(&it->second))) v->identity = 0;
        return m;
    }
};

// Middle edits of a deque may move either side of the edit. The same
// address can then name a different element. Only ordinary calls with
// element references need watches, scoped to their calling thread.
struct VQueueEdit {
    const void* queue;
    size_t index;
    enum Kind { Insert, Erase, Clear } kind;
};

struct VQueueWatch {
    inline static thread_local VQueueWatch* top = nullptr;
    VQueueWatch* previous = top;
    VScalarRef::View* view;
    void (*prepare)(VScalarRef::View*, const VQueueEdit&);

    template<class T>
    explicit VQueueWatch(T& v) noexcept : view(&v), prepare([](VScalarRef::View* base, const VQueueEdit& edit) {
        auto& path = *static_cast<T*>(base);
        path.template find<0>(path.root, &edit);
    }) { top = this; }
    VQueueWatch(const VQueueWatch&) = delete;
    VQueueWatch& operator=(const VQueueWatch&) = delete;
    ~VQueueWatch() { top = previous; }

    template<class F>
    static void apply(const VQueueEdit& edit, F operation) {
        for (auto* w = top; w; w = w->previous) w->prepare(w->view, edit);
        operation();
        // Establish the new identities before the next operation. A later
        // push_front may shift the selected element again before its first read.
        for (auto* w = top; w; w = w->previous) w->view->resolve(w->view);
    }
};

// An ordinary call owns this view until return, including nested calls.
// Never dereference a cached element pointer. A deque can shift an existing
// element on push_front/pop_front, and an entire dynamic row can disappear.
template<class Root, size_t Rank>
struct VElementRef : VScalarRef::View {
    Root& root;
    std::array<size_t, Rank> indices;
    std::array<uintptr_t, Rank> identities{};
    bool live = true;

    static VScalarRef resolve_element(View* self) noexcept {
        auto& view = *static_cast<VElementRef*>(self);
        return view.template find<0>(view.root);
    }

    VElementRef(Root& r, std::array<size_t, Rank> path)
        : View{resolve_element}, root(r), indices(path) { find<0>(root); }

    VScalarRef ref() noexcept { return {static_cast<View*>(this), 0}; }

    template<size_t I, class C>
    VScalarRef find(C& c, const VQueueEdit* edit = nullptr) noexcept {
        if (!live) return {};
        auto& i = indices[I];
        auto& identity = identities[I];
        const auto matches = [&](size_t pos) {
            return pos < c.size() && (!identity || reinterpret_cast<uintptr_t>(&c[pos]) == identity);
        };
        if (!matches(i)) {
            // End insertions and removals on a deque preserve references.
            if constexpr (requires { c.pop_front(); }) {
                if (identity) for (i = 0; i < c.size() && !matches(i); ++i) {}
            }
            if (!matches(i)) { live = false; return {}; }
        }
        if (!identity) identity = reinterpret_cast<uintptr_t>(&c[i]);
        VScalarRef value;
        if constexpr (I + 1 == Rank) value = VScalarRef::of(c[i]);
        else value = find<I + 1>(c[i], edit);
        if constexpr (requires { c.pop_front(); }) {
            if (edit && edit->queue == &c && live) {
                if (edit->kind == VQueueEdit::Clear || (edit->kind == VQueueEdit::Erase && i == edit->index))
                    live = false;
                else {
                    if (edit->kind == VQueueEdit::Insert && i >= edit->index) ++i;
                    if (edit->kind == VQueueEdit::Erase && i > edit->index) --i;
                    std::fill(identities.begin() + I, identities.end(), uintptr_t{});
                }
            }
        }
        return value;
    }

    template<class C = Root, size_t Remaining = Rank>
    static constexpr bool contains_queue() {
        if constexpr (requires(C& c) { c.pop_front(); }) return true;
        else if constexpr (Remaining > 1) return contains_queue<typename C::value_type, Remaining - 1>();
        else return false;
    }
};

template<bool Edits, class T>
inline auto watch_queue(T& path) {
    if constexpr (Edits && T::contains_queue()) return VQueueWatch(path);
    else return 0;
}

struct VTriggerSched {
    VWaitList waiting;
    std::vector<VCoroHandle> ready_q;
    VResumeBatch batches;
    VDelaySched* sched = nullptr; // Learns that something is ready
    uint64_t last_fire_time = ~uint64_t{0};

    template <class Proc> struct TriggerAwaitable {
        VTriggerSched& s;
        Proc proc;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if (proc && proc->state == VProc::KILLED) {
                return false;
            }
            s.waiting.add(VCoroHandle{h, wait_owner(std::move(proc))});
            return true;
        }
        void await_resume() const noexcept {}
    };

    TriggerAwaitable<std::shared_ptr<VProc>> await_trigger(std::shared_ptr<VProc> p) {
        return {*this, std::move(p)};
    }
    TriggerAwaitable<VProc*> await_trigger(VProc* p) { return {*this, p}; }

    // The wait of a loop that does nothing else, see VCoroSlot::stays. `stays` must stay in place while the process waits.
    template <class Stays> struct LoopAwaitable {
        VTriggerSched& s;
        VProc* proc;
        Stays& stays;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if (proc && proc->state == VProc::KILLED) return false;
            VCoroHandle handle{h, wait_owner(proc)};
            handle.slot->stays = [](void* loop, bool changed) -> bool { return (*static_cast<Stays*>(loop))(changed); };
            handle.slot->loop = &stays;
            s.waiting.add(std::move(handle));
            return true;
        }
        void await_resume() const noexcept {}
    };
    template <class Stays> LoopAwaitable<Stays> await_loop(VProc* p, Stays& stays) { return {*this, p, stays}; }

    void fire(uint64_t now = ~uint64_t{0}) {
        if (now != ~uint64_t{0}) last_fire_time = now;
        if (waiting.empty()) return;
        if (sched) sched->busy = true;
        waiting.move_live_to(ready_q);
    }

    bool resume_ready() { return batches.run(ready_q, &waiting); }

    void clear() {
        auto w = waiting.take();
        auto r = std::move(ready_q); ready_q.clear();
    }
};

// Processes on `wait (condition)`. All of them look at their condition again after each step. One that hands over a
// function for it is resumed only when that holds, since otherwise it would wait again at once.
struct VWaitSched {
    struct Waiter {
        VCoroHandle process;
        bool (*holds)(const void*) = nullptr;
        const void* condition = nullptr; // Lives in the suspended coroutine

        bool may_run() const {
            const auto* slot = process.slot.get();
            if (!holds || !slot || !slot->coro || !slot->proc || slot->proc->state != VProc::WAITING) return true;
            return slot->proc->owner()->state == VProc::SUSPENDED || holds(condition);
        }
    };
    std::vector<Waiter> waiting;
    std::vector<Waiter> storage;

    struct WaitAwaitable {
        VWaitSched& s;
        std::shared_ptr<VProc> proc;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if (proc && proc->state == VProc::KILLED) {
                return false;
            }
            s.waiting.push_back({VCoroHandle{h, std::move(proc)}});
            return true;
        }
        void await_resume() const noexcept {}
    };
    template <class Condition> struct ConditionAwaitable {
        VWaitSched& s;
        VProc* proc;
        const Condition& condition;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if (proc && proc->state == VProc::KILLED) return false;
            s.waiting.push_back({VCoroHandle{h, wait_owner(proc)}, [](const void* c) -> bool { return (*static_cast<const Condition*>(c))(); }, &condition});
            return true;
        }
        void await_resume() const noexcept {}
    };

    WaitAwaitable await_poll(std::shared_ptr<VProc> p) {
        return WaitAwaitable{*this, std::move(p)};
    }
    // The condition must stay in place while the process waits, and calling it must change nothing.
    template <class Condition> ConditionAwaitable<Condition> await_until(VProc* p, const Condition& condition) {
        return {*this, p, condition};
    }

    size_t first_to_run() const {
        size_t n = 0;
        while (n < waiting.size() && !waiting[n].may_run()) ++n;
        return n;
    }
    bool any_to_run() const { return first_to_run() != waiting.size(); }

    bool resume_all() {
        const size_t first = first_to_run();
        if (first == waiting.size()) return false;
        bool any = false;
        auto batch = std::move(storage);
        batch.assign(std::make_move_iterator(waiting.begin() + static_cast<std::ptrdiff_t>(first)), std::make_move_iterator(waiting.end()));
        waiting.resize(first);
        for (size_t n = 0; n < batch.size(); ++n) {
            if (n == 0 || batch[n].may_run()) any |= batch[n].process.resume();
            else waiting.push_back(std::move(batch[n]));
        }
        batch.clear();
        if (batch.capacity() > storage.capacity()) storage.swap(batch);
        return any;
    }

    void clear() {
        auto w = std::move(waiting); waiting.clear();
    }
};

struct VForkSyncState {
    size_t counter = 0;
    VCoroHandle susp;
    VDelaySched* sched = nullptr;
    bool inited = false;

    void done() {
        if (!inited || counter == 0) return;
        --counter;
        if (counter == 0 && !susp.empty()) {
            VCoroHandle h = std::move(susp);
            if (sched) sched->defer_handle(std::move(h));
        }
    }
};

inline void VProc::notify_done() {
    if (done_notified) return;
    done_notified = true;
    suspended_hold.reset();
    auto syncs = std::move(on_done_syncs);
    on_done_syncs.clear();
    for (auto& st : syncs) {
        if (st) st->done();
    }
    auto waiters = std::move(on_done_waiters);
    on_done_waiters.clear();
    for (auto& sl : waiters) {
        if (!sl || !sl->coro) continue;
        VDelaySched* ds = (sl->proc && sl->proc->sched) ? sl->proc->sched : sched;
        VCoroHandle h;
        h.slot = std::move(sl);
        if (ds && !ds->clearing) ds->defer_handle(std::move(h));
    }
}

inline void VProc::finish() {
    if (state != KILLED && state != FINISHED) state = FINISHED;
    notify_done();
}

inline void VProc::resume() {
    if (state != SUSPENDED) return;
    state = WAITING;
    if (suspended_hold) {
        auto sl = std::move(suspended_hold);
        suspended_hold.reset();
        VCoroHandle h;
        h.slot = std::move(sl);
        if (sched && !sched->clearing && !h.dead()) {
            sched->defer_handle(std::move(h));
        }
    }
}

inline void VProc::kill_tree() {
    auto subs = std::move(children);
    children.clear();
    for (auto& c : subs) {
        if (c) c->kill_tree();
    }
    if (state != KILLED && state != FINISHED) state = KILLED;
    auto hold = std::move(suspended_hold);
    suspended_hold.reset();
    notify_done();
    if (auto sl = hold ? std::move(hold) : suspended_slot.lock()) {
        suspended_slot.reset();
        if (sl->coro) {
            auto c = std::exchange(sl->coro, nullptr);
            if (sched && !sched->clearing) {
                sched->enqueue_kill_unwind(c, shared_from_this());
            } else {
                c.destroy();
            }
        }
    }
}

struct VForkSync {
    std::shared_ptr<VForkSyncState> state{std::make_shared<VForkSyncState>()};

    void init(size_t count, std::shared_ptr<VProc> parent, VDelaySched* sched) {
        (void)parent;
        state->counter = count;
        state->sched = sched;
        state->inited = true;
        state->susp = VCoroHandle{};
    }

    void watch(const std::shared_ptr<VProc>& child) {
        if (!child || child->is_dead()) {
            state->done();
            return;
        }
        child->on_done_syncs.push_back(state);
    }

    struct JoinAwaitable {
        std::shared_ptr<VForkSyncState> state;
        std::shared_ptr<VProc> parent;
        bool await_ready() const noexcept { return !state || state->counter == 0; }
        bool await_suspend(std::coroutine_handle<> h) {
            if (!state || state->counter == 0 ||
                (state->sched && state->sched->clearing) ||
                (parent && parent->state == VProc::KILLED)) {
                return false;
            }
            state->susp = VCoroHandle{h, std::move(parent)};
            return true;
        }
        void await_resume() const noexcept {}
    };

    JoinAwaitable join(std::shared_ptr<VProc> parent) {
        return JoinAwaitable{state, std::move(parent)};
    }
};

struct VDisableQueue {
    std::vector<std::shared_ptr<VProc>> procs;

    void add(const std::shared_ptr<VProc>& p) {
        std::erase_if(procs, [](const std::shared_ptr<VProc>& sp) {
            return !sp || (sp->is_dead() && !sp->has_live_descendant());
        });
        if (p) procs.push_back(p);
    }

    void disable_all() {
        auto batch = std::move(procs);
        procs.clear();
        for (const auto& sp : batch) {
            if (sp && (!sp->is_dead() || sp->has_live_descendant())) sp->kill_tree();
        }
    }

    void clear() { procs.clear(); }
};

struct VEventObserver {
    virtual ~VEventObserver() = default;
    virtual void on_trigger(const void* ev_state) = 0;
};

struct VEventState {
    uint64_t gen = 0;
    uint64_t triggered_at = ~0ULL;
    bool has_triggered = false;
    VWaitList waiters;
    std::vector<std::weak_ptr<VEventObserver>> observers;
};

struct VEvent {
    std::shared_ptr<VEventState> st{std::make_shared<VEventState>()};

    static VEvent null_event() {
        VEvent e;
        e.st.reset();
        return e;
    }

    bool operator==(const VEvent& o) const noexcept { return st == o.st; }
    bool operator!=(const VEvent& o) const noexcept { return st != o.st; }
    bool is_null() const noexcept { return !st; }

    uint64_t gen() const noexcept { return st ? st->gen : 0ULL; }
    bool triggered(uint64_t now) const noexcept { return st && st->has_triggered && st->triggered_at == now; }

    void trigger(uint64_t now, VDelaySched* sched) {
        if (!st) return;
        ++st->gen;
        st->has_triggered = true;
        st->triggered_at = now;
        std::vector<VCoroHandle> dropped;
        if (sched && !sched->clearing) {
            sched->busy = true;
            st->waiters.move_live_to(sched->deferred);
        } else dropped = st->waiters.take();
        auto obs = st->observers;
        std::erase_if(st->observers, [](const std::weak_ptr<VEventObserver>& w) { return w.expired(); });
        for (const auto& wo : obs) {
            if (auto locked = wo.lock()) locked->on_trigger(st.get());
        }
    }

    void nbtrigger(uint64_t now, uint64_t delay_ticks, VDelaySched* sched) {
        auto s = st;
        if (!s || !sched || sched->clearing) return;
        if (delay_ticks == 0) {
            sched->busy = true;
            sched->nba_events.push_back([s, now, sched]() { VEvent{s}.trigger(now, sched); });
        } else {
            const uint64_t tgt = now + delay_ticks;
            sched->timed_events.emplace(tgt, [s, tgt, sched]() { VEvent{s}.trigger(tgt, sched); });
        }
    }

    struct Awaitable {
        std::shared_ptr<VEventState> st;
        std::shared_ptr<VProc> proc;
        VDelaySched* sched;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if ((sched && sched->clearing) || (proc && proc->state == VProc::KILLED)) return false;
            if (!st) {
                if (sched) sched->dyn_trigs.push_back({[]() { return false; }, VCoroHandle{h, std::move(proc)}});
                return sched != nullptr;
            }
            st->waiters.add(VCoroHandle{h, std::move(proc)});
            return true;
        }
        void await_resume() const noexcept {}
    };

    Awaitable await_trigger(std::shared_ptr<VProc> proc, VDelaySched* sched) const {
        return Awaitable{st, std::move(proc), sched};
    }
};

struct VWaitOrderState : VEventObserver {
    std::vector<std::shared_ptr<VEventState>> evs;
    size_t idx = 0;
    bool done = false;
    bool* out_ok = nullptr;
    VDelaySched* sched = nullptr;
    VCoroHandle waiter;

    void on_trigger(const void* raw) override {
        if (done || waiter.dead()) { done = true; return; }
        if (idx >= evs.size()) return;
        if (raw == evs[idx].get()) {
            ++idx;
            if (idx < evs.size()) return;
            if (out_ok) *out_ok = true;
        } else {
            if (out_ok) *out_ok = false;
        }
        done = true;
        if (sched && !sched->clearing) sched->defer_handle(std::move(waiter));
    }
};

struct VWaitOrderAwaitable {
    std::shared_ptr<VWaitOrderState> ws;
    std::shared_ptr<VProc> proc;

    bool await_ready() const noexcept {
        if (!ws || ws->evs.empty()) {
            if (ws && ws->out_ok) *ws->out_ok = true;
            return true;
        }
        return false;
    }
    bool await_suspend(std::coroutine_handle<> h) {
        if (!ws || (ws->sched && ws->sched->clearing) || (proc && proc->state == VProc::KILLED)) return false;
        for (const auto& es : ws->evs) {
            if (!es) {
                if (ws->out_ok) *ws->out_ok = false;
                return false;
            }
        }
        ws->waiter = VCoroHandle{h, std::move(proc)};
        std::vector<const VEventState*> registered;
        for (const auto& es : ws->evs) {
            if (std::find(registered.begin(), registered.end(), es.get()) == registered.end()) {
                registered.push_back(es.get());
                es->observers.push_back(ws);
            }
        }
        return true;
    }
    void await_resume() const noexcept {}
};

inline VWaitOrderAwaitable vsim_wait_order(std::shared_ptr<VProc> proc, VDelaySched* sched,
                                           std::initializer_list<VEvent> evs, bool& out_ok) {
    auto ws = std::make_shared<VWaitOrderState>();
    ws->sched = sched;
    ws->out_ok = &out_ok;
    for (const auto& ev : evs) ws->evs.push_back(ev.st);
    out_ok = false;
    return VWaitOrderAwaitable{std::move(ws), std::move(proc)};
}

struct VSemaphore {
    int64_t keys = 0;
    std::deque<std::pair<int64_t, VCoroHandle>> waiters;

    void init(int64_t k = 0) {
        keys = k > 0 ? k : 0;
        waiters.clear();
    }

    bool try_get(int64_t n = 1) {
        if (n <= 0) return true;
        if (keys >= n) {
            keys -= n;
            return true;
        }
        return false;
    }

    void put(int64_t n = 1, VDelaySched* sched = nullptr) {
        if (n > 0) keys += n;
        while (!waiters.empty()) {
            if (waiters.front().second.dead()) {
                waiters.pop_front();
                continue;
            }
            if (keys < waiters.front().first) break;
            keys -= waiters.front().first;
            VCoroHandle h = std::move(waiters.front().second);
            waiters.pop_front();
            if (sched && !sched->clearing) sched->defer_handle(std::move(h));
        }
    }

    struct GetAwaitable {
        VSemaphore& sem;
        std::shared_ptr<VProc> proc;
        int64_t need;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if ((proc && proc->sched && proc->sched->clearing) || (proc && proc->state == VProc::KILLED)) return false;
            if (need <= 0) return false;
            while (!sem.waiters.empty() && sem.waiters.front().second.dead()) sem.waiters.pop_front();
            if (sem.keys >= need) {
                sem.keys -= need;
                return false;
            }
            sem.waiters.emplace_back(need, VCoroHandle{h, std::move(proc)});
            return true;
        }
        void await_resume() const noexcept {}
    };

    GetAwaitable get(std::shared_ptr<VProc> proc, int64_t n = 1) {
        return GetAwaitable{*this, std::move(proc), n};
    }
};

template <typename T>
struct VMailbox {
    int64_t bound = 0;
    std::deque<T> q;
    std::deque<std::pair<T, VCoroHandle>> put_waiters;
    struct GetWaiter {
        T* dst;
        bool peek;
        VCoroHandle h;
    };
    std::deque<GetWaiter> get_waiters;

    void init(int64_t b = 0) {
        bound = b > 0 ? b : 0;
        q.clear();
        put_waiters.clear();
        get_waiters.clear();
    }

    int64_t num() const noexcept { return static_cast<int64_t>(q.size()); }

    void wake_getters(VDelaySched* sched) {
        while (!q.empty() && !get_waiters.empty()) {
            auto& gw = get_waiters.front();
            if (gw.h.dead()) {
                get_waiters.pop_front();
                continue;
            }
            if (gw.dst) {
                if (gw.peek) *gw.dst = q.front();
                else *gw.dst = std::move(q.front());
            }
            const bool was_peek = gw.peek;
            VCoroHandle h = std::move(gw.h);
            get_waiters.pop_front();
            if (!was_peek) {
                q.pop_front();
                wake_putters(sched);
            }
            if (sched && !sched->clearing) sched->defer_handle(std::move(h));
        }
    }

    void wake_putters(VDelaySched* sched) {
        while (!put_waiters.empty() && (bound == 0 || static_cast<int64_t>(q.size()) < bound)) {
            auto& pw = put_waiters.front();
            if (pw.second.dead()) {
                put_waiters.pop_front();
                continue;
            }
            q.push_back(std::move(pw.first));
            VCoroHandle h = std::move(pw.second);
            put_waiters.pop_front();
            if (sched && !sched->clearing) sched->defer_handle(std::move(h));
            wake_getters(sched);
        }
    }

    bool try_put(T msg, VDelaySched* sched = nullptr) {
        if (bound > 0 && static_cast<int64_t>(q.size()) >= bound) return false;
        q.push_back(std::move(msg));
        wake_getters(sched);
        return true;
    }

    bool try_get(T& dst, VDelaySched* sched = nullptr) {
        if (q.empty()) return false;
        dst = std::move(q.front());
        q.pop_front();
        wake_putters(sched);
        return true;
    }

    bool try_peek(T& dst) const {
        if (q.empty()) return false;
        dst = q.front();
        return true;
    }

    struct PutAwaitable {
        VMailbox& mb;
        std::shared_ptr<VProc> proc;
        T msg;
        VDelaySched* sched;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if ((sched && sched->clearing) || (proc && proc->state == VProc::KILLED)) return false;
            if (mb.bound == 0 || static_cast<int64_t>(mb.q.size()) < mb.bound) {
                mb.q.push_back(std::move(msg));
                mb.wake_getters(sched);
                return false;
            }
            mb.put_waiters.emplace_back(std::move(msg), VCoroHandle{h, std::move(proc)});
            return true;
        }
        void await_resume() const noexcept {}
    };

    struct GetAwaitable {
        VMailbox& mb;
        std::shared_ptr<VProc> proc;
        T* dst;
        VDelaySched* sched;
        bool peek;
        bool await_ready() const noexcept { return false; }
        bool await_suspend(std::coroutine_handle<> h) {
            if ((sched && sched->clearing) || (proc && proc->state == VProc::KILLED)) return false;
            while (!mb.get_waiters.empty() && mb.get_waiters.front().h.dead()) mb.get_waiters.pop_front();
            if (!mb.q.empty()) {
                if (dst) {
                    if (peek) *dst = mb.q.front();
                    else *dst = std::move(mb.q.front());
                }
                if (!peek) {
                    mb.q.pop_front();
                    mb.wake_putters(sched);
                }
                return false;
            }
            mb.get_waiters.push_back(GetWaiter{dst, peek, VCoroHandle{h, std::move(proc)}});
            return true;
        }
        void await_resume() const noexcept {}
    };

    PutAwaitable put(std::shared_ptr<VProc> proc, T msg, VDelaySched* sched) {
        return PutAwaitable{*this, std::move(proc), std::move(msg), sched};
    }

    GetAwaitable get(std::shared_ptr<VProc> proc, T& dst, VDelaySched* sched, bool peek = false) {
        return GetAwaitable{*this, std::move(proc), &dst, sched, peek};
    }
};
#endif

template <unsigned W>
inline uint64_t vsim_stream_rl(uint64_t src, uint32_t slice_w) {
    static_assert(W >= 1u && W <= 64u, "scalar vsim_stream_rl width");
    const uint64_t wmask = (W == 64u) ? ~0ULL : ((1ULL << W) - 1ULL);
    const uint64_t v = src & wmask;
    if (slice_w == 0u || slice_w >= W) return v;
    uint64_t out = 0ULL;
    for (uint32_t src_lo = 0u; src_lo < W;) {
        const uint32_t chunk = (slice_w < W - src_lo) ? slice_w : (W - src_lo);
        const uint32_t dst_lo = W - src_lo - chunk;
        const uint64_t mask = (chunk >= 64u) ? ~0ULL : ((1ULL << chunk) - 1ULL);
        out |= ((v >> src_lo) & mask) << dst_lo;
        src_lo += chunk;
    }
    return out;
}

inline bool sv_udp_match_2state(uint8_t bit, char sym) {
    const uint8_t b = bit & 1u;
    switch (sym) {
        case '0': return b == 0u;
        case '1': return b == 1u;
        case '?': case 'b': case 'B': return true;
        default: return false;
    }
}

} // namespace vsim_rt

// ---------------------------------------------------------------------------------------------------------------
// VPI C API
// ---------------------------------------------------------------------------------------------------------------
#ifdef VELOSIM_VPI_OBJECTS
#include "velosim_vpi_objects.hpp"
#else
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
        // Peel only trailing selects. A scope in the parent name may
        // itself contain brackets, e.g. t.gen[1].bus[2][3].
        std::vector<int32_t> indices;
        for (size_t end = cand.size(); end && cand[end - 1] == ']';) {
            const auto pos = cand.rfind('[', end - 1);
            if (pos == std::string::npos) break;
            int32_t index;
            const char* last = cand.data() + end - 1;
            const auto result = std::from_chars(cand.data() + pos + 1, last, index);
            if (result.ec != std::errc{} || result.ptr != last) break;
            indices.push_back(index);
            auto parent = rt.sig_names.find(cand.substr(0, pos));
            if (parent != rt.sig_names.end()) {
                std::reverse(indices.begin(), indices.end());
                if (auto* bit = rt.select_net(rt.sig_h[parent->second].get(), indices)) return reinterpret_cast<vpiHandle>(bit);
                break;
            }
            end = pos;
        }
        auto m = rt.scope_names.find(cand); if (m != rt.scope_names.end()) return reinterpret_cast<vpiHandle>(rt.scope_h[static_cast<size_t>(m->second)].get());
    }
    return nullptr;
}

inline VS_VPI_EXPORT vpiHandle vpi_handle_by_index(vpiHandle object, PLI_INT32 index) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* h = rt.find(object);
    if (!h) { set_err("invalid handle"); return nullptr; }
    if (h->kind == HK_SIG || h->kind == HK_ROW) return reinterpret_cast<vpiHandle>(rt.select_net(h, {&index, 1}));
    if (h->kind == HK_ARR) {
        const ArrDesc& a = rt.arrs[static_cast<size_t>(h->a)];
        const int64_t k = static_cast<int64_t>(index) - a.lo;
        if (k < 0 || k >= a.depth) return nullptr;
        return reinterpret_cast<vpiHandle>(rt.word(h->a, k));
    }
    return nullptr;
}

inline VS_VPI_EXPORT vpiHandle vpi_handle_by_multi_index(vpiHandle object, PLI_INT32 count, PLI_INT32* indices) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    if (!indices || count <= 0) return nullptr;
    if (count == 1) return vpi_handle_by_index(object, indices[0]);
    H* h = rt.find(object);
    if (!h || (h->kind != HK_SIG && h->kind != HK_ROW) ||
        static_cast<size_t>(count) > Runtime::rank(rt.sigs[h->a]) - h->depth) return nullptr;
    return reinterpret_cast<vpiHandle>(rt.select_net(h, {indices, static_cast<size_t>(count)}));
}

inline VS_VPI_EXPORT vpiHandle vpi_handle(PLI_INT32 relation, vpiHandle object) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* h = rt.find(object);
    if (!h) { set_err("invalid handle"); return nullptr; }
    if (h->kind == HK_NET_BIT || h->kind == HK_ROW) {
        if (relation == vpiParent) return reinterpret_cast<vpiHandle>(h->parent);
        if (relation == vpiIndex) return reinterpret_cast<vpiHandle>(rt.make(HK_RANGE, 0, h->index));
    }
    if (relation == vpiScope || relation == vpiModule) {
        int32_t sc = -1;
        if (h->kind == HK_SIG || h->kind == HK_NET_BIT || h->kind == HK_ROW) sc = rt.sigs[static_cast<size_t>(h->a)].scope;
        else if (h->kind == HK_ARR || h->kind == HK_WORD) sc = rt.arrs[static_cast<size_t>(h->a)].scope;
        else if (h->kind == HK_SCOPE) sc = rt.scopes[static_cast<size_t>(h->a)].parent;
        return sc < 0 ? nullptr : reinterpret_cast<vpiHandle>(rt.scope_h[static_cast<size_t>(sc)].get());
    }
    if (relation == vpiLeftRange || relation == vpiRightRange) {
        if (h->kind == HK_ROW) {
            const auto [left, right] = Runtime::axis(rt.sigs[h->a], h->depth);
            return reinterpret_cast<vpiHandle>(rt.make(HK_RANGE, 0, relation == vpiLeftRange ? left : right));
        }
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
        if (h && (h->kind == HK_SIG || h->kind == HK_ROW) && kind == vpiRange) {
            const SigDesc& sd = rt.sigs[static_cast<size_t>(h->a)];
            if (sd.packed_ranges.size() > 1) {
                for (size_t d = h->depth; d < sd.packed_ranges.size(); ++d) items.push_back(rt.make(HK_DIM, h->a, static_cast<int64_t>(d)));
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
        if (h->kind == HK_CB) rt.drop_cb(h);
        else rt.dyn.erase(h);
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
    if (prop == vpiTimeUnit && !object) return rt.ctx ? rt.ctx->timeunit() : -12;
    H* h = rt.find(object);
    if (!h) { set_err("invalid handle"); return 0; }
    switch (prop) {
        case vpiTimeUnit: return h->kind == HK_SCOPE ? rt.scopes[static_cast<size_t>(h->a)].timeunit : (rt.ctx ? rt.ctx->timeunit() : -12);
        case vpiTimePrecision: return h->kind == HK_SCOPE ? rt.scopes[static_cast<size_t>(h->a)].timeprec : (rt.ctx ? rt.ctx->timeprecision() : -12);
        case vpiType:
            if (h->kind == HK_ROW) return vpiPartSelect;
            if (h->kind == HK_NET_BIT) return vpiNetBit;
            if (h->kind == HK_SIG && rt.net_forces.contains(rt.sigs[static_cast<size_t>(h->a)].ptr)) return vpiNet;
            switch (h->kind) { case HK_SCOPE: return rt.scopes[static_cast<size_t>(h->a)].is_pkg ? vpiPackage : vpiModule; case HK_SIG: { const SigDesc& sd = rt.sigs[static_cast<size_t>(h->a)]; return sd.is_param ? vpiParameter : sd.kind == 1 ? vpiRealVar : sd.kind == 2 ? vpiStringVar : vpiReg; } case HK_ARR: return vpiMemory; case HK_WORD: return vpiMemoryWord; case HK_RANGE: return vpiConstant; case HK_ITER: return vpiIterator; default: return vpiCallback; }
        case vpiConstType: if (h->kind == HK_SIG && rt.sigs[static_cast<size_t>(h->a)].is_param) return vpiDecConst; return h->kind == HK_RANGE ? vpiIntConst : 0;
        case vpiTopModule: return h->kind == HK_SCOPE && rt.scopes[static_cast<size_t>(h->a)].parent < 0 && !rt.scopes[static_cast<size_t>(h->a)].is_pkg;
        case vpiSize:
            if (h->kind == HK_NET_BIT || h->kind == HK_ROW) return h->width;
            if (h->kind == HK_SIG) return static_cast<PLI_INT32>(rt.sigs[static_cast<size_t>(h->a)].width);
            if (h->kind == HK_ARR) return static_cast<PLI_INT32>(rt.arrs[static_cast<size_t>(h->a)].depth);
            if (h->kind == HK_WORD) return static_cast<PLI_INT32>(rt.arrs[static_cast<size_t>(h->a)].ew);
            if (h->kind == HK_RANGE) return 32;
            return 0;
        case vpiDirection: return h->kind == HK_SIG ? rt.sigs[static_cast<size_t>(h->a)].dir : 0;
        case vpiSigned: if (h->kind == HK_SIG || h->kind == HK_WORD) return rt.view(h).sgn; return 0;
        case vpiScalar: if (h->kind == HK_NET_BIT) return 1; if (h->kind == HK_SIG || h->kind == HK_WORD) return rt.view(h).width == 1; return 0;
        case vpiVector: if (h->kind == HK_ROW) return 1; if (h->kind == HK_SIG || h->kind == HK_WORD) return rt.view(h).width > 1; return 0;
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
        case HK_ROW:
        case HK_NET_BIT: {
            const auto& s = rt.sigs[static_cast<size_t>(h->a)];
            std::string ix;
            for (auto* at = h; at->parent; at = at->parent)
                ix = "[" + std::to_string(at->index) + "]" + ix;
            name = s.name + ix; full = s.full + ix; break;
        }
        case HK_WORD: { const ArrDesc& s = rt.arrs[static_cast<size_t>(h->a)]; const std::string ix = "[" + std::to_string(s.lo + h->b) + "]"; name = s.name + ix; full = s.full + ix; break; }
        default: set_err("named object required"); return nullptr;
    }
    switch (prop) {
        case vpiName: rt.sbuf = name; break;
        case vpiFullName: rt.sbuf = full; break;
        case vpiDefName: rt.sbuf = def.empty() ? name : def; break;
        case vpiType:
            if (h->kind == HK_ROW) rt.sbuf = "vpiPartSelect";
            else if (h->kind == HK_NET_BIT) rt.sbuf = "vpiNetBit";
            else if (h->kind == HK_SIG && rt.net_forces.contains(rt.sigs[static_cast<size_t>(h->a)].ptr)) rt.sbuf = "vpiNet";
            else rt.sbuf = h->kind == HK_SCOPE ? "vpiModule" : h->kind == HK_ARR ? "vpiMemory" : "vpiReg";
            break;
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
    if (h->kind == HK_ROW) {
        Planes data(nwords(h->width));
        rt.read_row(h, data.a, data.b);
        get_value(View{data.a, h->width, false, data.b}, value);
        return;
    }
    if (h->kind == HK_NET_BIT) {
        get_bit_value(rt.read_net_bit(h), value);
        return;
    }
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
    H* h = rt.find(object);
    if (h && flags == vpiReleaseFlag && (h->kind == HK_SIG || h->kind == HK_NET_BIT || h->kind == HK_ROW)) {
        const auto& sd = rt.sigs[static_cast<size_t>(h->a)];
        if (auto it = rt.net_forces.find(sd.ptr); it != rt.net_forces.end()) {
            it->second.apply(flags, h->kind == HK_SIG ? -1 : h->b, h->width);
            if (value && value->format != vpiSuppressVal) vpi_get_value(object, value);
            return nullptr;
        }
        if (h->kind == HK_SIG) {
            if (sd.is_param) { set_err("cannot write a parameter"); return nullptr; }
            rt.release_variable(h->a);
            return nullptr;
        }
    }
    if (!value) { set_err("null VPI value"); return nullptr; }
    if (h && (h->kind == HK_NET_BIT || h->kind == HK_ROW)) {
        const auto parent = view_of(rt.sigs[static_cast<size_t>(h->a)]);
        if (flags != vpiForceFlag && flags != vpiNoDelay && flags != vpiInertialDelay) {
            set_err("unsupported VPI put flag"); return nullptr;
        }
        if (flags == vpiInertialDelay) {
            Runtime::Pend pd; pd.v = parent; pd.bit = h->b; pd.count = h->width;
            queue_value(rt.pending, pd, value);
        } else {
            Planes data(nwords(h->width));
            if (!decode_value(h->width, value, data.a, data.b)) return nullptr;
            if (flags == vpiForceFlag) {
                auto& hook = rt.net_forces.at(parent.ptr);
                if (hook.capture) hook.capture();
            }
            rt.write_value(parent, data.a, data.b, h->b, flags, h->width);
        }
        return nullptr;
    }
    if (!h || (h->kind != HK_SIG && h->kind != HK_WORD)) { set_err("signal handle required"); return nullptr; }
    View v = rt.view(h);
    if (h->kind == HK_SIG && rt.sigs[static_cast<size_t>(h->a)].kind == 1 && value->format == vpiRealVal) {
        const auto& sd = rt.sigs[static_cast<size_t>(h->a)];
        if (sd.is_param) { set_err("cannot write a parameter"); return nullptr; }
        uint64_t bits = 0; std::memcpy(&bits, &value->value.real, 8);
        if (flags == vpiInertialDelay) {
            Runtime::Pend pd; pd.v = v; pd.sig_idx = h->a; pd.count = 64; pd.offset = rt.pending.words.size();
            rt.pending.words.insert(rt.pending.words.end(), {bits, 0});
            rt.pending.writes.push_back(std::move(pd));
            return nullptr;
        }
        if (flags == vpiForceFlag) {
            const uint64_t zero = 0;
            rt.force_variable(h->a, &bits, &zero);
        } else if (flags != vpiNoDelay) {
            set_err("unsupported VPI put flag");
        } else if (!sd.forced) {
            v_write(v, &bits);
        }
        return nullptr;
    }
    if (h->kind == HK_SIG && rt.sigs[static_cast<size_t>(h->a)].kind == 2 && rt.sigs[static_cast<size_t>(h->a)].str_ptr) {
        SigDesc& sd = rt.sigs[static_cast<size_t>(h->a)];
        if (sd.is_param) { set_err("cannot write a parameter"); return nullptr; }
        std::string ns = (value->format == vpiStringVal && value->value.str) ? std::string(value->value.str) : std::string();
        if (flags == vpiInertialDelay) {
            Runtime::Pend pd; pd.sig_idx = h->a; pd.str_val = std::move(ns); pd.has_str = true;
            rt.pending.writes.push_back(std::move(pd));
            return nullptr;
        }
        if (flags != vpiNoDelay && flags != vpiForceFlag) { set_err("unsupported VPI put flag"); return nullptr; }
        if (flags == vpiNoDelay && sd.forced) return nullptr;
        if (flags == vpiForceFlag) { sd.forced = true; sd.str_val = ns; sd.has_str = true; }
        *sd.str_ptr = std::move(ns);
        return nullptr;
    }
    if (h->kind == HK_SIG && rt.sigs[static_cast<size_t>(h->a)].is_param) { set_err("cannot write a parameter"); return nullptr; }
    if (flags == vpiReleaseFlag) return nullptr;
    if (flags == vpiInertialDelay) {
        Runtime::Pend pd; pd.v = v; pd.count = v.width;
        if (h->kind == HK_SIG) {
            pd.sig_idx = h->a;
            if (rt.sigs[static_cast<size_t>(h->a)].kind == 2 && value->format == vpiStringVal && value->value.str) {
                pd.str_val = value->value.str;
                pd.has_str = true;
            }
        }
        queue_value(rt.pending, pd, value);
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
            if (auto it = rt.net_forces.find(sd.ptr); it != rt.net_forces.end()) {
                if (it->second.capture) it->second.capture();
                if (put_value(v, value)) it->second.apply(flags, -1, v.width);
                return nullptr;
            }
            // A malformed replacement must leave the previous force intact.
            Planes data(n);
            if (!decode_value(v.width, value, data.a, data.b)) return nullptr;
            rt.force_variable(h->a, data.a, data.b);
            return nullptr;
        }
    }
    if (put_value(v, value) && !rt.net_forces.empty())
        if (auto it = rt.net_forces.find(v.ptr); it != rt.net_forces.end()) it->second.apply(vpiNoDelay, -1, v.width);
    return nullptr;
}

inline VS_VPI_EXPORT void vpi_get_time(vpiHandle object, p_vpi_time t) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    if (!t) { set_err("null time"); return; }
    const uint64_t n = rt.now();
    if (t->type == vpiSimTime) { t->high = static_cast<PLI_UINT32>(n >> 32); t->low = static_cast<PLI_UINT32>(n); t->real = 0; }
    else if (t->type == vpiScaledRealTime) {
        double dtime = static_cast<double>(n);
        if (object) {
            if (H* h = rt.find(object); h && h->kind == HK_SCOPE) {
                const int32_t tp = rt.ctx ? rt.ctx->timeprecision() : -12;
                const int32_t tu = rt.scopes[static_cast<size_t>(h->a)].timeunit;
                dtime *= std::pow(10.0, static_cast<double>(tp - tu));
            }
        }
        t->real = dtime;
    }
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
        if (!obj || (obj->kind != HK_SIG && obj->kind != HK_WORD && obj->kind != HK_NET_BIT && obj->kind != HK_ROW)) { set_err("value-change callback requires a signal"); return nullptr; }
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
        } else if (obj->kind == HK_NET_BIT) {
            h->snap_bit = rt.read_net_bit(obj);
        } else {
            rt.snapshot(obj, h->snap);
        }
    }
    rt.cbs.push_back(h);
    return reinterpret_cast<vpiHandle>(h);
}

inline VS_VPI_EXPORT PLI_INT32 vpi_remove_cb(vpiHandle object) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    H* h = rt.find(object);
    if (!h || h->kind != HK_CB) { set_err("callback handle required"); return 0; }
    rt.drop_cb(h);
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
    va_list ap; va_start(ap, fmt); const std::string text = vsim_log::format(fmt, ap); va_end(ap); vsim_log::print(text); return static_cast<PLI_INT32>(text.size());
}

inline VS_VPI_EXPORT PLI_INT32 vpi_get_vlog_info(p_vpi_vlog_info info) {
    using namespace vsim_rt; Runtime& rt = Runtime::instance(); rt.err.clear();
    if (!info) { set_err("null info"); return 0; }
    static char version[] = "1.0";
    info->product = rt.product.data(); info->version = version;
    info->argc = rt.ctx ? rt.ctx->argc() : 0; info->argv = rt.ctx ? rt.ctx->argv() : nullptr;
    return 1;
}
} // extern "C"
#endif // VELOSIM_VPI_OBJECTS

// ---------------------------------------------------------------------------------------------------------------
// Fast direct C ABI: no handles, no strings, no allocation. Signal ids are stable for the model's lifetime.
// ---------------------------------------------------------------------------------------------------------------
extern "C" {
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

// ---------------------------------------------------------------------------------------------------------------
// IEEE 1800-2023 DPI-C runtime (scopes, user data, bit/part-select helpers)
// ---------------------------------------------------------------------------------------------------------------
namespace vsim_rt {

struct DpiScope {
    std::string name;
    DpiScope* canonical = nullptr; // The same instance under the generator's own name.
    void* model = nullptr;
    int32_t timeunit = -12;
    int32_t timeprec = -12;
    std::unordered_map<void*, void*> user_data;
    DpiScope* shown = nullptr;     // On a canonical entry: the same instance under the host's name for the model.

    DpiScope& owner() { return canonical ? *canonical : *this; }
};

// A scope of a model: the row of the scope that holds it, -1 for a top module or -2 for a package.
struct DpiScopeRow {
    int32_t parent;
    const char* name;
    int32_t timeunit, timeprec;
};
struct DpiRuntime {
    static DpiRuntime& instance() { static DpiRuntime r; return r; }
    static DpiScope*& active_scope_slot() { thread_local DpiScope* s = nullptr; return s; }
    static const char*& caller_file_slot() { thread_local const char* f = nullptr; return f; }
    static int& caller_line_slot() { thread_local int l = 0; return l; }
    static void keep_exports();
    static const char*& calling_scope_slot() { thread_local const char* s = nullptr; return s; }
    static void call_site(const char* file, int line, const char* scope) {
        call_site(file, line);
        calling_scope_slot() = scope;
    }
    static void call_site(const char* file, int line) {
        pending_file_slot() = file;
        pending_line_slot() = line;
    }
    static const char*& pending_file_slot() { thread_local const char* f = nullptr; return f; }
    static int& pending_line_slot() { thread_local int l = 0; return l; }

    std::deque<DpiScope> scopes;
    std::unordered_map<std::string, DpiScope*> by_name;
    std::unordered_set<const void*> valid_scopes;
    void* default_model = nullptr;

    DpiScope* register_scope(const char* name, void* model, int32_t tu = -12, int32_t tp = -12) {
        if (!name) return nullptr;
        if (auto it = by_name.find(name); it != by_name.end()) {
            it->second->model = model;
            it->second->timeunit = tu;
            it->second->timeprec = tp;
            if (!default_model) default_model = model;
            return it->second;
        }
        scopes.push_back(DpiScope{name, nullptr, model, tu, tp, {}});
        DpiScope* p = &scopes.back();
        by_name.emplace(p->name, p);
        valid_scopes.insert(p);
        if (!default_model) default_model = model;
        return p;
    }
    void clear_model(void* model) {
        if (default_model == model) default_model = nullptr;
        for (auto& sc : scopes) {
            if (sc.model == model) sc.model = nullptr;
            if (active_scope_slot() == &sc && sc.model == nullptr) active_scope_slot() = nullptr;
        }
    }
    DpiScope* find_scope(const char* name) const {
        if (!name) return nullptr;
        if (auto it = by_name.find(name); it != by_name.end()) return it->second;
        return nullptr;
    }
    void link_alias(const char* alias, const char* name) {
        if (DpiScope* a = find_scope(alias)) a->canonical = find_scope(name);
    }
    // `path` names an instance below the model, which the host called `model`.
    void name_scope(const char* model, const char* path, const char* known, const char* canonical) {
        const std::string name = model && *model ? std::string(model) + "." + path : path;
        DpiScope* from = find_scope(known);
        if (!from || find_scope(name.c_str())) return;
        register_scope(name.c_str(), from->model, from->timeunit, from->timeprec);
        link_alias(name.c_str(), canonical);
        if (DpiScope* c = find_scope(canonical)) c->shown = find_scope(name.c_str());
    }
    // Registers the scopes of a model. A design with one top module has two names for each scope: one that starts
    // at "top", and one with the module's own name after it. With `named`, a third starts at the host's name.
    template <size_t N>
    void register_scopes(const DpiScopeRow (&rows)[N], void* model, bool one_top, const char* host, bool named) {
        std::vector<std::string> known(N), full(one_top ? N : 0);
        for (size_t i = 0; i < N; ++i) {
            const DpiScopeRow& row = rows[i];
            const bool package = row.parent == -2, top = row.parent == -1;
            known[i] = package || (top && !one_top) ? row.name : top ? "top" : known[static_cast<size_t>(row.parent)] + "." + row.name;
            register_scope(known[i].c_str(), model, row.timeunit, row.timeprec);
            if (!one_top) continue;
            full[i] = package ? row.name : (top ? "top" : full[static_cast<size_t>(row.parent)]) + "." + row.name;
            if (package || full[i] == known[i]) continue;
            register_scope(full[i].c_str(), model, row.timeunit, row.timeprec);
            link_alias(full[i].c_str(), known[i].c_str());
            if (named) name_scope(host, full[i].c_str() + 4, full[i].c_str(), known[i].c_str());
        }
    }
    [[noreturn]] static void scope_missing(const char* cname) {
        std::fflush(stdout);
        vsim_log::error("%%Error: unknown:0: Testbench C called '%s' but scope wasn't set, perhaps due to dpi import call without 'context', or missing svSetScope. See IEEE 1800-2023 35.5.3.\nAborting...\n", cname);
        std::exit(1);
    }
    // True while C code runs that was imported without `context`; it must not ask for its scope.
    static bool& no_context_slot() { thread_local bool b = false; return b; }
    static void context_needed() {
        if (!no_context_slot()) return;
        std::fflush(stdout);
        vsim_log::message(vsim_log::Level::warning, "%Warning: DPI C Function called by Verilog DPI import with missing 'context' keyword.\n");
    }
    // Selects the exporting instance for a call from C.
    template <size_t N>
    static size_t export_index(DpiScope* scope, const char* cname, const char* const (&owners)[N]) {
        if (scope)
            for (size_t i = 0; i < N; ++i)
                if (scope->owner().name == owners[i]) return i;
        if (!scope) scope_missing(cname);
        std::fflush(stdout);
        {
            const char* shown = scope->name.c_str();
            if (std::strncmp(shown, "top.", 4) == 0) shown += 4;
            vsim_log::error("%%Error: unknown:0: Testbench C called '%s' but this DPI export function exists only in other scopes, not scope '%s'\nAborting...\n", cname, shown);
        }
        std::exit(1);
    }
    bool is_valid(svScope sc) const {
        return sc && valid_scopes.contains(sc);
    }
};

struct SvScopeGuard {
    DpiScope* prev_scope = nullptr;
    const char* prev_file = nullptr;
    int prev_line = 0;
    bool prev_no_context = DpiRuntime::no_context_slot();
    // `sc` is null for an import without `context`: its C code has no scope (35.5.3).
    explicit SvScopeGuard(DpiScope* sc)
        : prev_scope(DpiRuntime::active_scope_slot()),
          prev_file(DpiRuntime::caller_file_slot()),
          prev_line(DpiRuntime::caller_line_slot()) {
        DpiRuntime::active_scope_slot() = sc;
        DpiRuntime::no_context_slot() = !sc;
        DpiRuntime::caller_file_slot() = DpiRuntime::pending_file_slot();
        DpiRuntime::caller_line_slot() = DpiRuntime::pending_line_slot();
    }
    ~SvScopeGuard() {
        DpiRuntime::active_scope_slot() = prev_scope;
        DpiRuntime::no_context_slot() = prev_no_context;
        DpiRuntime::caller_file_slot() = prev_file;
        DpiRuntime::caller_line_slot() = prev_line;
    }
};

} // namespace vsim_rt

#ifdef VELOSIM_VPI_OBJECTS
// The scope of the import that is running, as svGetScope() gives it.
inline const VerilatedScope* Verilated::dpiScope() {
    vsim_rt::DpiRuntime::context_needed();
    auto* scope = vsim_rt::DpiRuntime::active_scope_slot();
    return scope ? scopeFind((scope->owner().shown ? scope->owner().shown : scope)->name.c_str()) : nullptr;
}
#endif
// ---- saved models (generated with EmitOptions::savable) ----
namespace vsim_rt {
[[noreturn]] inline void save_failed(const std::string& file, const char* what) {
    std::fflush(stdout);
    vsim_log::error("%%Error: %s:0: %s%s\nAborting...\n", file.c_str(), what, file.c_str());
    std::exit(1);
}
// Moves the values of a model in one direction. Types without a rule here do not compile.
template <class Raw, bool Saving> struct Archive {
    Raw& raw;
    template <class T> void value(T& v) {
        using U = std::remove_cv_t<T>;
        static_assert(!std::is_pointer_v<U>, "a pointer cannot be saved");
        if constexpr (std::is_trivially_copyable_v<U>) raw(&v, sizeof v);
        else if constexpr (requires { v.has_value(); v.reset(); }) {
            bool some = v.has_value();
            value(some);
            if constexpr (!Saving) { if (some) v.emplace(); else v.reset(); }
            if (some) value(*v);
        } else if constexpr (requires { typename U::mapped_type; }) {
            if constexpr (requires { v.fallback; }) value(v.fallback);
            uint64_t n = v.size();
            value(n);
            if constexpr (Saving) {
                for (auto& [key, item] : v) { auto k = key; value(k); value(item); }
            } else {
                v.clear();
                for (; n; --n) {
                    typename U::key_type key{};
                    typename U::mapped_type item{};
                    value(key);
                    value(item);
                    v.emplace(std::move(key), std::move(item));
                }
            }
        } else if constexpr (requires { v.resize(size_t{}); v.begin(); }) {
            uint64_t n = v.size();
            value(n);
            if constexpr (!Saving) v.resize(static_cast<size_t>(n));
            if constexpr (std::is_same_v<U, std::string>) { if (n) raw(v.data(), v.size()); }
            else for (auto& item : v) value(item);
        } else if constexpr (requires { std::tuple_size<U>::value; v.begin(); }) {
            for (auto& item : v) value(item);
        } else static_assert(!sizeof(U), "this member's type cannot be saved");
    }
};
// The generator behind $random and $urandom.
inline std::string rng_text() { std::ostringstream o; o << sv_rng(); return o.str(); }
inline void rng_text(const std::string& s) { std::istringstream i(s); i >> sv_rng(); }

class SaveFile {
protected:
    std::FILE* file_ = nullptr;
    std::string name_;
    static constexpr char head[] = "velosim-save-1\n", tail[] = "velosim-save-end\n";
    void open(const char* name, const char* mode) { close(); name_ = name; file_ = std::fopen(name, mode); }
    SaveFile() = default;
    ~SaveFile() { close(); }
public:
    SaveFile(const SaveFile&) = delete;
    SaveFile& operator=(const SaveFile&) = delete;
    bool isOpen() const { return file_; }
    const std::string& filename() const { return name_; }
    void flush() { if (file_) std::fflush(file_); }
    void close() {
        if (file_ && std::fclose(file_) != 0) save_failed(name_, "Can't write save-restore file: ");
        file_ = nullptr;
    }
};
} // namespace vsim_rt

class VerilatedSave : public vsim_rt::SaveFile {
public:
    void open(const char* name) { SaveFile::open(name, "wb"); }
    void open(const std::string& name) { open(name.c_str()); }
    void operator()(const void* p, size_t n) {
        if (!file_ || std::fwrite(p, 1, n, file_) != n) vsim_rt::save_failed(name_, "Can't write save-restore file: ");
    }
    template <class Model> VerilatedSave& operator<<(Model& model) {
        vsim_rt::Archive<VerilatedSave, true> a{*this};
        (*this)(head, sizeof head);
        uint64_t key = Model::_archive_key, time = model.contextp()->time();
        bool finish = model.contextp()->gotFinish(), error = model.contextp()->gotError();
        std::string rng = vsim_rt::rng_text();
        a.value(key); a.value(time); a.value(finish); a.value(error); a.value(rng);
        model._archive(a);
        (*this)(tail, sizeof tail);
        return *this;
    }
};
class VerilatedRestore : public vsim_rt::SaveFile {
    void check(const char* text, size_t n, const char* what) {
        std::string got(n, '\0');
        if (!file_ || std::fread(got.data(), 1, n, file_) != n || std::memcmp(got.data(), text, n)) vsim_rt::save_failed(name_, what);
    }
public:
    void open(const char* name) { SaveFile::open(name, "rb"); }
    void open(const std::string& name) { open(name.c_str()); }
    void operator()(void* p, size_t n) {
        if (!file_ || std::fread(p, 1, n, file_) != n) vsim_rt::save_failed(name_, "Can't deserialize; file is too short: ");
    }
    template <class Model> VerilatedRestore& operator>>(Model& model) {
        vsim_rt::Archive<VerilatedRestore, false> a{*this};
        check(head, sizeof head, "Can't deserialize; file has wrong header signature, or file not found: ");
        uint64_t key = 0, time = 0;
        bool finish = false, error = false;
        std::string rng;
        a.value(key);
        if (key != Model::_archive_key) vsim_rt::save_failed(name_, "Can't deserialize save-restore file as was made from different model: ");
        a.value(time); a.value(finish); a.value(error); a.value(rng);
        model._archive(a);
        check(tail, sizeof tail, "Can't deserialize; file has wrong end-of-file signature: ");
        model.contextp()->time(time);
        model.contextp()->gotFinish(finish);
        model.contextp()->gotError(error);
        vsim_rt::rng_text(rng);
        return *this;
    }
};

inline void VerilatedContext::scopesDump() const { Verilated::scopesDump(); }
inline void Verilated::scopesDump() {
    vsim_log::printf("DPI scopes:\n");
    for (const auto& sc : vsim_rt::DpiRuntime::instance().scopes) vsim_log::printf("  %s\n", sc.name.c_str());
}

extern "C" {

inline VS_VPI_EXPORT const char* svDpiVersion(void) { return "1800-2005"; }

inline VS_VPI_EXPORT svScope svGetScope(void) {
    vsim_rt::DpiRuntime::context_needed();
    return static_cast<svScope>(vsim_rt::DpiRuntime::active_scope_slot());
}

inline VS_VPI_EXPORT svScope svSetScope(const svScope scope) {
    auto*& cur = vsim_rt::DpiRuntime::active_scope_slot();
    svScope prev = static_cast<svScope>(cur);
    cur = (scope && vsim_rt::DpiRuntime::instance().is_valid(scope)) ? static_cast<vsim_rt::DpiScope*>(scope) : nullptr;
    return prev;
}

inline VS_VPI_EXPORT const char* svGetNameFromScope(const svScope scope) {
    if (!vsim_rt::DpiRuntime::instance().is_valid(scope)) return nullptr;
    auto* sc = static_cast<vsim_rt::DpiScope*>(scope);
    return (sc->owner().shown ? sc->owner().shown : sc)->name.c_str();
}

inline VS_VPI_EXPORT svScope svGetScopeFromName(const char* scopeName) {
    return static_cast<svScope>(vsim_rt::DpiRuntime::instance().find_scope(scopeName));
}

inline VS_VPI_EXPORT int svPutUserData(const svScope scope, void* userKey, void* userData) {
    if (!userKey || !vsim_rt::DpiRuntime::instance().is_valid(scope)) return -1;
    auto& data = static_cast<vsim_rt::DpiScope*>(scope)->owner().user_data;
    if (userData) data[userKey] = userData;
    else data.erase(userKey);
    return 0;
}

inline VS_VPI_EXPORT void* svGetUserData(const svScope scope, void* userKey) {
    if (!userKey || !vsim_rt::DpiRuntime::instance().is_valid(scope)) return nullptr;
    auto& ud = static_cast<vsim_rt::DpiScope*>(scope)->owner().user_data;
    auto it = ud.find(userKey);
    return it == ud.end() ? nullptr : it->second;
}

inline VS_VPI_EXPORT int svGetCallerInfo(const char** fileName, int* lineNumber) {
    vsim_rt::DpiRuntime::context_needed();
    const char* f = vsim_rt::DpiRuntime::caller_file_slot();
    int l = vsim_rt::DpiRuntime::caller_line_slot();
    if (!f) return 0;
    if (fileName) *fileName = f;
    if (lineNumber) *lineNumber = l;
    return 1;
}

inline VS_VPI_EXPORT int svIsDisabledState(void) { return 0; }
inline VS_VPI_EXPORT void svAckDisabledState(void) {}

inline VS_VPI_EXPORT svBit svGetBitselBit(const svBitVecVal* s, int i) {
    if (!s || i < 0) return 0;
    return static_cast<svBit>((s[i >> 5] >> (i & 31)) & 1U);
}

inline VS_VPI_EXPORT svLogic svGetBitselLogic(const svLogicVecVal* s, int i) {
    if (!s || i < 0) return sv_x;
    const uint32_t a = (static_cast<uint32_t>(s[i >> 5].aval) >> (i & 31)) & 1U;
    const uint32_t b = (static_cast<uint32_t>(s[i >> 5].bval) >> (i & 31)) & 1U;
    return static_cast<svLogic>(a | (b << 1));
}

inline VS_VPI_EXPORT void svPutBitselBit(svBitVecVal* d, int i, svBit s) {
    if (!d || i < 0) return;
    const uint32_t m = 1U << (i & 31);
    if (s & 1U) d[i >> 5] |= m;
    else d[i >> 5] &= ~m;
}

inline VS_VPI_EXPORT void svPutBitselLogic(svLogicVecVal* d, int i, svLogic s) {
    if (!d || i < 0) return;
    const uint32_t m = 1U << (i & 31);
    uint32_t av = static_cast<uint32_t>(d[i >> 5].aval);
    uint32_t bv = static_cast<uint32_t>(d[i >> 5].bval);
    if (s & 1U) av |= m; else av &= ~m;
    if (s & 2U) bv |= m; else bv &= ~m;
    d[i >> 5].aval = static_cast<decltype(d[0].aval)>(av);
    d[i >> 5].bval = static_cast<decltype(d[0].bval)>(bv);
}

// The width may exceed one word. The destination receives whole words, zero-filled above it.
inline VS_VPI_EXPORT void svGetPartselBit(svBitVecVal* d, const svBitVecVal* s, int i, int w) {
    if (!d || !s || i < 0 || w <= 0) return;
    const int idx = i >> 5, sh = i & 31, words = SV_PACKED_DATA_NELEMS(w);
    for (int k = 0; k < words; ++k) {
        const int n = std::min(w - 32 * k, 32);
        uint32_t v = s[idx + k] >> sh;
        if (sh + n > 32) v |= s[idx + k + 1] << (32 - sh);
        d[k] = SV_GET_UNSIGNED_BITS(v, n);
    }
}

inline VS_VPI_EXPORT void svGetPartselLogic(svLogicVecVal* d, const svLogicVecVal* s, int i, int w) {
    if (!d || !s || i < 0 || w <= 0) return;
    const int idx = i >> 5, sh = i & 31, words = SV_PACKED_DATA_NELEMS(w);
    for (int k = 0; k < words; ++k) {
        const int n = std::min(w - 32 * k, 32);
        uint32_t av = static_cast<uint32_t>(s[idx + k].aval) >> sh;
        uint32_t bv = static_cast<uint32_t>(s[idx + k].bval) >> sh;
        if (sh + n > 32) {
            av |= static_cast<uint32_t>(s[idx + k + 1].aval) << (32 - sh);
            bv |= static_cast<uint32_t>(s[idx + k + 1].bval) << (32 - sh);
        }
        d[k].aval = static_cast<decltype(d->aval)>(SV_GET_UNSIGNED_BITS(av, n));
        d[k].bval = static_cast<decltype(d->bval)>(SV_GET_UNSIGNED_BITS(bv, n));
    }
}

inline VS_VPI_EXPORT void svPutPartselBit(svBitVecVal* d, const svBitVecVal s, int i, int w) {
    if (!d || i < 0 || w <= 0 || w > 32) return;
    const int idx = i >> 5, sh = i & 31;
    const uint32_t m = w == 32 ? ~0U : SV_MASK(w);
    const uint32_t v = s & m;
    d[idx] = (d[idx] & ~(m << sh)) | (v << sh);
    if (sh > 0 && sh + w > 32) {
        const uint32_t hm = m >> (32 - sh);
        d[idx + 1] = (d[idx + 1] & ~hm) | (v >> (32 - sh));
    }
}

inline VS_VPI_EXPORT void svPutPartselLogic(svLogicVecVal* d, const svLogicVecVal s, int i, int w) {
    if (!d || i < 0 || w <= 0 || w > 32) return;
    const int idx = i >> 5, sh = i & 31;
    const uint32_t m = w == 32 ? ~0U : SV_MASK(w);
    const uint32_t sav = static_cast<uint32_t>(s.aval) & m;
    const uint32_t sbv = static_cast<uint32_t>(s.bval) & m;
    uint32_t dav = static_cast<uint32_t>(d[idx].aval);
    uint32_t dbv = static_cast<uint32_t>(d[idx].bval);
    dav = (dav & ~(m << sh)) | (sav << sh);
    dbv = (dbv & ~(m << sh)) | (sbv << sh);
    d[idx].aval = static_cast<decltype(d[0].aval)>(dav);
    d[idx].bval = static_cast<decltype(d[0].bval)>(dbv);
    if (sh > 0 && sh + w > 32) {
        const uint32_t hm = m >> (32 - sh);
        uint32_t dav2 = static_cast<uint32_t>(d[idx + 1].aval);
        uint32_t dbv2 = static_cast<uint32_t>(d[idx + 1].bval);
        dav2 = (dav2 & ~hm) | (sav >> (32 - sh));
        dbv2 = (dbv2 & ~hm) | (sbv >> (32 - sh));
        d[idx + 1].aval = static_cast<decltype(d[0].aval)>(dav2);
        d[idx + 1].bval = static_cast<decltype(d[0].bval)>(dbv2);
    }
}

} // extern "C"

namespace vsim_rt {

struct SvOpenDim {
    int32_t left = 0;
    int32_t right = 0;
    int32_t size = 0;
    int32_t stride = 1;
    bool reversed = false; // Stored from the high bound down.
};

struct SvOpenArray {
    void* data = nullptr;
    int32_t elem_bits = 32;
    int32_t elem_bytes = 4;
    bool is_4state = false; // Elements are svLogicVecVal words.
    int32_t packed_left = 31;
    int32_t packed_right = 0;
    std::vector<SvOpenDim> dims;

    SvOpenArray() = default;
    SvOpenArray(const SvOpenArray&) = delete;
    SvOpenArray& operator=(const SvOpenArray&) = delete;
    virtual ~SvOpenArray() = default;
    virtual void commit() const {} // Copies the C representation back into the actual.
    svOpenArrayHandle handle() const { return const_cast<SvOpenArray*>(this); }

    int64_t total_elems() const {
        int64_t n = 1; // A packed actual is one element.
        for (const auto& d : dims) n *= (d.size > 0 ? d.size : 0);
        return n;
    }
    void* elem_ptr_v(int n, const int* idxs) const {
        if (!data || n != static_cast<int>(dims.size()) || n <= 0) return nullptr;
        int64_t off = 0;
        for (int k = 0; k < n; ++k) {
            const auto& d = dims[static_cast<size_t>(k)];
            const int64_t rel = static_cast<int64_t>(idxs[k]) - std::min(d.left, d.right);
            if (rel < 0 || rel >= d.size) return nullptr;
            off += (d.reversed ? d.size - 1 - rel : rel) * d.stride;
        }
        return static_cast<uint8_t*>(data) + off * elem_bytes;
    }
    uint64_t read_elem_u64(const void* ep) const {
        if (!ep) return 0;
        if (elem_bytes <= 1) return *static_cast<const uint8_t*>(ep);
        if (elem_bytes <= 2) { uint16_t x; std::memcpy(&x, ep, 2); return x; }
        if (elem_bytes <= 4) { uint32_t x; std::memcpy(&x, ep, 4); return x; }
        uint64_t x; std::memcpy(&x, ep, 8); return x;
    }
    void write_elem_u64(void* ep, uint64_t v) const {
        if (!ep) return;
        if (elem_bytes <= 1) *static_cast<uint8_t*>(ep) = static_cast<uint8_t>(v);
        else if (elem_bytes <= 2) { uint16_t x = static_cast<uint16_t>(v); std::memcpy(ep, &x, 2); }
        else if (elem_bytes <= 4) { uint32_t x = static_cast<uint32_t>(v); std::memcpy(ep, &x, 4); }
        else std::memcpy(ep, &v, 8);
    }
};

inline const SvOpenArray* as_oa(const svOpenArrayHandle h) {
    return static_cast<const SvOpenArray*>(h);
}

inline void oa_read_vec_bit(const SvOpenArray* oa, const void* ep, svBitVecVal* d) {
    if (!oa || !ep || !d) return;
    const int nw = SV_PACKED_DATA_NELEMS(oa->elem_bits);
    const int nb = (oa->elem_bits + 7) >> 3;
    if (oa->is_4state) {
        const auto* p = static_cast<const svLogicVecVal*>(ep);
        for (int i = 0; i < nw; ++i) d[i] = static_cast<svBitVecVal>(p[i].aval);
        return;
    }
    std::memset(d, 0, static_cast<size_t>(nw) * sizeof(svBitVecVal));
    std::memcpy(d, ep, static_cast<size_t>(std::min(nb, oa->elem_bytes)));
}

inline void oa_write_vec_bit(const SvOpenArray* oa, void* ep, const svBitVecVal* s) {
    if (!oa || !ep || !s) return;
    if (oa->is_4state) {
        auto* p = static_cast<svLogicVecVal*>(ep);
        for (int i = 0; i < SV_PACKED_DATA_NELEMS(oa->elem_bits); ++i) {
            p[i].aval = static_cast<decltype(p[i].aval)>(s[i]);
            p[i].bval = 0;
        }
        return;
    }
    const int nb = (oa->elem_bits + 7) >> 3;
    std::memset(ep, 0, static_cast<size_t>(oa->elem_bytes));
    std::memcpy(ep, s, static_cast<size_t>(std::min(nb, oa->elem_bytes)));
}

inline void oa_read_vec_logic(const SvOpenArray* oa, const void* ep, svLogicVecVal* d) {
    if (!oa || !ep || !d) return;
    const int nw = SV_PACKED_DATA_NELEMS(oa->elem_bits);
    if (oa->is_4state) {
        std::memcpy(d, ep, static_cast<size_t>(nw) * sizeof(svLogicVecVal));
        return;
    }
    const uint8_t* p = static_cast<const uint8_t*>(ep);
    for (int i = 0; i < nw; ++i) {
        uint32_t w = 0;
        const int off = i * 4;
        if (off < oa->elem_bytes) std::memcpy(&w, p + off, static_cast<size_t>(std::min(4, oa->elem_bytes - off)));
        d[i].aval = static_cast<decltype(d[0].aval)>(w);
        d[i].bval = 0;
    }
}

inline void oa_write_vec_logic(const SvOpenArray* oa, void* ep, const svLogicVecVal* s) {
    if (!oa || !ep || !s) return;
    const int nw = SV_PACKED_DATA_NELEMS(oa->elem_bits);
    if (oa->is_4state) {
        std::memcpy(ep, s, static_cast<size_t>(nw) * sizeof(svLogicVecVal));
        return;
    }
    uint8_t* p = static_cast<uint8_t*>(ep);
    std::memset(p, 0, static_cast<size_t>(oa->elem_bytes));
    for (int i = 0; i < nw; ++i) {
        const int off = i * 4;
        if (off < oa->elem_bytes) {
            uint32_t w = static_cast<uint32_t>(s[i].aval);
            std::memcpy(p + off, &w, static_cast<size_t>(std::min(4, oa->elem_bytes - off)));
        }
    }
}

inline void* oa_elem_va(const svOpenArrayHandle h, int indx1, va_list ap) {
    const SvOpenArray* oa = as_oa(h);
    if (!oa || oa->dims.empty()) return nullptr;
    const int n = static_cast<int>(oa->dims.size());
    std::vector<int> idx(static_cast<size_t>(n));
    idx[0] = indx1;
    for (int k = 1; k < n; ++k) idx[static_cast<size_t>(k)] = va_arg(ap, int);
    return oa->elem_ptr_v(n, idx.data());
}

// ---- Conversion between model storage and the DPI-C representation (IEEE 1800-2023 H.7) ----
// Each converter handles one element. C is the C type, N the number of C objects per element,
// and pass() the form of a small value handed over by value.
template <class T> concept DpiContainer = requires(T& v) { v.begin(); v.end(); v.size(); } &&
    !std::is_same_v<std::remove_cvref_t<T>, std::string>;
template <class T> concept DpiWide = requires(T& v) { v.w[0]; };

template <class S> constexpr uint32_t dpi_word(const S& s, unsigned i) {
    if constexpr (DpiWide<const S>) return static_cast<uint32_t>(s.w[i / 2] >> (32 * (i % 2)));
    else return i < 2 ? static_cast<uint32_t>(static_cast<uint64_t>(s) >> (32 * i)) : 0U;
}
template <class S> constexpr void dpi_or_word(S& d, unsigned i, uint32_t v) {
    if constexpr (DpiWide<S>) d.w[i / 2] |= static_cast<uint64_t>(v) << (32 * (i % 2));
    else if (i < 2) d = static_cast<S>(static_cast<uint64_t>(d) | (static_cast<uint64_t>(v) << (32 * i)));
}
// C code may leave garbage above the declared width, which the model must never see.
constexpr uint32_t dpi_top_mask(unsigned width, unsigned i) {
    return width % 32 == 0 || i + 1 < (width + 31) / 32 ? ~0U : (1U << (width % 32)) - 1U;
}

template <class T, unsigned W> struct DpiNum {
    using C = T;
    static constexpr size_t N = 1;
    static constexpr int bits = W;
    static constexpr bool logic_words = false;
    template <class S> static constexpr bool same_layout = sizeof(S) == sizeof(C) && W == 8 * sizeof(C);
    template <class S> static C pass(const S& s) { return static_cast<C>(static_cast<uint64_t>(s)); }
    template <class S> static void put(C* d, const S& s) { *d = pass(s); }
    template <class S> static void get(S& d, const C* s) {
        d = static_cast<S>(static_cast<uint64_t>(*s) & (W >= 64 ? ~0ULL : (1ULL << (W % 64)) - 1ULL));
    }
};
template <class T> struct DpiReal {
    using C = T;
    using Bits = std::conditional_t<sizeof(T) == 8, uint64_t, uint32_t>;
    static constexpr size_t N = 1;
    static constexpr int bits = 8 * sizeof(T);
    static constexpr bool logic_words = false;
    template <class S> static constexpr bool same_layout = sizeof(S) == sizeof(C);
    template <class S> static C pass(const S& s) { return std::bit_cast<T>(static_cast<Bits>(s)); }
    template <class S> static void put(C* d, const S& s) { *d = pass(s); }
    template <class S> static void get(S& d, const C* s) { d = static_cast<S>(std::bit_cast<Bits>(*s)); }
};
struct DpiStr {
    using C = const char*;
    static constexpr size_t N = 1;
    static constexpr int bits = 64;
    static constexpr bool logic_words = false;
    template <class S> static constexpr bool same_layout = false;
    static C pass(const std::string& s) { return s.c_str(); }
    static void put(C* d, const std::string& s) { *d = s.c_str(); }
    static void get(std::string& d, const C* s) {
        // An untouched output still points into the destination itself.
        if (*s != d.c_str()) d = *s ? std::string(*s) : std::string();
    }
};
struct DpiPtr {
    using C = void*;
    static constexpr size_t N = 1;
    static constexpr int bits = 64;
    static constexpr bool logic_words = false;
    template <class S> static constexpr bool same_layout = std::is_pointer_v<S>;
    template <class S> static C pass(const S& s) {
        if constexpr (std::is_pointer_v<S>) return s;
        else return reinterpret_cast<void*>(static_cast<uintptr_t>(s));
    }
    template <class S> static void put(C* d, const S& s) { *d = pass(s); }
    template <class S> static void get(S& d, const C* s) {
        if constexpr (std::is_pointer_v<S>) d = *s;
        else d = static_cast<S>(reinterpret_cast<uintptr_t>(*s));
    }
};
template <unsigned W> struct DpiBitVec {
    using C = svBitVecVal;
    static constexpr size_t N = (W + 31) / 32;
    static constexpr int bits = W;
    static constexpr bool logic_words = false;
    template <class S> static constexpr bool same_layout = false;
    template <class S> static C pass(const S& s) { return dpi_word(s, 0); }
    template <class S> static void put(C* d, const S& s) {
        for (unsigned i = 0; i < N; ++i) d[i] = dpi_word(s, i);
    }
    template <class S> static void get(S& d, const C* s) {
        d = S{};
        for (unsigned i = 0; i < N; ++i) dpi_or_word(d, i, s[i] & dpi_top_mask(W, i));
    }
};
template <unsigned W> struct DpiLogicVec {
    using C = svLogicVecVal;
    static constexpr size_t N = (W + 31) / 32;
    static constexpr int bits = W;
    static constexpr bool logic_words = true;
    template <class S> static constexpr bool same_layout = false;
    template <class S> static void put(C* d, const S& s) {
        for (unsigned i = 0; i < N; ++i) {
            d[i].aval = static_cast<decltype(d->aval)>(dpi_word(s, i));
            d[i].bval = 0;
        }
    }
    // Two-state storage has no X or Z, so only the value bits are kept.
    template <class S> static void get(S& d, const C* s) {
        d = S{};
        for (unsigned i = 0; i < N; ++i)
            dpi_or_word(d, i, static_cast<uint32_t>(s[i].aval) & dpi_top_mask(W, i));
    }
};

template <class T> size_t dpi_count(T& v) {
    if constexpr (DpiContainer<T>) {
        if (v.size() == 0) return 0;
        return v.size() * dpi_count(*v.begin());
    } else return 1;
}
template <class F, class S> void dpi_store_next(typename F::C*& d, const S& s) {
    if constexpr (DpiContainer<const S>) { for (const auto& e : s) dpi_store_next<F>(d, e); }
    else { F::put(d, s); d += F::N; }
}
template <class F, class S> void dpi_store(typename F::C* d, const S& s) {
    if (d) dpi_store_next<F>(d, s);
}
template <class F, class S> void dpi_load_next(S& d, const typename F::C*& s) {
    if constexpr (DpiContainer<S>) { for (auto& e : d) dpi_load_next<F>(e, s); }
    else { F::get(d, s); s += F::N; }
}
template <class F, class S> void dpi_load(S& d, const typename F::C* s) {
    if (s) dpi_load_next<F>(d, s);
}
template <class F, class S> S dpi_result(const typename F::C& c) { S s{}; F::get(s, &c); return s; }

// C-side buffer of a pointer argument. Storage that already has the C layout is passed directly,
// so C code sees one stable address for the array.
template <class F, class R> class DpiBuf {
    using S = std::remove_reference_t<R>;
    using C = typename F::C;
    S& src_;
    C* ptr_ = nullptr;
    std::array<C, F::N> small_{};
    std::vector<C> large_;
    bool direct_ = false;

    template <class T> static consteval bool contiguous() {
        if constexpr (!DpiContainer<T>) return F::template same_layout<std::remove_cv_t<T>>;
        else if constexpr (requires(T& v) { v.data(); })
            return !DpiContainer<typename T::value_type> && F::template same_layout<typename T::value_type>;
        else return false;
    }
public:
    explicit DpiBuf(S& s) : src_(s) {
        if constexpr (contiguous<S>()) {
            direct_ = true;
            if constexpr (DpiContainer<S>) ptr_ = reinterpret_cast<C*>(const_cast<std::remove_const_t<typename S::value_type>*>(s.data()));
            else ptr_ = reinterpret_cast<C*>(const_cast<std::remove_const_t<S>*>(&s));
        } else {
            const size_t n = dpi_count(s) * F::N;
            if (n > F::N) { large_.resize(n); ptr_ = large_.data(); }
            else ptr_ = small_.data();
            dpi_store<F>(ptr_, s);
        }
    }
    DpiBuf(const DpiBuf&) = delete;
    DpiBuf& operator=(const DpiBuf&) = delete;
    C* data() const { return ptr_; }
    void commit() const {
        if constexpr (!std::is_const_v<S>)
            if (!direct_) dpi_load<F>(src_, ptr_);
    }
};

// Part of a fixed array passed as a whole fixed array. An invalid row index has base -1: it
// reads default values and ignores writes. Mirrored axes are declared in opposite directions.
struct FixedArrayAxis { size_t count; bool mirrored; };
template <class D, bool Out, class S> class FixedArrayArg {
    S& src_;
    int64_t base_;
    std::vector<FixedArrayAxis> axes_;
    D value_{};
    size_t slot(size_t i) const {
        size_t result = 0, stride = 1;
        for (size_t d = axes_.size(); d-- > 0; i /= axes_[d].count) {
            const size_t k = i % axes_[d].count;
            result += (axes_[d].mirrored ? axes_[d].count - 1 - k : k) * stride;
            stride *= axes_[d].count;
        }
        return static_cast<size_t>(base_) + result;
    }
public:
    FixedArrayArg(S& src, int64_t base, std::vector<FixedArrayAxis> axes) : src_(src), base_(base), axes_(std::move(axes)) {
        if (base_ >= 0) for (size_t i = 0; i < value_.size(); ++i) value_[i] = src_[slot(i)];
    }
    FixedArrayArg(const FixedArrayArg&) = delete;
    FixedArrayArg& operator=(const FixedArrayArg&) = delete;
    ~FixedArrayArg() {
        if constexpr (Out) if (base_ >= 0) for (size_t i = 0; i < value_.size(); ++i) src_[slot(i)] = std::move(value_[i]);
    }
    D& ref() { return value_; }
};
// The temporary, and so the write back, ends with the full expression that contains the call.
template <class D, bool Out, class S>
FixedArrayArg<D, Out, std::remove_reference_t<S>> fixed_array_arg(S&& src, int64_t base, std::vector<FixedArrayAxis> axes) {
    return {src, base, std::move(axes)};
}

// Reads one value from a word. `at` is its lowest bit.
template <class T> void read_bits(T& value, const uint64_t* words, uint32_t at, uint32_t width) {
    if constexpr (std::is_integral_v<T>) value = static_cast<T>(word_bits(words, at, width));
    else for (uint32_t k = 0; k * 64 < width; ++k) value.w[k] = word_bits(words, at + k * 64, std::min(width - k * 64, 64u));
}

// The reverse, into bits that are still zero.
template <class T> void write_bits(const T& value, uint64_t* words, uint32_t at, uint32_t width) {
    const auto put = [&](uint64_t bits, uint32_t low, uint32_t count) {
        const uint32_t word = low / 64, shift = low % 64;
        if (count < 64) bits &= (uint64_t{1} << count) - 1;
        words[word] |= bits << shift;
        if (shift + count > 64) words[word + 1] |= bits >> (64 - shift);
    };
    if constexpr (std::is_integral_v<T>) put(static_cast<uint64_t>(value), at, width);
    else for (uint32_t k = 0; k * 64 < width; ++k) put(value.w[k], at + k * 64, std::min(width - k * 64, 64u));
}

// The place of the k-th element, counted from the left, in an array variable.
inline size_t declared_slot(size_t k, std::span<const FixedArrayAxis> axes) {
    size_t slot = 0, stride = 1;
    for (auto axis = axes.rbegin(); axis != axes.rend(); ++axis) {
        const size_t i = k % axis->count;
        slot += (axis->mirrored ? axis->count - 1 - i : i) * stride;
        stride *= axis->count;
        k /= axis->count;
    }
    return slot;
}

// A fixed array inside a structure that is stored as one word, copied to an array of its own.
// The leftmost element has the highest bits. Mirrored axes are declared as [high:low].
template <class D, class W>
D array_from_bits(const W& word, uint32_t width, std::initializer_list<FixedArrayAxis> axes) {
    uint64_t single = 0;
    const uint64_t* words = &single;
    if constexpr (std::is_integral_v<W>) single = static_cast<uint64_t>(word);
    else words = word.w;
    D result{};
    for (size_t k = 0; k < result.size(); ++k)
        read_bits(result[declared_slot(k, {axes.begin(), axes.size()})], words, static_cast<uint32_t>(result.size() - 1 - k) * width, width);
    return result;
}

// A fixed array member of a structure, which has one array inside the other for its dimensions,
// passed as one flat array. An output is copied back when the full expression ends.
template <class D, size_t Rank, bool Out, class S> class RecordArrayArg {
    S& src_;
    std::array<FixedArrayAxis, Rank> axes_;
    D value_{};
    template <size_t Level, class T, class Visit> static void visit(T& value, size_t& k, Visit& each) {
        if constexpr (Level == Rank) each(value, k++);
        else for (auto& row : value) visit<Level + 1>(row, k, each);
    }
public:
    RecordArrayArg(S& src, const FixedArrayAxis (&axes)[Rank]) : src_(src), axes_(std::to_array(axes)) {
        size_t k = 0;
        auto read = [&](const auto& element, size_t i) { value_[declared_slot(i, axes_)] = element; };
        visit<0>(src_, k, read);
    }
    RecordArrayArg(const RecordArrayArg&) = delete;
    RecordArrayArg& operator=(const RecordArrayArg&) = delete;
    ~RecordArrayArg() {
        if constexpr (Out) {
            size_t k = 0;
            auto write = [&](auto& element, size_t i) { element = value_[declared_slot(i, axes_)]; };
            visit<0>(src_, k, write);
        }
    }
    D& ref() { return value_; }
};
template <class D, size_t Rank, bool Out, class S>
RecordArrayArg<D, Rank, Out, std::remove_reference_t<S>> record_array_arg(S&& src, const FixedArrayAxis (&axes)[Rank]) {
    return {src, axes};
}

// The same copy for an output argument. The full expression that contains the call ends with the store.
template <class D, class Store> class WordArrayArg {
    D value_;
    Store store_;
public:
    WordArrayArg(D value, Store store) : value_(std::move(value)), store_(std::move(store)) {}
    WordArrayArg(const WordArrayArg&) = delete;
    WordArrayArg& operator=(const WordArrayArg&) = delete;
    ~WordArrayArg() { store_(value_); }
    D& ref() { return value_; }
};
template <class D, class Store> WordArrayArg<D, Store> word_array_arg(D value, Store store) {
    return {std::move(value), std::move(store)};
}

struct DpiNoStore { template <class T> void operator()(const T&) const {} };

template <class F, class S, class Store> struct DpiOpenArray final : SvOpenArray {
    std::remove_reference_t<S>& src;
    DpiBuf<F, S> buf;
    Store store;
    DpiOpenArray(std::remove_reference_t<S>& s, int64_t left, int64_t right, std::vector<SvOpenDim> d, Store st)
        : src(s), buf(s), store(std::move(st)) {
        data = buf.data();
        elem_bits = F::bits;
        elem_bytes = static_cast<int32_t>(F::N * sizeof(typename F::C));
        is_4state = F::logic_words;
        packed_left = static_cast<int32_t>(left);
        packed_right = static_cast<int32_t>(right);
        dims = std::move(d);
        int32_t stride = 1;
        for (size_t i = dims.size(); i-- > 0;) { dims[i].stride = stride; stride *= dims[i].size; }
    }
    void commit() const override { buf.commit(); store(src); }
};
// A temporary actual lives until the end of the full expression that contains the call.
template <class F, class S, class Store = DpiNoStore>
DpiOpenArray<F, S, Store> dpi_open(S&& s, int64_t left, int64_t right, std::vector<SvOpenDim> dims, Store store = {}) {
    return {s, left, right, std::move(dims), std::move(store)};
}
template <class S> SvOpenDim dpi_dynamic_dim(const S& s) {
    const auto n = static_cast<int32_t>(s.size());
    return {0, n - 1, n, 1, false};
}

} // namespace vsim_rt

extern "C" {

inline VS_VPI_EXPORT int svDimensions(const svOpenArrayHandle h) {
    const auto* oa = vsim_rt::as_oa(h);
    return oa ? static_cast<int>(oa->dims.size()) : 0;
}

inline VS_VPI_EXPORT int svLeft(const svOpenArrayHandle h, int d) {
    const auto* oa = vsim_rt::as_oa(h);
    if (!oa) return 0;
    if (d == 0) return oa->packed_left;
    if (d < 1 || d > static_cast<int>(oa->dims.size())) return 0;
    return oa->dims[static_cast<size_t>(d - 1)].left;
}

inline VS_VPI_EXPORT int svRight(const svOpenArrayHandle h, int d) {
    const auto* oa = vsim_rt::as_oa(h);
    if (!oa) return 0;
    if (d == 0) return oa->packed_right;
    if (d < 1 || d > static_cast<int>(oa->dims.size())) return 0;
    return oa->dims[static_cast<size_t>(d - 1)].right;
}

inline VS_VPI_EXPORT int svLow(const svOpenArrayHandle h, int d) {
    return std::min(svLeft(h, d), svRight(h, d));
}

inline VS_VPI_EXPORT int svHigh(const svOpenArrayHandle h, int d) {
    return std::max(svLeft(h, d), svRight(h, d));
}

inline VS_VPI_EXPORT int svIncrement(const svOpenArrayHandle h, int d) {
    return svLeft(h, d) >= svRight(h, d) ? 1 : -1;
}

inline VS_VPI_EXPORT int svSize(const svOpenArrayHandle h, int d) {
    const auto* oa = vsim_rt::as_oa(h);
    if (!oa) return 0;
    if (d == 0) return oa->elem_bits;
    if (d < 1 || d > static_cast<int>(oa->dims.size())) return 0;
    return oa->dims[static_cast<size_t>(d - 1)].size;
}

inline VS_VPI_EXPORT void* svGetArrayPtr(const svOpenArrayHandle h) {
    const auto* oa = vsim_rt::as_oa(h);
    return oa ? oa->data : nullptr;
}

inline VS_VPI_EXPORT int svSizeOfArray(const svOpenArrayHandle h) {
    const auto* oa = vsim_rt::as_oa(h);
    return oa ? static_cast<int>(oa->total_elems() * oa->elem_bytes) : 0;
}

inline VS_VPI_EXPORT void* svGetArrElemPtr(const svOpenArrayHandle h, int indx1, ...) {
    va_list ap; va_start(ap, indx1);
    void* p = vsim_rt::oa_elem_va(h, indx1, ap);
    va_end(ap);
    return p;
}

inline VS_VPI_EXPORT void* svGetArrElemPtr1(const svOpenArrayHandle h, int i1) {
    const auto* oa = vsim_rt::as_oa(h); int idx[1] = {i1}; return oa ? oa->elem_ptr_v(1, idx) : nullptr;
}
inline VS_VPI_EXPORT void* svGetArrElemPtr2(const svOpenArrayHandle h, int i1, int i2) {
    const auto* oa = vsim_rt::as_oa(h); int idx[2] = {i1, i2}; return oa ? oa->elem_ptr_v(2, idx) : nullptr;
}
inline VS_VPI_EXPORT void* svGetArrElemPtr3(const svOpenArrayHandle h, int i1, int i2, int i3) {
    const auto* oa = vsim_rt::as_oa(h); int idx[3] = {i1, i2, i3}; return oa ? oa->elem_ptr_v(3, idx) : nullptr;
}

inline VS_VPI_EXPORT svBit svGetBitArrElem(const svOpenArrayHandle s, int indx1, ...) {
    va_list ap; va_start(ap, indx1); void* p = vsim_rt::oa_elem_va(s, indx1, ap); va_end(ap);
    const auto* oa = vsim_rt::as_oa(s); return static_cast<svBit>(oa ? (oa->read_elem_u64(p) & 1ULL) : 0ULL);
}
inline VS_VPI_EXPORT svBit svGetBitArrElem1(const svOpenArrayHandle s, int i1) {
    const auto* oa = vsim_rt::as_oa(s); int idx[1] = {i1}; return static_cast<svBit>(oa ? (oa->read_elem_u64(oa->elem_ptr_v(1, idx)) & 1ULL) : 0ULL);
}
inline VS_VPI_EXPORT svBit svGetBitArrElem2(const svOpenArrayHandle s, int i1, int i2) {
    const auto* oa = vsim_rt::as_oa(s); int idx[2] = {i1, i2}; return static_cast<svBit>(oa ? (oa->read_elem_u64(oa->elem_ptr_v(2, idx)) & 1ULL) : 0ULL);
}
inline VS_VPI_EXPORT svBit svGetBitArrElem3(const svOpenArrayHandle s, int i1, int i2, int i3) {
    const auto* oa = vsim_rt::as_oa(s); int idx[3] = {i1, i2, i3}; return static_cast<svBit>(oa ? (oa->read_elem_u64(oa->elem_ptr_v(3, idx)) & 1ULL) : 0ULL);
}

inline VS_VPI_EXPORT void svPutBitArrElem(const svOpenArrayHandle d, svBit value, int indx1, ...) {
    va_list ap; va_start(ap, indx1); void* p = vsim_rt::oa_elem_va(d, indx1, ap); va_end(ap);
    const auto* oa = vsim_rt::as_oa(d); if (oa) oa->write_elem_u64(p, value & 1U);
}
inline VS_VPI_EXPORT void svPutBitArrElem1(const svOpenArrayHandle d, svBit value, int i1) {
    const auto* oa = vsim_rt::as_oa(d); int idx[1] = {i1}; if (oa) oa->write_elem_u64(oa->elem_ptr_v(1, idx), value & 1U);
}
inline VS_VPI_EXPORT void svPutBitArrElem2(const svOpenArrayHandle d, svBit value, int i1, int i2) {
    const auto* oa = vsim_rt::as_oa(d); int idx[2] = {i1, i2}; if (oa) oa->write_elem_u64(oa->elem_ptr_v(2, idx), value & 1U);
}
inline VS_VPI_EXPORT void svPutBitArrElem3(const svOpenArrayHandle d, svBit value, int i1, int i2, int i3) {
    const auto* oa = vsim_rt::as_oa(d); int idx[3] = {i1, i2, i3}; if (oa) oa->write_elem_u64(oa->elem_ptr_v(3, idx), value & 1U);
}

inline VS_VPI_EXPORT svLogic svGetLogicArrElem(const svOpenArrayHandle s, int indx1, ...) {
    va_list ap; va_start(ap, indx1); void* p = vsim_rt::oa_elem_va(s, indx1, ap); va_end(ap);
    const auto* oa = vsim_rt::as_oa(s); return static_cast<svLogic>(oa ? (oa->read_elem_u64(p) & 1ULL) : sv_x);
}
inline VS_VPI_EXPORT svLogic svGetLogicArrElem1(const svOpenArrayHandle s, int i1) {
    const auto* oa = vsim_rt::as_oa(s); int idx[1] = {i1}; return static_cast<svLogic>(oa ? (oa->read_elem_u64(oa->elem_ptr_v(1, idx)) & 1ULL) : sv_x);
}
inline VS_VPI_EXPORT svLogic svGetLogicArrElem2(const svOpenArrayHandle s, int i1, int i2) {
    const auto* oa = vsim_rt::as_oa(s); int idx[2] = {i1, i2}; return static_cast<svLogic>(oa ? (oa->read_elem_u64(oa->elem_ptr_v(2, idx)) & 1ULL) : sv_x);
}
inline VS_VPI_EXPORT svLogic svGetLogicArrElem3(const svOpenArrayHandle s, int i1, int i2, int i3) {
    const auto* oa = vsim_rt::as_oa(s); int idx[3] = {i1, i2, i3}; return static_cast<svLogic>(oa ? (oa->read_elem_u64(oa->elem_ptr_v(3, idx)) & 1ULL) : sv_x);
}

inline VS_VPI_EXPORT void svPutLogicArrElem(const svOpenArrayHandle d, svLogic value, int indx1, ...) {
    va_list ap; va_start(ap, indx1); void* p = vsim_rt::oa_elem_va(d, indx1, ap); va_end(ap);
    const auto* oa = vsim_rt::as_oa(d); if (oa) oa->write_elem_u64(p, value & 1U);
}
inline VS_VPI_EXPORT void svPutLogicArrElem1(const svOpenArrayHandle d, svLogic value, int i1) {
    const auto* oa = vsim_rt::as_oa(d); int idx[1] = {i1}; if (oa) oa->write_elem_u64(oa->elem_ptr_v(1, idx), value & 1U);
}
inline VS_VPI_EXPORT void svPutLogicArrElem2(const svOpenArrayHandle d, svLogic value, int i1, int i2) {
    const auto* oa = vsim_rt::as_oa(d); int idx[2] = {i1, i2}; if (oa) oa->write_elem_u64(oa->elem_ptr_v(2, idx), value & 1U);
}
inline VS_VPI_EXPORT void svPutLogicArrElem3(const svOpenArrayHandle d, svLogic value, int i1, int i2, int i3) {
    const auto* oa = vsim_rt::as_oa(d); int idx[3] = {i1, i2, i3}; if (oa) oa->write_elem_u64(oa->elem_ptr_v(3, idx), value & 1U);
}

inline VS_VPI_EXPORT void svGetBitArrElemVecVal(svBitVecVal* d, const svOpenArrayHandle s, int indx1, ...) {
    va_list ap; va_start(ap, indx1); void* p = vsim_rt::oa_elem_va(s, indx1, ap); va_end(ap);
    vsim_rt::oa_read_vec_bit(vsim_rt::as_oa(s), p, d);
}
inline VS_VPI_EXPORT void svGetBitArrElem1VecVal(svBitVecVal* d, const svOpenArrayHandle s, int i1) {
    const auto* oa = vsim_rt::as_oa(s); int idx[1] = {i1}; vsim_rt::oa_read_vec_bit(oa, oa ? oa->elem_ptr_v(1, idx) : nullptr, d);
}
inline VS_VPI_EXPORT void svGetBitArrElem2VecVal(svBitVecVal* d, const svOpenArrayHandle s, int i1, int i2) {
    const auto* oa = vsim_rt::as_oa(s); int idx[2] = {i1, i2}; vsim_rt::oa_read_vec_bit(oa, oa ? oa->elem_ptr_v(2, idx) : nullptr, d);
}
inline VS_VPI_EXPORT void svGetBitArrElem3VecVal(svBitVecVal* d, const svOpenArrayHandle s, int i1, int i2, int i3) {
    const auto* oa = vsim_rt::as_oa(s); int idx[3] = {i1, i2, i3}; vsim_rt::oa_read_vec_bit(oa, oa ? oa->elem_ptr_v(3, idx) : nullptr, d);
}

inline VS_VPI_EXPORT void svPutBitArrElemVecVal(const svOpenArrayHandle d, const svBitVecVal* s, int indx1, ...) {
    va_list ap; va_start(ap, indx1); void* p = vsim_rt::oa_elem_va(d, indx1, ap); va_end(ap);
    vsim_rt::oa_write_vec_bit(vsim_rt::as_oa(d), p, s);
}
inline VS_VPI_EXPORT void svPutBitArrElem1VecVal(const svOpenArrayHandle d, const svBitVecVal* s, int i1) {
    const auto* oa = vsim_rt::as_oa(d); int idx[1] = {i1}; vsim_rt::oa_write_vec_bit(oa, oa ? oa->elem_ptr_v(1, idx) : nullptr, s);
}
inline VS_VPI_EXPORT void svPutBitArrElem2VecVal(const svOpenArrayHandle d, const svBitVecVal* s, int i1, int i2) {
    const auto* oa = vsim_rt::as_oa(d); int idx[2] = {i1, i2}; vsim_rt::oa_write_vec_bit(oa, oa ? oa->elem_ptr_v(2, idx) : nullptr, s);
}
inline VS_VPI_EXPORT void svPutBitArrElem3VecVal(const svOpenArrayHandle d, const svBitVecVal* s, int i1, int i2, int i3) {
    const auto* oa = vsim_rt::as_oa(d); int idx[3] = {i1, i2, i3}; vsim_rt::oa_write_vec_bit(oa, oa ? oa->elem_ptr_v(3, idx) : nullptr, s);
}

inline VS_VPI_EXPORT void svGetLogicArrElemVecVal(svLogicVecVal* d, const svOpenArrayHandle s, int indx1, ...) {
    va_list ap; va_start(ap, indx1); void* p = vsim_rt::oa_elem_va(s, indx1, ap); va_end(ap);
    vsim_rt::oa_read_vec_logic(vsim_rt::as_oa(s), p, d);
}
inline VS_VPI_EXPORT void svGetLogicArrElem1VecVal(svLogicVecVal* d, const svOpenArrayHandle s, int i1) {
    const auto* oa = vsim_rt::as_oa(s); int idx[1] = {i1}; vsim_rt::oa_read_vec_logic(oa, oa ? oa->elem_ptr_v(1, idx) : nullptr, d);
}
inline VS_VPI_EXPORT void svGetLogicArrElem2VecVal(svLogicVecVal* d, const svOpenArrayHandle s, int i1, int i2) {
    const auto* oa = vsim_rt::as_oa(s); int idx[2] = {i1, i2}; vsim_rt::oa_read_vec_logic(oa, oa ? oa->elem_ptr_v(2, idx) : nullptr, d);
}
inline VS_VPI_EXPORT void svGetLogicArrElem3VecVal(svLogicVecVal* d, const svOpenArrayHandle s, int i1, int i2, int i3) {
    const auto* oa = vsim_rt::as_oa(s); int idx[3] = {i1, i2, i3}; vsim_rt::oa_read_vec_logic(oa, oa ? oa->elem_ptr_v(3, idx) : nullptr, d);
}

inline VS_VPI_EXPORT void svPutLogicArrElemVecVal(const svOpenArrayHandle d, const svLogicVecVal* s, int indx1, ...) {
    va_list ap; va_start(ap, indx1); void* p = vsim_rt::oa_elem_va(d, indx1, ap); va_end(ap);
    vsim_rt::oa_write_vec_logic(vsim_rt::as_oa(d), p, s);
}
inline VS_VPI_EXPORT void svPutLogicArrElem1VecVal(const svOpenArrayHandle d, const svLogicVecVal* s, int i1) {
    const auto* oa = vsim_rt::as_oa(d); int idx[1] = {i1}; vsim_rt::oa_write_vec_logic(oa, oa ? oa->elem_ptr_v(1, idx) : nullptr, s);
}
inline VS_VPI_EXPORT void svPutLogicArrElem2VecVal(const svOpenArrayHandle d, const svLogicVecVal* s, int i1, int i2) {
    const auto* oa = vsim_rt::as_oa(d); int idx[2] = {i1, i2}; vsim_rt::oa_write_vec_logic(oa, oa ? oa->elem_ptr_v(2, idx) : nullptr, s);
}
inline VS_VPI_EXPORT void svPutLogicArrElem3VecVal(const svOpenArrayHandle d, const svLogicVecVal* s, int i1, int i2, int i3) {
    const auto* oa = vsim_rt::as_oa(d); int idx[3] = {i1, i2, i3}; vsim_rt::oa_write_vec_logic(oa, oa ? oa->elem_ptr_v(3, idx) : nullptr, s);
}

inline VS_VPI_EXPORT int svGetTime(const svScope scope, svTimeVal* time) {
    if (!time) return -1;
    if (scope && !vsim_rt::DpiRuntime::instance().is_valid(scope)) return -1;
    const auto& rt = vsim_rt::Runtime::instance();
    const uint64_t n = rt.now();
    time->high = static_cast<uint32_t>(n >> 32);
    time->low = static_cast<uint32_t>(n);
    if (time->type == sv_scaled_real_time) {
        double dtime = static_cast<double>(n);
        if (scope) {
            const int32_t tp = rt.ctx ? rt.ctx->timeprecision() : -12;
            const int32_t tu = static_cast<const vsim_rt::DpiScope*>(scope)->timeunit;
            dtime *= std::pow(10.0, static_cast<double>(tp - tu));
        }
        time->real = dtime;
    }
    return 0;
}

inline VS_VPI_EXPORT int svGetTimeUnit(const svScope scope, int32_t* time_unit) {
    if (!time_unit) return -1;
    if (!scope) {
        const auto& rt = vsim_rt::Runtime::instance();
        *time_unit = rt.ctx ? rt.ctx->timeunit() : -12;
        return 0;
    }
    if (!vsim_rt::DpiRuntime::instance().is_valid(scope)) return -1;
    *time_unit = static_cast<const vsim_rt::DpiScope*>(scope)->timeunit;
    return 0;
}

inline VS_VPI_EXPORT int svGetTimePrecision(const svScope scope, int32_t* time_precision) {
    if (!time_precision) return -1;
    if (!scope) {
        const auto& rt = vsim_rt::Runtime::instance();
        *time_precision = rt.ctx ? rt.ctx->timeprecision() : -12;
        return 0;
    }
    if (!vsim_rt::DpiRuntime::instance().is_valid(scope)) return -1;
    *time_precision = static_cast<const vsim_rt::DpiScope*>(scope)->timeprec;
    return 0;
}

} // extern "C"

inline void vsim_rt::DpiRuntime::keep_exports() {
    static const void* const keep[] = {
        reinterpret_cast<const void*>(&svDpiVersion), reinterpret_cast<const void*>(&svGetScope),
        reinterpret_cast<const void*>(&svSetScope), reinterpret_cast<const void*>(&svGetNameFromScope),
        reinterpret_cast<const void*>(&svGetScopeFromName), reinterpret_cast<const void*>(&svPutUserData),
        reinterpret_cast<const void*>(&svGetUserData), reinterpret_cast<const void*>(&svGetCallerInfo),
        reinterpret_cast<const void*>(&svIsDisabledState), reinterpret_cast<const void*>(&svAckDisabledState),
        reinterpret_cast<const void*>(&svGetBitselBit), reinterpret_cast<const void*>(&svGetBitselLogic),
        reinterpret_cast<const void*>(&svPutBitselBit), reinterpret_cast<const void*>(&svPutBitselLogic),
        reinterpret_cast<const void*>(&svGetPartselBit), reinterpret_cast<const void*>(&svGetPartselLogic),
        reinterpret_cast<const void*>(&svPutPartselBit), reinterpret_cast<const void*>(&svPutPartselLogic),
        reinterpret_cast<const void*>(&svDimensions), reinterpret_cast<const void*>(&svLeft),
        reinterpret_cast<const void*>(&svRight), reinterpret_cast<const void*>(&svLow),
        reinterpret_cast<const void*>(&svHigh), reinterpret_cast<const void*>(&svIncrement),
        reinterpret_cast<const void*>(&svSize), reinterpret_cast<const void*>(&svGetArrayPtr),
        reinterpret_cast<const void*>(&svSizeOfArray), reinterpret_cast<const void*>(&svGetArrElemPtr),
        reinterpret_cast<const void*>(&svGetArrElemPtr1), reinterpret_cast<const void*>(&svGetArrElemPtr2),
        reinterpret_cast<const void*>(&svGetArrElemPtr3), reinterpret_cast<const void*>(&svGetBitArrElem),
        reinterpret_cast<const void*>(&svGetBitArrElem1), reinterpret_cast<const void*>(&svGetBitArrElem2),
        reinterpret_cast<const void*>(&svGetBitArrElem3), reinterpret_cast<const void*>(&svPutBitArrElem),
        reinterpret_cast<const void*>(&svPutBitArrElem1), reinterpret_cast<const void*>(&svPutBitArrElem2),
        reinterpret_cast<const void*>(&svPutBitArrElem3), reinterpret_cast<const void*>(&svGetLogicArrElem),
        reinterpret_cast<const void*>(&svGetLogicArrElem1), reinterpret_cast<const void*>(&svGetLogicArrElem2),
        reinterpret_cast<const void*>(&svGetLogicArrElem3), reinterpret_cast<const void*>(&svPutLogicArrElem),
        reinterpret_cast<const void*>(&svPutLogicArrElem1), reinterpret_cast<const void*>(&svPutLogicArrElem2),
        reinterpret_cast<const void*>(&svPutLogicArrElem3), reinterpret_cast<const void*>(&svGetBitArrElemVecVal),
        reinterpret_cast<const void*>(&svGetBitArrElem1VecVal), reinterpret_cast<const void*>(&svGetBitArrElem2VecVal),
        reinterpret_cast<const void*>(&svGetBitArrElem3VecVal), reinterpret_cast<const void*>(&svPutBitArrElemVecVal),
        reinterpret_cast<const void*>(&svPutBitArrElem1VecVal), reinterpret_cast<const void*>(&svPutBitArrElem2VecVal),
        reinterpret_cast<const void*>(&svPutBitArrElem3VecVal), reinterpret_cast<const void*>(&svGetLogicArrElemVecVal),
        reinterpret_cast<const void*>(&svGetLogicArrElem1VecVal), reinterpret_cast<const void*>(&svGetLogicArrElem2VecVal),
        reinterpret_cast<const void*>(&svGetLogicArrElem3VecVal), reinterpret_cast<const void*>(&svPutLogicArrElemVecVal),
        reinterpret_cast<const void*>(&svPutLogicArrElem1VecVal), reinterpret_cast<const void*>(&svPutLogicArrElem2VecVal),
        reinterpret_cast<const void*>(&svPutLogicArrElem3VecVal), reinterpret_cast<const void*>(&svGetTime),
        reinterpret_cast<const void*>(&svGetTimeUnit), reinterpret_cast<const void*>(&svGetTimePrecision)};
    static const void* const* volatile sink = keep;
    (void)sink;
}

inline void vsim_rt::Runtime::keep_exports() {
    static const void* const keep[] = {
#ifndef VELOSIM_VPI_OBJECTS
        reinterpret_cast<const void*>(&vpi_handle_by_name), reinterpret_cast<const void*>(&vpi_handle_by_index), reinterpret_cast<const void*>(&vpi_handle_by_multi_index), reinterpret_cast<const void*>(&vpi_handle),
        reinterpret_cast<const void*>(&vpi_iterate), reinterpret_cast<const void*>(&vpi_scan), reinterpret_cast<const void*>(&vpi_free_object),
        reinterpret_cast<const void*>(&vpi_compare_objects), reinterpret_cast<const void*>(&vpi_get), reinterpret_cast<const void*>(&vpi_get_str),
        reinterpret_cast<const void*>(&vpi_get_value), reinterpret_cast<const void*>(&vpi_put_value), reinterpret_cast<const void*>(&vpi_get_time),
        reinterpret_cast<const void*>(&vpi_register_cb), reinterpret_cast<const void*>(&vpi_remove_cb), reinterpret_cast<const void*>(&vpi_chk_error),
        reinterpret_cast<const void*>(&vpi_control), reinterpret_cast<const void*>(&vpi_printf), reinterpret_cast<const void*>(&vpi_get_vlog_info),
#endif
        reinterpret_cast<const void*>(&velosim_fast_abi_version), reinterpret_cast<const void*>(&velosim_fast_signal_count),
        reinterpret_cast<const void*>(&velosim_fast_find), reinterpret_cast<const void*>(&velosim_fast_info), reinterpret_cast<const void*>(&velosim_fast_read_u64),
        reinterpret_cast<const void*>(&velosim_fast_write_u64), reinterpret_cast<const void*>(&velosim_fast_read_batch_u32),
        reinterpret_cast<const void*>(&velosim_fast_write_batch_u32), reinterpret_cast<const void*>(&velosim_fast_read_planes),
        reinterpret_cast<const void*>(&velosim_fast_write_planes), reinterpret_cast<const void*>(&velosim_fast_eval),
        reinterpret_cast<const void*>(&velosim_fast_step_cycles)};
    static const void* const* volatile sink = keep;
    (void)sink;
}

#ifndef VELOSIM_VPI_OBJECTS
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
            if (obj && obj->kind == HK_NET_BIT) {
                const auto bits = rt.read_net_bit(obj);
                if (bits != h->snap_bit) {
                    h->snap_bit = bits;
                    invoke_cb(h);
                    any = true;
                }
                continue;
            }
            rt.snapshot(obj, cur);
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
        if (!rt.pending.writes.empty()) {
            // Isolate this flush from any new writes queued by a model hook.
            auto q = std::exchange(rt.pending, Runtime::PendingBatch{});
            for (auto& p : q.writes) {
                if (p.sig_idx >= 0 && static_cast<size_t>(p.sig_idx) < rt.sigs.size()) {
                    SigDesc& sd = rt.sigs[static_cast<size_t>(p.sig_idx)];
                    if (sd.forced) continue;
                    if (p.has_str) {
                        if (sd.str_ptr) { *sd.str_ptr = p.str_val; continue; }
                        sd.str_val = p.str_val; sd.has_str = true;
                    }
                }
                const auto* a = q.words.data() + p.offset;
                rt.write_value(p.v, a, a + nwords(p.count), p.bit, vpiNoDelay, p.count);
            }
            if (rt.pending.writes.empty()) {
                q.writes.clear();
                q.words.clear();
                rt.pending = std::move(q);
            }
        }
        // Even an empty flush restores variables changed by model evaluation.
        for (const auto id : rt.forced_vars) {
            const auto& sd = rt.sigs[static_cast<size_t>(id)];
            v_write_ab(view_of(sd), sd.force_a.data(), sd.force_b.data());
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
#endif // VELOSIM_VPI_OBJECTS

// ---------------------------------------------------------------------------------------------------------------
// VCD tracing (VerilatedVcdC / VerilatedFstC are the same writer; FST output is written as VCD)
// ---------------------------------------------------------------------------------------------------------------
class VerilatedVcdC {
public:
    VerilatedVcdC() = default;
    ~VerilatedVcdC() { close(); }
    VerilatedVcdC(const VerilatedVcdC&) = delete;
    VerilatedVcdC& operator=(const VerilatedVcdC&) = delete;
    int64_t max_array = 32; // Verilator's default --trace-max-array. Larger memories would dominate the file.
    // The model says where it lies, because dumps may read whatever is inside it.
    void attach(vsim_rt::Runtime* rt, const void* model = nullptr, size_t size = 0) {
        rt_ = rt;
        model_ = static_cast<const char*>(model);
        model_size_ = size;
    }
    void open(const char* path) { close(); f_ = std::fopen(path, "wb"); header_ = false; first_ = true; last_time_ = 0; vars_.clear(); }
    bool isOpen() const { return f_ != nullptr; }
    bool closeChecked() {
        const bool good = !f_ || !std::ferror(f_);
        const bool closed = !f_ || std::fclose(f_) == 0;
        f_ = nullptr;
        header_ = false;
        first_ = true;
        last_time_ = 0;
        vars_.clear();
        return good && closed;
    }
    void set_time_unit(const char*) {}
    void set_time_resolution(const char*) {}
    void spTrace(void*) {}
    void flush() { if (f_) std::fflush(f_); }
    void dump(uint64_t t) {
        if (!f_ || !rt_) return;
        if (!header_) write_header();
        find_changes();
        used_ = 0;
        if (first_ || t != last_time_) {
            char* const text = room(24);
            *text = '#';
            char* const end = std::to_chars(text + 1, text + 22, t).ptr;
            *end = '\n';
            used_ = static_cast<size_t>(end + 1 - text);
        }
        for (size_t w = 0; w < changed_.size(); ++w)
            for (uint64_t bits = std::exchange(changed_[w], 0); bits; bits &= bits - 1) emit(shown_[w * 64 + static_cast<size_t>(std::countr_zero(bits))]);
        std::fwrite(out_.data(), 1, used_, f_);
        last_time_ = t;
        first_ = false;
    }
    void close() { (void)closeChecked(); }
private:
    // One declared name. Names that share storage share the identifier of the first one.
    struct Var {
        std::string name;
        int32_t scope = 0;
        vsim_rt::View view;
        bool real = false, has_range = false, port = false, fixed = false;
        int32_t left = 0, right = 0;
        size_t canon = 0;
    };
    static std::string ident(size_t i) { std::string s; do { s += static_cast<char>(33 + i % 94); i /= 94; } while (i); return s; }
    // What a dump needs of a variable, with the end of its line ready to copy.
    struct Shown {
        vsim_rt::View view;
        bool real = false;
        uint8_t end_size = 0;
        std::array<char, 8> end{};
    };
    // The storage of all variables lies in a few long runs, because a model keeps its signals next to each other.
    // Each dump compares these runs with a copy, and each byte that differs names the variable to write.
    static constexpr size_t step = 256;  // Bytes compared at once
    static constexpr size_t gap = 64;    // Shorter gaps between variables are compared too
    static constexpr uint32_t nobody = ~0u, several = 1u << 31;
    struct Run { const char* at; size_t size, copy; };
    static size_t plane_bytes(const vsim_rt::View& v) { return v.b_ptr ? vsim_rt::nwords(v.width) * 8u : vsim_rt::stride_of(v.width); }
    bool in_model(const char* at) const {
        return !std::less<const char*>{}(at, model_) && std::less<const char*>{}(at, model_ + model_size_);
    }
    void lay_out() {
        std::vector<std::tuple<const char*, size_t, uint32_t>> places;
        shown_.assign(vars_.size(), {});
        changed_.assign((vars_.size() + 63) / 64, 0);
        for (size_t i = 0; i < vars_.size(); ++i) {
            const auto& v = vars_[i];
            if (v.canon != i) continue;
            changed_[i / 64] |= uint64_t{1} << (i % 64);
            auto& s = shown_[i];
            s.view = v.view;
            s.real = v.real;
            const std::string end = (v.view.width == 1 && !v.real ? "" : " ") + ident(i) + "\n";
            s.end_size = static_cast<uint8_t>(end.copy(s.end.data(), s.end.size()));
            if (v.fixed) continue; // Only the first dump shows a parameter
            places.emplace_back(static_cast<const char*>(v.view.ptr), plane_bytes(v.view), static_cast<uint32_t>(i));
            if (v.view.b_ptr) places.emplace_back(static_cast<const char*>(v.view.b_ptr), plane_bytes(v.view), static_cast<uint32_t>(i));
        }
        std::sort(places.begin(), places.end(), [](const auto& a, const auto& b) { return std::less<const char*>{}(std::get<0>(a), std::get<0>(b)); });
        runs_.clear(); owner_.clear(); shared_.clear();
        for (const auto& [at, size, i] : places) {
            // Outside the model only padding fits into a gap of less than 8 bytes, so this never reads between two allocations.
            if (runs_.empty() || at >= runs_.back().at + runs_.back().size + (in_model(runs_.back().at) && in_model(at) ? gap : 8))
                runs_.push_back({at, 0, (owner_.size() + 7) / 8 * 8});
            Run& r = runs_.back();
            const size_t from = static_cast<size_t>(at - r.at);
            r.size = std::max(r.size, from + size);
            owner_.resize(r.copy + r.size, nobody);
            for (size_t k = 0; k < size; ++k) {
                uint32_t& owner = owner_[r.copy + from + k];
                if (owner == nobody) { owner = i; continue; }
                if (!(owner & several)) {
                    shared_.push_back({owner});
                    owner = several | static_cast<uint32_t>(shared_.size() - 1);
                }
                shared_[owner & ~several].push_back(i);
            }
        }
        copy_.resize((owner_.size() + 7) / 8 * 8);
        for (const Run& r : runs_) std::memcpy(copy_.data() + r.copy, r.at, r.size);
    }
    void mark(uint32_t i) { changed_[i / 64] |= uint64_t{1} << (i % 64); }
    void look(size_t byte) {
        const uint32_t owner = owner_[byte];
        if (!(owner & several)) mark(owner);
        else if (owner != nobody) for (const uint32_t i : shared_[owner & ~several]) mark(i);
    }
    void find_changes() {
        if (first_) return; // Everything is marked already
        for (const Run& r : runs_)
            for (size_t o = 0; o < r.size; o += step) {
                const size_t end = std::min(o + step, r.size);
                if (!std::memcmp(r.at + o, copy_.data() + r.copy + o, end - o)) continue;
                size_t k = o;
                for (; k + 8 <= end; k += 8) {
                    uint64_t now, old;
                    std::memcpy(&now, r.at + k, 8);
                    std::memcpy(&old, copy_.data() + r.copy + k, 8);
                    if (now == old) continue;
                    std::memcpy(copy_.data() + r.copy + k, &now, 8);
                    for (uint64_t x = now ^ old; x;) {
                        const size_t bit = static_cast<size_t>(std::endian::native == std::endian::little ? std::countr_zero(x) : std::countl_zero(x)) / 8 * 8;
                        look(r.copy + k + bit / 8);
                        x &= ~(uint64_t{0xff} << (std::endian::native == std::endian::little ? bit : 56 - bit));
                    }
                }
                for (; k < end; ++k)
                    if (char& old = copy_[r.copy + k]; r.at[k] != old) { old = r.at[k]; look(r.copy + k); }
            }
    }
    // Where the next `size` characters go.
    char* room(size_t size) {
        if (out_.size() < used_ + size) out_.resize(std::max(out_.size() * 2, used_ + size));
        return out_.data() + used_;
    }
    void emit(const Shown& s) {
        const uint32_t width = s.view.width;
        char* const start = room(width + 80u);
        char* p = start;
        if (!s.view.b_ptr && width <= 64) {
            uint64_t a = 0;
            vsim_rt::v_read(s.view, &a);
            if (s.real) p = real_text(p, a, width);
            else if (width == 1) *p++ = static_cast<char>('0' + (a & 1u));
            else { *p++ = 'b'; p = known_bits(p, &a, width); }
        } else p = emit_planes(p, s);
        std::memcpy(p, s.end.data(), s.end.size());
        used_ += static_cast<size_t>(p - start) + s.end_size;
    }
    static char* real_text(char* p, uint64_t a, uint32_t width) {
        const double value = width == 32 ? static_cast<double>(std::bit_cast<float>(static_cast<uint32_t>(a))) : std::bit_cast<double>(a);
        return p + std::snprintf(p, 40, "r%.16g", value);
    }
    char* emit_planes(char* p, const Shown& s) {
        const uint32_t width = s.view.width, n = vsim_rt::nwords(width);
        if (planes_.size() < 2u * n) planes_.resize(2u * n);
        const uint64_t* const a = planes_.data();
        const uint64_t* const b = a + n;
        vsim_rt::v_read_ab(s.view, planes_.data(), planes_.data() + n);
        if (s.real) return real_text(p, a[0], width);
        if (width == 1) { *p++ = vsim_rt::ab_char(vsim_rt::bit_of(a, 0), vsim_rt::bit_of(b, 0)); return p; }
        *p++ = 'b';
        if (std::all_of(b, b + n, [](uint64_t w) { return !w; })) return known_bits(p, a, width);
        bool started = false;
        for (uint32_t k = width; k-- > 0;) {
            const char c = vsim_rt::ab_char(vsim_rt::bit_of(a, k), vsim_rt::bit_of(b, k));
            // A VCD reader extends a leading X or Z across omitted bits.
            // Keep one known zero when trimming 00x... or 00z....
            if (!started && (c == 'x' || c == 'z') && k + 1 < width) *p++ = '0';
            if (c != '0') started = true;
            if (started) *p++ = c;
        }
        return p;
    }
    // Writes a value without X or Z and without leading zeros. It may store up to 7 characters too many.
    static char* known_bits(char* p, const uint64_t* a, uint32_t width) {
        static constexpr auto digits = [] {
            std::array<std::array<char, 8>, 256> t{};
            for (size_t x = 0; x < 256; ++x) for (size_t k = 0; k < 8; ++k) t[x][k] = (x >> (7 - k)) & 1u ? '1' : '0';
            return t;
        }();
        const auto put = [&p](uint64_t x, uint32_t count) { // The upper `count` bits
            for (uint32_t k = 0; k < count; k += 8, x <<= 8) std::memcpy(p + k, digits[x >> 56].data(), 8);
            p += count;
        };
        uint32_t w = vsim_rt::nwords(width) - 1;
        uint64_t x = a[w] & vsim_rt::mask64(width - 64u * w);
        while (!x && w) x = a[--w];
        if (!x) { *p++ = '0'; return p; }
        const uint32_t zeros = static_cast<uint32_t>(std::countl_zero(x));
        put(x << zeros, 64 - zeros);
        while (w) put(a[--w], 64);
        return p;
    }
    void declare(const Var& v) {
        const std::string id = ident(v.canon);
        if (v.real) std::fprintf(f_, "$var real 64 %s %s $end\n", id.c_str(), v.name.c_str());
        else if (!v.has_range) std::fprintf(f_, "$var wire 1 %s %s $end\n", id.c_str(), v.name.c_str());
        else std::fprintf(f_, "$var wire %u %s %s [%d:%d] $end\n", v.view.width, id.c_str(), v.name.c_str(), v.left, v.right);
    }
    bool dumped(int32_t sc) const {
        const auto& roots = rt_->dump_roots;
        for (int32_t s = sc; s >= 0; s = rt_->scopes[static_cast<size_t>(s)].parent) if (roots.contains(s)) return true;
        return roots.empty();
    }
    bool encloses_dumped(int32_t sc) const {
        return dumped(sc) || std::any_of(rt_->dump_roots.begin(), rt_->dump_roots.end(), [&](int32_t root) {
            for (; root >= 0; root = rt_->scopes[static_cast<size_t>(root)].parent) if (root == sc) return true;
            return false;
        });
    }
    void scope(int32_t sc) {
        if (!encloses_dumped(sc)) return;
        std::fprintf(f_, "$scope module %s $end\n", rt_->scopes[static_cast<size_t>(sc)].name.c_str());
        for (const size_t i : scope_vars_[static_cast<size_t>(sc)]) declare(vars_[i]);
        for (const int32_t k : scope_children_[static_cast<size_t>(sc)]) scope(k);
        std::fprintf(f_, "$upscope $end\n");
    }
    void collect_array(const vsim_rt::ArrDesc& a) {
        if (a.depth < 1 || a.depth > max_array || !a.base || !dumped(a.scope)) return;
        auto bounds = a.bounds;
        if (bounds.empty()) {
            const bool declared = a.left != INT64_MIN;
            bounds.emplace_back(declared ? a.left : a.lo, declared ? a.right : a.lo + a.depth - 1);
        }
        for (int64_t ordinal = 0; ordinal < a.depth; ++ordinal) {
            // Storage counts up from the low index of every axis, whatever its declared direction.
            std::string subscripts;
            int64_t rest = ordinal, slot = 0, stride = 1;
            for (size_t d = bounds.size(); d-- > 0;) {
                const auto [left, right] = bounds[d];
                const int64_t count = (left > right ? left - right : right - left) + 1;
                const int64_t index = left <= right ? left + rest % count : left - rest % count;
                subscripts = "[" + std::to_string(index) + "]" + subscripts;
                slot += (index - std::min(left, right)) * stride;
                stride *= count;
                rest /= count;
            }
            if (stride != a.depth) return;
            Var v;
            v.name = a.name + subscripts;
            v.scope = a.scope;
            v.real = a.kind == 1;
            v.view.ptr = static_cast<char*>(a.base) + slot * static_cast<int64_t>(a.stride);
            v.view.width = a.ew;
            if (a.b_offset) v.view.b_ptr = static_cast<char*>(v.view.ptr) + a.b_offset;
            v.has_range = a.ew > 1;
            v.left = static_cast<int32_t>(a.ew) - 1;
            vars_.push_back(std::move(v));
        }
    }
    void write_header() {
        const auto scale = vsim_rt::sv_timescale_str(rt_->ctx ? rt_->ctx->timeprecision() : -12);
        vars_.clear();
        for (const auto& s : rt_->sigs) {
            // A string has no VCD representation.
            if (!s.traceable || !s.ptr || !dumped(s.scope)) continue;
            Var v;
            v.name = s.name; v.scope = s.scope; v.view = vsim_rt::view_of(s);
            v.real = s.kind == 1; v.port = s.scope == 0 && s.dir != 0; v.fixed = s.is_param;
            v.has_range = s.width != 1 || s.has_range; v.left = s.left; v.right = s.right;
            vars_.push_back(std::move(v));
        }
        for (const auto& a : rt_->arrs) collect_array(a);
        std::map<std::tuple<const void*, uint32_t, bool>, size_t> storage;
        for (size_t i = 0; i < vars_.size(); ++i)
            vars_[i].canon = storage.emplace(std::tuple{static_cast<const void*>(vars_[i].view.ptr), vars_[i].view.width, vars_[i].real}, i).first->second;
        lay_out();
        std::fprintf(f_, "$version VeloSim $end\n$timescale %s $end\n", scale.c_str());
        // Like Verilator, show the ports once more under the name the host gave the model.
        const bool named = !rt_->model_name.empty();
        if (named) {
            std::fprintf(f_, "$scope module %s $end\n", rt_->model_name.c_str());
            for (const auto& v : vars_) if (v.port) declare(v);
        }
        // Searching all scopes and variables again for each scope takes minutes on a design with 20,000 scopes.
        const size_t scopes = rt_->scopes.size();
        scope_vars_.assign(scopes, {});
        scope_children_.assign(scopes, {});
        for (size_t i = 0; i < vars_.size(); ++i)
            if (const auto sc = vars_[i].scope; sc >= 0 && static_cast<size_t>(sc) < scopes) scope_vars_[static_cast<size_t>(sc)].push_back(i);
        for (size_t k = 0; k < scopes; ++k)
            if (const auto parent = rt_->scopes[k].parent; parent >= 0 && static_cast<size_t>(parent) < scopes)
                scope_children_[static_cast<size_t>(parent)].push_back(static_cast<int32_t>(k));
        for (size_t k = 0; k < scopes; ++k)
            if (rt_->scopes[k].parent < 0 && (!rt_->scopes[k].is_pkg || !scope_vars_[k].empty())) scope(static_cast<int32_t>(k));
        if (named) std::fprintf(f_, "$upscope $end\n");
        std::fprintf(f_, "$enddefinitions $end\n");
        header_ = true; first_ = true; last_time_ = 0;
    }
    FILE* f_ = nullptr;
    vsim_rt::Runtime* rt_ = nullptr;
    const char* model_ = nullptr;
    size_t model_size_ = 0;
    bool header_ = false, first_ = true;
    uint64_t last_time_ = 0;
    std::vector<Var> vars_;
    std::vector<std::vector<size_t>> scope_vars_;        // The variables directly in each scope
    std::vector<std::vector<int32_t>> scope_children_;   // The scopes directly in each scope
    std::vector<Run> runs_;
    std::vector<char> copy_;                       // What the last dump saw
    std::vector<uint32_t> owner_;                  // The variable of each byte of the copy
    std::vector<std::vector<uint32_t>> shared_;    // Variables of a byte that belongs to several
    std::vector<uint64_t> changed_, planes_;       // One bit per variable; one value while it is written
    std::vector<Shown> shown_;
    std::vector<char> out_;                        // The text of one dump
    size_t used_ = 0;
};
using VerilatedFstC = VerilatedVcdC;

#endif // VELOSIM_VERILATED_HPP
