#pragma once
/*
 * VeloSim Isolated Worker-Process Cosim Client (vsrtl::cosim::IsolatedDevice)
 *
 * Spawns velosim_cosim_worker as a separate child OS process connected over
 * unlinked POSIX shared memory + stderr pipe:
 *   - Parent NEVER calls dlopen() on the target plugin.
 *   - Fatal crashes (SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGABRT) terminate only the worker;
 *     the parent stays 100% alive and receives CosimFault(VS_COSIM_ERR_CRASH) with signal + stderr.
 *   - Infinite loops / hangs are killed via SIGKILL after timeout_ms and reaped cleanly (zero zombies).
 *   - Full snapshot/restore, backdoor R/W, leak detection, and static-slab canary checking work transparently.
 */

#include "velosim_cosim_host.hpp"
#include "velosim_cosim_shm.h"
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if !defined(_WIN32)
#  include <fcntl.h>
#  include <sched.h>
#  include <sys/mman.h>
#  include <sys/wait.h>
#  include <unistd.h>
#endif

namespace vsrtl::cosim {

class IsolatedDevice {
public:
    IsolatedDevice() = default;
    ~IsolatedDevice() {
        try {
            close(false);
        } catch (...) {
        }
    }

    IsolatedDevice(const IsolatedDevice&) = delete;
    IsolatedDevice& operator=(const IsolatedDevice&) = delete;

    void open(std::string instance_name, const std::string& worker_path,
              const std::string& plugin_path, const std::string& config = "",
              CosimOptions opts = {}, uint32_t timeout_ms = 2000) {
#if defined(_WIN32)
        (void)instance_name; (void)worker_path; (void)plugin_path; (void)config; (void)opts; (void)timeout_ms;
        throw CosimFault(VS_COSIM_ERR_UNSUPPORTED, "isolated", "open", 0, "isolated worker requires POSIX");
#else
        close(false);
        name_ = std::move(instance_name);
        timeout_ms_ = timeout_ms == 0 ? 2000u : timeout_ms;

        /* Create unlinked anonymous shared memory backing file (zero temp-file leaks). */
        char tmpl[] = "/tmp/velosim_cosim_shm_XXXXXX";
        int fd = mkstemp(tmpl);
        if (fd < 0) {
            throw CosimFault(VS_COSIM_ERR_OOM, name_, "shm", 0, "mkstemp failed for shared memory");
        }
        unlink(tmpl);
        if (ftruncate(fd, static_cast<off_t>(sizeof(ipc::ShmChannel))) != 0) {
            ::close(fd);
            throw CosimFault(VS_COSIM_ERR_OOM, name_, "shm", 0, "ftruncate failed for shared memory");
        }
        void* mem = mmap(nullptr, sizeof(ipc::ShmChannel), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (mem == MAP_FAILED) {
            ::close(fd);
            throw CosimFault(VS_COSIM_ERR_OOM, name_, "shm", 0, "mmap failed for shared memory");
        }
        shm_fd_ = fd;
        ch_ = static_cast<ipc::ShmChannel*>(mem);
        std::memset(ch_, 0, sizeof(ipc::ShmChannel));
        ch_->magic = ipc::kShmMagic;
        ch_->version = ipc::kShmVersion;
        ch_->cmd_seq.store(0, std::memory_order_relaxed);
        ch_->rsp_seq.store(0, std::memory_order_relaxed);
        seq_ = 0;

        int err_pipe[2] = {-1, -1};
        if (pipe(err_pipe) != 0) {
            cleanupResources();
            throw CosimFault(VS_COSIM_ERR_OOM, name_, "pipe", 0, "pipe failed");
        }

        /* Ensure shm_fd_ is inherited across exec while stderr read end is CLOEXEC. */
        fcntl(shm_fd_, F_SETFD, 0);
        fcntl(err_pipe[0], F_SETFD, FD_CLOEXEC);
        fcntl(err_pipe[0], F_SETFL, O_NONBLOCK);

        pid_t pid = fork();
        if (pid < 0) {
            ::close(err_pipe[0]);
            ::close(err_pipe[1]);
            cleanupResources();
            throw CosimFault(VS_COSIM_ERR_OOM, name_, "fork", 0, "fork failed");
        }
        if (pid == 0) {
            /* Child: redirect stderr to pipe and exec worker */
            dup2(err_pipe[1], STDERR_FILENO);
            ::close(err_pipe[0]);
            ::close(err_pipe[1]);
            std::string fd_str = std::to_string(shm_fd_);
            char* const argv[] = {
                const_cast<char*>(worker_path.c_str()),
                const_cast<char*>("--fd"),
                const_cast<char*>(fd_str.c_str()),
                nullptr
            };
            execv(worker_path.c_str(), argv);
            std::perror("execv(velosim_cosim_worker) failed");
            _exit(127);
        }

        ::close(err_pipe[1]);
        stderr_fd_ = err_pipe[0];
        child_pid_ = pid;

        /* Send CMD_OPEN over SHM */
        std::snprintf(ch_->instance_name, ipc::kMaxNameBytes, "%s", name_.c_str());
        std::snprintf(ch_->plugin_path, ipc::kMaxPathBytes, "%s", plugin_path.c_str());
        std::snprintf(ch_->config_str, ipc::kMaxConfigBytes, "%s", config.c_str());
        ch_->flags = (opts.allow_heap ? 1u : 0u) | (opts.check_canaries_each_step ? 2u : 0u);
        ch_->arg0 = static_cast<uint64_t>(opts.max_heap_bytes);

        try {
            sendCommand(ipc::CMD_OPEN, "open", 0);
        } catch (...) {
            killAndCleanup();
            throw;
        }

        layout_ = ch_->layout;
        in_port_names_.resize(layout_.in_port_count);
        in_ports_.resize(layout_.in_port_count);
        for (uint32_t i = 0; i < layout_.in_port_count; ++i) {
            in_port_names_[i] = ch_->in_ports[i].name;
            in_ports_[i] = {in_port_names_[i].c_str(), ch_->in_ports[i].width,
                            ch_->in_ports[i].direction, ch_->in_ports[i].flags};
        }
        out_port_names_.resize(layout_.out_port_count);
        out_ports_.resize(layout_.out_port_count);
        for (uint32_t i = 0; i < layout_.out_port_count; ++i) {
            out_port_names_[i] = ch_->out_ports[i].name;
            out_ports_[i] = {out_port_names_[i].c_str(), ch_->out_ports[i].width,
                             ch_->out_ports[i].direction, ch_->out_ports[i].flags};
        }
        initialized_ = true;
#endif
    }

    void reset(uint64_t sim_time = 0) {
        requireOpen("reset", sim_time);
        sendCommand(ipc::CMD_RESET, "reset", sim_time);
    }

    inline void step(uint64_t sim_time, const vs_cosim_w4* in_pins, vs_cosim_w4* out_pins) {
        if (!initialized_) [[unlikely]] {
            throw CosimFault(VS_COSIM_ERR_INVALID_ARG, name_, "step", sim_time, "isolated device not open");
        }
        if (layout_.in_port_count > 0 && in_pins) {
            std::memcpy(ch_->in_pins, in_pins, layout_.in_port_count * sizeof(vs_cosim_w4));
        }
        sendCommand(ipc::CMD_STEP, "step", sim_time);
        if (layout_.out_port_count > 0 && out_pins) {
            std::memcpy(out_pins, ch_->out_pins, layout_.out_port_count * sizeof(vs_cosim_w4));
        }
    }

    std::vector<uint8_t> snapshot() {
        requireOpen("snapshot", 0);
        sendCommand(ipc::CMD_SNAPSHOT, "snapshot", 0);
        return std::vector<uint8_t>(ch_->bulk, ch_->bulk + ch_->rsp_bulk_len);
    }

    void restore(const std::vector<uint8_t>& snap) {
        requireOpen("restore", 0);
        if (snap.size() > ipc::kBulkCapacity) {
            throw CosimFault(VS_COSIM_ERR_BUFFER_TOO_SMALL, name_, "restore", 0, "snapshot exceeds SHM bulk buffer");
        }
        std::memcpy(ch_->bulk, snap.data(), snap.size());
        ch_->bulk_len = static_cast<uint32_t>(snap.size());
        sendCommand(ipc::CMD_RESTORE, "restore", 0);
    }

    vs_cosim_w4 readMem(uint64_t word_addr) {
        requireOpen("readMem", 0);
        ch_->arg0 = word_addr;
        sendCommand(ipc::CMD_READ_MEM, "readMem", 0);
        return ch_->rsp_w4;
    }

    void writeMem(uint64_t word_addr, vs_cosim_w4 val) {
        requireOpen("writeMem", 0);
        ch_->arg0 = word_addr;
        ch_->arg_w4 = val;
        sendCommand(ipc::CMD_WRITE_MEM, "writeMem", 0);
    }

    size_t loadHex(const std::string& path, uint64_t base_word_addr = 0) {
        requireOpen("loadHex", 0);
        std::snprintf(ch_->path_arg, ipc::kMaxPathBytes, "%s", path.c_str());
        ch_->arg0 = base_word_addr;
        sendCommand(ipc::CMD_LOAD_HEX, "loadHex", 0);
        return static_cast<size_t>(ch_->rsp_u64);
    }

    void verifyIntegrity(uint64_t sim_time = 0) {
        requireOpen("verify", sim_time);
        sendCommand(ipc::CMD_VERIFY, "verify", sim_time);
    }

    void close(bool throw_on_fault = true) {
        vs_cosim_status err = VS_COSIM_OK;
        std::string err_msg;
        if (initialized_ && ch_ && child_pid_ > 0) {
            try {
                sendCommand(ipc::CMD_SHUTDOWN, "destroy", 0);
            } catch (const CosimFault& f) {
                err = f.status;
                err_msg = f.what();
            }
        }
        killAndCleanup();
        if (throw_on_fault && err != VS_COSIM_OK) {
            throw CosimFault(err, name_, "destroy", 0, err_msg);
        }
    }

    const std::string& name() const noexcept { return name_; }
    const vs_cosim_layout& layout() const noexcept { return layout_; }
    const std::vector<vs_cosim_port_desc>& inputPorts() const noexcept { return in_ports_; }
    const std::vector<vs_cosim_port_desc>& outputPorts() const noexcept { return out_ports_; }
    bool isOpen() const noexcept { return initialized_; }

private:
    std::string name_;
    uint32_t timeout_ms_ = 2000;
    int shm_fd_ = -1;
    int stderr_fd_ = -1;
#if defined(_WIN32)
    int child_pid_ = -1; /* open() always throws here, so no worker exists */
#else
    pid_t child_pid_ = -1;
#endif
    ipc::ShmChannel* ch_ = nullptr;
    uint32_t seq_ = 0;
    vs_cosim_layout layout_{};
    std::vector<std::string> in_port_names_;
    std::vector<std::string> out_port_names_;
    std::vector<vs_cosim_port_desc> in_ports_;
    std::vector<vs_cosim_port_desc> out_ports_;
    bool initialized_ = false;

    void requireOpen(const char* phase, uint64_t t) const {
        if (!initialized_ || !ch_ || child_pid_ <= 0) {
            throw CosimFault(VS_COSIM_ERR_INVALID_ARG, name_, phase, t, "isolated device not open");
        }
    }

    std::string drainStderr() const {
#if defined(_WIN32)
        return {};
#else
        if (stderr_fd_ < 0) return {};
        std::string out;
        char buf[512];
        ssize_t n;
        while ((n = ::read(stderr_fd_, buf, sizeof(buf))) > 0) {
            out.append(buf, static_cast<size_t>(n));
            if (out.size() > 1024) break;
        }
        while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
        return out;
#endif
    }

    void sendCommand(ipc::CmdKind cmd, const char* phase, uint64_t sim_time) {
#if !defined(_WIN32)
        ch_->cmd = static_cast<uint32_t>(cmd);
        ch_->sim_time = sim_time;
        const uint32_t target = ++seq_;
        ch_->cmd_seq.store(target, std::memory_order_release);

        /* Fast spin first for sub-microsecond step latency */
        for (uint32_t spins = 0; spins < 4000; ++spins) {
            if (ch_->rsp_seq.load(std::memory_order_acquire) == target) {
                goto got_response;
            }
#if defined(__x86_64__) || defined(__i386__)
            __builtin_ia32_pause();
#elif defined(__aarch64__)
            asm volatile("yield");
#endif
        }

        /* Slower poll with liveness + watchdog timeout checks */
        {
            const auto start = std::chrono::steady_clock::now();
            while (ch_->rsp_seq.load(std::memory_order_acquire) != target) {
                int wstatus = 0;
                pid_t r = waitpid(child_pid_, &wstatus, WNOHANG);
                if (r == child_pid_) {
                    child_pid_ = -1;
                    initialized_ = false;
                    std::string err_tail = drainStderr();
                    std::string detail;
                    if (WIFSIGNALED(wstatus)) {
                        int sig = WTERMSIG(wstatus);
                        detail = std::string("isolated worker killed by ") + detail::signalName(sig) +
                                 " (signal " + std::to_string(sig) + ")";
                    } else if (WIFEXITED(wstatus)) {
                        detail = "isolated worker exited unexpectedly with code " + std::to_string(WEXITSTATUS(wstatus));
                    } else {
                        detail = "isolated worker terminated unexpectedly";
                    }
                    if (!err_tail.empty()) detail += " [stderr: " + err_tail + "]";
                    throw CosimFault(VS_COSIM_ERR_CRASH, name_, phase, sim_time, detail);
                }
                auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - start).count();
                if (elapsed_ms >= static_cast<long long>(timeout_ms_)) {
                    kill(child_pid_, SIGKILL);
                    waitpid(child_pid_, &wstatus, 0);
                    child_pid_ = -1;
                    initialized_ = false;
                    std::string err_tail = drainStderr();
                    std::string detail = "isolated worker timed out after " + std::to_string(timeout_ms_) +
                                         "ms (killed via SIGKILL)";
                    if (!err_tail.empty()) detail += " [stderr: " + err_tail + "]";
                    throw CosimFault(VS_COSIM_ERR_CRASH, name_, phase, sim_time, detail);
                }
                usleep(100);
            }
        }

    got_response:
        auto st = static_cast<vs_cosim_status>(ch_->status);
        if (st != VS_COSIM_OK) {
            std::string detail = ch_->error_msg[0] ? std::string(ch_->error_msg) : std::string(vs_cosim_status_name(st));
            throw CosimFault(st, name_, phase, sim_time, detail);
        }
#else
        (void)cmd; (void)phase; (void)sim_time;
#endif
    }

    void killAndCleanup() noexcept {
#if !defined(_WIN32)
        initialized_ = false;
        if (child_pid_ > 0) {
            int wstatus = 0;
            /* Give worker a brief moment to exit cleanly after CMD_SHUTDOWN before SIGKILL */
            for (int i = 0; i < 50; ++i) {
                if (waitpid(child_pid_, &wstatus, WNOHANG) == child_pid_) {
                    child_pid_ = -1;
                    break;
                }
                usleep(1000);
            }
            if (child_pid_ > 0) {
                kill(child_pid_, SIGKILL);
                waitpid(child_pid_, &wstatus, 0);
                child_pid_ = -1;
            }
        }
        cleanupResources();
#endif
    }

    void cleanupResources() noexcept {
#if !defined(_WIN32)
        if (ch_) {
            munmap(ch_, sizeof(ipc::ShmChannel));
            ch_ = nullptr;
        }
        if (shm_fd_ >= 0) {
            ::close(shm_fd_);
            shm_fd_ = -1;
        }
        if (stderr_fd_ >= 0) {
            ::close(stderr_fd_);
            stderr_fd_ = -1;
        }
#endif
    }
};

} // namespace vsrtl::cosim
