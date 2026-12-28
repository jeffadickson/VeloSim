# To look at after the speed run 2026-12-28

7 open. The run is still going.

- **BlackParrot** wrong result since 2026-12-26, last run 2026-12-27: check: 5420 cycles, Verilator 5481
- **NVDLA** waveforms differ since 2026-12-26, last run 2026-12-27: verilate: stopped after 900 s
- **OpenTitan** waveforms differ since 2026-12-26, last run 2026-12-27: 0 chip_sim_tb.u_dut.top_earlgrey.spi_device_passthrough_req [12:0] 0010100000001 != 0010100000000 (not compared with Verilator -O0: compile: no time left tonight)
- **XiangShan** waveforms differ since 2026-12-25, last run 2026-12-25: 0 tb.top.l_soc.misc.debugModule.debug.dmOuter.dmiBypass.bar.bypass_reg 0 != 1
- **AXI-Crossbar** behind Verilator since 2026-12-25, last run 2026-12-28: 0.91 of Verilator's speed
  - Functions: `eval_p0` 10%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 7%, `_settle_part27` 4%
  - 0.6%, line `80439: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10ULL)) != 0)) { try { seq733(); } catch (const ModelExit&)`
  - 0.5%, line `79929: bool _launched = _coro_nba_pending; // By a process that suspends`
- **HammerBlade** behind Verilator since 2026-12-26, last run 2026-12-27: 0.39 of Verilator's speed
  - Functions: `_settle_after` 8%, `eval_p0` 4%, `_settle_part245` 3%
  - 0.4%, line `33642: }`
  - 0.4%, line `42846: }`
- **XiangShan** behind Verilator since 2026-12-25, last run 2026-12-27: 0.91 of Verilator's speed
  - Functions: `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 10%, `vsim_rt::differing_bytes` 5%, `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 4%
  - 0.4%, line `1377547: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1538741: _now255702_ = static_cast<uint64_t>((static_cast<uint64_t>(((((static_cast<uint64_t>(R0.s58634_output`
