/*
 * VeloSim Isolated Worker Proxy Plugin (libvelosim_cosim_isolated)
 *
 * Exposes IsolatedDevice behind the standard velosim_cosim.h ABI v1 vtable!
 * This lets C++, C# (cosim_ffi), and Rust (cosim_ffi) hosts run ANY untrusted or
 * WIP C++ cosim plugin in a separate OS child process using the exact same
 * GuardedCosimDevice / CosimSession loader — with zero duplicate IPC code.
 *
 * Config string format (pipe-delimited so inner ';' configs pass through untouched):
 *   "worker=/abs/velosim_cosim_worker|plugin=/abs/libvelosim_dram.so|timeout_ms=1000|allow_heap=0|max_heap=67108864|check_canaries=1|inner=read_latency=2;row_miss_penalty=2"
 */

#include "velosim_cosim_isolated.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#if !defined(_WIN32)
#  include <sys/wait.h>
#  include <unistd.h>
#endif

namespace {

using namespace vsrtl::cosim;

struct ProxyConfig {
    std::string worker;
    std::string plugin;
    std::string inner;
    uint32_t timeout_ms = 2000;
    CosimOptions opts{};
};

ProxyConfig parseProxyConfig(const char* cfg) {
    ProxyConfig out;
    if (!cfg || !*cfg) return out;
    std::string s(cfg);
    size_t pos = 0;
    while (pos < s.size()) {
        size_t bar = s.find('|', pos);
        std::string item = (bar == std::string::npos) ? s.substr(pos) : s.substr(pos, bar - pos);
        pos = (bar == std::string::npos) ? s.size() : bar + 1;
        size_t eq = item.find('=');
        if (eq == std::string::npos) continue;
        std::string k = item.substr(0, eq);
        std::string v = item.substr(eq + 1);
        if (k == "worker") out.worker = v;
        else if (k == "plugin") out.plugin = v;
        else if (k == "inner") out.inner = v;
        else if (k == "timeout_ms") out.timeout_ms = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 0));
        else if (k == "allow_heap") out.opts.allow_heap = (std::strtoul(v.c_str(), nullptr, 0) != 0);
        else if (k == "max_heap") out.opts.max_heap_bytes = static_cast<size_t>(std::strtoull(v.c_str(), nullptr, 0));
        else if (k == "check_canaries") out.opts.check_canaries_each_step = (std::strtoul(v.c_str(), nullptr, 0) != 0);
    }
    return out;
}

struct DescribeResult {
    vs_cosim_layout inner_layout{};
    std::vector<std::string> in_names;
    std::vector<vs_cosim_port_desc> in_ports;
    std::vector<std::string> out_names;
    std::vector<vs_cosim_port_desc> out_ports;
};

/* Run velosim_cosim_worker --describe in a short-lived child so parent never dlopen()s target plugin. */
bool probePluginIsolated(const ProxyConfig& pc, DescribeResult& out) {
    if (pc.worker.empty() || pc.plugin.empty()) return false;
    std::string text;
    char buf[512];
#if defined(_WIN32)
    HANDLE read_end = nullptr, write_end = nullptr;
    if (!CreatePipe(&read_end, &write_end, nullptr, 0)) return false;
    vsrtl::cosim::detail::WorkerProcess probe;
    const DWORD error = vsrtl::cosim::detail::spawnWorker(pc.worker, {"--describe", pc.plugin, pc.inner},
                                                          write_end, nullptr, nullptr, probe);
    CloseHandle(write_end);
    DWORD got = 0;
    while (error == 0 && ReadFile(read_end, buf, static_cast<DWORD>(sizeof(buf)), &got, nullptr) && got > 0) {
        text.append(buf, got);
    }
    CloseHandle(read_end);
    if (error != 0) return false;
    DWORD exit_code = 1;
    WaitForSingleObject(probe.process, INFINITE);
    GetExitCodeProcess(probe.process, &exit_code);
    vsrtl::cosim::detail::closeHandle(probe.process);
    vsrtl::cosim::detail::closeHandle(probe.job);
    if (exit_code != 0) return false;
#else
    int pfd[2] = {-1, -1};
    if (pipe(pfd) != 0) return false;
    pid_t pid = fork();
    if (pid < 0) {
        ::close(pfd[0]); ::close(pfd[1]);
        return false;
    }
    if (pid == 0) {
        dup2(pfd[1], STDOUT_FILENO);
        ::close(pfd[0]); ::close(pfd[1]);
        char* const argv[] = {
            const_cast<char*>(pc.worker.c_str()),
            const_cast<char*>("--describe"),
            const_cast<char*>(pc.plugin.c_str()),
            const_cast<char*>(pc.inner.c_str()),
            nullptr
        };
        execv(pc.worker.c_str(), argv);
        _exit(127);
    }
    ::close(pfd[1]);
    ssize_t n;
    while ((n = ::read(pfd[0], buf, sizeof(buf))) > 0) text.append(buf, static_cast<size_t>(n));
    ::close(pfd[0]);
    int wstatus = 0;
    waitpid(pid, &wstatus, 0);
    if (!WIFEXITED(wstatus) || WEXITSTATUS(wstatus) != 0) return false;
#endif

    std::istringstream iss(text);
    std::string line;
    bool got_layout = false;
    while (std::getline(iss, line)) {
        std::istringstream ls(line);
        std::string tag;
        if (!(ls >> tag)) continue;
        if (tag == "LAYOUT") {
            ls >> out.inner_layout.abi_version >> out.inner_layout.caps
               >> out.inner_layout.state_bytes >> out.inner_layout.state_align
               >> out.inner_layout.in_port_count >> out.inner_layout.out_port_count;
            got_layout = true;
        } else if (tag == "IN" || tag == "OUT") {
            std::string nm;
            uint32_t w = 0, d = 0, fl = 0;
            ls >> nm >> w >> d >> fl;
            if (tag == "IN") {
                out.in_names.push_back(nm);
                out.in_ports.push_back({nullptr, w, d, fl});
            } else {
                out.out_names.push_back(nm);
                out.out_ports.push_back({nullptr, w, d, fl});
            }
        }
    }
    return got_layout;
}

/* Fixed static string pool for describe_ports C strings (zero heap leaks across calls). */
std::mutex g_pool_mu;
char g_name_pool[ipc::kMaxPorts * 2][ipc::kMaxNameBytes]{};

struct alignas(64) ProxyState {
    IsolatedDevice dev;
    char error_buf[512]{};
    uint32_t caps = 0;

    void setError(const std::string& msg) noexcept {
        std::snprintf(error_buf, sizeof(error_buf), "%s", msg.c_str());
    }
};

vs_cosim_status abiQueryLayout(const char* cfg, vs_cosim_layout* out) noexcept {
    if (!out) return VS_COSIM_ERR_INVALID_ARG;
    try {
        auto pc = parseProxyConfig(cfg);
        DescribeResult dr;
        if (!probePluginIsolated(pc, dr)) return VS_COSIM_ERR_INVALID_ARG;
        out->abi_version = VS_COSIM_ABI_VERSION;
        out->caps = dr.inner_layout.caps & ~VS_COSIM_CAP_STATIC_ONLY;
        out->state_bytes = sizeof(ProxyState);
        out->state_align = alignof(ProxyState);
        out->in_port_count = dr.inner_layout.in_port_count;
        out->out_port_count = dr.inner_layout.out_port_count;
        return VS_COSIM_OK;
    } catch (...) {
        return VS_COSIM_ERR_EXCEPTION;
    }
}

vs_cosim_status abiDescribePorts(const char* cfg,
                                 vs_cosim_port_desc* in_p, uint32_t ic,
                                 vs_cosim_port_desc* out_p, uint32_t oc) noexcept {
    try {
        auto pc = parseProxyConfig(cfg);
        DescribeResult dr;
        if (!probePluginIsolated(pc, dr)) return VS_COSIM_ERR_INVALID_ARG;
        if (ic < dr.in_ports.size() || oc < dr.out_ports.size()) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        std::lock_guard<std::mutex> lock(g_pool_mu);
        for (size_t i = 0; i < dr.in_ports.size() && i < ipc::kMaxPorts; ++i) {
            std::snprintf(g_name_pool[i], ipc::kMaxNameBytes, "%s", dr.in_names[i].c_str());
            in_p[i] = {g_name_pool[i], dr.in_ports[i].width, dr.in_ports[i].direction, dr.in_ports[i].flags};
        }
        for (size_t i = 0; i < dr.out_ports.size() && i < ipc::kMaxPorts; ++i) {
            std::snprintf(g_name_pool[ipc::kMaxPorts + i], ipc::kMaxNameBytes, "%s", dr.out_names[i].c_str());
            out_p[i] = {g_name_pool[ipc::kMaxPorts + i], dr.out_ports[i].width, dr.out_ports[i].direction, dr.out_ports[i].flags};
        }
        return VS_COSIM_OK;
    } catch (...) {
        return VS_COSIM_ERR_EXCEPTION;
    }
}

vs_cosim_status abiInit(void* buf, size_t bytes, const char* cfg, const vs_cosim_allocator*) noexcept {
    if (!buf || bytes < sizeof(ProxyState)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
    auto* st = ::new (buf) ProxyState();
    try {
        auto pc = parseProxyConfig(cfg);
        st->dev.open("isolated", pc.worker, pc.plugin, pc.inner, pc.opts, pc.timeout_ms);
        st->caps = st->dev.layout().caps;
        return VS_COSIM_OK;
    } catch (const CosimFault& f) {
        st->setError(f.what());
        return f.status;
    } catch (const std::exception& ex) {
        st->setError(ex.what());
        return VS_COSIM_ERR_EXCEPTION;
    } catch (...) {
        st->setError("unknown exception in isolated proxy init");
        return VS_COSIM_ERR_EXCEPTION;
    }
}

vs_cosim_status abiReset(void* s) noexcept {
    auto* st = static_cast<ProxyState*>(s);
    try { st->dev.reset(); return VS_COSIM_OK; }
    catch (const CosimFault& f) { st->setError(f.what()); return f.status; }
    catch (...) { st->setError("exception in isolated reset"); return VS_COSIM_ERR_EXCEPTION; }
}

vs_cosim_status abiStep(void* s, uint64_t t, const vs_cosim_w4* in, vs_cosim_w4* out) noexcept {
    auto* st = static_cast<ProxyState*>(s);
    try { st->dev.step(t, in, out); return VS_COSIM_OK; }
    catch (const CosimFault& f) { st->setError(f.what()); return f.status; }
    catch (...) { st->setError("exception in isolated step"); return VS_COSIM_ERR_EXCEPTION; }
}

vs_cosim_status abiDestroy(void* s) noexcept {
    auto* st = static_cast<ProxyState*>(s);
    vs_cosim_status res = VS_COSIM_OK;
    try {
        st->dev.close(true);
    } catch (const CosimFault& f) {
        st->setError(f.what());
        res = f.status;
    } catch (...) {
        st->setError("exception in isolated destroy");
        res = VS_COSIM_ERR_EXCEPTION;
    }
    st->~ProxyState();
    return res;
}

const char* abiLastError(const void* s) noexcept {
    return s ? static_cast<const ProxyState*>(s)->error_buf : "null state";
}

vs_cosim_status abiSnapshot(const void* s, void* dst, size_t dst_bytes, size_t* out_written) noexcept {
    auto* st = const_cast<ProxyState*>(static_cast<const ProxyState*>(s));
    try {
        auto snap = st->dev.snapshot();
        if (out_written) *out_written = snap.size();
        if (dst_bytes < snap.size()) { st->setError("snapshot buffer too small"); return VS_COSIM_ERR_BUFFER_TOO_SMALL; }
        std::memcpy(dst, snap.data(), snap.size());
        return VS_COSIM_OK;
    } catch (const CosimFault& f) { st->setError(f.what()); return f.status; }
    catch (...) { st->setError("exception in isolated snapshot"); return VS_COSIM_ERR_EXCEPTION; }
}

vs_cosim_status abiRestore(void* s, const void* src, size_t src_bytes) noexcept {
    auto* st = static_cast<ProxyState*>(s);
    try {
        const auto* p = static_cast<const uint8_t*>(src);
        st->dev.restore(std::vector<uint8_t>(p, p + src_bytes));
        return VS_COSIM_OK;
    } catch (const CosimFault& f) { st->setError(f.what()); return f.status; }
    catch (...) { st->setError("exception in isolated restore"); return VS_COSIM_ERR_EXCEPTION; }
}

vs_cosim_status abiReadMem(const void* s, uint64_t addr, vs_cosim_w4* out_val) noexcept {
    auto* st = const_cast<ProxyState*>(static_cast<const ProxyState*>(s));
    try { *out_val = st->dev.readMem(addr); return VS_COSIM_OK; }
    catch (const CosimFault& f) { st->setError(f.what()); return f.status; }
    catch (...) { st->setError("exception in isolated read_mem"); return VS_COSIM_ERR_EXCEPTION; }
}

vs_cosim_status abiWriteMem(void* s, uint64_t addr, vs_cosim_w4 val) noexcept {
    auto* st = static_cast<ProxyState*>(s);
    try { st->dev.writeMem(addr, val); return VS_COSIM_OK; }
    catch (const CosimFault& f) { st->setError(f.what()); return f.status; }
    catch (...) { st->setError("exception in isolated write_mem"); return VS_COSIM_ERR_EXCEPTION; }
}

vs_cosim_status abiLoadHex(void* s, const char* path, uint64_t base, size_t* loaded) noexcept {
    auto* st = static_cast<ProxyState*>(s);
    try {
        size_t n = st->dev.loadHex(path ? path : "", base);
        if (loaded) *loaded = n;
        return VS_COSIM_OK;
    } catch (const CosimFault& f) { st->setError(f.what()); return f.status; }
    catch (...) { st->setError("exception in isolated load_hex"); return VS_COSIM_ERR_EXCEPTION; }
}

const vs_cosim_vtable kIsolatedProxyTable = {
    VS_COSIM_ABI_VERSION, VS_COSIM_MAGIC, "velosim.isolated_proxy",
    &abiQueryLayout, &abiDescribePorts, &abiInit, &abiReset, &abiStep,
    &abiDestroy, &abiLastError, &abiSnapshot, &abiRestore,
    &abiReadMem, &abiWriteMem, &abiLoadHex
};

} // namespace

extern "C" VS_COSIM_API const vs_cosim_vtable* velosim_cosim_get_vtable(void) {
    return &kIsolatedProxyTable;
}
