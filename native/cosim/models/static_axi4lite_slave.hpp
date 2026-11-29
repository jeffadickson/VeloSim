#pragma once
/*
 * VeloSim Reference Static-Allocated C++20 AXI4-Lite 32-bit Slave Model
 *
 * 100% static-slab allocated (zero malloc/new).
 * Implements:
 *   - Independent AW, W, B, AR, R channels (handles AW-first, W-first, or simultaneous)
 *   - Configurable read_wait and write_wait backpressure cycles
 *   - 4-state W4 storage with 4-bit byte write strobes (wstrb[3:0])
 *   - Byte-addressed 32-bit word aperture (word_idx = addr >> 2); returns SLVERR (2'b10)
 *     or VS_COSIM_ERR_ADDR_OOB when strict_oob=1
 *   - Strict X/Z control checking (VS_COSIM_ERR_UNKNOWN_CONTROL)
 *   - Backdoor read_mem / write_mem / load_hex + instant memcpy snapshot() / restore()
 *
 * Config string syntax (optional, semicolon-separated):
 *   "read_wait=1;write_wait=1;check_unknown=1;strict_oob=0"
 */

#include "../velosim_cosim.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <string>

namespace vsrtl::cosim {

template <size_t DepthWords = 1024>
struct alignas(64) StaticAxi4LiteSlave {
    static_assert(DepthWords > 0, "DepthWords must be > 0");

    enum InPin : uint32_t {
        IN_ACLK    = 0,
        IN_ARESETN = 1,
        IN_AWVALID = 2,
        IN_AWADDR  = 3,
        IN_WVALID  = 4,
        IN_WDATA   = 5,
        IN_WSTRB   = 6,
        IN_BREADY  = 7,
        IN_ARVALID = 8,
        IN_ARADDR  = 9,
        IN_RREADY  = 10,
        IN_COUNT   = 11
    };

    enum OutPin : uint32_t {
        OUT_AWREADY = 0,
        OUT_WREADY  = 1,
        OUT_BVALID  = 2,
        OUT_BRESP   = 3,
        OUT_ARREADY = 4,
        OUT_RVALID  = 5,
        OUT_RDATA   = 6,
        OUT_RRESP   = 7,
        OUT_COUNT   = 8
    };

    static constexpr uint64_t kRespOkay   = 0ULL; /* 2'b00 */
    static constexpr uint64_t kRespSlvErr = 2ULL; /* 2'b10 */

    uint32_t read_wait = 0;
    uint32_t write_wait = 0;
    uint8_t  check_unknown = 1;
    uint8_t  strict_oob = 0;
    uint8_t  prev_clk = 0;

    /* Latched write channel state (decoupled AW & W) */
    uint8_t  have_aw = 0;
    uint32_t latched_awaddr = 0;
    uint8_t  have_w = 0;
    vs_cosim_w4 latched_wdata{0, 0};
    uint8_t  latched_wstrb = 0;
    uint8_t  w_pending = 0;
    uint32_t w_timer = 0;
    uint64_t pending_bresp = kRespOkay;

    /* Latched read channel state */
    uint8_t  r_pending = 0;
    uint32_t r_timer = 0;
    vs_cosim_w4 pending_rdata{0, 0};
    uint64_t pending_rresp = kRespOkay;

    /* Output registers */
    vs_cosim_w4 out_awready{1, 0};
    vs_cosim_w4 out_wready{1, 0};
    vs_cosim_w4 out_bvalid{0, 0};
    vs_cosim_w4 out_bresp{0, 0};
    vs_cosim_w4 out_arready{1, 0};
    vs_cosim_w4 out_rvalid{0, 0};
    vs_cosim_w4 out_rdata{0, 0};
    vs_cosim_w4 out_rresp{0, 0};

    char error_buf[256]{};
    vs_cosim_w4 regs[DepthWords]{};

    void setError(const char* msg) noexcept {
        std::snprintf(error_buf, sizeof(error_buf), "%s", msg ? msg : "");
    }

    static bool isKnown(vs_cosim_w4 w, uint64_t mask) noexcept { return (w.b & mask) == 0ULL; }

    void parseConfig(const char* cfg) noexcept {
        if (!cfg || !*cfg) return;
        const char* p = cfg;
        while (*p) {
            while (*p == ' ' || *p == ';' || *p == ',') ++p;
            if (!*p) break;
            const char* ks = p;
            while (*p && *p != '=' && *p != ';' && *p != ',') ++p;
            size_t kl = static_cast<size_t>(p - ks);
            if (*p != '=') { while (*p && *p != ';' && *p != ',') ++p; continue; }
            ++p;
            const char* vs = p;
            while (*p && *p != ';' && *p != ',') ++p;
            unsigned long val = std::strtoul(vs, nullptr, 0);
            if (kl == 9 && std::memcmp(ks, "read_wait", 9) == 0) read_wait = static_cast<uint32_t>(val > 16 ? 16 : val);
            else if (kl == 10 && std::memcmp(ks, "write_wait", 10) == 0) write_wait = static_cast<uint32_t>(val > 16 ? 16 : val);
            else if (kl == 13 && std::memcmp(ks, "check_unknown", 13) == 0) check_unknown = val != 0 ? 1 : 0;
            else if (kl == 10 && std::memcmp(ks, "strict_oob", 10) == 0) strict_oob = val != 0 ? 1 : 0;
        }
    }

    void clearRegs() noexcept {
        for (size_t i = 0; i < DepthWords; ++i) regs[i] = vs_cosim_w4{0ULL, 0ULL};
    }

    void resetLogic() noexcept {
        prev_clk = 0;
        have_aw = 0; have_w = 0; w_pending = 0; w_timer = 0;
        r_pending = 0; r_timer = 0;
        out_awready = {1, 0}; out_wready = {1, 0};
        out_bvalid = {0, 0}; out_bresp = {0, 0};
        out_arready = {1, 0};
        out_rvalid = {0, 0}; out_rdata = {0, 0}; out_rresp = {0, 0};
        error_buf[0] = '\0';
    }

    vs_cosim_status stepImpl(uint64_t /*t*/, const vs_cosim_w4* in, vs_cosim_w4* out) noexcept {
        if (!in || !out) { setError("null pin array passed to StaticAxi4LiteSlave::step"); return VS_COSIM_ERR_INVALID_ARG; }
        if (check_unknown && !isKnown(in[IN_ACLK], 1ULL)) {
            setError("unknown (X/Z) aclk on StaticAxi4LiteSlave");
            return VS_COSIM_ERR_UNKNOWN_CONTROL;
        }
        const uint8_t cur_clk = static_cast<uint8_t>(in[IN_ACLK].a & 1ULL);
        const bool posedge = (prev_clk == 0 && cur_clk == 1);
        prev_clk = cur_clk;

        if (posedge) {
            if (check_unknown && !isKnown(in[IN_ARESETN], 1ULL)) {
                setError("unknown (X/Z) aresetn on StaticAxi4LiteSlave");
                return VS_COSIM_ERR_UNKNOWN_CONTROL;
            }
            if ((in[IN_ARESETN].a & 1ULL) == 0ULL) {
                resetLogic();
            } else {
                /* --- Write Response (B) handshake --- */
                if ((out_bvalid.a & 1ULL) != 0ULL && (in[IN_BREADY].a & 1ULL) != 0ULL) {
                    out_bvalid = {0, 0};
                    out_bresp = {0, 0};
                }
                /* Advance pending write wait timer */
                if (w_pending && (out_bvalid.a & 1ULL) == 0ULL) {
                    if (w_timer > 0) --w_timer;
                    if (w_timer == 0) {
                        out_bvalid = {1, 0};
                        out_bresp = {pending_bresp, 0};
                        w_pending = 0;
                    }
                }
                /* Latch AW channel */
                if (check_unknown && !isKnown(in[IN_AWVALID], 1ULL)) {
                    setError("unknown (X/Z) awvalid on StaticAxi4LiteSlave");
                    return VS_COSIM_ERR_UNKNOWN_CONTROL;
                }
                if ((in[IN_AWVALID].a & 1ULL) != 0ULL && (out_awready.a & 1ULL) != 0ULL) {
                    if (check_unknown && !isKnown(in[IN_AWADDR], 0xFFFFFFFFULL)) {
                        setError("unknown (X/Z) awaddr during active AW handshake");
                        return VS_COSIM_ERR_UNKNOWN_CONTROL;
                    }
                    latched_awaddr = static_cast<uint32_t>(in[IN_AWADDR].a & 0xFFFFFFFFULL);
                    have_aw = 1;
                }
                /* Latch W channel */
                if (check_unknown && !isKnown(in[IN_WVALID], 1ULL)) {
                    setError("unknown (X/Z) wvalid on StaticAxi4LiteSlave");
                    return VS_COSIM_ERR_UNKNOWN_CONTROL;
                }
                if ((in[IN_WVALID].a & 1ULL) != 0ULL && (out_wready.a & 1ULL) != 0ULL) {
                    if (check_unknown && !isKnown(in[IN_WSTRB], 0xFULL)) {
                        setError("unknown (X/Z) wstrb during active W handshake");
                        return VS_COSIM_ERR_UNKNOWN_CONTROL;
                    }
                    latched_wdata = vs_cosim_w4{in[IN_WDATA].a & 0xFFFFFFFFULL, in[IN_WDATA].b & 0xFFFFFFFFULL};
                    latched_wstrb = static_cast<uint8_t>(in[IN_WSTRB].a & 0xFULL);
                    have_w = 1;
                }
                /* Commit write once both AW and W have arrived */
                if (have_aw && have_w && !w_pending && (out_bvalid.a & 1ULL) == 0ULL) {
                    const uint32_t word_idx = latched_awaddr >> 2;
                    if (word_idx >= DepthWords) {
                        if (strict_oob) {
                            std::snprintf(error_buf, sizeof(error_buf), "AXI4-Lite write addr 0x%x out of bounds", latched_awaddr);
                            return VS_COSIM_ERR_ADDR_OOB;
                        }
                        pending_bresp = kRespSlvErr;
                    } else {
                        uint64_t bm = 0ULL;
                        if (latched_wstrb & 1u) bm |= 0x000000FFULL;
                        if (latched_wstrb & 2u) bm |= 0x0000FF00ULL;
                        if (latched_wstrb & 4u) bm |= 0x00FF0000ULL;
                        if (latched_wstrb & 8u) bm |= 0xFF000000ULL;
                        vs_cosim_w4 cur = regs[word_idx];
                        regs[word_idx] = vs_cosim_w4{
                            (cur.a & ~bm) | (latched_wdata.a & bm),
                            (cur.b & ~bm) | (latched_wdata.b & bm)
                        };
                        pending_bresp = kRespOkay;
                    }
                    have_aw = 0;
                    have_w = 0;
                    if (write_wait == 0) {
                        out_bvalid = {1, 0};
                        out_bresp = {pending_bresp, 0};
                    } else {
                        w_pending = 1;
                        w_timer = write_wait;
                    }
                }
                out_awready = vs_cosim_w4{(!have_aw && !w_pending) ? 1ULL : 0ULL, 0};
                out_wready  = vs_cosim_w4{(!have_w && !w_pending) ? 1ULL : 0ULL, 0};

                /* --- Read Response (R) handshake --- */
                if ((out_rvalid.a & 1ULL) != 0ULL && (in[IN_RREADY].a & 1ULL) != 0ULL) {
                    out_rvalid = {0, 0};
                    out_rdata = {0, 0};
                    out_rresp = {0, 0};
                }
                if (r_pending && (out_rvalid.a & 1ULL) == 0ULL) {
                    if (r_timer > 0) --r_timer;
                    if (r_timer == 0) {
                        out_rvalid = {1, 0};
                        out_rdata = pending_rdata;
                        out_rresp = {pending_rresp, 0};
                        r_pending = 0;
                    }
                }
                /* Accept AR channel */
                if (check_unknown && !isKnown(in[IN_ARVALID], 1ULL)) {
                    setError("unknown (X/Z) arvalid on StaticAxi4LiteSlave");
                    return VS_COSIM_ERR_UNKNOWN_CONTROL;
                }
                if ((in[IN_ARVALID].a & 1ULL) != 0ULL && (out_arready.a & 1ULL) != 0ULL) {
                    if (check_unknown && !isKnown(in[IN_ARADDR], 0xFFFFFFFFULL)) {
                        setError("unknown (X/Z) araddr during active AR handshake");
                        return VS_COSIM_ERR_UNKNOWN_CONTROL;
                    }
                    const uint32_t araddr = static_cast<uint32_t>(in[IN_ARADDR].a & 0xFFFFFFFFULL);
                    const uint32_t word_idx = araddr >> 2;
                    if (word_idx >= DepthWords) {
                        if (strict_oob) {
                            std::snprintf(error_buf, sizeof(error_buf), "AXI4-Lite read addr 0x%x out of bounds", araddr);
                            return VS_COSIM_ERR_ADDR_OOB;
                        }
                        pending_rdata = {0, 0};
                        pending_rresp = kRespSlvErr;
                    } else {
                        pending_rdata = regs[word_idx];
                        pending_rresp = kRespOkay;
                    }
                    if (read_wait == 0 && (out_rvalid.a & 1ULL) == 0ULL) {
                        out_rvalid = {1, 0};
                        out_rdata = pending_rdata;
                        out_rresp = {pending_rresp, 0};
                    } else {
                        r_pending = 1;
                        r_timer = read_wait == 0 ? 1u : read_wait;
                    }
                }
                out_arready = vs_cosim_w4{(!r_pending && (out_rvalid.a & 1ULL) == 0ULL) ? 1ULL : 0ULL, 0};
            }
        }

        out[OUT_AWREADY] = out_awready;
        out[OUT_WREADY]  = out_wready;
        out[OUT_BVALID]  = out_bvalid;
        out[OUT_BRESP]   = out_bresp;
        out[OUT_ARREADY] = out_arready;
        out[OUT_RVALID]  = out_rvalid;
        out[OUT_RDATA]   = out_rdata;
        out[OUT_RRESP]   = out_rresp;
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiQueryLayout(const char*, vs_cosim_layout* out) noexcept {
        if (!out) return VS_COSIM_ERR_INVALID_ARG;
        out->abi_version = VS_COSIM_ABI_VERSION;
        out->caps = VS_COSIM_CAP_STATIC_ONLY | VS_COSIM_CAP_SNAPSHOT | VS_COSIM_CAP_BACKDOOR;
        out->state_bytes = sizeof(StaticAxi4LiteSlave);
        out->state_align = alignof(StaticAxi4LiteSlave);
        out->in_port_count = IN_COUNT;
        out->out_port_count = OUT_COUNT;
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiDescribePorts(const char*, vs_cosim_port_desc* in_p, uint32_t ic,
                                            vs_cosim_port_desc* out_p, uint32_t oc) noexcept {
        if (ic < IN_COUNT || oc < OUT_COUNT || !in_p || !out_p) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        in_p[IN_ACLK]    = {"aclk",    1,  VS_COSIM_INPUT, VS_COSIM_PORT_CLOCK};
        in_p[IN_ARESETN] = {"aresetn", 1,  VS_COSIM_INPUT, VS_COSIM_PORT_RESET};
        in_p[IN_AWVALID] = {"awvalid", 1,  VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_AWADDR]  = {"awaddr",  32, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_WVALID]  = {"wvalid",  1,  VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_WDATA]   = {"wdata",   32, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_WSTRB]   = {"wstrb",   4,  VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_BREADY]  = {"bready",  1,  VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_ARVALID] = {"arvalid", 1,  VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_ARADDR]  = {"araddr",  32, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_RREADY]  = {"rready",  1,  VS_COSIM_INPUT, VS_COSIM_PORT_NONE};

        out_p[OUT_AWREADY] = {"awready", 1,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_WREADY]  = {"wready",  1,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_BVALID]  = {"bvalid",  1,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_BRESP]   = {"bresp",   2,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_ARREADY] = {"arready", 1,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_RVALID]  = {"rvalid",  1,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_RDATA]   = {"rdata",   32, VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_RRESP]   = {"rresp",   2,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiInit(void* buf, size_t bytes, const char* cfg, const vs_cosim_allocator*) noexcept {
        if (!buf) return VS_COSIM_ERR_INVALID_ARG;
        if (bytes < sizeof(StaticAxi4LiteSlave)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        if ((reinterpret_cast<uintptr_t>(buf) & (alignof(StaticAxi4LiteSlave) - 1)) != 0) return VS_COSIM_ERR_ALIGNMENT;
        auto* self = ::new (buf) StaticAxi4LiteSlave();
        self->parseConfig(cfg);
        self->clearRegs();
        self->resetLogic();
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiReset(void* s) noexcept {
        if (!s) return VS_COSIM_ERR_INVALID_ARG;
        static_cast<StaticAxi4LiteSlave*>(s)->resetLogic();
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiStep(void* s, uint64_t t, const vs_cosim_w4* in, vs_cosim_w4* out) noexcept {
        return s ? static_cast<StaticAxi4LiteSlave*>(s)->stepImpl(t, in, out) : VS_COSIM_ERR_INVALID_ARG;
    }

    static vs_cosim_status abiDestroy(void* s) noexcept {
        if (!s) return VS_COSIM_ERR_INVALID_ARG;
        static_cast<StaticAxi4LiteSlave*>(s)->~StaticAxi4LiteSlave();
        return VS_COSIM_OK;
    }

    static const char* abiLastError(const void* s) noexcept {
        return s ? static_cast<const StaticAxi4LiteSlave*>(s)->error_buf : "null state";
    }

    static vs_cosim_status abiSnapshot(const void* s, void* dst, size_t n, size_t* out) noexcept {
        if (!s || !dst || !out) return VS_COSIM_ERR_INVALID_ARG;
        if (n < sizeof(StaticAxi4LiteSlave)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        std::memcpy(dst, s, sizeof(StaticAxi4LiteSlave));
        *out = sizeof(StaticAxi4LiteSlave);
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiRestore(void* s, const void* src, size_t n) noexcept {
        if (!s || !src) return VS_COSIM_ERR_INVALID_ARG;
        if (n != sizeof(StaticAxi4LiteSlave)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        std::memcpy(s, src, sizeof(StaticAxi4LiteSlave));
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiReadMem(const void* s, uint64_t word_addr, vs_cosim_w4* out_val) noexcept {
        if (!s || !out_val) return VS_COSIM_ERR_INVALID_ARG;
        const auto* self = static_cast<const StaticAxi4LiteSlave*>(s);
        if (word_addr >= DepthWords) return VS_COSIM_ERR_ADDR_OOB;
        *out_val = self->regs[word_addr];
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiWriteMem(void* s, uint64_t word_addr, vs_cosim_w4 val) noexcept {
        if (!s) return VS_COSIM_ERR_INVALID_ARG;
        auto* self = static_cast<StaticAxi4LiteSlave*>(s);
        if (word_addr >= DepthWords) { self->setError("AXI4-Lite backdoor write OOB"); return VS_COSIM_ERR_ADDR_OOB; }
        self->regs[word_addr] = vs_cosim_w4{val.a & 0xFFFFFFFFULL, val.b & 0xFFFFFFFFULL};
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiLoadHex(void* s, const char* path, uint64_t base_word_addr, size_t* out_loaded) noexcept {
        if (!s || !path) return VS_COSIM_ERR_INVALID_ARG;
        auto* self = static_cast<StaticAxi4LiteSlave*>(s);
        try {
            std::ifstream f(path);
            if (!f) { self->setError("AXI4-Lite load_hex cannot open file"); return VS_COSIM_ERR_INVALID_ARG; }
            uint64_t cur = base_word_addr;
            size_t loaded = 0;
            std::string tok;
            while (f >> tok) {
                if (tok.size() >= 2 && tok[0] == '/' && tok[1] == '/') { std::string r; std::getline(f, r); continue; }
                if (tok[0] == '@') { cur = std::strtoull(tok.c_str() + 1, nullptr, 16); continue; }
                if (cur >= DepthWords) { self->setError("AXI4-Lite load_hex OOB"); return VS_COSIM_ERR_ADDR_OOB; }
                self->regs[cur++] = vs_cosim_w4{std::strtoull(tok.c_str(), nullptr, 16) & 0xFFFFFFFFULL, 0ULL};
                ++loaded;
            }
            if (out_loaded) *out_loaded = loaded;
            return VS_COSIM_OK;
        } catch (...) {
            self->setError("exception in StaticAxi4LiteSlave::load_hex");
            return VS_COSIM_ERR_EXCEPTION;
        }
    }

    static const vs_cosim_vtable* vtable() noexcept {
        static const vs_cosim_vtable kTable = {
            VS_COSIM_ABI_VERSION, VS_COSIM_MAGIC, "velosim.static_axi4lite_slave",
            &abiQueryLayout, &abiDescribePorts, &abiInit, &abiReset, &abiStep,
            &abiDestroy, &abiLastError, &abiSnapshot, &abiRestore,
            &abiReadMem, &abiWriteMem, &abiLoadHex
        };
        return &kTable;
    }
};

} // namespace vsrtl::cosim
