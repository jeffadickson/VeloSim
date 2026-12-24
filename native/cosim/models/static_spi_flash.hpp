#pragma once
/*
 * VeloSim Reference Static-Allocated C++20 SPI NOR Flash Model (Mode 0: CPOL=0, CPHA=0)
 *
 * 100% static-slab allocated (zero heap allocations).
 * Supported JEDEC SPI NOR commands:
 *   0x9F  RDID          (3-byte JEDEC ID, default 0xEF, 0x40, 0x15)
 *   0x03  READ          (24-bit big-endian address, continuous streaming read)
 *   0x06  WREN          (set Write Enable Latch)
 *   0x04  WRDI          (clear Write Enable Latch)
 *   0x05  RDSR          (read status register: bit 1 = WEL)
 *   0x02  PAGE PROGRAM  (24-bit address + byte writes when WEL=1)
 *
 * Backdoor read_mem / write_mem / load_hex operate on byte addresses 0..DepthBytes-1.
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

template <size_t DepthBytes = 16384>
struct alignas(64) StaticSpiFlash {
    static_assert(DepthBytes >= 256, "DepthBytes must be >= 256");

    enum InPin : uint32_t {
        IN_SCLK  = 0,
        IN_CS_N  = 1,
        IN_MOSI  = 2,
        IN_COUNT = 3
    };

    enum OutPin : uint32_t {
        OUT_MISO  = 0,
        OUT_COUNT = 1
    };

    enum State : uint8_t {
        ST_IDLE     = 0,
        ST_OPCODE   = 1,
        ST_ADDR     = 2,
        ST_READ     = 3,
        ST_PROG     = 4,
        ST_RDID     = 5,
        ST_RDSR     = 6,
        ST_IGNORE   = 7
    };

    uint8_t check_unknown = 1;
    uint8_t strict_oob = 1;
    uint8_t jedec_id[3] = {0xEF, 0x40, 0x15};

    uint8_t prev_sclk = 0;
    uint8_t prev_cs_n = 1;
    uint8_t wel = 0;
    uint8_t state = ST_IDLE;
    uint8_t opcode = 0;
    uint8_t shift_in = 0;
    uint8_t shift_out = 0xFF;
    uint8_t bit_idx = 0;
    uint8_t addr_bytes = 0;
    uint32_t cur_addr = 0;
    uint8_t rdid_idx = 0;

    vs_cosim_w4 out_miso{0, 1}; /* Hi-Z when cs_n == 1 */

    char error_buf[256]{};
    uint8_t flash[DepthBytes]{};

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
            if (kl == 13 && std::memcmp(ks, "check_unknown", 13) == 0) check_unknown = val != 0 ? 1 : 0;
            else if (kl == 10 && std::memcmp(ks, "strict_oob", 10) == 0) strict_oob = val != 0 ? 1 : 0;
            else if (kl == 8 && std::memcmp(ks, "jedec_id", 8) == 0) {
                jedec_id[0] = static_cast<uint8_t>((val >> 16) & 0xFF);
                jedec_id[1] = static_cast<uint8_t>((val >> 8) & 0xFF);
                jedec_id[2] = static_cast<uint8_t>(val & 0xFF);
            }
        }
    }

    void clearFlash() noexcept { std::memset(flash, 0xFF, sizeof(flash)); }

    void resetLogic() noexcept {
        prev_sclk = 0;
        prev_cs_n = 1;
        wel = 0;
        state = ST_IDLE;
        opcode = 0;
        shift_in = 0;
        shift_out = 0xFF;
        bit_idx = 0;
        addr_bytes = 0;
        cur_addr = 0;
        rdid_idx = 0;
        out_miso = vs_cosim_w4{0ULL, 1ULL}; /* Z when deselected */
        error_buf[0] = '\0';
    }

    vs_cosim_status loadNextReadByte() noexcept {
        if (cur_addr >= DepthBytes) {
            if (strict_oob) {
                std::snprintf(error_buf, sizeof(error_buf), "SPI Flash read addr 0x%x out of bounds (depth=%zu)", cur_addr, DepthBytes);
                return VS_COSIM_ERR_ADDR_OOB;
            }
            cur_addr %= static_cast<uint32_t>(DepthBytes);
        }
        shift_out = flash[cur_addr++];
        return VS_COSIM_OK;
    }

    vs_cosim_status stepImpl(uint64_t /*t*/, const vs_cosim_w4* in, vs_cosim_w4* out) noexcept {
        if (!in || !out) { setError("null pin array passed to StaticSpiFlash::step"); return VS_COSIM_ERR_INVALID_ARG; }
        if (check_unknown) {
            if (!isKnown(in[IN_SCLK], 1ULL)) { setError("unknown (X/Z) sclk on StaticSpiFlash"); return VS_COSIM_ERR_UNKNOWN_CONTROL; }
            if (!isKnown(in[IN_CS_N], 1ULL)) { setError("unknown (X/Z) cs_n on StaticSpiFlash"); return VS_COSIM_ERR_UNKNOWN_CONTROL; }
        }
        const uint8_t cur_sclk = static_cast<uint8_t>(in[IN_SCLK].a & 1ULL);
        const uint8_t cur_cs_n = static_cast<uint8_t>(in[IN_CS_N].a & 1ULL);
        const bool posedge = (prev_sclk == 0 && cur_sclk == 1);
        const bool negedge = (prev_sclk == 1 && cur_sclk == 0);

        if (cur_cs_n == 1) {
            if (prev_cs_n == 0 && state == ST_PROG) {
                wel = 0; /* Page program auto-clears WEL on CS_N deassertion */
            }
            state = ST_IDLE;
            bit_idx = 0;
            out_miso = vs_cosim_w4{0ULL, 1ULL}; /* Hi-Z */
        } else {
            if (prev_cs_n == 1) {
                /* CS_N falling edge starts new transaction */
                state = ST_OPCODE;
                shift_in = 0;
                shift_out = 0xFF;
                bit_idx = 0;
                addr_bytes = 0;
                cur_addr = 0;
                rdid_idx = 0;
                out_miso = vs_cosim_w4{0ULL, 0ULL};
            }

            if (posedge) {
                if (check_unknown && !isKnown(in[IN_MOSI], 1ULL)) {
                    setError("unknown (X/Z) mosi on StaticSpiFlash posedge");
                    return VS_COSIM_ERR_UNKNOWN_CONTROL;
                }
                const uint8_t mosi = static_cast<uint8_t>(in[IN_MOSI].a & 1ULL);
                shift_in = static_cast<uint8_t>((shift_in << 1) | mosi);
                ++bit_idx;

                if (bit_idx == 8) {
                    bit_idx = 0;
                    if (state == ST_OPCODE) {
                        opcode = shift_in;
                        if (opcode == 0x9F) {
                            state = ST_RDID;
                            rdid_idx = 0;
                            shift_out = jedec_id[0];
                        } else if (opcode == 0x05) {
                            state = ST_RDSR;
                            shift_out = static_cast<uint8_t>(wel ? 0x02 : 0x00);
                        } else if (opcode == 0x06) {
                            wel = 1;
                            state = ST_IGNORE;
                        } else if (opcode == 0x04) {
                            wel = 0;
                            state = ST_IGNORE;
                        } else if (opcode == 0x03 || opcode == 0x02) {
                            state = ST_ADDR;
                            addr_bytes = 0;
                            cur_addr = 0;
                        } else {
                            state = ST_IGNORE;
                        }
                    } else if (state == ST_ADDR) {
                        cur_addr = (cur_addr << 8) | shift_in;
                        ++addr_bytes;
                        if (addr_bytes == 3) {
                            if (opcode == 0x03) {
                                state = ST_READ;
                                vs_cosim_status st = loadNextReadByte();
                                if (st != VS_COSIM_OK) { prev_sclk = cur_sclk; prev_cs_n = cur_cs_n; return st; }
                            } else {
                                state = ST_PROG;
                            }
                        }
                    } else if (state == ST_READ) {
                        vs_cosim_status st = loadNextReadByte();
                        if (st != VS_COSIM_OK) { prev_sclk = cur_sclk; prev_cs_n = cur_cs_n; return st; }
                    } else if (state == ST_PROG) {
                        if (cur_addr >= DepthBytes) {
                            if (strict_oob) {
                                std::snprintf(error_buf, sizeof(error_buf), "SPI Flash program addr 0x%x out of bounds (depth=%zu)", cur_addr, DepthBytes);
                                prev_sclk = cur_sclk; prev_cs_n = cur_cs_n;
                                return VS_COSIM_ERR_ADDR_OOB;
                            }
                            cur_addr %= static_cast<uint32_t>(DepthBytes);
                        }
                        if (wel) flash[cur_addr] = shift_in;
                        ++cur_addr;
                    } else if (state == ST_RDID) {
                        ++rdid_idx;
                        shift_out = (rdid_idx < 3) ? jedec_id[rdid_idx] : 0x00;
                    } else if (state == ST_RDSR) {
                        shift_out = static_cast<uint8_t>(wel ? 0x02 : 0x00);
                    }
                }
            }

            if (negedge) {
                if (state == ST_READ || state == ST_RDID || state == ST_RDSR) {
                    const uint8_t bit = static_cast<uint8_t>((shift_out >> (7 - bit_idx)) & 1u);
                    out_miso = vs_cosim_w4{bit, 0ULL};
                } else {
                    out_miso = vs_cosim_w4{0ULL, 0ULL};
                }
            }
        }

        prev_sclk = cur_sclk;
        prev_cs_n = cur_cs_n;
        out[OUT_MISO] = out_miso;
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiQueryLayout(const char*, vs_cosim_layout* out) noexcept {
        if (!out) return VS_COSIM_ERR_INVALID_ARG;
        out->abi_version = VS_COSIM_ABI_VERSION;
        out->caps = VS_COSIM_CAP_STATIC_ONLY | VS_COSIM_CAP_SNAPSHOT | VS_COSIM_CAP_BACKDOOR;
        out->state_bytes = sizeof(StaticSpiFlash);
        out->state_align = alignof(StaticSpiFlash);
        out->in_port_count = IN_COUNT;
        out->out_port_count = OUT_COUNT;
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiDescribePorts(const char*, vs_cosim_port_desc* in_p, uint32_t ic,
                                            vs_cosim_port_desc* out_p, uint32_t oc) noexcept {
        if (ic < IN_COUNT || oc < OUT_COUNT || !in_p || !out_p) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        in_p[IN_SCLK] = {"sclk", 1, VS_COSIM_INPUT, VS_COSIM_PORT_CLOCK};
        in_p[IN_CS_N] = {"cs_n", 1, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        in_p[IN_MOSI] = {"mosi", 1, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
        out_p[OUT_MISO] = {"miso", 1, VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiInit(void* buf, size_t bytes, const char* cfg, const vs_cosim_allocator*) noexcept {
        if (!buf) return VS_COSIM_ERR_INVALID_ARG;
        if (bytes < sizeof(StaticSpiFlash)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        if ((reinterpret_cast<uintptr_t>(buf) & (alignof(StaticSpiFlash) - 1)) != 0) return VS_COSIM_ERR_ALIGNMENT;
        auto* self = ::new (buf) StaticSpiFlash();
        self->parseConfig(cfg);
        self->clearFlash();
        self->resetLogic();
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiReset(void* s) noexcept {
        if (!s) return VS_COSIM_ERR_INVALID_ARG;
        static_cast<StaticSpiFlash*>(s)->resetLogic();
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiStep(void* s, uint64_t t, const vs_cosim_w4* in, vs_cosim_w4* out) noexcept {
        return s ? static_cast<StaticSpiFlash*>(s)->stepImpl(t, in, out) : VS_COSIM_ERR_INVALID_ARG;
    }

    static vs_cosim_status abiDestroy(void* s) noexcept {
        if (!s) return VS_COSIM_ERR_INVALID_ARG;
        static_cast<StaticSpiFlash*>(s)->~StaticSpiFlash();
        return VS_COSIM_OK;
    }

    static const char* abiLastError(const void* s) noexcept {
        return s ? static_cast<const StaticSpiFlash*>(s)->error_buf : "null state";
    }

    static vs_cosim_status abiSnapshot(const void* s, void* dst, size_t n, size_t* out) noexcept {
        if (!s || !dst || !out) return VS_COSIM_ERR_INVALID_ARG;
        if (n < sizeof(StaticSpiFlash)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        std::memcpy(dst, s, sizeof(StaticSpiFlash));
        *out = sizeof(StaticSpiFlash);
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiRestore(void* s, const void* src, size_t n) noexcept {
        if (!s || !src) return VS_COSIM_ERR_INVALID_ARG;
        if (n != sizeof(StaticSpiFlash)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
        std::memcpy(s, src, sizeof(StaticSpiFlash));
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiReadMem(const void* s, uint64_t addr, vs_cosim_w4* out_val) noexcept {
        if (!s || !out_val) return VS_COSIM_ERR_INVALID_ARG;
        const auto* self = static_cast<const StaticSpiFlash*>(s);
        if (addr >= DepthBytes) return VS_COSIM_ERR_ADDR_OOB;
        *out_val = vs_cosim_w4{self->flash[addr], 0ULL};
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiWriteMem(void* s, uint64_t addr, vs_cosim_w4 val) noexcept {
        if (!s) return VS_COSIM_ERR_INVALID_ARG;
        auto* self = static_cast<StaticSpiFlash*>(s);
        if (addr >= DepthBytes) { self->setError("SPI Flash backdoor write out of bounds"); return VS_COSIM_ERR_ADDR_OOB; }
        self->flash[addr] = static_cast<uint8_t>(val.a & 0xFFULL);
        return VS_COSIM_OK;
    }

    static vs_cosim_status abiLoadHex(void* s, const char* path, uint64_t base_addr, size_t* out_loaded) noexcept {
        if (!s || !path) return VS_COSIM_ERR_INVALID_ARG;
        auto* self = static_cast<StaticSpiFlash*>(s);
        try {
            std::ifstream f(path);
            if (!f) { self->setError("SPI Flash load_hex cannot open file"); return VS_COSIM_ERR_INVALID_ARG; }
            uint64_t cur = base_addr;
            size_t loaded = 0;
            std::string tok;
            while (f >> tok) {
                if (tok.size() >= 2 && tok[0] == '/' && tok[1] == '/') { std::string r; std::getline(f, r); continue; }
                if (tok[0] == '@') { cur = std::strtoull(tok.c_str() + 1, nullptr, 16); continue; }
                if (cur >= DepthBytes) { self->setError("SPI Flash load_hex address OOB"); return VS_COSIM_ERR_ADDR_OOB; }
                self->flash[cur++] = static_cast<uint8_t>(std::strtoull(tok.c_str(), nullptr, 16) & 0xFFULL);
                ++loaded;
            }
            if (out_loaded) *out_loaded = loaded;
            return VS_COSIM_OK;
        } catch (...) {
            self->setError("exception in StaticSpiFlash::load_hex");
            return VS_COSIM_ERR_EXCEPTION;
        }
    }

    static const vs_cosim_vtable* vtable() noexcept {
        static const vs_cosim_vtable kTable = {
            VS_COSIM_ABI_VERSION, VS_COSIM_MAGIC, "velosim.static_spi_flash",
            &abiQueryLayout, &abiDescribePorts, &abiInit, &abiReset, &abiStep,
            &abiDestroy, &abiLastError, &abiSnapshot, &abiRestore,
            &abiReadMem, &abiWriteMem, &abiLoadHex
        };
        return &kTable;
    }
};

} // namespace vsrtl::cosim
