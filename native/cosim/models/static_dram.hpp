#pragma once
/*
 * VeloSim Reference Static-Allocated C++20 DRAM Cosimulation Model
 *
 * 100% static-slab allocated (zero malloc/new in init, step, snapshot, or destroy).
 * Implements:
 *   - Configurable depth, bank count, row size, read latency, and row-miss penalty
 *   - 4-state IEEE 1800 W4 storage with per-byte write strobes (wstrb[3:0])
 *   - Strict X/Z control checking (VS_COSIM_ERR_UNKNOWN_CONTROL)
 *   - Strict out-of-bounds address checking (VS_COSIM_ERR_ADDR_OOB)
 *   - Backdoor read_mem / write_mem / IEEE 1364 $readmemh load_hex
 *   - Instant memcpy snapshot() / restore() for VeloSim Time-Travel
 *
 * Config string syntax (optional, semicolon-separated):
 *   "read_latency=2;row_miss_penalty=2;check_unknown=1;strict_oob=1;init_zero=1"
 */

#include "../velosim_cosim.h"
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <string>

namespace vsrtl::cosim {

template <size_t DepthWords = 4096, size_t Banks = 4, size_t RowWords = 64, size_t PipeCap = 32>
struct alignas(64) StaticDram {
    static_assert(DepthWords > 0, "DepthWords must be > 0");
    static_assert(Banks > 0 && (Banks & (Banks - 1)) == 0, "Banks must be power of two");
    static_assert(RowWords > 0 && (RowWords & (RowWords - 1)) == 0, "RowWords must be power of two");
    static_assert(PipeCap >= 4, "PipeCap must be >= 4");

    enum InPin : uint32_t {
        IN_CLK       = 0,
        IN_RST_N     = 1,
        IN_REQ_VALID = 2,
        IN_WE        = 3,
        IN_ADDR      = 4,
        IN_WDATA     = 5,
        IN_WSTRB     = 6,
        IN_COUNT     = 7
    };

    enum OutPin : uint32_t {
        OUT_REQ_READY = 0,
        OUT_RVALID    = 1,
        OUT_RDATA     = 2,
        OUT_COUNT     = 3
    };

    struct PendingRead {
        vs_cosim_w4 data;
        uint32_t remaining;
        uint32_t active;
    };

    /* Configuration */
    uint32_t read_latency = 2;
    uint32_t row_miss_penalty = 2;
    uint8_t  check_unknown = 1;
    uint8_t  strict_oob = 1;
    uint8_t  init_zero = 1;
    uint8_t  prev_clk = 0;

    /* Output registers */
    vs_cosim_w4 out_req_ready{1, 0};
    vs_cosim_w4 out_rvalid{0, 0};
    vs_cosim_w4 out_rdata{0, 0};

    /* Bank / open-row state */
    uint32_t open_row[Banks]{};
    uint8_t  bank_open[Banks]{};

    /* Static read-response pipeline */
    PendingRead pipe[PipeCap]{};
    uint32_t pipe_count = 0;

    /* Telemetry counters */
    uint64_t read_count = 0;
    uint64_t write_count = 0;
    uint64_t row_hits = 0;
    uint64_t row_misses = 0;

    /* Non-allocating slab-resident diagnostic string */
    char error_buf[256]{};

    /* Fixed static 4-state memory array (zero heap) */
    vs_cosim_w4 mem[DepthWords]{};

    void setError(const char* msg) noexcept {
        if (!msg) {
            error_buf[0] = '\0';
            return;
        }
        std::snprintf(error_buf, sizeof(error_buf), "%s", msg);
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
            const char* kstart = p;
            while (*p && *p != '=' && *p != ';' && *p != ',') ++p;
            size_t klen = static_cast<size_t>(p - kstart);
            if (*p != '=') {
                while (*p && *p != ';' && *p != ',') ++p;
                continue;
            }
            ++p;
            const char* vstart = p;
            while (*p && *p != ';' && *p != ',') ++p;
            unsigned long val = std::strtoul(vstart, nullptr, 0);
            if (klen == 12 && std::memcmp(kstart, "read_latency", 12) == 0) {
                read_latency = static_cast<uint32_t>(val > 16 ? 16 : val);
            } else if (klen == 16 && std::memcmp(kstart, "row_miss_penalty", 16) == 0) {
                row_miss_penalty = static_cast<uint32_t>(val > 16 ? 16 : val);
            } else if (klen == 13 && std::memcmp(kstart, "check_unknown", 13) == 0) {
                check_unknown = val != 0 ? 1 : 0;
            } else if (klen == 10 && std::memcmp(kstart, "strict_oob", 10) == 0) {
                strict_oob = val != 0 ? 1 : 0;
            } else if (klen == 9 && std::memcmp(kstart, "init_zero", 9) == 0) {
                init_zero = val != 0 ? 1 : 0;
            }
        }
    }

    void clearMemory() noexcept {
        vs_cosim_w4 fill = init_zero ? vs_cosim_w4{0ULL, 0ULL} : vs_cosim_w4{0xFFFFFFFFULL, 0xFFFFFFFFULL};
        for (size_t i = 0; i < DepthWords; ++i) mem[i] = fill;
    }

    void resetLogic() noexcept {
        prev_clk = 0;
        out_req_ready = vs_cosim_w4{1ULL, 0ULL};
        out_rvalid = vs_cosim_w4{0ULL, 0ULL};
        out_rdata = vs_cosim_w4{0ULL, 0ULL};
        for (size_t b = 0; b < Banks; ++b) {
            bank_open[b] = 0;
            open_row[b] = 0;
        }
        for (size_t i = 0; i < PipeCap; ++i) pipe[i] = PendingRead{{0, 0}, 0, 0};
        pipe_count = 0;
        read_count = 0;
        write_count = 0;
        row_hits = 0;
        row_misses = 0;
        error_buf[0] = '\0';
    }

    vs_cosim_status stepImpl(uint64_t /*sim_time*/, const vs_cosim_w4* in, vs_cosim_w4* out) noexcept {
        if (!in || !out) {
            setError("null pin array passed to StaticDram::step");
            return VS_COSIM_ERR_INVALID_ARG;
        }

        const vs_cosim_w4 clk_w = in[IN_CLK];
        const vs_cosim_w4 rst_n_w = in[IN_RST_N];
        if (check_unknown && !isKnown(clk_w, 1ULL)) {
            setError("unknown (X/Z) clock on StaticDram");
            return VS_COSIM_ERR_UNKNOWN_CONTROL;
        }
        const uint8_t cur_clk = static_cast<uint8_t>(clk_w.a & 1ULL);
        const bool posedge = (prev_clk == 0 && cur_clk == 1);
        prev_clk = cur_clk;

        if (posedge) {
            if (check_unknown && !isKnown(rst_n_w, 1ULL)) {
                setError("unknown (X/Z) rst_n on StaticDram posedge");
                return VS_COSIM_ERR_UNKNOWN_CONTROL;
            }
            if ((rst_n_w.a & 1ULL) == 0ULL) {
                /* Active-low reset clears pipeline/banks but preserves DRAM contents. */
                out_req_ready = vs_cosim_w4{1ULL, 0ULL};
                out_rvalid = vs_cosim_w4{0ULL, 0ULL};
                out_rdata = vs_cosim_w4{0ULL, 0ULL};
                for (size_t b = 0; b < Banks; ++b) {
                    bank_open[b] = 0;
                    open_row[b] = 0;
                }
                for (size_t i = 0; i < PipeCap; ++i) pipe[i].active = 0;
                pipe_count = 0;
            } else {
                /* 1. Advance pipelined reads and emit at most one matured response. */
                out_rvalid = vs_cosim_w4{0ULL, 0ULL};
                out_rdata = vs_cosim_w4{0ULL, 0ULL};
                bool emitted = false;
                for (size_t i = 0; i < PipeCap; ++i) {
                    if (!pipe[i].active) continue;
                    if (pipe[i].remaining > 0) --pipe[i].remaining;
                    if (pipe[i].remaining == 0 && !emitted) {
                        out_rvalid = vs_cosim_w4{1ULL, 0ULL};
                        out_rdata = pipe[i].data;
                        pipe[i].active = 0;
                        if (pipe_count > 0) --pipe_count;
                        emitted = true;
                    }
                }

                /* 2. Accept new request if req_valid && req_ready. */
                const vs_cosim_w4 req_valid_w = in[IN_REQ_VALID];
                if (check_unknown && !isKnown(req_valid_w, 1ULL)) {
                    setError("unknown (X/Z) req_valid on StaticDram");
                    return VS_COSIM_ERR_UNKNOWN_CONTROL;
                }
                if ((req_valid_w.a & 1ULL) != 0ULL && (out_req_ready.a & 1ULL) != 0ULL) {
                    const vs_cosim_w4 we_w = in[IN_WE];
                    const vs_cosim_w4 addr_w = in[IN_ADDR];
                    const vs_cosim_w4 wdata_w = in[IN_WDATA];
                    const vs_cosim_w4 wstrb_w = in[IN_WSTRB];

                    if (check_unknown) {
                        if (!isKnown(we_w, 1ULL)) {
                            setError("unknown (X/Z) we during active DRAM request");
                            return VS_COSIM_ERR_UNKNOWN_CONTROL;
                        }
                        if (!isKnown(addr_w, 0xFFFFFFFFULL)) {
                            setError("unknown (X/Z) addr during active DRAM request");
                            return VS_COSIM_ERR_UNKNOWN_CONTROL;
                        }
                        if ((we_w.a & 1ULL) != 0ULL && !isKnown(wstrb_w, 0xFULL)) {
                            setError("unknown (X/Z) wstrb during active DRAM write");
                            return VS_COSIM_ERR_UNKNOWN_CONTROL;
                        }
                    }

                    uint64_t word_addr = addr_w.a & 0xFFFFFFFFULL;
                    if (word_addr >= DepthWords) {
                        if (strict_oob) {
                            std::snprintf(error_buf, sizeof(error_buf),
                                          "DRAM word address 0x%llx out of bounds (depth=%zu)",
                                          static_cast<unsigned long long>(word_addr), DepthWords);
                            return VS_COSIM_ERR_ADDR_OOB;
                        }
                        word_addr %= DepthWords;
                    }

                    const size_t row_idx = static_cast<size_t>(word_addr / RowWords);
                    const size_t bank = row_idx & (Banks - 1);
                    const uint32_t row = static_cast<uint32_t>(row_idx / Banks);
                    const bool hit = (bank_open[bank] != 0) && (open_row[bank] == row);
                    if (hit) ++row_hits;
                    else ++row_misses;
                    bank_open[bank] = 1;
                    open_row[bank] = row;

                    if ((we_w.a & 1ULL) != 0ULL) {
                        /* Masked byte write preserving 4-state bits per byte lane. */
                        uint64_t strb = wstrb_w.a & 0xFULL;
                        uint64_t bit_mask = 0ULL;
                        if (strb & 1ULL) bit_mask |= 0x000000FFULL;
                        if (strb & 2ULL) bit_mask |= 0x0000FF00ULL;
                        if (strb & 4ULL) bit_mask |= 0x00FF0000ULL;
                        if (strb & 8ULL) bit_mask |= 0xFF000000ULL;
                        vs_cosim_w4 cur = mem[word_addr];
                        mem[word_addr] = vs_cosim_w4{
                            (cur.a & ~bit_mask) | (wdata_w.a & bit_mask),
                            (cur.b & ~bit_mask) | (wdata_w.b & bit_mask)
                        };
                        ++write_count;
                    } else {
                        const uint32_t eff_lat = read_latency + (hit ? 0u : row_miss_penalty);
                        const vs_cosim_w4 rword = mem[word_addr];
                        ++read_count;
                        if (eff_lat == 0 && !emitted) {
                            out_rvalid = vs_cosim_w4{1ULL, 0ULL};
                            out_rdata = rword;
                        } else {
                            uint32_t delay = eff_lat == 0 ? 1u : eff_lat;
                            /* Ensure strict FIFO ordering if a previous request has >= delay. */
                            for (size_t i = 0; i < PipeCap; ++i) {
                                if (pipe[i].active && pipe[i].remaining >= delay) {
                                    delay = pipe[i].remaining + 1u;
                                }
                            }
                            bool placed = false;
                            for (size_t i = 0; i < PipeCap; ++i) {
                                if (!pipe[i].active) {
                                    pipe[i] = PendingRead{rword, delay, 1u};
                                    ++pipe_count;
                                    placed = true;
                                    break;
                                }
                            }
                            if (!placed) {
                                setError("DRAM read pipeline overflow");
                                return VS_COSIM_ERR_PROTOCOL;
                            }
                        }
                    }
                }

                out_req_ready = vs_cosim_w4{(pipe_count + 1 < PipeCap) ? 1ULL : 0ULL, 0ULL};
            }
        }

        out[OUT_REQ_READY] = out_req_ready;
        out[OUT_RVALID] = out_rvalid;
        out[OUT_RDATA] = out_rdata;
        return VS_COSIM_OK;
    }

    /* ---------------- C ABI vtable thunks (zero exceptions across extern "C") ---------------- */

    static vs_cosim_status abiQueryLayout(const char* /*cfg*/, vs_cosim_layout* out) noexcept {
        if (!out) return VS_COSIM_ERR_INVALID_ARG;
        out->abi_version = VS_COSIM_ABI_VERSION;
        out->caps = VS_COSIM_CAP_STATIC_ONLY | VS_COSIM_CAP_SNAPSHOT | VS_COSIM_CAP_BACKDOOR;
        out->state_bytes = sizeof(StaticDram);
        out->state_align = alignof(StaticDram);
        out->in_port_count = IN_COUNT;
        out->out_port_count = OUT_COUNT;
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiDescribePorts(const char* /*cfg*/,
                                            vs_cosim_port_desc* in_ports, uint32_t in_cap,
                                            vs_cosim_port_desc* out_ports, uint32_t out_cap) noexcept {
        if (in_cap < IN_COUNT || out_cap < OUT_COUNT || !in_ports || !out_ports) {
            return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        }
        in_ports[IN_CLK]       = {"clk",       1,  VS_COSIM_INPUT, VS_COSIM_PORT_CLOCK};
        in_ports[IN_RST_N]     = {"rst_n",     1,  VS_COSIM_INPUT, VS_COSIM_PORT_RESET};
        in_ports[IN_REQ_VALID] = {"req_valid", 1,  VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_ports[IN_WE]        = {"we",        1,  VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_ports[IN_ADDR]      = {"addr",      32, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_ports[IN_WDATA]     = {"wdata",     32, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_ports[IN_WSTRB]     = {"wstrb",     4,  VS_COSIM_INPUT, VS_COSIM_PORT_NONE};

        out_ports[OUT_REQ_READY] = {"req_ready", 1,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_ports[OUT_RVALID]    = {"rvalid",    1,  VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        out_ports[OUT_RDATA]     = {"rdata",     32, VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiInit(void* state_buf, size_t state_bytes, const char* cfg,
                                   const vs_cosim_allocator* /*alloc*/) noexcept {
        if (!state_buf) return VS_COSIM_ERR_INVALID_ARG;
        if (state_bytes < sizeof(StaticDram)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        if ((reinterpret_cast<uintptr_t>(state_buf) & (alignof(StaticDram) - 1)) != 0) {
            return VS_COSIM_ERR_ALIGNMENT;
        }
        auto* self = ::new (state_buf) StaticDram();
        self->parseConfig(cfg);
        self->clearMemory();
        self->resetLogic();
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiReset(void* state) noexcept {
        if (!state) return VS_COSIM_ERR_INVALID_ARG;
        static_cast<StaticDram*>(state)->resetLogic();
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiStep(void* state, uint64_t sim_time,
                                   const vs_cosim_w4* in_pins, vs_cosim_w4* out_pins) noexcept {
        if (!state) return VS_COSIM_ERR_INVALID_ARG;
        return static_cast<StaticDram*>(state)->stepImpl(sim_time, in_pins, out_pins);
    }

    static vs_cosim_status abiDestroy(void* state) noexcept {
        if (!state) return VS_COSIM_ERR_INVALID_ARG;
        static_cast<StaticDram*>(state)->~StaticDram();
        return VS_COSIM_OK;
    }

    static const char* abiLastError(const void* state) noexcept {
        if (!state) return "null state";
        return static_cast<const StaticDram*>(state)->error_buf;
    }

    static vs_cosim_status abiSnapshot(const void* state, void* dst, size_t dst_bytes, size_t* out_written) noexcept {
        if (!state || !dst || !out_written) return VS_COSIM_ERR_INVALID_ARG;
        if (dst_bytes < sizeof(StaticDram)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        std::memcpy(dst, state, sizeof(StaticDram));
        *out_written = sizeof(StaticDram);
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiRestore(void* state, const void* src, size_t src_bytes) noexcept {
        if (!state || !src) return VS_COSIM_ERR_INVALID_ARG;
        if (src_bytes != sizeof(StaticDram)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        std::memcpy(state, src, sizeof(StaticDram));
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiReadMem(const void* state, uint64_t word_addr, vs_cosim_w4* out_val) noexcept {
        if (!state || !out_val) return VS_COSIM_ERR_INVALID_ARG;
        const auto* self = static_cast<const StaticDram*>(state);
        if (word_addr >= DepthWords) return VS_COSIM_ERR_ADDR_OOB;
        *out_val = self->mem[word_addr];
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiWriteMem(void* state, uint64_t word_addr, vs_cosim_w4 val) noexcept {
        if (!state) return VS_COSIM_ERR_INVALID_ARG;
        auto* self = static_cast<StaticDram*>(state);
        if (word_addr >= DepthWords) {
            self->setError("backdoor write_mem address out of bounds");
            return VS_COSIM_ERR_ADDR_OOB;
        }
        self->mem[word_addr] = vs_cosim_w4{val.a & 0xFFFFFFFFULL, val.b & 0xFFFFFFFFULL};
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiLoadHex(void* state, const char* path, uint64_t base_addr, size_t* out_loaded) noexcept {
        if (!state || !path) return VS_COSIM_ERR_INVALID_ARG;
        auto* self = static_cast<StaticDram*>(state);
        try {
            std::ifstream f(path);
            if (!f) {
                self->setError("load_hex failed to open file");
                return VS_COSIM_ERR_INVALID_ARG;
            }
            uint64_t cur = base_addr;
            size_t loaded = 0;
            std::string tok;
            while (f >> tok) {
                if (tok.size() >= 2 && tok[0] == '/' && tok[1] == '/') {
                    std::string rest;
                    std::getline(f, rest);
                    continue;
                }
                if (tok[0] == '@') {
                    cur = std::strtoull(tok.c_str() + 1, nullptr, 16);
                    continue;
                }
                if (cur >= DepthWords) {
                    self->setError("load_hex address exceeds DRAM depth");
                    return VS_COSIM_ERR_ADDR_OOB;
                }
                uint64_t v = std::strtoull(tok.c_str(), nullptr, 16) & 0xFFFFFFFFULL;
                self->mem[cur++] = vs_cosim_w4{v, 0ULL};
                ++loaded;
            }
            if (out_loaded) *out_loaded = loaded;
            return VS_COSIM_OK;
        } catch (...) {
            self->setError("exception inside StaticDram::load_hex");
            return VS_COSIM_ERR_EXCEPTION;
        }
    }

    static const vs_cosim_vtable* vtable() noexcept {
        static const vs_cosim_vtable kTable = {
            VS_COSIM_ABI_VERSION,
            VS_COSIM_MAGIC,
            "velosim.static_dram",
            &abiQueryLayout,
            &abiDescribePorts,
            &abiInit,
            &abiReset,
            &abiStep,
            &abiDestroy,
            &abiLastError,
            &abiSnapshot,
            &abiRestore,
            &abiReadMem,
            &abiWriteMem,
            &abiLoadHex
        };
        return &kTable;
    }
};

} // namespace vsrtl::cosim
