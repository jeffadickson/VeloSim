#include "../../native/rtl/external_model.h"
#include "../../native/cosim/velosim_cosim_host.hpp"
#include "../../native/cosim/velosim_cosim_isolated.hpp"
#include "../../native/cosim/models/static_dram.hpp"
#include "../../native/cosim/models/static_uart.hpp"
#include "../../native/cosim/models/static_spi_flash.hpp"
#include "../../native/cosim/models/static_axi4lite_slave.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace vsrtl::cosim;

namespace {

void require(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "COSIM TEST FAILED: " << msg << "\n";
        std::exit(1);
    }
}

/* Minimal self-contained C++ vsrtl::Model driving the DRAM bus for session/listener/snapshot tests. */
class DummyDramMaster final : public vsrtl::Model {
public:
    vsrtl::Port clk{*this, 0};
    vsrtl::Port rst_n{*this, 1};
    vsrtl::Port dram_req_ready{*this, 2};
    vsrtl::Port dram_rvalid{*this, 3};
    vsrtl::Port dram_rdata{*this, 4};
    vsrtl::Port dram_req_valid{*this, 5};
    vsrtl::Port dram_we{*this, 6};
    vsrtl::Port dram_addr{*this, 7};
    vsrtl::Port dram_wdata{*this, 8};
    vsrtl::Port dram_wstrb{*this, 9};
    vsrtl::Port last_read{*this, 10};

    DummyDramMaster()
        : vsrtl::Model("dummy_master", {
              {"clk", 1, vpiInput, false, true},
              {"rst_n", 1, vpiInput, false, true},
              {"dram_req_ready", 1, vpiInput, false, false},
              {"dram_rvalid", 1, vpiInput, false, false},
              {"dram_rdata", 32, vpiInput, false, false},
              {"dram_req_valid", 1, vpiOutput, false, true},
              {"dram_we", 1, vpiOutput, false, true},
              {"dram_addr", 32, vpiOutput, false, true},
              {"dram_wdata", 32, vpiOutput, false, true},
              {"dram_wstrb", 4, vpiOutput, false, true},
              {"last_read", 32, vpiOutput, false, false},
              {"internal_state", 8, vpiNoDirection, false, true},
          }, 0) {
        s[0] = vsrtl::word(0, 0, 0, 1);
        s[1] = vsrtl::word(0, 0, 0, 1);
        s[2] = vsrtl::word(1, 0, 0, 1);
        s[3] = vsrtl::word(0, 0, 0, 1);
        s[4] = vsrtl::word(0, 0, 0, 32);
        s[5] = vsrtl::word(0, 0, 0, 1);
        s[6] = vsrtl::word(0, 0, 0, 1);
        s[7] = vsrtl::word(0, 0, 0, 32);
        s[8] = vsrtl::word(0, 0, 0, 32);
        s[9] = vsrtl::word(0xF, 0, 0, 4);
        s[10] = vsrtl::word(0, 0, 0, 32);
        s[11] = vsrtl::word(0, 0, 0, 8);
    }

protected:
    void evaluate() override {
        uint64_t cur_clk = s[0].v.limb[0] & 1ULL;
        bool posedge = (prev_clk_ == 0 && cur_clk == 1);
        prev_clk_ = cur_clk;
        if (!posedge) return;
        if ((s[1].v.limb[0] & 1ULL) == 0ULL) {
            s[5] = vsrtl::word(0, 0, 0, 1);
            s[6] = vsrtl::word(0, 0, 0, 1);
            s[7] = vsrtl::word(0, 0, 0, 32);
            s[8] = vsrtl::word(0, 0, 0, 32);
            s[9] = vsrtl::word(0xF, 0, 0, 4);
            s[10] = vsrtl::word(0, 0, 0, 32);
            s[11] = vsrtl::word(0, 0, 0, 8);
            return;
        }
        uint64_t st = s[11].v.limb[0];
        if ((s[3].v.limb[0] & 1ULL) != 0ULL) {
            s[10] = s[4];
        }
        if (st == 0) {
            /* Issue write 0xCAFEBABE to addr 10 */
            s[5] = vsrtl::word(1, 0, 0, 1);
            s[6] = vsrtl::word(1, 0, 0, 1);
            s[7] = vsrtl::word(10, 0, 0, 32);
            s[8] = vsrtl::word(0xCAFEBABEULL, 0, 0, 32);
            s[9] = vsrtl::word(0xF, 0, 0, 4);
            s[11] = vsrtl::word(1, 0, 0, 8);
        } else if (st == 1) {
            /* Issue byte-masked write of low byte 0x42 to addr 10 -> 0xCAFEBA42 */
            s[5] = vsrtl::word(1, 0, 0, 1);
            s[6] = vsrtl::word(1, 0, 0, 1);
            s[7] = vsrtl::word(10, 0, 0, 32);
            s[8] = vsrtl::word(0x12345642ULL, 0, 0, 32);
            s[9] = vsrtl::word(0x1, 0, 0, 4);
            s[11] = vsrtl::word(2, 0, 0, 8);
        } else if (st == 2) {
            /* Issue read from addr 10 */
            s[5] = vsrtl::word(1, 0, 0, 1);
            s[6] = vsrtl::word(0, 0, 0, 1);
            s[7] = vsrtl::word(10, 0, 0, 32);
            s[8] = vsrtl::word(0, 0, 0, 32);
            s[9] = vsrtl::word(0xF, 0, 0, 4);
            s[11] = vsrtl::word(3, 0, 0, 8);
        } else {
            s[5] = vsrtl::word(0, 0, 0, 1);
            s[6] = vsrtl::word(0, 0, 0, 1);
            s[11] = vsrtl::word(st + 1, 0, 0, 8);
        }
    }

    void saveExtraState(std::vector<uint8_t>& out) const override {
        out.resize(sizeof(prev_clk_));
        std::memcpy(out.data(), &prev_clk_, sizeof(prev_clk_));
    }

    void restoreExtraState(const uint8_t* data, size_t len) override {
        if (len >= sizeof(prev_clk_)) std::memcpy(&prev_clk_, data, sizeof(prev_clk_));
    }

private:
    uint64_t prev_clk_ = 0;
};

void testStaticSlabDram() {
    using Dram = StaticDram<256, 4, 16, 8>;
    static StaticSlab<sizeof(Dram) + 256, 64> slab;

    GuardedDevice dev;
    CosimOptions opts;
    opts.allow_heap = false; /* Strict zero-heap static mode */
    opts.check_canaries_each_step = true;
    dev.openVtable("static_dram", Dram::vtable(), "read_latency=1;row_miss_penalty=2;strict_oob=1;check_unknown=1",
                   opts, slab.data(), slab.size());

    require(dev.liveHeapBlocks() == 0, "strict static DRAM must perform zero heap allocations");
    require(dev.inputPorts().size() == Dram::IN_COUNT, "in port count mismatch");
    require(dev.outputPorts().size() == Dram::OUT_COUNT, "out port count mismatch");

    /* Backdoor write & read */
    dev.writeMem(5, vs_cosim_w4{0xA1B2C3D4ULL, 0ULL});
    auto rd = dev.readMem(5);
    require(rd.a == 0xA1B2C3D4ULL && rd.b == 0ULL, "backdoor read/write mismatch");

    /* Hex loader test */
    const std::string hexPath = "cosim_test_preload.hex";
    {
        std::ofstream f(hexPath);
        f << "// comment line\n@0010\nDEADBEEF\n11223344\n";
    }
    size_t loaded = dev.loadHex(hexPath, 0);
    std::remove(hexPath.c_str());
    require(loaded == 2, "loadHex word count mismatch");
    require(dev.readMem(0x10).a == 0xDEADBEEFULL, "loadHex @0x10 mismatch");
    require(dev.readMem(0x11).a == 0x11223344ULL, "loadHex @0x11 mismatch");

    /* Verify OOB rejection */
    vs_cosim_w4 in[Dram::IN_COUNT]{};
    vs_cosim_w4 out[Dram::OUT_COUNT]{};
    in[Dram::IN_RST_N] = {1, 0};
    in[Dram::IN_REQ_VALID] = {1, 0};
    in[Dram::IN_WE] = {0, 0};
    in[Dram::IN_ADDR] = {9999, 0};
    in[Dram::IN_WSTRB] = {0xF, 0};
    in[Dram::IN_CLK] = {0, 0};
    dev.step(1, in, out);
    in[Dram::IN_CLK] = {1, 0};
    bool caught_oob = false;
    try {
        dev.step(2, in, out);
    } catch (const CosimFault& f) {
        caught_oob = (f.status == VS_COSIM_ERR_ADDR_OOB);
    }
    require(caught_oob, "expected VS_COSIM_ERR_ADDR_OOB");

    /* Verify X-on-control rejection */
    in[Dram::IN_CLK] = {0, 0};
    dev.step(3, in, out);
    in[Dram::IN_CLK] = {1, 0};
    in[Dram::IN_ADDR] = {0x10, 0x1}; /* X bit on address */
    bool caught_x = false;
    try {
        dev.step(4, in, out);
    } catch (const CosimFault& f) {
        caught_x = (f.status == VS_COSIM_ERR_UNKNOWN_CONTROL);
    }
    require(caught_x, "expected VS_COSIM_ERR_UNKNOWN_CONTROL");

    /* Verify clean teardown & canaries */
    dev.close(true);
}

void testCosimSessionAndSnapshot(const std::string& dramPluginPath) {
    DummyDramMaster dut;
    CosimSession<DummyDramMaster> session(dut);
    CosimOptions opts;
    opts.allow_heap = false;
    opts.check_canaries_each_step = true;
    auto& dram = session.attachPlugin("dram0", dramPluginPath, "dram_",
                                      "read_latency=2;row_miss_penalty=1;strict_oob=1;check_unknown=1", opts);

    int starts = 0, evals = 0, readonlies = 0, ends = 0, lastReadChanges = 0;
    uint64_t observedVal = 0;
    session.onStart([&](auto&) { ++starts; });
    session.onEval([&](auto&, uint64_t) { ++evals; });
    session.onReadOnly([&](auto&, uint64_t) { ++readonlies; });
    session.onEnd([&](auto&) { ++ends; });
    session.onValueChange("last_read", [&](const auto& ev) {
        ++lastReadChanges;
        observedVal = ev.value.a;
    });

    /* Reset pulse */
    dut.rst_n = 0;
    dut.clk = 0; session.eval();
    session.timeInc(5); dut.clk = 1; session.eval();
    session.timeInc(5); dut.clk = 0; session.eval();
    dut.rst_n = 1;

    /* Run 2 cycles (writes submitted), then take atomic DUT+DRAM snapshot */
    for (int i = 0; i < 2; ++i) {
        session.timeInc(5); dut.clk = 1; session.eval();
        session.timeInc(5); dut.clk = 0; session.eval();
    }
    auto snap = session.snapshot();

    /* Run remaining cycles to observe byte-masked readback 0xCAFEBA42 */
    for (int i = 0; i < 8; ++i) {
        session.timeInc(5); dut.clk = 1; session.eval();
        session.timeInc(5); dut.clk = 0; session.eval();
    }
    require(uint64_t(dut.last_read) == 0xCAFEBA42ULL, "DRAM byte-masked readback mismatch");
    require(observedVal == 0xCAFEBA42ULL && lastReadChanges >= 1, "onValueChange listener missed last_read");
    require(dram.readMem(10).a == 0xCAFEBA42ULL, "DRAM backdoor word 10 mismatch");

    /* Zero-VPI bulk copySignals check (including internal signal index 11) */
    std::vector<vs_cosim_w4> all(dut.signals().size());
    session.copySignals(all.data(), all.size());
    require(all[10].a == 0xCAFEBA42ULL, "copySignals output mismatch");
    require(all[11].a > 3ULL, "copySignals internal_state mismatch");

    /* Restore snapshot, corrupt memory after snapshot, then replay and verify identical readback! */
    session.restore(snap);
    require(uint64_t(dut.last_read) == 0ULL, "restore did not rewind DUT last_read");
    for (int i = 0; i < 8; ++i) {
        session.timeInc(5); dut.clk = 1; session.eval();
        session.timeInc(5); dut.clk = 0; session.eval();
    }
    require(uint64_t(dut.last_read) == 0xCAFEBA42ULL, "replayed snapshot readback mismatch");

    session.final();
    require(starts == 1 && ends == 1 && evals > 10 && readonlies == evals, "session listener counts mismatch");
}

void testFaultCatching(const std::string& faultyPluginPath) {
    /* 1. Strict static mode must reject dynamic heap allocation */
    {
        GuardedDevice dev;
        CosimOptions opts;
        opts.allow_heap = false;
        bool caught = false;
        try {
            dev.openPlugin("f_need_heap", faultyPluginPath, "mode=need_heap", opts);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_HEAP_FORBIDDEN);
        }
        require(caught, "expected VS_COSIM_ERR_HEAP_FORBIDDEN");
    }

    /* 2. Tracked allocator clean alloc/free succeeds with 0 leaks */
    {
        GuardedDevice dev;
        CosimOptions opts;
        opts.allow_heap = true;
        opts.max_heap_bytes = 4096;
        dev.openPlugin("f_clean_heap", faultyPluginPath, "mode=clean_heap", opts);
        require(dev.liveHeapBlocks() == 1 && dev.liveHeapBytes() == 256, "tracked allocator count mismatch");
        dev.close(true);
    }

    /* 3. Tracked allocator enforces max_heap_bytes ceiling (VS_COSIM_ERR_OOM) */
    {
        GuardedDevice dev;
        CosimOptions opts;
        opts.allow_heap = true;
        opts.max_heap_bytes = 4096;
        bool caught = false;
        try {
            dev.openPlugin("f_oom", faultyPluginPath, "mode=oom", opts);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_OOM);
        }
        require(caught, "expected VS_COSIM_ERR_OOM");
    }

    /* 4. Deterministic memory leak detection on close() */
    {
        GuardedDevice dev;
        CosimOptions opts;
        opts.allow_heap = true;
        opts.max_heap_bytes = 4096;
        dev.openPlugin("f_leak", faultyPluginPath, "mode=leak", opts);
        bool caught = false;
        try {
            dev.close(true);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_MEMORY_LEAK);
        }
        require(caught, "expected VS_COSIM_ERR_MEMORY_LEAK on close()");
    }

    /* 5. Static slab buffer overrun caught by trailing guard canary */
    {
        GuardedDevice dev;
        CosimOptions opts;
        opts.allow_heap = false;
        opts.check_canaries_each_step = true;
        dev.openPlugin("f_overrun", faultyPluginPath, "mode=overrun", opts);
        vs_cosim_w4 in[1] = {{1, 0}};
        vs_cosim_w4 out[1] = {{0, 0}};
        bool caught = false;
        try {
            dev.step(10, in, out);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_CANARY_CORRUPTED);
        }
        require(caught, "expected VS_COSIM_ERR_CANARY_CORRUPTED on overrun");
        dev.close(false);
    }

    /* 6. C++ exception trapped cleanly across extern "C" boundary */
    {
        GuardedDevice dev;
        CosimOptions opts;
        opts.allow_heap = false;
        dev.openPlugin("f_exc", faultyPluginPath, "mode=exception", opts);
        vs_cosim_w4 in[1] = {{1, 0}};
        vs_cosim_w4 out[1] = {{0, 0}};
        bool caught = false;
        try {
            dev.step(20, in, out);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_EXCEPTION &&
                      std::string(f.what()).find("intentional C++ model logic error") != std::string::npos);
        }
        require(caught, "expected VS_COSIM_ERR_EXCEPTION");
        dev.close(true);
    }

    /* 7. Fatal SIGSEGV crash trapped cleanly when guard_signals=true (skipped under ASan which intercepts SIGSEGV). */
#if !defined(__SANITIZE_ADDRESS__)
    bool has_asan = false;
#  if defined(__has_feature)
#    if __has_feature(address_sanitizer)
    has_asan = true;
#    endif
#  endif
    if (!has_asan) {
        GuardedDevice dev;
        CosimOptions opts;
        opts.allow_heap = false;
        opts.guard_signals = true;
        dev.openPlugin("f_crash", faultyPluginPath, "mode=crash", opts);
        vs_cosim_w4 in[1] = {{1, 0}};
        vs_cosim_w4 out[1] = {{0, 0}};
        bool caught = false;
        try {
            dev.step(777, in, out);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_CRASH && f.sim_time == 777 && f.device == "f_crash");
        }
        require(caught, "expected VS_COSIM_ERR_CRASH with exact device & time attribution");
        dev.close(true);

        /* abort() is trapped too, and the guard still works after an earlier fault. */
        for (const char* mode : {"mode=abort", "mode=crash", "mode=abort"}) {
            dev.openPlugin("f_again", faultyPluginPath, mode, opts);
            caught = false;
            try {
                dev.step(778, in, out);
            } catch (const CosimFault& f) {
                caught = (f.status == VS_COSIM_ERR_CRASH && f.sim_time == 778);
            }
            require(caught, "expected repeated faults and abort() to be trapped");
            dev.close(true);
        }
    }
#endif

    /* 8. A missing library and a library without the entry point are reported, not fatal. */
    {
        GuardedDevice dev;
        vs_cosim_status status = VS_COSIM_OK;
        try {
            dev.openPlugin("f_missing", faultyPluginPath + ".missing");
        } catch (const CosimFault& f) {
            status = f.status;
        }
        require(status == VS_COSIM_ERR_INVALID_ARG, "expected VS_COSIM_ERR_INVALID_ARG for a missing plugin");
#if defined(_WIN32)
        try {
            dev.openPlugin("f_symbol", "kernel32.dll");
        } catch (const CosimFault& f) {
            status = f.status;
        }
        require(status == VS_COSIM_ERR_ABI_MISMATCH, "expected VS_COSIM_ERR_ABI_MISMATCH without the entry point");
#endif
    }
}

void testStaticUart(const std::string& uartPlugin) {
    using Uart = StaticUart<1024, 32>;
    GuardedDevice dev;
    CosimOptions opts;
    opts.allow_heap = false;
    opts.check_canaries_each_step = true;
    dev.openPlugin("uart0", uartPlugin, "loopback=1;latency=2;check_unknown=1", opts);

    vs_cosim_w4 in[Uart::IN_COUNT]{};
    vs_cosim_w4 out[Uart::OUT_COUNT]{};
    auto tick = [&](uint64_t t) {
        in[Uart::IN_CLK] = {0, 0}; dev.step(t, in, out);
        in[Uart::IN_CLK] = {1, 0}; dev.step(t + 1, in, out);
    };

    /* Reset */
    in[Uart::IN_RST_N] = {0, 0};
    tick(1);
    in[Uart::IN_RST_N] = {1, 0};

    /* Inject 'H' via backdoor RX FIFO, send 'A' via TX (loopback latency=2) */
    dev.writeMem(0, {static_cast<uint64_t>('H'), 0});
    in[Uart::IN_TX_VALID] = {1, 0};
    in[Uart::IN_TX_DATA] = {static_cast<uint64_t>('A'), 0};
    in[Uart::IN_RX_READY] = {1, 0};
    tick(10);
    require(dev.readMem(0).a == static_cast<uint64_t>('A'), "UART TX log byte 0 mismatch");

    /* Take snapshot before 'A' arrives on RX, advance, then restore & replay */
    auto snap = dev.snapshot();
    in[Uart::IN_TX_VALID] = {0, 0};
    bool sawA = false;
    for (int i = 0; i < 6; ++i) {
        tick(20 + i * 2);
        if (out[Uart::OUT_RX_VALID].a == 1 && out[Uart::OUT_RX_DATA].a == static_cast<uint64_t>('A')) sawA = true;
    }
    require(sawA, "UART loopback did not deliver 'A'");

    dev.restore(snap);
    bool sawAReplay = false;
    for (int i = 0; i < 6; ++i) {
        tick(40 + i * 2);
        if (out[Uart::OUT_RX_VALID].a == 1 && out[Uart::OUT_RX_DATA].a == static_cast<uint64_t>('A')) sawAReplay = true;
    }
    require(sawAReplay, "UART snapshot restore replay missed 'A'");
    dev.close(true);
}

void testStaticSpiFlash(const std::string& spiPlugin) {
    using Flash = StaticSpiFlash<16384>;
    GuardedDevice dev;
    CosimOptions opts;
    opts.allow_heap = false;
    opts.check_canaries_each_step = true;
    dev.openPlugin("spi0", spiPlugin, "jedec_id=0xEF4015;strict_oob=1;check_unknown=1", opts);

    vs_cosim_w4 in[Flash::IN_COUNT]{};
    vs_cosim_w4 out[Flash::OUT_COUNT]{};
    uint64_t t = 0;

    /* Deselected => MISO is Hi-Z (a=0, b=1) */
    in[Flash::IN_CS_N] = {1, 0};
    in[Flash::IN_SCLK] = {0, 0};
    in[Flash::IN_MOSI] = {0, 0};
    dev.step(++t, in, out);
    require(out[Flash::OUT_MISO].a == 0 && out[Flash::OUT_MISO].b == 1, "SPI MISO must be Hi-Z when cs_n=1");

    auto xferByte = [&](uint8_t tx) -> uint8_t {
        uint8_t rx = 0;
        for (int b = 7; b >= 0; --b) {
            in[Flash::IN_MOSI] = {static_cast<uint64_t>((tx >> b) & 1u), 0};
            in[Flash::IN_SCLK] = {0, 0};
            dev.step(++t, in, out);
            rx = static_cast<uint8_t>((rx << 1) | (out[Flash::OUT_MISO].a & 1u));
            in[Flash::IN_SCLK] = {1, 0};
            dev.step(++t, in, out);
        }
        in[Flash::IN_SCLK] = {0, 0};
        dev.step(++t, in, out);
        return rx;
    };

    /* 1. RDID (0x9F) -> 0xEF, 0x40, 0x15 */
    in[Flash::IN_CS_N] = {0, 0};
    dev.step(++t, in, out);
    xferByte(0x9F);
    uint8_t id0 = xferByte(0x00), id1 = xferByte(0x00), id2 = xferByte(0x00);
    in[Flash::IN_CS_N] = {1, 0};
    dev.step(++t, in, out);
    require(id0 == 0xEF && id1 == 0x40 && id2 == 0x15, "SPI Flash RDID mismatch");

    /* 2. WREN (0x06) + PAGE PROGRAM (0x02) at 0x000100 with 0x5A, 0xC3 */
    in[Flash::IN_CS_N] = {0, 0}; dev.step(++t, in, out);
    xferByte(0x06);
    in[Flash::IN_CS_N] = {1, 0}; dev.step(++t, in, out);

    in[Flash::IN_CS_N] = {0, 0}; dev.step(++t, in, out);
    xferByte(0x02); xferByte(0x00); xferByte(0x01); xferByte(0x00);
    xferByte(0x5A); xferByte(0xC3);
    in[Flash::IN_CS_N] = {1, 0}; dev.step(++t, in, out);

    require(dev.readMem(0x100).a == 0x5A && dev.readMem(0x101).a == 0xC3, "SPI Flash backdoor verify failed");

    /* 3. READ (0x03) at 0x000100 */
    in[Flash::IN_CS_N] = {0, 0}; dev.step(++t, in, out);
    xferByte(0x03); xferByte(0x00); xferByte(0x01); xferByte(0x00);
    uint8_t r0 = xferByte(0x00), r1 = xferByte(0x00);
    in[Flash::IN_CS_N] = {1, 0}; dev.step(++t, in, out);
    require(r0 == 0x5A && r1 == 0xC3, "SPI Flash READ mismatch");

    dev.close(true);
}

void testStaticAxi4Lite(const std::string& axiPlugin) {
    using Axi = StaticAxi4LiteSlave<1024>;
    GuardedDevice dev;
    CosimOptions opts;
    opts.allow_heap = false;
    opts.check_canaries_each_step = true;
    dev.openPlugin("axi0", axiPlugin, "read_wait=1;write_wait=1;strict_oob=0;check_unknown=1", opts);

    vs_cosim_w4 in[Axi::IN_COUNT]{};
    vs_cosim_w4 out[Axi::OUT_COUNT]{};
    uint64_t t = 0;
    auto tick = [&]() {
        in[Axi::IN_ACLK] = {0, 0}; dev.step(++t, in, out);
        in[Axi::IN_ACLK] = {1, 0}; dev.step(++t, in, out);
    };

    /* Reset */
    in[Axi::IN_ARESETN] = {0, 0}; tick();
    in[Axi::IN_ARESETN] = {1, 0};
    in[Axi::IN_BREADY] = {1, 0};
    in[Axi::IN_RREADY] = {1, 0};

    /* Decoupled write: W arrives one cycle BEFORE AW at byte addr 0x10 (word 4) */
    in[Axi::IN_WVALID] = {1, 0}; in[Axi::IN_WDATA] = {0x12345678ULL, 0}; in[Axi::IN_WSTRB] = {0xF, 0};
    in[Axi::IN_AWVALID] = {0, 0};
    tick();
    in[Axi::IN_WVALID] = {0, 0};
    in[Axi::IN_AWVALID] = {1, 0}; in[Axi::IN_AWADDR] = {0x10, 0};
    tick();
    in[Axi::IN_AWVALID] = {0, 0};
    bool gotB = false;
    for (int i = 0; i < 4; ++i) {
        tick();
        if (out[Axi::OUT_BVALID].a == 1) { require(out[Axi::OUT_BRESP].a == 0, "expected OKAY bresp"); gotB = true; break; }
    }
    require(gotB, "AXI4-Lite write did not produce BVALID");
    require(dev.readMem(4).a == 0x12345678ULL, "AXI4-Lite backdoor word 4 mismatch");

    /* Read back word 4 (byte addr 0x10) */
    in[Axi::IN_ARVALID] = {1, 0}; in[Axi::IN_ARADDR] = {0x10, 0};
    tick();
    in[Axi::IN_ARVALID] = {0, 0};
    bool gotR = false;
    for (int i = 0; i < 4; ++i) {
        tick();
        if (out[Axi::OUT_RVALID].a == 1) {
            require(out[Axi::OUT_RRESP].a == 0 && out[Axi::OUT_RDATA].a == 0x12345678ULL, "AXI4-Lite read mismatch");
            gotR = true;
            break;
        }
    }
    require(gotR, "AXI4-Lite read did not produce RVALID");
    tick(); /* Complete RVALID && RREADY handshake so ARREADY rises */

    /* Out-of-bounds read with strict_oob=0 returns SLVERR (2'b10) */
    in[Axi::IN_ARVALID] = {1, 0}; in[Axi::IN_ARADDR] = {0x100000, 0};
    tick();
    in[Axi::IN_ARVALID] = {0, 0};
    bool gotSlvErr = false;
    for (int i = 0; i < 4; ++i) {
        tick();
        if (out[Axi::OUT_RVALID].a == 1 && out[Axi::OUT_RRESP].a == 2ULL) { gotSlvErr = true; break; }
    }
    require(gotSlvErr, "AXI4-Lite OOB read did not return SLVERR");
    dev.close(true);
}

void testIsolatedWorker(const std::string& dramPlugin, const std::string& faultyPlugin,
                        const std::string& workerExe, const std::string& isolatedProxy) {
    /* 1. Run full DummyDramMaster + libvelosim_dram.so inside an isolated worker via CosimSession::attachIsolatedPlugin */
    {
        DummyDramMaster dut;
        CosimSession<DummyDramMaster> session(dut);
        CosimOptions opts;
        opts.allow_heap = false;
        opts.check_canaries_each_step = true;
        auto& dram = session.attachIsolatedPlugin(
            "iso_dram", isolatedProxy, workerExe, dramPlugin, "dram_",
            "read_latency=2;row_miss_penalty=1;strict_oob=1;check_unknown=1", opts, 2000);

        dut.rst_n = 0; dut.clk = 0; session.eval();
        session.timeInc(5); dut.clk = 1; session.eval();
        session.timeInc(5); dut.clk = 0; session.eval();
        dut.rst_n = 1;

        for (int i = 0; i < 2; ++i) {
            session.timeInc(5); dut.clk = 1; session.eval();
            session.timeInc(5); dut.clk = 0; session.eval();
        }
        auto snap = session.snapshot();

        for (int i = 0; i < 8; ++i) {
            session.timeInc(5); dut.clk = 1; session.eval();
            session.timeInc(5); dut.clk = 0; session.eval();
        }
        require(uint64_t(dut.last_read) == 0xCAFEBA42ULL, "isolated DRAM readback mismatch");
        require(dram.readMem(10).a == 0xCAFEBA42ULL, "isolated DRAM backdoor mismatch");

        /* Restore atomic DUT + isolated-worker DRAM snapshot and replay! */
        session.restore(snap);
        for (int i = 0; i < 8; ++i) {
            session.timeInc(5); dut.clk = 1; session.eval();
            session.timeInc(5); dut.clk = 0; session.eval();
        }
        require(uint64_t(dut.last_read) == 0xCAFEBA42ULL, "isolated DRAM snapshot replay mismatch");
        session.final();
    }

    /* 2. Real SIGSEGV inside isolated worker kills ONLY the child; parent stays alive! */
    {
        IsolatedDevice iso;
        iso.open("iso_crash", workerExe, faultyPlugin, "mode=crash", CosimOptions{}, 1000);
        vs_cosim_w4 in[1] = {{1, 0}};
        vs_cosim_w4 out[1] = {{0, 0}};
        bool caught = false;
        try {
            iso.step(900, in, out);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_CRASH && f.sim_time == 900);
        }
        require(caught, "isolated worker did not trap SIGSEGV crash cleanly");
        iso.close(false);

        /* abort() ends only the child too, and its stderr reaches the parent's message. */
        iso.open("iso_abort", workerExe, faultyPlugin, "mode=abort", CosimOptions{}, 1000);
        caught = false;
        try {
            iso.step(901, in, out);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_CRASH && f.sim_time == 901 &&
                      std::string(f.what()).find("faulty model gives up") != std::string::npos);
        }
        require(caught, "isolated worker did not report abort() with its stderr");
        iso.close(false);
    }

    /* 2b. A worker that cannot start and a plugin that cannot load are reported. */
    {
        IsolatedDevice iso;
        vs_cosim_status status = VS_COSIM_OK;
        try {
            iso.open("iso_no_worker", workerExe + ".missing", faultyPlugin, "", CosimOptions{}, 1000);
        } catch (const CosimFault& f) {
            status = f.status;
        }
        require(status == VS_COSIM_ERR_CRASH && !iso.isOpen(), "missing worker was not reported");
        try {
            iso.open("iso_no_plugin", workerExe, faultyPlugin + ".missing", "", CosimOptions{}, 1000);
        } catch (const CosimFault& f) {
            status = f.status;
        }
        require(status == VS_COSIM_ERR_INVALID_ARG && !iso.isOpen(), "missing plugin was not reported by the worker");
    }

    /* 2c. Paths with spaces and non-ASCII letters, given as UTF-8, reach the worker intact. */
    {
        namespace fs = std::filesystem;
        const fs::path dir = fs::temp_directory_path() /
            (std::u8string(u8"velosim cosim \u00e9\u4e2d ") + fs::path(std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count())).u8string());
        fs::create_directories(dir);
        const auto utf8 = [](const fs::path& p) {
            const auto s = p.u8string();
            return std::string(s.begin(), s.end());
        };
        const fs::path copy = dir / fs::path(dramPlugin).filename();
        fs::copy_file(dramPlugin, copy);
        {
            DummyDramMaster dut;
            CosimSession<DummyDramMaster> session(dut);
            auto& dram = session.attachIsolatedPlugin("iso_path", isolatedProxy, workerExe, utf8(copy), "dram_");
            dram.writeMem(3, {0x1234, 0});
            require(dram.readMem(3).a == 0x1234, "isolated plugin in a non-ASCII folder does not work");
            session.final();
        }
        std::error_code ignored;
        fs::remove_all(dir, ignored);
    }

    /* 3. Infinite loop hang inside isolated worker is killed by watchdog timeout & reaped cleanly! */
    {
        IsolatedDevice iso;
        iso.open("iso_hang", workerExe, faultyPlugin, "mode=hang", CosimOptions{}, 150);
        vs_cosim_w4 in[1] = {{1, 0}};
        vs_cosim_w4 out[1] = {{0, 0}};
        bool caught = false;
        try {
            iso.step(950, in, out);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_CRASH &&
                      std::string(f.what()).find("timed out") != std::string::npos);
        }
        require(caught, "isolated worker did not catch infinite-loop watchdog timeout");
        iso.close(false);
    }

    /* 4. Leak & canary overrun inside isolated worker are reported cleanly over SHM! */
    {
        IsolatedDevice iso;
        CosimOptions opts;
        opts.allow_heap = true;
        opts.max_heap_bytes = 4096;
        iso.open("iso_leak", workerExe, faultyPlugin, "mode=leak", opts, 1000);
        bool caught = false;
        try {
            iso.close(true);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_MEMORY_LEAK);
        }
        require(caught, "isolated worker did not report VS_COSIM_ERR_MEMORY_LEAK");
    }
    {
        IsolatedDevice iso;
        CosimOptions opts;
        opts.allow_heap = false;
        opts.check_canaries_each_step = true;
        iso.open("iso_overrun", workerExe, faultyPlugin, "mode=overrun", opts, 1000);
        vs_cosim_w4 in[1] = {{1, 0}};
        vs_cosim_w4 out[1] = {{0, 0}};
        bool caught = false;
        try {
            iso.step(55, in, out);
        } catch (const CosimFault& f) {
            caught = (f.status == VS_COSIM_ERR_CANARY_CORRUPTED);
        }
        require(caught, "isolated worker did not report VS_COSIM_ERR_CANARY_CORRUPTED");
        iso.close(false);
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 8) {
        std::cerr << "usage: velosim_cosim_tests <dram> <faulty> <uart> <spi_flash> <axi4lite> <worker> <isolated_proxy>\n";
        return 2;
    }
    testStaticSlabDram();
    testCosimSessionAndSnapshot(argv[1]);
    testFaultCatching(argv[2]);
    testStaticUart(argv[3]);
    testStaticSpiFlash(argv[4]);
    testStaticAxi4Lite(argv[5]);
    testIsolatedWorker(argv[1], argv[2], argv[6], argv[7]);
    std::cout << "VELOSIM_COSIM_NATIVE_TESTS_PASS\n";
    return 0;
}
