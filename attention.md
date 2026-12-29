# To look at after the speed run 2026-12-29

9 open. The run is still going.

- **BlackParrot** wrong result since 2026-12-26, last run 2026-12-27: check: 5420 cycles, Verilator 5481
- **NVDLA** waveforms differ since 2026-12-26, last run 2026-12-28: verilate: stopped after 900 s
- **OpenTitan** waveforms differ since 2026-12-26, last run 2026-12-28: 0 chip_sim_tb.u_dut.top_earlgrey.spi_device_passthrough_req [12:0] 0010100000001 != 0010100000000 (not compared with Verilator -O0: compile: stopped after 2400 s)
- **XiangShan** waveforms differ since 2026-12-25, last run 2026-12-25: 0 tb.top.l_soc.misc.debugModule.debug.dmOuter.dmiBypass.bar.bypass_reg 0 != 1
- **Caliptra** failed since 2026-12-28, last run 2026-12-28: elaborate: elaboration error: VFE_UNRESOLVED_RANGE /home/jeffd/velosim-speed/src/rtlmeter/designs/Caliptra/src/caliptra-rtl/axi_dma_req_if.sv:29 the range of a vector isn't constant, or takes too long to calculate
- **BlackParrot** failed since 2026-12-28, last run 2026-12-28: elaborate: elaboration error: VFE_UNRESOLVED_RANGE /home/jeffd/velosim-speed/src/rtlmeter/designs/BlackParrot/src/bp/bp_processor.sv:228 the range of a vector isn't constant, or takes too long to calculate
- **AXI-Crossbar** behind Verilator since 2026-12-25, last run 2026-12-29: 0.92 of Verilator's speed
  - Functions: `eval_p0` 10%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 7%, `_settle_part27` 5%
  - 0.5%, line `73663: for (int _it = 0; _run[4] | _run[5] | _run[6] | _run[7] | _run[8] | _run[9] | _run[10] | _run[11] | _ru`
  - 0.5%, line `80449: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x4000ULL)) != 0)) { try { seq748(); } catch (const ModelExit`
- **HammerBlade** behind Verilator since 2026-12-26, last run 2026-12-28: 0.39 of Verilator's speed
  - Functions: `_settle_after` 8%, `eval_p0` 4%, `_settle_part244` 2%
  - 0.8%, line `363818: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | `
  - 0.4%, line `363962: if (_live) _apply_live_forces();`
- **XiangShan** behind Verilator since 2026-12-25, last run 2026-12-29: 0.85 of Verilator's speed
  - Functions: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 11%, `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 3%, `to_ullong` 3%
  - 0.4%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1420978: N0.s111917_allocated_0 = static_cast<uint8_t>((((~(static_cast<uint64_t>(s112315__GEN_95) & static_ca`

## Merges between the good run of 2026-12-27 and that of 2026-12-28: Caliptra, BlackParrot

- VeloSim 0eb17aa3 #303: Hunter: four more faults of Verilator
- VeloSim b4585115 #302: velosim-gpu-model: keep the busiest words in registers
- VeloSim 656f6ace #301: generator gpu: a thousand copies, and no folders left behind
- VeloSim cd2b332a #292: Run generated models on the GPU
- VeloSim f81465b5 #300: Keep stores into nested maps and maps in structures inside functions
- VeloSim 5b3fd962 #299: Hunter: joined blocks keep their order, and three faults of Verilator
- VeloSim 2123a9e9 #298: Take LogForge 1304ab9: no long wait for a missing viewer
- VeloSim cffd2708 #297: Hunter: faults 58 and 59 of Verilator, bits that seem to float
- VeloSim fd9bd474 #296: Hunter: go around Icarus's known faults, report where only Icarus disagrees
- VeloSim bdc8bec6 #295: Run delays in loops and conditions in velosim_cc
- VeloSim f9786341 #290: Use the LogForge that makes its records on its own thread
- VeloSim a3ff10aa #294: Test names in later generate blocks, fix a crash with delays
- VeloSim 0cbd3fd9 #293: Hunter: networks, codes, math units and whole small chips
- VeloSim 21966f13 #291: Hunter: working hardware of random sizes that checks its own answers
- VeloSim ea747755 #289: Hunter: fault 57 of Verilator is wrong with optimization too
- VeloSim c7fb813a #288: Steps for running Hunter on another PC
- VeloSim 67bee5d7 #279: Write array loops and wide values with std::simd types
- VeloSim 34fa339d #284: Use LogForge and RailwayForge in models and tools
- VeloSim 60e33153 #287: Hunter on other machines: setup, seeds of their own and exchange of finds
- VeloSim 35b43c79 #286: Hunter: faults 56 and 57 of Verilator, and fewer known faults in its designs
- VeloSim 977894a2 #285: Probes for Hunter's seven finds of December 27
- VeloSim 812e56d7 #281: Report every limit that ended silently, and fix forces and logic on fields and objects
- VeloSim 6c12a63c #277: Build models as C++26
- VeloSim bc30bed1 #283: Hunter: store through virtual interfaces between the clock edges
- VeloSim 9e33238b #282: Hunter: fault 55 of Verilator, and fewer known faults in its designs
- VeloSim: 8 earlier ones
- velosim-frontend ed034ce #141: Arrays behind virtual interfaces, and patterns for map arguments and results
- velosim-frontend 73edf2b #140: Take LogForge 1304ab9: no long wait for a missing viewer
- velosim-frontend c2adc60 #139: Resolve names in generate blocks that come later
- velosim-frontend 24b548b #138: Run legal code that Hunter found refused, and fix slices of constant arrays
- velosim-frontend 6083d97 #137: Report ranges and expansions that ran into a silent limit
- velosim-frontend a63133b #136: Report through LogForge
- velosim-frontend 30b1ddc #135: Four faults Hunter found: patterns in queues and constants, later instances in properties
