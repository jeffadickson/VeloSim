#pragma once
/*
 * VeloSim Isolated Cosim Worker Shared-Memory IPC Layout
 *
 * Used between the parent host (velosim_cosim_isolated.hpp / libvelosim_cosim_isolated)
 * and the isolated child process (velosim_cosim_worker).
 *
 * Security & Reliability Guarantees:
 *   - Parent never dlopen()s the target plugin; all plugin code executes inside the worker.
 *   - Shared memory is created via mkstemp + immediate unlink + inherited fd (zero temp file leaks).
 *     On Windows it is an unnamed pagefile-backed section whose handle only the worker inherits.
 *   - Hot step() path uses atomic acquire/release spin-then-yield over flat W4 arrays (zero syscalls).
 *   - Fatal crashes (SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGABRT) and infinite loops (watchdog timeout)
 *     terminate only the worker child while keeping the parent simulator / C# GUI alive.
 */

#include "velosim_cosim.h"
#include <atomic>
#include <cstdint>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#else
#  include <sched.h>
#  include <unistd.h>
#endif

namespace vsrtl::cosim::ipc {

static constexpr uint32_t kShmMagic = 0x56534953u; /* "VSIS" */
static constexpr uint32_t kShmVersion = 2u;
static constexpr uint32_t kMaxPorts = 64u;
static constexpr size_t   kMaxNameBytes = 64u;
static constexpr size_t   kMaxPathBytes = 1024u;
static constexpr size_t   kMaxConfigBytes = 2048u;
static constexpr size_t   kMaxErrorBytes = 512u;
static constexpr size_t   kBulkCapacity = 262144u; /* 256 KiB staging for snapshot/restore */

enum CmdKind : uint32_t {
    CMD_NONE      = 0,
    CMD_OPEN      = 1,
    CMD_RESET     = 2,
    CMD_STEP      = 3,
    CMD_SNAPSHOT  = 4,
    CMD_RESTORE   = 5,
    CMD_READ_MEM  = 6,
    CMD_WRITE_MEM = 7,
    CMD_LOAD_HEX  = 8,
    CMD_VERIFY    = 9,
    CMD_SHUTDOWN  = 10
};

struct ShmPortDesc {
    char     name[kMaxNameBytes];
    uint32_t width;
    uint32_t direction;
    uint32_t flags;
};

struct alignas(64) ShmChannel {
    uint32_t magic;
    uint32_t version;

    /* Handshake counters (cache-line separated for zero false sharing) */
    alignas(64) std::atomic<uint32_t> cmd_seq;
    alignas(64) std::atomic<uint32_t> rsp_seq;
    alignas(64) std::atomic<uint32_t> worker_ready; /* 1 once the worker runs and has loaded the plugin image */

    /* Request header */
    alignas(64) uint32_t cmd;
    uint32_t flags; /* bit 0: allow_heap, bit 1: check_canaries_each_step */
    uint64_t sim_time;
    uint64_t arg0;  /* word_addr or max_heap_bytes */
    vs_cosim_w4 arg_w4;
    uint32_t bulk_len;

    /* Response header */
    int32_t  status;
    uint32_t rsp_bulk_len;
    uint64_t rsp_u64;
    vs_cosim_w4 rsp_w4;
    vs_cosim_layout layout;

    /* Hot-path flat W4 pin buffers */
    alignas(64) vs_cosim_w4 in_pins[kMaxPorts];
    alignas(64) vs_cosim_w4 out_pins[kMaxPorts];

    /* Port metadata populated by CMD_OPEN */
    ShmPortDesc in_ports[kMaxPorts];
    ShmPortDesc out_ports[kMaxPorts];

    /* Cold-path strings & diagnostics */
    char instance_name[kMaxNameBytes];
    char plugin_path[kMaxPathBytes];
    char config_str[kMaxConfigBytes];
    char path_arg[kMaxPathBytes];
    char error_msg[kMaxErrorBytes];

    /* Snapshot / restore staging buffer */
    alignas(64) uint8_t bulk[kBulkCapacity];
};

/* Spin-wait hint for the polling loops on both sides of the channel. */
inline void cpuRelax() noexcept {
#if defined(_WIN32)
    YieldProcessor();
#elif defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    asm volatile("yield");
#endif
}

inline void yieldThread() noexcept {
#if defined(_WIN32)
    SwitchToThread();
#else
    sched_yield();
#endif
}

/* Sleep for roughly the given time. Sleep() alone would round up to the Windows
 * timer tick (up to 15.6 ms), so use a high-resolution timer where there is one. */
inline void napMicros(uint32_t us) noexcept {
#if defined(_WIN32)
    struct Timer {
        HANDLE handle = nullptr;
        Timer() noexcept {
#  if defined(CREATE_WAITABLE_TIMER_HIGH_RESOLUTION)
            handle = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                            TIMER_MODIFY_STATE | SYNCHRONIZE);
#  endif
        }
        ~Timer() { if (handle) CloseHandle(handle); }
    };
    static thread_local Timer timer;
    LARGE_INTEGER due;
    due.QuadPart = -static_cast<LONGLONG>(us) * 10;
    if (timer.handle && SetWaitableTimer(timer.handle, &due, 0, nullptr, nullptr, FALSE)) {
        WaitForSingleObject(timer.handle, INFINITE);
    } else {
        Sleep(1);
    }
#else
    usleep(us);
#endif
}

} // namespace vsrtl::cosim::ipc
