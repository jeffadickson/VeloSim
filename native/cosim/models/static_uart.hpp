#pragma once
/*
 * VeloSim Reference Static-Allocated C++20 UART Cosimulation Model
 *
 * 100% static-slab allocated (zero malloc/new in init, step, snapshot, or destroy).
 * Implements:
 *   - Full-duplex valid/ready byte-stream TX and RX channels
 *   - Configurable internal loopback mode + configurable byte latency
 *   - Static circular TX log (readable via backdoor read_mem) and static RX queue
 *     (injectable via backdoor write_mem for interactive testbenches / C# GUIs)
 *   - Strict X/Z control checking (VS_COSIM_ERR_UNKNOWN_CONTROL)
 *   - Instant memcpy snapshot() / restore()
 *
 * Config string syntax (optional, semicolon-separated):
 *   "loopback=0;latency=1;check_unknown=1"
 */

#include "../velosim_cosim.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace vsrtl::cosim {

template <size_t FifoCap = 1024, size_t PipeCap = 32>
struct alignas(64) StaticUart {
    static_assert(FifoCap >= 16, "FifoCap must be >= 16");
    static_assert(PipeCap >= 4, "PipeCap must be >= 4");

    enum InPin : uint32_t {
        IN_CLK      = 0,
        IN_RST_N    = 1,
        IN_TX_VALID = 2,
        IN_TX_DATA  = 3,
        IN_RX_READY = 4,
        IN_COUNT    = 5
    };

    enum OutPin : uint32_t {
        OUT_TX_READY = 0,
        OUT_RX_VALID = 1,
        OUT_RX_DATA  = 2,
        OUT_TX_COUNT = 3,
        OUT_RX_COUNT = 4,
        OUT_COUNT    = 5
    };

    struct LoopEntry {
        uint8_t byte;
        uint32_t remaining;
        uint8_t active;
    };

    uint8_t  loopback = 0;
    uint32_t latency = 1;
    uint8_t  check_unknown = 1;
    uint8_t  prev_clk = 0;

    vs_cosim_w4 out_tx_ready{1, 0};
    vs_cosim_w4 out_rx_valid{0, 0};
    vs_cosim_w4 out_rx_data{0, 0};
    vs_cosim_w4 out_tx_count{0, 0};
    vs_cosim_w4 out_rx_count{0, 0};

    uint8_t  tx_log[FifoCap]{};
    uint32_t tx_total = 0;

    uint8_t  rx_fifo[FifoCap]{};
    uint32_t rx_head = 0;
    uint32_t rx_tail = 0;
    uint32_t rx_len = 0;
    uint32_t rx_total = 0;

    LoopEntry loop_pipe[PipeCap]{};

    char error_buf[256]{};

    void setError(const char* msg) noexcept {
        std::snprintf(error_buf, sizeof(error_buf), "%s", msg ? msg : "");
    }

    static bool isKnown(vs_cosim_w4 w, uint64_t mask) noexcept {
        return (w.b & mask) == 0ULL;
    }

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
            if (kl == 8 && std::memcmp(ks, "loopback", 8) == 0) loopback = val != 0 ? 1 : 0;
            else if (kl == 7 && std::memcmp(ks, "latency", 7) == 0) latency = static_cast<uint32_t>(val > 16 ? 16 : val);
            else if (kl == 13 && std::memcmp(ks, "check_unknown", 13) == 0) check_unknown = val != 0 ? 1 : 0;
        }
    }

    bool pushRxByte(uint8_t b) noexcept {
        if (rx_len >= FifoCap) return false;
        rx_fifo[rx_tail] = b;
        rx_tail = (rx_tail + 1u) % FifoCap;
        ++rx_len;
        return true;
    }

    void resetLogic() noexcept {
        prev_clk = 0;
        tx_total = 0;
        rx_head = 0;
        rx_tail = 0;
        rx_len = 0;
        rx_total = 0;
        for (size_t i = 0; i < PipeCap; ++i) loop_pipe[i] = LoopEntry{0, 0, 0};
        out_tx_ready = vs_cosim_w4{1, 0};
        out_rx_valid = vs_cosim_w4{0, 0};
        out_rx_data = vs_cosim_w4{0, 0};
        out_tx_count = vs_cosim_w4{0, 0};
        out_rx_count = vs_cosim_w4{0, 0};
        error_buf[0] = '\0';
    }

    vs_cosim_status stepImpl(uint64_t /*t*/, const vs_cosim_w4* in, vs_cosim_w4* out) noexcept {
        if (!in || !out) { setError("null pin array passed to StaticUart::step"); return VS_COSIM_ERR_INVALID_ARG; }
        if (check_unknown && !isKnown(in[IN_CLK], 1ULL)) {
            setError("unknown (X/Z) clock on StaticUart");
            return VS_COSIM_ERR_UNKNOWN_CONTROL;
        }
        const uint8_t cur_clk = static_cast<uint8_t>(in[IN_CLK].a & 1ULL);
        const bool posedge = (prev_clk == 0 && cur_clk == 1);
        prev_clk = cur_clk;

        if (posedge) {
            if (check_unknown && !isKnown(in[IN_RST_N], 1ULL)) {
                setError("unknown (X/Z) rst_n on StaticUart");
                return VS_COSIM_ERR_UNKNOWN_CONTROL;
            }
            if ((in[IN_RST_N].a & 1ULL) == 0ULL) {
                for (size_t i = 0; i < PipeCap; ++i) loop_pipe[i].active = 0;
                out_tx_ready = vs_cosim_w4{1, 0};
                out_rx_valid = vs_cosim_w4{rx_len > 0 ? 1ULL : 0ULL, 0};
                out_rx_data = vs_cosim_w4{rx_len > 0 ? rx_fifo[rx_head] : 0ULL, 0};
            } else {
                /* 1. Consume RX byte if DUT accepted it (rx_valid && rx_ready). */
                if (check_unknown && !isKnown(in[IN_RX_READY], 1ULL)) {
                    setError("unknown (X/Z) rx_ready on StaticUart");
                    return VS_COSIM_ERR_UNKNOWN_CONTROL;
                }
                if ((out_rx_valid.a & 1ULL) != 0ULL && (in[IN_RX_READY].a & 1ULL) != 0ULL && rx_len > 0) {
                    rx_head = (rx_head + 1u) % FifoCap;
                    --rx_len;
                    ++rx_total;
                }

                /* 2. Advance loopback delay pipeline. */
                for (size_t i = 0; i < PipeCap; ++i) {
                    if (!loop_pipe[i].active) continue;
                    if (loop_pipe[i].remaining > 0) --loop_pipe[i].remaining;
                    if (loop_pipe[i].remaining == 0) {
                        if (pushRxByte(loop_pipe[i].byte)) {
                            loop_pipe[i].active = 0;
                        }
                    }
                }

                /* 3. Accept TX byte from DUT if tx_valid && tx_ready. */
                if (check_unknown && !isKnown(in[IN_TX_VALID], 1ULL)) {
                    setError("unknown (X/Z) tx_valid on StaticUart");
                    return VS_COSIM_ERR_UNKNOWN_CONTROL;
                }
                if ((in[IN_TX_VALID].a & 1ULL) != 0ULL && (out_tx_ready.a & 1ULL) != 0ULL) {
                    if (check_unknown && !isKnown(in[IN_TX_DATA], 0xFFULL)) {
                        setError("unknown (X/Z) tx_data during active UART TX");
                        return VS_COSIM_ERR_UNKNOWN_CONTROL;
                    }
                    const uint8_t b = static_cast<uint8_t>(in[IN_TX_DATA].a & 0xFFULL);
                    tx_log[tx_total % FifoCap] = b;
                    ++tx_total;
                    if (loopback) {
                        if (latency == 0) {
                            pushRxByte(b);
                        } else {
                            bool queued = false;
                            for (size_t i = 0; i < PipeCap; ++i) {
                                if (!loop_pipe[i].active) {
                                    loop_pipe[i] = LoopEntry{b, latency, 1};
                                    queued = true;
                                    break;
                                }
                            }
                            if (!queued) {
                                setError("UART loopback pipeline overflow");
                                return VS_COSIM_ERR_PROTOCOL;
                            }
                        }
                    }
                }

                /* 4. Present head of RX FIFO. */
                out_rx_valid = vs_cosim_w4{rx_len > 0 ? 1ULL : 0ULL, 0};
                out_rx_data = vs_cosim_w4{rx_len > 0 ? rx_fifo[rx_head] : 0ULL, 0};
                out_tx_count = vs_cosim_w4{tx_total, 0};
                out_rx_count = vs_cosim_w4{rx_total, 0};
                out_tx_ready = vs_cosim_w4{1, 0};
            }
        }

        out[OUT_TX_READY] = out_tx_ready;
        out[OUT_RX_VALID] = out_rx_valid;
        out[OUT_RX_DATA]  = out_rx_data;
        out[OUT_TX_COUNT] = out_tx_count;
        out[OUT_RX_COUNT] = out_rx_count;
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiQueryLayout(const char* /*cfg*/, vs_cosim_layout* out) noexcept {
        if (!out) return VS_COSIM_ERR_INVALID_ARG;
        out->abi_version = VS_COSIM_ABI_VERSION;
        out->caps = VS_COSIM_CAP_STATIC_ONLY | VS_COSIM_CAP_SNAPSHOT | VS_COSIM_CAP_BACKDOOR;
        out->state_bytes = sizeof(StaticUart);
        out->state_align = alignof(StaticUart);
        out->in_port_count = IN_COUNT;
        out->out_port_count = OUT_COUNT;
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiDescribePorts(const char* /*cfg*/,
                                            vs_cosim_port_desc* in_p, uint32_t ic,
                                            vs_cosim_port_desc* out_p, uint32_t oc) noexcept {
        if (ic < IN_COUNT || oc < OUT_COUNT || !in_p || !out_p) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        in_p[IN_CLK]      = {"clk",      1, VS_COSIM_INPUT, VS_COSIM_PORT_CLOCK};
        in_p[IN_RST_N]    = {"rst_n",    1, VS_COSIM_INPUT, VS_COSIM_PORT_RESET};
        in_p[IN_TX_VALID] = {"tx_valid", 1, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_TX_DATA]  = {"tx_data",  8, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_RX_READY] = {"rx_ready", 1, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};

        out_p[OUT_TX_READY] = {"tx_ready", 1,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_RX_VALID] = {"rx_valid", 1,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_RX_DATA]  = {"rx_data",  8,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_TX_COUNT] = {"tx_count", 32, VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_RX_COUNT] = {"rx_count", 32, VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiInit(void* buf, size_t bytes, const char* cfg, const vs_cosim_allocator*) noexcept {
        if (!buf) return VS_COSIM_ERR_INVALID_ARG;
        if (bytes < sizeof(StaticUart)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        if ((reinterpret_cast<uintptr_t>(buf) & (alignof(StaticUart) - 1)) != 0) return VS_COSIM_ERR_ALIGNMENT;
        auto* self = ::new (buf) StaticUart();
        self->parseConfig(cfg);
        self->resetLogic();
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiReset(void* s) noexcept {
        if (!s) return VS_COSIM_ERR_INVALID_ARG;
        static_cast<StaticUart*>(s)->resetLogic();
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiStep(void* s, uint64_t t, const vs_cosim_w4* in, vs_cosim_w4* out) noexcept {
        return s ? static_cast<StaticUart*>(s)->stepImpl(t, in, out) : VS_COSIM_ERR_INVALID_ARG;
    }

    static vs_cosim_status abiDestroy(void* s) noexcept {
        if (!s) return VS_COSIM_ERR_INVALID_ARG;
        static_cast<StaticUart*>(s)->~StaticUart();
        return VS_COSIM_OK;
    }

    static const char* abiLastError(const void* s) noexcept {
        return s ? static_cast<const StaticUart*>(s)->error_buf : "null state";
    }

    static vs_cosim_status abiSnapshot(const void* s, void* dst, size_t n, size_t* out) noexcept {
        if (!s || !dst || !out) return VS_COSIM_ERR_INVALID_ARG;
        if (n < sizeof(StaticUart)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        std::memcpy(dst, s, sizeof(StaticUart));
        *out = sizeof(StaticUart);
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiRestore(void* s, const void* src, size_t n) noexcept {
        if (!s || !src) return VS_COSIM_ERR_INVALID_ARG;
        if (n != sizeof(StaticUart)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        std::memcpy(s, src, sizeof(StaticUart));
        return VS_COSIM_OK;
    }

    /* Backdoor read_mem(idx) reads captured TX log byte; write_mem(_, val) enqueues an RX byte. */
    static vs_cosim_status abiReadMem(const void* s, uint64_t idx, vs_cosim_w4* out_val) noexcept {
        if (!s || !out_val) return VS_COSIM_ERR_INVALID_ARG;
        const auto* self = static_cast<const StaticUart*>(s);
        if (idx >= FifoCap) return VS_COSIM_ERR_ADDR_OOB;
        *out_val = vs_cosim_w4{self->tx_log[idx], 0ULL};
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiWriteMem(void* s, uint64_t /*addr*/, vs_cosim_w4 val) noexcept {
        if (!s) return VS_COSIM_ERR_INVALID_ARG;
        auto* self = static_cast<StaticUart*>(s);
        if (!self->pushRxByte(static_cast<uint8_t>(val.a & 0xFFULL))) {
            self->setError("UART RX FIFO full during backdoor inject");
            return VS_COSIM_ERR_PROTOCOL;
        }
        self->out_rx_valid = vs_cosim_w4{1ULL, 0ULL};
        self->out_rx_data = vs_cosim_w4{self->rx_fifo[self->rx_head], 0ULL};
        return VS_COSIM_OK;
    }

    static const vs_cosim_vtable* vtable() noexcept {
        static const vs_cosim_vtable kTable = {
            VS_COSIM_ABI_VERSION, VS_COSIM_MAGIC, "velosim.static_uart",
            &abiQueryLayout, &abiDescribePorts, &abiInit, &abiReset, &abiStep,
            &abiDestroy, &abiLastError, &abiSnapshot, &abiRestore,
            &abiReadMem, &abiWriteMem, nullptr
        };
        return &kTable;
    }
};

} // namespace vsrtl::cosim
