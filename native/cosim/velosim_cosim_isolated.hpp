#pragma once
/*
 * VeloSim Isolated Worker-Process Cosim Client (vsrtl::cosim::IsolatedDevice)
 *
 * Spawns velosim_cosim_worker as a separate child OS process connected over
 * unlinked POSIX shared memory (an unnamed section on Windows) + stderr pipe:
 *   - Parent NEVER calls dlopen() on the target plugin.
 *   - Fatal crashes (SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGABRT) terminate only the worker;
 *     the parent stays 100% alive and receives CosimFault(VS_COSIM_ERR_CRASH) with signal + stderr.
 *   - Infinite loops / hangs are killed (SIGKILL / TerminateProcess) after timeout_ms and reaped cleanly.
 *   - Starting the worker and loading the plugin image has its own limit (kStartTimeoutMs), because the
 *     first launch of a new program can take seconds, for example during an antivirus scan.
 *   - On Windows a job object also ends the worker if the parent dies.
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
#  include <sys/mman.h>
#  include <sys/wait.h>
#  include <unistd.h>
#endif

namespace vsrtl::cosim {

#if defined(_WIN32)
namespace detail {

/* Append one argument using the quoting rules of the Microsoft C runtime. */
inline void appendArgument(std::wstring& line, const std::wstring& arg) {
    if (!line.empty()) line += L' ';
    if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        line += arg;
        return;
    }
    line += L'"';
    size_t slashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') {
            ++slashes;
            continue;
        }
        line.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
        slashes = 0;
        line += c;
    }
    line.append(slashes * 2, L'\\');
    line += L'"';
}

inline void closeHandle(HANDLE& handle) noexcept {
    if (handle) CloseHandle(handle);
    handle = nullptr;
}

/* Inheritable copy of `source`, or of this process's own standard handle, or NUL. */
inline HANDLE inheritableHandle(HANDLE source, DWORD std_id) noexcept {
    if (!source) source = GetStdHandle(std_id);
    HANDLE copy = nullptr;
    if (source && source != INVALID_HANDLE_VALUE &&
        DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), &copy, 0, TRUE, DUPLICATE_SAME_ACCESS)) {
        return copy;
    }
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    copy = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                       OPEN_EXISTING, 0, nullptr);
    return copy == INVALID_HANDLE_VALUE ? nullptr : copy;
}

struct WorkerProcess {
    HANDLE process = nullptr;
    HANDLE job = nullptr;
};

/*
 * Start the worker so that it inherits only its standard handles and `extra`.
 * A null out/err passes on this process's own handle. Returns 0 or a Windows error code.
 */
inline DWORD spawnWorker(const std::string& exe, const std::vector<std::string>& args,
                         HANDLE out, HANDLE err, HANDLE extra, WorkerProcess& result) {
    std::wstring path = widen(exe);
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES &&
        GetFileAttributesW((path + L".exe").c_str()) != INVALID_FILE_ATTRIBUTES) {
        path += L".exe";
    }
    std::wstring line;
    appendArgument(line, path);
    for (const auto& arg : args) appendArgument(line, widen(arg));

    HANDLE handles[4] = {inheritableHandle(nullptr, STD_INPUT_HANDLE), inheritableHandle(out, STD_OUTPUT_HANDLE),
                         inheritableHandle(err, STD_ERROR_HANDLE), extra};
    DWORD code = 0;
    if (!handles[0] || !handles[1] || !handles[2]) {
        code = ERROR_INVALID_HANDLE;
    } else {
        STARTUPINFOEXW si{};
        si.StartupInfo.cb = sizeof(si);
        si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        si.StartupInfo.hStdInput = handles[0];
        si.StartupInfo.hStdOutput = handles[1];
        si.StartupInfo.hStdError = handles[2];
        SIZE_T bytes = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
        std::vector<uint8_t> storage(bytes);
        si.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        if (!InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &bytes)) {
            code = GetLastError();
        } else {
            PROCESS_INFORMATION pi{};
            DWORD flags = EXTENDED_STARTUPINFO_PRESENT | CREATE_SUSPENDED;
            if (GetConsoleCP() == 0) flags |= CREATE_NO_WINDOW; /* no console pops up under a GUI host */
            if (!UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles,
                                           (extra ? 4 : 3) * sizeof(HANDLE), nullptr, nullptr) ||
                !CreateProcessW(path.c_str(), line.data(), nullptr, nullptr, TRUE, flags, nullptr, nullptr,
                                &si.StartupInfo, &pi)) {
                code = GetLastError();
            } else {
                result.process = pi.hProcess;
                result.job = CreateJobObjectW(nullptr, nullptr);
                if (result.job) {
                    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
                    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
                    if (!SetInformationJobObject(result.job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)) ||
                        !AssignProcessToJobObject(result.job, pi.hProcess)) {
                        closeHandle(result.job); /* the worker still runs, only without this safety net */
                    }
                }
                ResumeThread(pi.hThread);
                CloseHandle(pi.hThread);
            }
            DeleteProcThreadAttributeList(si.lpAttributeList);
        }
    }
    for (int i = 0; i < 3; ++i) closeHandle(handles[i]);
    return code;
}

} // namespace detail
#endif

class IsolatedDevice {
public:
    static constexpr uint32_t kStartTimeoutMs = 30000;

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
        close(false);
        name_ = std::move(instance_name);
        timeout_ms_ = timeout_ms == 0 ? 2000u : timeout_ms;

        createChannel();
        std::snprintf(ch_->instance_name, ipc::kMaxNameBytes, "%s", name_.c_str());
        std::snprintf(ch_->plugin_path, ipc::kMaxPathBytes, "%s", plugin_path.c_str());
        std::snprintf(ch_->config_str, ipc::kMaxConfigBytes, "%s", config.c_str());
        startWorker(worker_path);

        try {
            waitForWorker([this] { return ch_->worker_ready.load(std::memory_order_acquire) != 0; },
                          kStartTimeoutMs, "open", 0);
            /* Send CMD_OPEN over SHM */
            ch_->flags = (opts.allow_heap ? 1u : 0u) | (opts.check_canaries_each_step ? 2u : 0u);
            ch_->arg0 = static_cast<uint64_t>(opts.max_heap_bytes);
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
        if (initialized_ && ch_ && hasWorker()) {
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
#if defined(_WIN32)
    HANDLE shm_ = nullptr;
    HANDLE stderr_read_ = nullptr;
    detail::WorkerProcess worker_{};
#else
    int shm_fd_ = -1;
    int stderr_fd_ = -1;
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
        if (!initialized_ || !ch_ || !hasWorker()) {
            throw CosimFault(VS_COSIM_ERR_INVALID_ARG, name_, phase, t, "isolated device not open");
        }
    }

    /* Create the zeroed shared-memory channel. */
    void createChannel() {
#if defined(_WIN32)
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        shm_ = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0,
                                  static_cast<DWORD>(sizeof(ipc::ShmChannel)), nullptr);
        void* mem = shm_ ? MapViewOfFile(shm_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(ipc::ShmChannel)) : nullptr;
        if (!mem) {
            const DWORD code = GetLastError();
            cleanupResources();
            throw CosimFault(VS_COSIM_ERR_OOM, name_, "shm", 0, "shared memory failed: " + detail::windowsError(code));
        }
#else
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
#endif
        ch_ = static_cast<ipc::ShmChannel*>(mem);
        std::memset(ch_, 0, sizeof(ipc::ShmChannel));
        ch_->magic = ipc::kShmMagic;
        ch_->version = ipc::kShmVersion;
        ch_->cmd_seq.store(0, std::memory_order_relaxed);
        ch_->rsp_seq.store(0, std::memory_order_relaxed);
        ch_->worker_ready.store(0, std::memory_order_relaxed);
        seq_ = 0;
    }

    void startWorker(const std::string& worker_path) {
#if defined(_WIN32)
        HANDLE stderr_write = nullptr;
        if (!CreatePipe(&stderr_read_, &stderr_write, nullptr, 0)) {
            const DWORD code = GetLastError();
            cleanupResources();
            throw CosimFault(VS_COSIM_ERR_OOM, name_, "pipe", 0, "pipe failed: " + detail::windowsError(code));
        }
        const DWORD code = detail::spawnWorker(
            worker_path, {"--handle", std::to_string(reinterpret_cast<uintptr_t>(shm_))},
            nullptr, stderr_write, shm_, worker_);
        detail::closeHandle(stderr_write);
        detail::closeHandle(shm_); /* the mapped view keeps the memory; nothing else may inherit it */
        if (code != 0) {
            cleanupResources();
            throw CosimFault(VS_COSIM_ERR_CRASH, name_, "open", 0,
                             "cannot start isolated worker '" + worker_path + "': " + detail::windowsError(code));
        }
#else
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
#endif
    }

    bool hasWorker() const noexcept {
#if defined(_WIN32)
        return worker_.process != nullptr;
#else
        return child_pid_ > 0;
#endif
    }

    /* If the worker has ended, reap it, describe how it ended and return true. */
    bool reapIfExited(std::string& how) {
#if defined(_WIN32)
        if (WaitForSingleObject(worker_.process, 0) != WAIT_OBJECT_0) return false;
        DWORD code = 0;
        GetExitCodeProcess(worker_.process, &code);
        releaseWorker();
        char hex[16];
        std::snprintf(hex, sizeof(hex), "0x%08lX", static_cast<unsigned long>(code));
        if (const char* fault = detail::exceptionName(code)) {
            how = std::string("isolated worker killed by ") + fault + " (" + hex + ")";
        } else if (code == 3) {
            how = "isolated worker exited unexpectedly with code 3 (abort)";
        } else if (code >= 0xC0000000u) {
            how = std::string("isolated worker killed by exception ") + hex;
        } else {
            how = "isolated worker exited unexpectedly with code " + std::to_string(code);
        }
        return true;
#else
        int wstatus = 0;
        if (waitpid(child_pid_, &wstatus, WNOHANG) != child_pid_) return false;
        child_pid_ = -1;
        if (WIFSIGNALED(wstatus)) {
            int sig = WTERMSIG(wstatus);
            how = std::string("isolated worker killed by ") + detail::signalName(sig) +
                  " (signal " + std::to_string(sig) + ")";
        } else if (WIFEXITED(wstatus)) {
            how = "isolated worker exited unexpectedly with code " + std::to_string(WEXITSTATUS(wstatus));
        } else {
            how = "isolated worker terminated unexpectedly";
        }
        return true;
#endif
    }

    void killWorker() noexcept {
#if defined(_WIN32)
        TerminateProcess(worker_.process, 1);
        WaitForSingleObject(worker_.process, INFINITE);
        releaseWorker();
#else
        int wstatus = 0;
        kill(child_pid_, SIGKILL);
        waitpid(child_pid_, &wstatus, 0);
        child_pid_ = -1;
#endif
    }

#if defined(_WIN32)
    void releaseWorker() noexcept {
        detail::closeHandle(worker_.process);
        detail::closeHandle(worker_.job); /* also ends anything the worker itself started */
    }
#endif

    std::string drainStderr() const {
        std::string out;
        char buf[512];
#if defined(_WIN32)
        DWORD available = 0, n = 0;
        while (stderr_read_ && out.size() <= 1024 &&
               PeekNamedPipe(stderr_read_, nullptr, 0, nullptr, &available, nullptr) && available > 0 &&
               ReadFile(stderr_read_, buf, static_cast<DWORD>(sizeof(buf)), &n, nullptr) && n > 0) {
            out.append(buf, n);
        }
#else
        if (stderr_fd_ < 0) return {};
        ssize_t n;
        while ((n = ::read(stderr_fd_, buf, sizeof(buf))) > 0) {
            out.append(buf, static_cast<size_t>(n));
            if (out.size() > 1024) break;
        }
#endif
        while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
        return out;
    }

    [[noreturn]] void failWorker(std::string detail, const char* phase, uint64_t sim_time) {
        initialized_ = false;
        std::string err_tail = drainStderr();
        if (!err_tail.empty()) detail += " [stderr: " + err_tail + "]";
        throw CosimFault(VS_COSIM_ERR_CRASH, name_, phase, sim_time, detail);
    }

    /* Poll until done(), the worker ends, or limit_ms passes. */
    template <class Done>
    void waitForWorker(Done done, uint32_t limit_ms, const char* phase, uint64_t sim_time) {
        const auto start = std::chrono::steady_clock::now();
        while (!done()) {
            std::string how;
            if (reapIfExited(how)) {
                if (done()) return; /* it answered between the two checks, then exited (CMD_SHUTDOWN) */
                failWorker(how, phase, sim_time);
            }
            const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start).count();
            if (elapsed_ms >= static_cast<long long>(limit_ms)) {
                killWorker();
#if defined(_WIN32)
                const char* killed = "ms (terminated)";
#else
                const char* killed = "ms (killed via SIGKILL)";
#endif
                failWorker("isolated worker timed out after " + std::to_string(limit_ms) + killed, phase, sim_time);
            }
            ipc::napMicros(100);
        }
    }

    void sendCommand(ipc::CmdKind cmd, const char* phase, uint64_t sim_time) {
        ch_->cmd = static_cast<uint32_t>(cmd);
        ch_->sim_time = sim_time;
        const uint32_t target = ++seq_;
        ch_->cmd_seq.store(target, std::memory_order_release);
        const auto answered = [this, target] { return ch_->rsp_seq.load(std::memory_order_acquire) == target; };

        /* Fast spin first for sub-microsecond step latency */
        bool got = false;
        for (uint32_t spins = 0; spins < 4000 && !(got = answered()); ++spins) ipc::cpuRelax();
        /* Slower poll with liveness + watchdog timeout checks */
        if (!got) waitForWorker(answered, timeout_ms_, phase, sim_time);

        auto st = static_cast<vs_cosim_status>(ch_->status);
        if (st != VS_COSIM_OK) {
            std::string detail = ch_->error_msg[0] ? std::string(ch_->error_msg) : std::string(vs_cosim_status_name(st));
            throw CosimFault(st, name_, phase, sim_time, detail);
        }
    }

    void killAndCleanup() noexcept {
        initialized_ = false;
        if (hasWorker()) {
            /* Give worker a brief moment to exit cleanly after CMD_SHUTDOWN before killing it */
#if defined(_WIN32)
            if (WaitForSingleObject(worker_.process, 50) == WAIT_OBJECT_0) releaseWorker();
#else
            int wstatus = 0;
            for (int i = 0; i < 50; ++i) {
                if (waitpid(child_pid_, &wstatus, WNOHANG) == child_pid_) {
                    child_pid_ = -1;
                    break;
                }
                usleep(1000);
            }
#endif
            if (hasWorker()) killWorker();
        }
        cleanupResources();
    }

    void cleanupResources() noexcept {
#if defined(_WIN32)
        if (ch_) {
            UnmapViewOfFile(ch_);
            ch_ = nullptr;
        }
        detail::closeHandle(shm_);
        detail::closeHandle(stderr_read_);
#else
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
