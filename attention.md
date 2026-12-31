# To look at after the speed run 2026-12-31

6 open. The run is still going.

- **NVDLA** waveforms differ since 2026-12-26, last run 2026-12-31: verilate: stopped after 900 s
- **OpenTitan** waveforms differ since 2026-12-26, last run 2026-12-29: 0 chip_sim_tb.u_dut.top_earlgrey.spi_device_passthrough_req [12:0] 0010100000001 != 0010100000000 (not compared with Verilator -O0: compile: no time left tonight)
- **AXI-Crossbar** behind Verilator since 2026-12-25, last run 2026-12-31: 0.90 of Verilator's speed
  - Functions: `eval_p0` 13%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6%, `_settle_part27` 4%
  - 0.8%, line `79929: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.5%, line `73642: _run[5] &= 0x3fULL;`
- **BlackParrot** behind Verilator since 2026-12-29, last run 2026-12-31: 0.54 of Verilator's speed
  - Functions: `_settle_after` 6%, `eval_p0` 5%, `_settle_part336` 2%
  - 0.9%, line `286: Wide sar(uint64_t s) const { const bool neg = top_bit(); if (s >= Bits) return neg ? ones() : Wide(); Wid`
  - 0.9%, line `452324: const bool t0 = (((_rose & 0x1ULL)) != 0);`
- **HammerBlade** behind Verilator since 2026-12-26, last run 2026-12-30: 0.39 of Verilator's speed
  - Functions: `_settle_after` 7%, `eval_p0` 6%, `_settle_part244` 2%
  - 0.4%, line `357113: s24098_cache_pkt_4 = static_cast<uint32_t>((s24210_r_data_o).extract_u64(28, 32));`
  - 0.4%, line `44906: ++_sva_pass_count;`
- **XiangShan** behind Verilator since 2026-12-25, last run 2026-12-31: 0.86 of Verilator's speed
  - Functions: `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 8%, `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 8%, `to_ullong` 3%
  - 0.3%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1538646: _now255702_ = static_cast<uint64_t>((static_cast<uint64_t>(((((static_cast<uint64_t>(R0.s58634_output`
