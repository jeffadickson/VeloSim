#pragma once
/*
 * VeloSim C++20 Guarded Cosim Host & Unified Listener Session
 *
 * Features:
 *   - Caller-owned aligned static slab with 64-byte leading/trailing guard canaries
 *   - Optional tracked allocator with hard byte cap, per-block canaries, and leak check
 *   - Optional fault guard (POSIX signals SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGABRT, or the
 *     matching Windows exceptions and abort()) with exact device/phase/sim_time attribution
 *   - Zero-string-lookup pre-bound flat W4 pin stepping
 *   - Unified C++20 Session & Listener API (onStart/onCycle/onValueChange/onReadOnly/onEnd)
 *   - Atomic DUT + CosimDevice snapshot()/restore()
 *
 * On Windows this header includes <windows.h>, whose macros (IN, OUT, ...) can clash with
 * HDL port names, so include the generated model header first.
 */

#include "velosim_cosim.h"
#include <algorithm>
#include <array>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <setjmp.h>
#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#else
#  include <dlfcn.h>
#endif

namespace vsrtl::cosim {

class CosimFault : public std::runtime_error {
public:
    vs_cosim_status status;
    std::string device;
    std::string phase;
    uint64_t sim_time;

    CosimFault(vs_cosim_status st, std::string dev, std::string ph, uint64_t t, const std::string& msg)
        : std::runtime_error(format(st, dev, ph, t, msg)),
          status(st),
          device(std::move(dev)),
          phase(std::move(ph)),
          sim_time(t) {}

private:
    static std::string format(vs_cosim_status st, const std::string& dev, const std::string& ph,
                              uint64_t t, const std::string& msg) {
        std::string out = "[VeloSim CosimFault] status=";
        out += vs_cosim_status_name(st);
        out += " device='";
        out += dev;
        out += "' phase=";
        out += ph;
        out += " time=";
        out += std::to_string(t);
        if (!msg.empty()) {
            out += ": ";
            out += msg;
        }
        return out;
    }
};

struct CosimOptions {
    bool allow_heap = false;       /* false => strict static mode (alloc == nullptr) */
    size_t max_heap_bytes = 64ULL * 1024ULL * 1024ULL;
    bool guard_signals = false;    /* true => trap SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGABRT (or the Windows equivalents) */
    bool check_canaries_each_step = false;
};

/*
 * Tracked host allocator with per-block leading/trailing 64-bit guard canaries,
 * hard memory ceiling, and deterministic leak detection on teardown.
 */
class TrackedAllocator {
public:
    static constexpr uint64_t kHeadCanary = 0x5653414C4C4F4331ULL;
    static constexpr uint64_t kTailCanary = 0x56535441494C3939ULL;

    struct BlockMeta {
        void* raw = nullptr;
        size_t req_size = 0;
        size_t offset = 0;
    };

    explicit TrackedAllocator(size_t max_bytes = 64ULL * 1024ULL * 1024ULL) noexcept
        : max_bytes_(max_bytes) {}

    ~TrackedAllocator() {
        for (auto& kv : live_) {
            std::free(kv.second.raw);
        }
        live_.clear();
    }

    TrackedAllocator(const TrackedAllocator&) = delete;
    TrackedAllocator& operator=(const TrackedAllocator&) = delete;

    vs_cosim_allocator c_allocator() noexcept {
        return vs_cosim_allocator{this, &TrackedAllocator::allocThunk, &TrackedAllocator::freeThunk};
    }

    size_t liveBlocks() const noexcept { return live_.size(); }
    size_t liveBytes() const noexcept { return live_bytes_; }
    size_t peakBytes() const noexcept { return peak_bytes_; }
    size_t totalAllocs() const noexcept { return total_allocs_; }
    bool canaryCorrupted() const noexcept { return corrupted_; }

    vs_cosim_status verifyAll(std::string& detail) const {
        if (corrupted_) {
            detail = "heap block canary corrupted during free";
            return VS_COSIM_ERR_CANARY_CORRUPTED;
        }
        for (const auto& kv : live_) {
            if (!checkCanaries(static_cast<const uint8_t*>(kv.first), kv.second.req_size)) {
                detail = "live heap block canary corrupted";
                return VS_COSIM_ERR_CANARY_CORRUPTED;
            }
        }
        if (!live_.empty() || live_bytes_ != 0) {
            detail = "leaked " + std::to_string(live_.size()) + " block(s) (" +
                     std::to_string(live_bytes_) + " bytes)";
            return VS_COSIM_ERR_MEMORY_LEAK;
        }
        return VS_COSIM_OK;
    }

private:
    size_t max_bytes_ = 0;
    size_t live_bytes_ = 0;
    size_t peak_bytes_ = 0;
    size_t total_allocs_ = 0;
    bool corrupted_ = false;
    std::unordered_map<void*, BlockMeta> live_;

    static bool checkCanaries(const uint8_t* user_ptr, size_t req_size) noexcept {
        uint64_t head = 0, tail = 0;
        std::memcpy(&head, user_ptr - sizeof(uint64_t), sizeof(uint64_t));
        std::memcpy(&tail, user_ptr + req_size, sizeof(uint64_t));
        return head == kHeadCanary && tail == kTailCanary;
    }

    static void* allocThunk(void* user, size_t size, size_t align) noexcept {
        return static_cast<TrackedAllocator*>(user)->allocImpl(size, align);
    }

    static void freeThunk(void* user, void* ptr, size_t size) noexcept {
        static_cast<TrackedAllocator*>(user)->freeImpl(ptr, size);
    }

    void* allocImpl(size_t size, size_t align) noexcept {
        if (size == 0) size = 1;
        if (align < alignof(max_align_t)) align = alignof(max_align_t);
        if ((align & (align - 1)) != 0) return nullptr;
        if (size > max_bytes_ || live_bytes_ > max_bytes_ - size) return nullptr;

        size_t total = size + align + sizeof(uint64_t) * 2;
        void* raw = std::malloc(total);
        if (!raw) return nullptr;

        uintptr_t base = reinterpret_cast<uintptr_t>(raw) + sizeof(uint64_t);
        uintptr_t aligned = (base + (align - 1)) & ~(align - 1);
        uint8_t* user_ptr = reinterpret_cast<uint8_t*>(aligned);
        uint64_t hc = kHeadCanary, tc = kTailCanary;
        std::memcpy(user_ptr - sizeof(uint64_t), &hc, sizeof(uint64_t));
        std::memcpy(user_ptr + size, &tc, sizeof(uint64_t));

        try {
            live_.emplace(user_ptr, BlockMeta{raw, size, static_cast<size_t>(aligned - reinterpret_cast<uintptr_t>(raw))});
        } catch (...) {
            std::free(raw);
            return nullptr;
        }
        live_bytes_ += size;
        if (live_bytes_ > peak_bytes_) peak_bytes_ = live_bytes_;
        ++total_allocs_;
        return user_ptr;
    }

    void freeImpl(void* ptr, size_t /*size*/) noexcept {
        if (!ptr) return;
        auto it = live_.find(ptr);
        if (it == live_.end()) {
            corrupted_ = true;
            return;
        }
        if (!checkCanaries(static_cast<const uint8_t*>(ptr), it->second.req_size)) {
            corrupted_ = true;
        }
        live_bytes_ -= it->second.req_size;
        std::free(it->second.raw);
        live_.erase(it);
    }
};

namespace detail {

/*
 * Shared-library loading. Paths are UTF-8; on Windows, text that is not valid UTF-8 is
 * read in the active code page, which is what a narrow main() receives in argv.
 */
#if defined(_WIN32)
inline std::wstring widen(const std::string& text) {
    if (text.empty()) return {};
    const int len = static_cast<int>(text.size());
    UINT cp = CP_UTF8;
    int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, text.data(), len, nullptr, 0);
    if (n <= 0) {
        cp = CP_ACP;
        n = MultiByteToWideChar(cp, 0, text.data(), len, nullptr, 0);
    }
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(cp, 0, text.data(), len, out.data(), n);
    return out;
}

inline std::string windowsError(DWORD code) {
    char buf[256]{};
    DWORD n = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
                             buf, static_cast<DWORD>(sizeof(buf)), nullptr);
    while (n > 0 && (buf[n - 1] == '\r' || buf[n - 1] == '\n' || buf[n - 1] == ' ')) --n;
    std::string out(buf, n);
    if (!out.empty()) out += ' ';
    return out + "(Windows error " + std::to_string(code) + ")";
}
#endif

inline void* loadLibrary(const std::string& path, std::string& error) {
#if defined(_WIN32)
    std::wstring wide = widen(path);
    DWORD flags = 0;
    if (wide.find_first_of(L"/\\") != std::wstring::npos) {
        /* Resolve to a full path so DLLs next to the plugin are found too. */
        const DWORD n = GetFullPathNameW(wide.c_str(), 0, nullptr, nullptr);
        std::wstring full(n, L'\0');
        const DWORD used = n ? GetFullPathNameW(wide.c_str(), n, full.data(), nullptr) : 0;
        if (used > 0 && used < n) {
            full.resize(used);
            wide = std::move(full);
            flags = LOAD_WITH_ALTERED_SEARCH_PATH;
        }
    }
    DWORD old_mode = 0;
    SetThreadErrorMode(SEM_FAILCRITICALERRORS, &old_mode); /* report a bad DLL here, not in a dialog box */
    HMODULE module = LoadLibraryExW(wide.c_str(), nullptr, flags);
    const DWORD code = module ? 0 : GetLastError();
    SetThreadErrorMode(old_mode, nullptr);
    if (!module) error = path + ": " + windowsError(code);
    return reinterpret_cast<void*>(module);
#else
    void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        const char* err = dlerror();
        error = err ? err : "failed to load cosim plugin";
    }
    return handle;
#endif
}

inline void* findSymbol(void* library, const char* name) noexcept {
#if defined(_WIN32)
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(library), name));
#else
    return dlsym(library, name);
#endif
}

inline void unloadLibrary(void* library) noexcept {
#if defined(_WIN32)
    FreeLibrary(static_cast<HMODULE>(library));
#else
    dlclose(library);
#endif
}

/*
 * Optional fault guard.
 * Catches synchronous hardware/abort faults inside a cosim plugin call and maps
 * them to VS_COSIM_ERR_CRASH with exact device/phase/time attribution. As with
 * siglongjmp, the plugin's own frames are abandoned without running destructors.
 * On Windows, abort() is caught only if the plugin and the host share the C runtime DLL
 * (/MD, -fms-runtime-lib=dll); an isolated worker contains it either way.
 */
struct FaultContext {
#if defined(_WIN32)
    jmp_buf env{};
#else
    sigjmp_buf env{};
#endif
    volatile sig_atomic_t active = 0;
    volatile sig_atomic_t caught_sig = 0; /* signal number; on Windows an exception code, or SIGABRT */
    const char* device = "";
    const char* phase = "";
    uint64_t sim_time = 0;
};

inline thread_local FaultContext g_fault_ctx{};

#if defined(_WIN32)
inline const char* exceptionName(DWORD code) noexcept {
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION:         return "access violation";
        case EXCEPTION_IN_PAGE_ERROR:            return "in-page error";
        case EXCEPTION_DATATYPE_MISALIGNMENT:    return "misaligned access";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:    return "array bounds exceeded";
        case EXCEPTION_ILLEGAL_INSTRUCTION:      return "illegal instruction";
        case EXCEPTION_PRIV_INSTRUCTION:         return "privileged instruction";
        case EXCEPTION_INT_DIVIDE_BY_ZERO:       return "integer divide by zero";
        case EXCEPTION_INT_OVERFLOW:             return "integer overflow";
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:       return "floating-point divide by zero";
        case EXCEPTION_FLT_INVALID_OPERATION:    return "invalid floating-point operation";
        case EXCEPTION_FLT_OVERFLOW:             return "floating-point overflow";
        case EXCEPTION_STACK_OVERFLOW:           return "stack overflow";
        case 0xC0000409u:                        return "fail-fast abort"; /* STATUS_STACK_BUFFER_OVERRUN */
        case 0xC0000374u:                        return "heap corruption"; /* STATUS_HEAP_CORRUPTION */
        default:                                 return nullptr;
    }
}

inline std::string describeFault(int sig) {
    if (sig == SIGABRT) return "trapped abort()";
    const DWORD code = static_cast<DWORD>(sig);
    const char* name = exceptionName(code);
    char hex[16];
    std::snprintf(hex, sizeof(hex), "0x%08lX", static_cast<unsigned long>(code));
    return std::string("trapped fatal exception ") + (name ? name : "unknown") + " (" + hex + ")";
}

[[noreturn]] inline void cosimFaultLanding() { longjmp(g_fault_ctx.env, 1); }

/* Runs before any handler in the plugin's frames, so a noexcept plugin entry point cannot
 * turn the fault into std::terminate. longjmp must not be called from inside exception
 * dispatch, so resume the thread at cosimFaultLanding instead. */
inline LONG CALLBACK cosimExceptionHandler(EXCEPTION_POINTERS* info) {
    if (!g_fault_ctx.active) return EXCEPTION_CONTINUE_SEARCH;
    const DWORD code = info->ExceptionRecord->ExceptionCode;
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION:
        case EXCEPTION_IN_PAGE_ERROR:
        case EXCEPTION_DATATYPE_MISALIGNMENT:
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        case EXCEPTION_ILLEGAL_INSTRUCTION:
        case EXCEPTION_PRIV_INSTRUCTION:
        case EXCEPTION_INT_DIVIDE_BY_ZERO:
        case EXCEPTION_INT_OVERFLOW:
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:
        case EXCEPTION_FLT_INVALID_OPERATION:
        case EXCEPTION_FLT_OVERFLOW:
            break;
        default: /* C++ exceptions, breakpoints, stack overflow (no stack left to recover on) */
            return EXCEPTION_CONTINUE_SEARCH;
    }
    g_fault_ctx.caught_sig = static_cast<sig_atomic_t>(code);
    g_fault_ctx.active = 0;
    CONTEXT* ctx = info->ContextRecord;
#  if defined(_M_X64) || defined(__x86_64__)
    ctx->Rsp = (ctx->Rsp & ~DWORD64{15}) - 64 - 8; /* home space, aligned as after a call */
    ctx->Rip = reinterpret_cast<DWORD64>(&cosimFaultLanding);
#  elif defined(_M_ARM64) || defined(__aarch64__)
    ctx->Sp = (ctx->Sp & ~DWORD64{15}) - 64;
    ctx->Pc = reinterpret_cast<DWORD64>(&cosimFaultLanding);
#  else
#    error "cosim fault guard supports x64 and ARM64 Windows only"
#  endif
    return EXCEPTION_CONTINUE_EXECUTION;
}

/* abort() raises SIGABRT as an ordinary call on the aborting thread. */
inline void cosimAbortHandler(int sig) {
    if (g_fault_ctx.active) {
        g_fault_ctx.caught_sig = sig;
        g_fault_ctx.active = 0;
        longjmp(g_fault_ctx.env, 1);
    }
    std::signal(sig, SIG_DFL);
    std::raise(sig);
}
#else
inline void cosimSignalHandler(int sig) {
    if (g_fault_ctx.active) {
        g_fault_ctx.caught_sig = sig;
        g_fault_ctx.active = 0;
        siglongjmp(g_fault_ctx.env, sig ? sig : 1);
    }
    std::signal(sig, SIG_DFL);
    std::raise(sig);
}

inline const char* signalName(int sig) noexcept {
    switch (sig) {
        case SIGSEGV: return "SIGSEGV";
        case SIGBUS:  return "SIGBUS";
        case SIGFPE:  return "SIGFPE";
        case SIGILL:  return "SIGILL";
        case SIGABRT: return "SIGABRT";
        default:      return "SIGNAL";
    }
}

inline std::string describeFault(int sig) {
    return std::string("trapped fatal signal ") + signalName(sig) + " (" + std::to_string(sig) + ")";
}
#endif

template <class Fn>
inline vs_cosim_status invokeGuarded(bool guard_signals, const char* dev, const char* phase,
                                     uint64_t sim_time, int& out_signal, Fn&& fn) noexcept {
    out_signal = 0;
    g_fault_ctx.device = dev;
    g_fault_ctx.phase = phase;
    g_fault_ctx.sim_time = sim_time;
    if (!guard_signals) {
        return fn();
    }
#if defined(_WIN32)
    void* const handler = AddVectoredExceptionHandler(1, &cosimExceptionHandler);
    const auto prev_abort = std::signal(SIGABRT, &cosimAbortHandler);
    g_fault_ctx.caught_sig = 0;
    vs_cosim_status st = VS_COSIM_OK;
    if (setjmp(g_fault_ctx.env) == 0) {
        /* A zero frame makes longjmp restore registers without unwinding the plugin's frames. */
        reinterpret_cast<_JUMP_BUFFER*>(&g_fault_ctx.env)->Frame = 0;
        g_fault_ctx.active = 1;
        st = fn();
        g_fault_ctx.active = 0;
    } else {
        out_signal = static_cast<int>(g_fault_ctx.caught_sig);
        st = VS_COSIM_ERR_CRASH;
    }
    std::signal(SIGABRT, prev_abort);
    if (handler) RemoveVectoredExceptionHandler(handler);
    return st;
#else
    constexpr int kSigs[5] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT};
    struct sigaction prev[5]{};
    struct sigaction sa{};
    sa.sa_handler = &cosimSignalHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_NODEFER;
    for (int i = 0; i < 5; ++i) sigaction(kSigs[i], &sa, &prev[i]);

    g_fault_ctx.caught_sig = 0;
    g_fault_ctx.active = 1;
    vs_cosim_status st = VS_COSIM_OK;
    if (sigsetjmp(g_fault_ctx.env, 1) == 0) {
        st = fn();
        g_fault_ctx.active = 0;
    } else {
        out_signal = static_cast<int>(g_fault_ctx.caught_sig);
        st = VS_COSIM_ERR_CRASH;
    }
    for (int i = 0; i < 5; ++i) sigaction(kSigs[i], &prev[i], nullptr);
    return st;
#endif
}

} // namespace detail

/*
 * Caller-owned static slab helper (compile-time fixed buffer with zero heap).
 */
template <size_t Bytes, size_t Align = 64>
struct alignas(Align) StaticSlab {
    static constexpr size_t kCanaryBytes = 64;
    alignas(Align) uint8_t storage[Bytes + kCanaryBytes * 2]{};
    uint8_t* data() noexcept { return storage; }
    size_t size() const noexcept { return sizeof(storage); }
};

/*
 * Guarded cosim device wrapper managing a single plugin or static vtable instance.
 * Enforces:
 *   - 64-byte leading and trailing guard canaries around the aligned state slab
 *   - Strict static mode (alloc == nullptr) or tracked-allocator leak checking
 *   - Optional crash trapping
 *   - Structured CosimFault diagnostics on every error
 */
class GuardedDevice {
public:
    static constexpr size_t kGuardBytes = 64;
    static constexpr uint8_t kLeadByte = 0x5A;
    static constexpr uint8_t kTrailByte = 0xA5;

    GuardedDevice() = default;
    ~GuardedDevice() {
        try {
            close(false);
        } catch (...) {
        }
    }

    GuardedDevice(const GuardedDevice&) = delete;
    GuardedDevice& operator=(const GuardedDevice&) = delete;

    /* Load a compiled shared library exporting velosim_cosim_get_vtable. */
    void openPlugin(std::string instance_name, const std::string& plugin_path,
                    const std::string& config = "", CosimOptions opts = {},
                    uint8_t* external_slab = nullptr, size_t external_slab_bytes = 0) {
        close(false);
        std::string load_error;
        void* handle = detail::loadLibrary(plugin_path, load_error);
        if (!handle) {
            throw CosimFault(VS_COSIM_ERR_INVALID_ARG, instance_name, "dlopen", 0, load_error);
        }
        auto getter = reinterpret_cast<vs_cosim_get_vtable_fn>(detail::findSymbol(handle, VS_COSIM_ENTRY_SYMBOL));
        if (!getter) {
            detail::unloadLibrary(handle);
            throw CosimFault(VS_COSIM_ERR_ABI_MISMATCH, instance_name, "dlsym", 0,
                             "missing symbol " VS_COSIM_ENTRY_SYMBOL);
        }
        const vs_cosim_vtable* vt = getter();
        dl_handle_ = handle;
        try {
            openVtable(std::move(instance_name), vt, config, opts, external_slab, external_slab_bytes);
        } catch (...) {
            detail::unloadLibrary(dl_handle_);
            dl_handle_ = nullptr;
            throw;
        }
    }

    /* Bind directly to an in-process vtable (zero dlopen). */
    void openVtable(std::string instance_name, const vs_cosim_vtable* vt,
                    const std::string& config = "", CosimOptions opts = {},
                    uint8_t* external_slab = nullptr, size_t external_slab_bytes = 0) {
        if (initialized_) close(false);
        name_ = std::move(instance_name);
        opts_ = opts;
        vt_ = vt;
        if (!vt_ || vt_->abi_version != VS_COSIM_ABI_VERSION || vt_->magic != VS_COSIM_MAGIC) {
            vt_ = nullptr;
            throw CosimFault(VS_COSIM_ERR_ABI_MISMATCH, name_, "open", 0, "invalid cosim vtable or ABI version");
        }
        if (!vt_->query_layout || !vt_->describe_ports || !vt_->init || !vt_->step || !vt_->destroy) {
            vt_ = nullptr;
            throw CosimFault(VS_COSIM_ERR_ABI_MISMATCH, name_, "open", 0, "incomplete cosim vtable");
        }

        const char* cfg_cstr = config.empty() ? nullptr : config.c_str();
        vs_cosim_status st = vt_->query_layout(cfg_cstr, &layout_);
        if (st != VS_COSIM_OK) {
            vt_ = nullptr;
            throw CosimFault(st, name_, "query_layout", 0, "query_layout failed");
        }
        if (layout_.abi_version != VS_COSIM_ABI_VERSION || layout_.state_bytes == 0 ||
            layout_.state_align == 0 || (layout_.state_align & (layout_.state_align - 1)) != 0) {
            vt_ = nullptr;
            throw CosimFault(VS_COSIM_ERR_ALIGNMENT, name_, "query_layout", 0, "invalid layout or alignment");
        }

        in_ports_.assign(layout_.in_port_count, vs_cosim_port_desc{});
        out_ports_.assign(layout_.out_port_count, vs_cosim_port_desc{});
        st = vt_->describe_ports(cfg_cstr,
                                 in_ports_.empty() ? nullptr : in_ports_.data(), layout_.in_port_count,
                                 out_ports_.empty() ? nullptr : out_ports_.data(), layout_.out_port_count);
        if (st != VS_COSIM_OK) {
            vt_ = nullptr;
            throw CosimFault(st, name_, "describe_ports", 0, "describe_ports failed");
        }

        /* Allocate aligned static slab + leading/trailing 64-byte guard canaries. */
        size_t align = std::max(layout_.state_align, size_t{64});
        size_t needed = kGuardBytes + layout_.state_bytes + kGuardBytes + align;
        uint8_t* raw = nullptr;
        if (external_slab) {
            if (external_slab_bytes < needed) {
                vt_ = nullptr;
                throw CosimFault(VS_COSIM_ERR_BUFFER_TOO_SMALL, name_, "init", 0,
                                 "caller static slab too small (need " + std::to_string(needed) + " bytes)");
            }
            raw = external_slab;
            owns_slab_ = false;
        } else {
            owned_slab_.assign(needed, 0);
            raw = owned_slab_.data();
            owns_slab_ = true;
        }

        uintptr_t base = reinterpret_cast<uintptr_t>(raw) + kGuardBytes;
        uintptr_t aligned = (base + (align - 1)) & ~(align - 1);
        state_ptr_ = reinterpret_cast<uint8_t*>(aligned);
        lead_guard_ = state_ptr_ - kGuardBytes;
        trail_guard_ = state_ptr_ + layout_.state_bytes;
        std::memset(lead_guard_, kLeadByte, kGuardBytes);
        std::memset(trail_guard_, kTrailByte, kGuardBytes);
        std::memset(state_ptr_, 0, layout_.state_bytes);

        tracked_alloc_.reset();
        vs_cosim_allocator c_alloc{};
        const vs_cosim_allocator* alloc_arg = nullptr;
        if (opts_.allow_heap) {
            tracked_alloc_ = std::make_unique<TrackedAllocator>(opts_.max_heap_bytes);
            c_alloc = tracked_alloc_->c_allocator();
            alloc_arg = &c_alloc;
        }

        int sig = 0;
        st = detail::invokeGuarded(opts_.guard_signals, name_.c_str(), "init", 0, sig, [&]() {
            return vt_->init(state_ptr_, layout_.state_bytes, cfg_cstr, alloc_arg);
        });
        if (st != VS_COSIM_OK) {
            std::string msg = formatFailure(st, sig);
            state_ptr_ = nullptr;
            vt_ = nullptr;
            throw CosimFault(st, name_, "init", 0, msg);
        }
        initialized_ = true;
        verifyIntegrity("init", 0);
    }

    void reset(uint64_t sim_time = 0) {
        requireInitialized("reset", sim_time);
        if (!vt_->reset) return;
        int sig = 0;
        vs_cosim_status st = detail::invokeGuarded(opts_.guard_signals, name_.c_str(), "reset", sim_time, sig, [&]() {
            return vt_->reset(state_ptr_);
        });
        if (st != VS_COSIM_OK) throw CosimFault(st, name_, "reset", sim_time, formatFailure(st, sig));
        if (opts_.check_canaries_each_step) verifyIntegrity("reset", sim_time);
    }

    inline void step(uint64_t sim_time, const vs_cosim_w4* in_pins, vs_cosim_w4* out_pins) {
        if (!initialized_) [[unlikely]] {
            throw CosimFault(VS_COSIM_ERR_INVALID_ARG, name_, "step", sim_time, "device not initialized");
        }
        vs_cosim_status st;
        int sig = 0;
        if (!opts_.guard_signals) [[likely]] {
            st = vt_->step(state_ptr_, sim_time, in_pins, out_pins);
        } else {
            st = detail::invokeGuarded(true, name_.c_str(), "step", sim_time, sig, [&]() {
                return vt_->step(state_ptr_, sim_time, in_pins, out_pins);
            });
        }
        if (st != VS_COSIM_OK) [[unlikely]] {
            throw CosimFault(st, name_, "step", sim_time, formatFailure(st, sig));
        }
        if (opts_.check_canaries_each_step) [[unlikely]] {
            verifyIntegrity("step", sim_time);
        }
    }

    void verifyIntegrity(const char* phase = "verify", uint64_t sim_time = 0) const {
        if (!state_ptr_) return;
        for (size_t i = 0; i < kGuardBytes; ++i) {
            if (lead_guard_[i] != kLeadByte) {
                throw CosimFault(VS_COSIM_ERR_CANARY_CORRUPTED, name_, phase, sim_time,
                                 "leading static-slab guard canary overwritten (buffer underrun)");
            }
            if (trail_guard_[i] != kTrailByte) {
                throw CosimFault(VS_COSIM_ERR_CANARY_CORRUPTED, name_, phase, sim_time,
                                 "trailing static-slab guard canary overwritten (buffer overrun)");
            }
        }
    }

    /* Destroy device and strictly verify zero memory leaks and intact guard canaries. */
    void close(bool throw_on_fault = true) {
        vs_cosim_status first_err = VS_COSIM_OK;
        std::string first_msg;

        if (initialized_ && vt_ && state_ptr_) {
            int sig = 0;
            vs_cosim_status st = detail::invokeGuarded(opts_.guard_signals, name_.c_str(), "destroy", 0, sig, [&]() {
                return vt_->destroy(state_ptr_);
            });
            if (st != VS_COSIM_OK) {
                first_err = st;
                first_msg = formatFailure(st, sig);
            }
            /* Check static slab canaries after destroy. */
            if (first_err == VS_COSIM_OK) {
                for (size_t i = 0; i < kGuardBytes; ++i) {
                    if (lead_guard_[i] != kLeadByte || trail_guard_[i] != kTrailByte) {
                        first_err = VS_COSIM_ERR_CANARY_CORRUPTED;
                        first_msg = "static-slab guard canary corrupted";
                        break;
                    }
                }
            }
            /* Check tracked allocator for leaks or heap block corruption. */
            if (first_err == VS_COSIM_OK && tracked_alloc_) {
                std::string detail;
                vs_cosim_status ast = tracked_alloc_->verifyAll(detail);
                if (ast != VS_COSIM_OK) {
                    first_err = ast;
                    first_msg = detail;
                }
            }
        }

        initialized_ = false;
        state_ptr_ = nullptr;
        lead_guard_ = nullptr;
        trail_guard_ = nullptr;
        tracked_alloc_.reset();
        owned_slab_.clear();
        vt_ = nullptr;
        if (dl_handle_) {
            detail::unloadLibrary(dl_handle_);
            dl_handle_ = nullptr;
        }
        if (throw_on_fault && first_err != VS_COSIM_OK) {
            throw CosimFault(first_err, name_, "destroy", 0, first_msg);
        }
    }

    std::vector<uint8_t> snapshot() const {
        requireInitialized("snapshot", 0);
        std::vector<uint8_t> buf(layout_.state_bytes);
        if (vt_->snapshot) {
            size_t written = 0;
            vs_cosim_status st = vt_->snapshot(state_ptr_, buf.data(), buf.size(), &written);
            if (st == VS_COSIM_ERR_BUFFER_TOO_SMALL && written > buf.size()) {
                buf.resize(written);
                written = 0;
                st = vt_->snapshot(state_ptr_, buf.data(), buf.size(), &written);
            }
            if (st != VS_COSIM_OK) throw CosimFault(st, name_, "snapshot", 0, formatFailure(st, 0));
            buf.resize(written);
            return buf;
        }
        if ((layout_.caps & VS_COSIM_CAP_STATIC_ONLY) != 0) {
            std::memcpy(buf.data(), state_ptr_, layout_.state_bytes);
            return buf;
        }
        throw CosimFault(VS_COSIM_ERR_UNSUPPORTED, name_, "snapshot", 0, "device does not support snapshot");
    }

    void restore(const std::vector<uint8_t>& snap) {
        requireInitialized("restore", 0);
        if (vt_->restore) {
            vs_cosim_status st = vt_->restore(state_ptr_, snap.data(), snap.size());
            if (st != VS_COSIM_OK) throw CosimFault(st, name_, "restore", 0, formatFailure(st, 0));
            return;
        }
        if ((layout_.caps & VS_COSIM_CAP_STATIC_ONLY) != 0 && snap.size() == layout_.state_bytes) {
            std::memcpy(state_ptr_, snap.data(), layout_.state_bytes);
            return;
        }
        throw CosimFault(VS_COSIM_ERR_UNSUPPORTED, name_, "restore", 0, "device does not support restore");
    }

    vs_cosim_w4 readMem(uint64_t word_addr) const {
        requireInitialized("readMem", 0);
        if (!vt_->read_mem) throw CosimFault(VS_COSIM_ERR_UNSUPPORTED, name_, "readMem", 0, "backdoor unsupported");
        vs_cosim_w4 val{0, 0};
        vs_cosim_status st = vt_->read_mem(state_ptr_, word_addr, &val);
        if (st != VS_COSIM_OK) throw CosimFault(st, name_, "readMem", 0, formatFailure(st, 0));
        return val;
    }

    void writeMem(uint64_t word_addr, vs_cosim_w4 val) {
        requireInitialized("writeMem", 0);
        if (!vt_->write_mem) throw CosimFault(VS_COSIM_ERR_UNSUPPORTED, name_, "writeMem", 0, "backdoor unsupported");
        vs_cosim_status st = vt_->write_mem(state_ptr_, word_addr, val);
        if (st != VS_COSIM_OK) throw CosimFault(st, name_, "writeMem", 0, formatFailure(st, 0));
    }

    size_t loadHex(const std::string& path, uint64_t base_word_addr = 0) {
        requireInitialized("loadHex", 0);
        if (!vt_->load_hex) throw CosimFault(VS_COSIM_ERR_UNSUPPORTED, name_, "loadHex", 0, "load_hex unsupported");
        size_t loaded = 0;
        vs_cosim_status st = vt_->load_hex(state_ptr_, path.c_str(), base_word_addr, &loaded);
        if (st != VS_COSIM_OK) throw CosimFault(st, name_, "loadHex", 0, formatFailure(st, 0));
        return loaded;
    }

    const std::string& name() const noexcept { return name_; }
    const vs_cosim_layout& layout() const noexcept { return layout_; }
    const std::vector<vs_cosim_port_desc>& inputPorts() const noexcept { return in_ports_; }
    const std::vector<vs_cosim_port_desc>& outputPorts() const noexcept { return out_ports_; }
    bool isOpen() const noexcept { return initialized_; }
    size_t liveHeapBlocks() const noexcept { return tracked_alloc_ ? tracked_alloc_->liveBlocks() : 0; }
    size_t liveHeapBytes() const noexcept { return tracked_alloc_ ? tracked_alloc_->liveBytes() : 0; }
    size_t peakHeapBytes() const noexcept { return tracked_alloc_ ? tracked_alloc_->peakBytes() : 0; }

private:
    std::string name_;
    CosimOptions opts_{};
    const vs_cosim_vtable* vt_ = nullptr;
    vs_cosim_layout layout_{};
    std::vector<vs_cosim_port_desc> in_ports_;
    std::vector<vs_cosim_port_desc> out_ports_;
    std::vector<uint8_t> owned_slab_;
    bool owns_slab_ = false;
    uint8_t* state_ptr_ = nullptr;
    uint8_t* lead_guard_ = nullptr;
    uint8_t* trail_guard_ = nullptr;
    std::unique_ptr<TrackedAllocator> tracked_alloc_;
    bool initialized_ = false;
    void* dl_handle_ = nullptr;

    void requireInitialized(const char* phase, uint64_t t) const {
        if (!initialized_ || !vt_ || !state_ptr_) {
            throw CosimFault(VS_COSIM_ERR_INVALID_ARG, name_, phase, t, "device not initialized");
        }
    }

    std::string formatFailure(vs_cosim_status st, int sig) const {
        if (st == VS_COSIM_ERR_CRASH && sig != 0) {
            return detail::describeFault(sig);
        }
        if (vt_ && vt_->last_error && state_ptr_) {
            const char* err = vt_->last_error(state_ptr_);
            if (err && *err) return std::string(err);
        }
        return std::string(vs_cosim_status_name(st));
    }
};

/*
 * Unified C++20 Cosimulation & Listener Session.
 * Wraps any generated VeloSim C++ vsrtl::Model (TModel) with:
 *   - Pre-bound flat W4 pin attachment for zero-string-lookup cosim stepping
 *   - Typed C++20 listeners (onStart, onEval, onValueChange, onReadOnly, onEnd)
 *   - Zero-VPI bulk internal signal snapshot (copySignals)
 *   - Atomic DUT + CosimDevice snapshot()/restore()
 */
template <class TModel>
class CosimSession {
public:
    struct Snapshot {
        decltype(std::declval<const TModel&>().snapshot()) dut;
        std::vector<std::vector<uint8_t>> devices;
    };

    struct ValueChangeEvent {
        size_t signal_id;
        const char* signal_name;
        uint64_t sim_time;
        vs_cosim_w4 value;
    };

    explicit CosimSession(TModel& dut) : dut_(dut) {
        const auto& sigs = dut_.signals();
        by_name_.reserve(sigs.size());
        masks_.resize(sigs.size());
        for (size_t i = 0; i < sigs.size(); ++i) {
            if (sigs[i].name) by_name_[sigs[i].name] = i;
            masks_[i] = sigs[i].width >= 64 ? ~uint64_t(0) : ((uint64_t(1) << sigs[i].width) - 1ULL);
        }
    }

    ~CosimSession() {
        for (auto& b : bindings_) {
            if (b.owned) b.owned->close(false);
        }
    }

    TModel& dut() noexcept { return dut_; }
    const TModel& dut() const noexcept { return dut_; }

    int findSignal(const std::string& name) const {
        auto it = by_name_.find(name);
        if (it != by_name_.end()) return static_cast<int>(it->second);
        std::string n = name;
        if (n.rfind("TOP.", 0) == 0) n.erase(0, 4);
        std::string pref = dut_.name() + ".";
        if (n.rfind(pref, 0) == 0) n.erase(0, pref.size());
        auto it2 = by_name_.find(n);
        return it2 != by_name_.end() ? static_cast<int>(it2->second) : -1;
    }

    /* Zero-VPI direct internal signal read as 16-byte W4. */
    inline vs_cosim_w4 getSignalW4(size_t id) const {
        const auto w = dut_.get(id);
        const uint64_t m = masks_[id];
        return vs_cosim_w4{(w.v.limb[0] | w.x.limb[0]) & m, (w.x.limb[0] | w.z.limb[0]) & m};
    }

    /* Zero-VPI direct input port write from 16-byte W4. */
    inline void putSignalW4(size_t id, vs_cosim_w4 val) {
        using ModelWord = decltype(dut_.get(size_t{0}));
        const int w = dut_.signals()[id].width;
        const uint64_t m = masks_[id];
        const uint64_t a = val.a & m;
        const uint64_t b = val.b & m;
        ModelWord dst{};
        dst.w = w;
        dst.v.limb[0] = a & ~b;
        dst.x.limb[0] = a & b;
        dst.z.limb[0] = ~a & b;
        dut_.put(id, dst);
    }

    /* Zero-VPI bulk copy of all DUT signals (ports + internals) for GUI/telemetry frames. */
    void copySignals(vs_cosim_w4* dest, size_t count) const {
        const size_t n = std::min(count, masks_.size());
        for (size_t i = 0; i < n; ++i) dest[i] = getSignalW4(i);
    }

    /* Attach an already-opened GuardedDevice by prefix + optional explicit pin overrides. */
    GuardedDevice& attach(GuardedDevice& dev, const std::string& dut_prefix = "",
                          const std::unordered_map<std::string, std::string>& pin_map = {}) {
        bindings_.push_back(makeBinding(&dev, nullptr, dut_prefix, pin_map));
        return dev;
    }

    /* Load and attach a compiled cosim plugin (.so/.dylib/.dll) owned by this session. */
    GuardedDevice& attachPlugin(const std::string& instance_name, const std::string& plugin_path,
                                const std::string& dut_prefix = "", const std::string& config = "",
                                CosimOptions opts = {},
                                const std::unordered_map<std::string, std::string>& pin_map = {}) {
        auto dev = std::make_unique<GuardedDevice>();
        dev->openPlugin(instance_name, plugin_path, config, opts);
        GuardedDevice* raw = dev.get();
        bindings_.push_back(makeBinding(raw, std::move(dev), dut_prefix, pin_map));
        return *raw;
    }

    /* Load and attach a plugin inside an isolated OS worker process via libvelosim_cosim_isolated. */
    GuardedDevice& attachIsolatedPlugin(const std::string& instance_name,
                                        const std::string& isolated_proxy_path,
                                        const std::string& worker_exe_path,
                                        const std::string& plugin_path,
                                        const std::string& dut_prefix = "",
                                        const std::string& inner_config = "",
                                        CosimOptions inner_opts = {},
                                        uint32_t timeout_ms = 2000,
                                        const std::unordered_map<std::string, std::string>& pin_map = {}) {
        std::string proxy_cfg = "worker=" + worker_exe_path +
                                "|plugin=" + plugin_path +
                                "|timeout_ms=" + std::to_string(timeout_ms) +
                                "|allow_heap=" + (inner_opts.allow_heap ? "1" : "0") +
                                "|max_heap=" + std::to_string(inner_opts.max_heap_bytes) +
                                "|check_canaries=" + (inner_opts.check_canaries_each_step ? "1" : "0") +
                                "|inner=" + inner_config;
        return attachPlugin(instance_name, isolated_proxy_path, dut_prefix, proxy_cfg, CosimOptions{}, pin_map);
    }

    /* Register typed listeners (parity with Rust/C# VpiSession + external tool hooks). */
    void onStart(std::function<void(CosimSession&)> cb) { on_start_.push_back(std::move(cb)); }
    void onEval(std::function<void(CosimSession&, uint64_t)> cb) { on_eval_.push_back(std::move(cb)); }
    void onReadOnly(std::function<void(CosimSession&, uint64_t)> cb) { on_readonly_.push_back(std::move(cb)); }
    void onEnd(std::function<void(CosimSession&)> cb) { on_end_.push_back(std::move(cb)); }
    void onValueChange(const std::string& signal_name, std::function<void(const ValueChangeEvent&)> cb) {
        int id = findSignal(signal_name);
        if (id < 0) throw std::invalid_argument("unknown signal for listener: " + signal_name);
        watchers_.push_back(Watcher{static_cast<size_t>(id), getSignalW4(static_cast<size_t>(id)), std::move(cb)});
    }

    /*
     * Evaluate DUT + step all attached cosim devices in deterministic lockstep:
     *   1. On first eval, fire onStart listeners.
     *   2. Settle/evaluate DUT.
     *   3. For each attached device: gather bound DUT signals -> device.step() -> drive bound DUT inputs.
     *   4. If any device drove updated outputs into the DUT, re-settle DUT combinational paths.
     *   5. Fire value-change, eval, and read-only listeners.
     */
    void eval() {
        if (!started_) {
            started_ = true;
            for (auto& cb : on_start_) cb(*this);
        }
        dut_.eval();
        const uint64_t t = dut_.time();
        bool drove_any = false;
        for (auto& b : bindings_) {
            for (size_t i = 0; i < b.in_sig_ids.size(); ++i) {
                b.in_buf[i] = getSignalW4(b.in_sig_ids[i]);
            }
            b.dev->step(t, b.in_buf.data(), b.out_buf.data());
            for (size_t i = 0; i < b.out_sig_ids.size(); ++i) {
                const size_t sid = b.out_sig_ids[i];
                const vs_cosim_w4 next = b.out_buf[i];
                if (!b.out_valid[i] || b.prev_out[i].a != next.a || b.prev_out[i].b != next.b) {
                    b.prev_out[i] = next;
                    b.out_valid[i] = 1;
                    putSignalW4(sid, next);
                    drove_any = true;
                }
            }
        }
        if (drove_any) {
            dut_.eval();
        }
        for (auto& w : watchers_) {
            vs_cosim_w4 cur = getSignalW4(w.sig_id);
            if (cur.a != w.prev.a || cur.b != w.prev.b) {
                w.prev = cur;
                w.cb(ValueChangeEvent{w.sig_id, dut_.signals()[w.sig_id].name, t, cur});
            }
        }
        for (auto& cb : on_eval_) cb(*this, t);
        for (auto& cb : on_readonly_) cb(*this, t);
    }

    void timeInc(uint64_t delta) { dut_.timeInc(delta); }

    /* Finalize DUT, fire onEnd listeners, and close owned devices with strict leak/canary checks. */
    void final() {
        if (finalized_) return;
        finalized_ = true;
        for (auto& cb : on_end_) cb(*this);
        dut_.final();
        for (auto& b : bindings_) {
            if (b.owned) b.owned->close(true);
        }
    }

    /* Atomic snapshot of DUT + all attached cosim devices. */
    Snapshot snapshot() const {
        Snapshot snap{dut_.snapshot(), {}};
        snap.devices.reserve(bindings_.size());
        for (const auto& b : bindings_) snap.devices.push_back(b.dev->snapshot());
        return snap;
    }

    /* Atomic restore of DUT + all attached cosim devices. */
    void restore(const Snapshot& snap) {
        if (snap.devices.size() != bindings_.size()) {
            throw std::invalid_argument("cosim snapshot device count mismatch");
        }
        dut_.restore(snap.dut);
        for (size_t i = 0; i < bindings_.size(); ++i) {
            bindings_[i].dev->restore(snap.devices[i]);
            std::fill(bindings_[i].out_valid.begin(), bindings_[i].out_valid.end(), 0);
        }
        for (auto& w : watchers_) w.prev = getSignalW4(w.sig_id);
    }

private:
    struct Binding {
        GuardedDevice* dev = nullptr;
        std::unique_ptr<GuardedDevice> owned;
        std::vector<size_t> in_sig_ids;
        std::vector<size_t> out_sig_ids;
        std::vector<vs_cosim_w4> in_buf;
        std::vector<vs_cosim_w4> out_buf;
        std::vector<vs_cosim_w4> prev_out;
        std::vector<uint8_t> out_valid;
    };

    struct Watcher {
        size_t sig_id;
        vs_cosim_w4 prev;
        std::function<void(const ValueChangeEvent&)> cb;
    };

    TModel& dut_;
    std::unordered_map<std::string, size_t> by_name_;
    std::vector<uint64_t> masks_;
    std::vector<Binding> bindings_;
    std::vector<Watcher> watchers_;
    std::vector<std::function<void(CosimSession&)>> on_start_;
    std::vector<std::function<void(CosimSession&, uint64_t)>> on_eval_;
    std::vector<std::function<void(CosimSession&, uint64_t)>> on_readonly_;
    std::vector<std::function<void(CosimSession&)>> on_end_;
    bool started_ = false;
    bool finalized_ = false;

    int resolvePort(const std::string& dev_port, const std::string& prefix,
                    const std::unordered_map<std::string, std::string>& pin_map) const {
        auto it = pin_map.find(dev_port);
        if (it != pin_map.end()) return findSignal(it->second);
        int id = findSignal(prefix + dev_port);
        if (id >= 0) return id;
        /* Common shared clock/reset fallback when prefixed device uses top-level clk/rst_n. */
        if (!prefix.empty()) {
            id = findSignal(dev_port);
            if (id >= 0) return id;
        }
        return -1;
    }

    Binding makeBinding(GuardedDevice* dev, std::unique_ptr<GuardedDevice> owned,
                        const std::string& prefix,
                        const std::unordered_map<std::string, std::string>& pin_map) const {
        Binding b;
        b.dev = dev;
        b.owned = std::move(owned);
        const auto& ips = dev->inputPorts();
        const auto& ops = dev->outputPorts();
        b.in_sig_ids.reserve(ips.size());
        b.out_sig_ids.reserve(ops.size());
        for (const auto& p : ips) {
            int sid = resolvePort(p.name, prefix, pin_map);
            if (sid < 0) {
                throw CosimFault(VS_COSIM_ERR_INVALID_ARG, dev->name(), "bind", 0,
                                 std::string("cannot bind device input pin '") + p.name + "'");
            }
            b.in_sig_ids.push_back(static_cast<size_t>(sid));
        }
        for (const auto& p : ops) {
            int sid = resolvePort(p.name, prefix, pin_map);
            if (sid < 0) {
                throw CosimFault(VS_COSIM_ERR_INVALID_ARG, dev->name(), "bind", 0,
                                 std::string("cannot bind device output pin '") + p.name + "'");
            }
            b.out_sig_ids.push_back(static_cast<size_t>(sid));
        }
        b.in_buf.resize(ips.size());
        b.out_buf.resize(ops.size());
        b.prev_out.resize(ops.size());
        b.out_valid.assign(ops.size(), 0);
        return b;
    }
};

} // namespace vsrtl::cosim
