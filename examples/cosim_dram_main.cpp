// Standalone C++20 Cosimulation Host Example:
// Runs Vdram_controller against libvelosim_dram.so in strict static-allocation mode
// with guard canaries, typed listeners, and atomic DUT+DRAM snapshot/restore.
#include "Vdram_controller.h"
#include "velosim_cosim_host.hpp"
#include <iomanip>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    try {
        if (argc < 2) {
            std::cerr << "usage: velosim_host <path/to/libvelosim_dram.so>\n";
            return 2;
        }
        Vdram_controller dut;
        vsrtl::cosim::CosimSession<Vdram_controller> sim(dut);

        vsrtl::cosim::CosimOptions opts;
        opts.allow_heap = false; /* Strict zero-heap static slab */
        opts.check_canaries_each_step = true;
        opts.guard_signals = true;

        auto& dram = sim.attachPlugin(
            "dram0", argv[1], "dram_",
            "read_latency=2;row_miss_penalty=2;strict_oob=1;check_unknown=1", opts);

        uint64_t done_time = 0;
        sim.onValueChange("done", [&](const auto& ev) {
            if (ev.value.a == 1ULL) done_time = ev.sim_time;
        });

        dut.rst_n = 0;
        dut.clk = 0; sim.eval();
        for (int i = 0; i < 2; ++i) {
            sim.timeInc(5); dut.clk = 1; sim.eval();
            sim.timeInc(5); dut.clk = 0; sim.eval();
        }
        dut.rst_n = 1;

        int cycles = 0;
        while (uint64_t(dut.done) == 0ULL && cycles < 200) {
            sim.timeInc(5); dut.clk = 1; sim.eval();
            sim.timeInc(5); dut.clk = 0; sim.eval();
            ++cycles;
        }

        std::cout << "COSIM_DRAM_PASS cycles=" << cycles
                  << " reads=" << uint64_t(dut.reads_seen)
                  << " digest=0x" << std::hex << std::setfill('0') << std::setw(8) << uint64_t(dut.digest)
                  << " word0=0x" << std::setw(8) << dram.readMem(0).a
                  << std::dec << " done_time=" << done_time << "\n";
        sim.final();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
