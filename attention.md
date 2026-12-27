# To look at after the speed run 2026-12-27

9 open. The run is still going.

- **Caliptra** wrong result since 2026-12-26, last run 2026-12-26: check: output differs: ' >>> SoC: Ready for Fuses deasserted after polling 1 times', Verilator '* TESTCASE PASSED'
- **BlackParrot** wrong result since 2026-12-26, last run 2026-12-26: check: 5420 cycles, Verilator 5481
- **Vortex** waveforms differ since 2026-12-25, last run 2026-12-26: 7010 tb.mem_rsp[0].data_d [511:0] 00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000
- **NVDLA** waveforms differ since 2026-12-26, last run 2026-12-26: verilate: stopped after 900 s
- **OpenTitan** waveforms differ since 2026-12-26, last run 2026-12-26: 0 chip_sim_tb.u_dut.top_earlgrey.spi_device_passthrough_req [12:0] 0010100000001 != 0010100000000
- **XiangShan** waveforms differ since 2026-12-25, last run 2026-12-25: 0 tb.top.l_soc.misc.debugModule.debug.dmOuter.dmiBypass.bar.bypass_reg 0 != 1
- **AXI-Crossbar** behind Verilator since 2026-12-25, last run 2026-12-27: 0.91 of Verilator's speed
  - Functions: `eval_p0` 9%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6%, `_settle_part27` 5%
  - 0.5%, line `79931: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.5%, line `80445: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x400ULL)) != 0)) { try { seq742(); } catch (const ModelExit&`
- **HammerBlade** behind Verilator since 2026-12-26, last run 2026-12-26: 0.39 of Verilator's speed
  - Functions: `_settle_after` 8%, `eval_p0` 5%, `_settle_part245` 2%
  - 0.5%, line `363818: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | `
  - 0.4%, line `55880: }`
- **XiangShan** behind Verilator since 2026-12-25, last run 2026-12-27: 0.91 of Verilator's speed
  - Functions: `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 10%, `vsim_rt::differing_bytes` 5%, `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 4%
  - 0.4%, line `1377547: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1538741: _now255702_ = static_cast<uint64_t>((static_cast<uint64_t>(((((static_cast<uint64_t>(R0.s58634_output`
