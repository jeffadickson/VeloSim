/*
 * VeloSim Isolated Cosimulation Worker Process (velosim_cosim_worker)
 *
 * Modes:
 *   1. --describe <plugin_path> [config]
 *      Probes plugin layout & port descriptors in a short-lived isolated process
 *      and prints machine-readable lines to stdout (so parent never dlopen()s untrusted plugins).
 *   2. --fd <shm_fd>   (on Windows: --handle <section_handle>)
 *      Maps the inherited shared-memory ShmChannel and services CMD_OPEN/STEP/SNAPSHOT/etc.
 *      Runs GuardedDevice with static-slab canaries and tracked allocator inside this child process.
 *      Any SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGABRT (or Windows exception) kills only this worker process.
 */

#include "velosim_cosim_host.hpp"
#include "velosim_cosim_shm.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
#  include <sys/mman.h>
#  include <unistd.h>
#endif

using namespace vsrtl::cosim;
using namespace vsrtl::cosim::ipc;

namespace {

int runDescribe(const char* plugin_path, const char* config) {
    try {
        /* Only need query_layout + describe_ports; load the library directly without calling init()
         * so even plugins requiring allow_heap=true describe cleanly! */
        std::string load_error;
        void* handle = detail::loadLibrary(plugin_path, load_error);
        if (!handle) {
            std::cerr << load_error << "\n";
            return 1;
        }
        auto getter = reinterpret_cast<vs_cosim_get_vtable_fn>(detail::findSymbol(handle, VS_COSIM_ENTRY_SYMBOL));
        if (!getter) {
            detail::unloadLibrary(handle);
            std::cerr << "missing " VS_COSIM_ENTRY_SYMBOL "\n";
            return 1;
        }
        const vs_cosim_vtable* vt = getter();
        if (!vt || vt->abi_version != VS_COSIM_ABI_VERSION || vt->magic != VS_COSIM_MAGIC ||
            !vt->query_layout || !vt->describe_ports) {
            detail::unloadLibrary(handle);
            std::cerr << "invalid cosim vtable\n";
            return 1;
        }
        vs_cosim_layout lay{};
        const char* cfg = (config && *config) ? config : nullptr;
        vs_cosim_status st = vt->query_layout(cfg, &lay);
        if (st != VS_COSIM_OK) {
            detail::unloadLibrary(handle);
            std::cerr << "query_layout failed: " << vs_cosim_status_name(st) << "\n";
            return 1;
        }
        std::vector<vs_cosim_port_desc> ins(lay.in_port_count);
        std::vector<vs_cosim_port_desc> outs(lay.out_port_count);
        st = vt->describe_ports(cfg, ins.empty() ? nullptr : ins.data(), lay.in_port_count,
                                outs.empty() ? nullptr : outs.data(), lay.out_port_count);
        if (st != VS_COSIM_OK) {
            detail::unloadLibrary(handle);
            std::cerr << "describe_ports failed: " << vs_cosim_status_name(st) << "\n";
            return 1;
        }
        std::printf("LAYOUT %u %u %zu %zu %u %u\n",
                    lay.abi_version, lay.caps, lay.state_bytes, lay.state_align,
                    lay.in_port_count, lay.out_port_count);
        for (const auto& p : ins) {
            std::printf("IN %s %u %u %u\n", p.name ? p.name : "", p.width, p.direction, p.flags);
        }
        for (const auto& p : outs) {
            std::printf("OUT %s %u %u %u\n", p.name ? p.name : "", p.width, p.direction, p.flags);
        }
        std::fflush(stdout);
        detail::unloadLibrary(handle);
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << "\n";
        return 1;
    }
}

void writeError(ShmChannel* ch, const std::string& msg) noexcept {
    std::snprintf(ch->error_msg, sizeof(ch->error_msg), "%s", msg.c_str());
}

#if defined(_WIN32)
/* End at once with the exception code as exit status, without the Windows error-report step. */
LONG WINAPI exitOnFault(EXCEPTION_POINTERS* info) {
    TerminateProcess(GetCurrentProcess(), info->ExceptionRecord->ExceptionCode);
    return EXCEPTION_EXECUTE_HANDLER;
}

std::string narrow(const wchar_t* text) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), n, nullptr, nullptr);
    out.resize(static_cast<size_t>(n - 1));
    return out;
}
#endif

/* `channel` is a file descriptor, or a section handle on Windows. */
int runWorker(const char* channel) {
#if defined(_WIN32)
    HANDLE section = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(std::strtoull(channel, nullptr, 10)));
    void* mem = MapViewOfFile(section, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(ShmChannel));
    if (!mem) {
        std::cerr << "velosim_cosim_worker: MapViewOfFile failed: " << detail::windowsError(GetLastError()) << "\n";
        return 2;
    }
    const auto unmap = [&] { UnmapViewOfFile(mem); CloseHandle(section); };
#else
    const int fd = std::atoi(channel);
    void* mem = mmap(nullptr, sizeof(ShmChannel), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (mem == MAP_FAILED) {
        std::perror("velosim_cosim_worker: mmap failed");
        return 2;
    }
    const auto unmap = [&] { munmap(mem, sizeof(ShmChannel)); close(fd); };
#endif
    auto* ch = static_cast<ShmChannel*>(mem);
    if (ch->magic != kShmMagic || ch->version != kShmVersion) {
        std::cerr << "velosim_cosim_worker: SHM magic/version mismatch\n";
        unmap();
        return 2;
    }

    /* Load the image now, so that a slow first load is not charged to the caller's command
     * timeout. CMD_OPEN loads it again (a reference count) and reports any error. */
    std::string load_error;
    void* preloaded = ch->plugin_path[0] ? detail::loadLibrary(ch->plugin_path, load_error) : nullptr;
    ch->worker_ready.store(1, std::memory_order_release);

    GuardedDevice dev;
    uint32_t seen_seq = 0;
    bool running = true;

    while (running) {
        /* Low-latency spin-then-sleep wait for next command */
        uint32_t cur = seen_seq;
        uint32_t spins = 0;
        while ((cur = ch->cmd_seq.load(std::memory_order_acquire)) == seen_seq) {
            if (spins < 4000) {
                ++spins;
                cpuRelax();
            } else if (spins < 8000) {
                ++spins;
                yieldThread();
            } else {
                napMicros(50);
            }
        }
        seen_seq = cur;
        ch->error_msg[0] = '\0';
        ch->status = VS_COSIM_OK;
        ch->rsp_bulk_len = 0;
        ch->rsp_u64 = 0;

        try {
            switch (static_cast<CmdKind>(ch->cmd)) {
                case CMD_OPEN: {
                    CosimOptions opts;
                    opts.allow_heap = (ch->flags & 1u) != 0u;
                    opts.check_canaries_each_step = (ch->flags & 2u) != 0u;
                    opts.max_heap_bytes = static_cast<size_t>(ch->arg0);
                    opts.guard_signals = false; /* Let OS signals kill ONLY this worker process! */
                    dev.openPlugin(ch->instance_name, ch->plugin_path, ch->config_str, opts);
                    ch->layout = dev.layout();
                    const auto& ins = dev.inputPorts();
                    const auto& outs = dev.outputPorts();
                    if (ins.size() > kMaxPorts || outs.size() > kMaxPorts) {
                        throw CosimFault(VS_COSIM_ERR_BUFFER_TOO_SMALL, dev.name(), "open", 0,
                                         "device exceeds isolated worker max port count (64)");
                    }
                    for (size_t i = 0; i < ins.size(); ++i) {
                        std::snprintf(ch->in_ports[i].name, kMaxNameBytes, "%s", ins[i].name ? ins[i].name : "");
                        ch->in_ports[i].width = ins[i].width;
                        ch->in_ports[i].direction = ins[i].direction;
                        ch->in_ports[i].flags = ins[i].flags;
                    }
                    for (size_t i = 0; i < outs.size(); ++i) {
                        std::snprintf(ch->out_ports[i].name, kMaxNameBytes, "%s", outs[i].name ? outs[i].name : "");
                        ch->out_ports[i].width = outs[i].width;
                        ch->out_ports[i].direction = outs[i].direction;
                        ch->out_ports[i].flags = outs[i].flags;
                    }
                    break;
                }
                case CMD_RESET:
                    dev.reset(ch->sim_time);
                    break;
                case CMD_STEP:
                    dev.step(ch->sim_time, ch->in_pins, ch->out_pins);
                    break;
                case CMD_SNAPSHOT: {
                    auto snap = dev.snapshot();
                    if (snap.size() > kBulkCapacity) {
                        throw CosimFault(VS_COSIM_ERR_BUFFER_TOO_SMALL, dev.name(), "snapshot", ch->sim_time,
                                         "snapshot exceeds SHM bulk capacity");
                    }
                    std::memcpy(ch->bulk, snap.data(), snap.size());
                    ch->rsp_bulk_len = static_cast<uint32_t>(snap.size());
                    break;
                }
                case CMD_RESTORE: {
                    if (ch->bulk_len > kBulkCapacity) {
                        throw CosimFault(VS_COSIM_ERR_INVALID_ARG, dev.name(), "restore", ch->sim_time,
                                         "restore payload exceeds SHM bulk capacity");
                    }
                    std::vector<uint8_t> snap(ch->bulk, ch->bulk + ch->bulk_len);
                    dev.restore(snap);
                    break;
                }
                case CMD_READ_MEM:
                    ch->rsp_w4 = dev.readMem(ch->arg0);
                    break;
                case CMD_WRITE_MEM:
                    dev.writeMem(ch->arg0, ch->arg_w4);
                    break;
                case CMD_LOAD_HEX:
                    ch->rsp_u64 = static_cast<uint64_t>(dev.loadHex(ch->path_arg, ch->arg0));
                    break;
                case CMD_VERIFY:
                    dev.verifyIntegrity("verify", ch->sim_time);
                    break;
                case CMD_SHUTDOWN:
                    dev.close(true);
                    running = false;
                    break;
                default:
                    ch->status = VS_COSIM_ERR_INVALID_ARG;
                    writeError(ch, "unknown worker command");
                    break;
            }
        } catch (const CosimFault& f) {
            ch->status = static_cast<int32_t>(f.status);
            writeError(ch, f.what());
            if (static_cast<CmdKind>(ch->cmd) == CMD_SHUTDOWN) running = false;
        } catch (const std::exception& ex) {
            ch->status = static_cast<int32_t>(VS_COSIM_ERR_EXCEPTION);
            writeError(ch, ex.what());
            if (static_cast<CmdKind>(ch->cmd) == CMD_SHUTDOWN) running = false;
        } catch (...) {
            ch->status = static_cast<int32_t>(VS_COSIM_ERR_EXCEPTION);
            writeError(ch, "unknown C++ exception in worker");
            if (static_cast<CmdKind>(ch->cmd) == CMD_SHUTDOWN) running = false;
        }

        ch->rsp_seq.store(seen_seq, std::memory_order_release);
    }

    if (preloaded) detail::unloadLibrary(preloaded);
    unmap();
    return 0;
}

} // namespace

namespace {

int workerMain(int argc, const char* const* argv) {
    if (argc >= 3 && std::strcmp(argv[1], "--describe") == 0) {
        return runDescribe(argv[2], argc >= 4 ? argv[3] : "");
    }
#if defined(_WIN32)
    const char* const channel_flag = "--handle";
#else
    const char* const channel_flag = "--fd";
#endif
    if (argc >= 3 && std::strcmp(argv[1], channel_flag) == 0) {
        return runWorker(argv[2]);
    }
    std::cerr << "usage: velosim_cosim_worker (--describe <plugin> [config] | " << channel_flag << " <shm>)\n";
    return 2;
}

} // namespace

#if defined(_WIN32)
int wmain(int argc, wchar_t** argv) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    SetUnhandledExceptionFilter(&exitOnFault);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT); /* abort() exits with code 3 */
    std::vector<std::string> utf8;
    for (int i = 0; i < argc; ++i) utf8.push_back(narrow(argv[i]));
    std::vector<const char*> args;
    for (const auto& arg : utf8) args.push_back(arg.c_str());
    return workerMain(argc, args.data());
}
#else
int main(int argc, char** argv) { return workerMain(argc, argv); }
#endif
