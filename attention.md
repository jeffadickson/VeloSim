# To look at after the speed run 2026-12-30

6 open. The run is still going.

- **NVDLA** waveforms differ since 2026-12-26, last run 2026-12-30: verilate: stopped after 900 s
- **OpenTitan** waveforms differ since 2026-12-26, last run 2026-12-29: 0 chip_sim_tb.u_dut.top_earlgrey.spi_device_passthrough_req [12:0] 0010100000001 != 0010100000000 (not compared with Verilator -O0: compile: no time left tonight)
- **AXI-Crossbar** behind Verilator since 2026-12-25, last run 2026-12-30: 0.93 of Verilator's speed
  - Functions: `eval_p0` 12%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 5%, `_settle_after` 4%
  - 0.6%, line `80447: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x1000ULL)) != 0)) { try { seq745(); } catch (const ModelExit`
  - 0.5%, line `9849: _settle();`
- **BlackParrot** behind Verilator since 2026-12-29, last run 2026-12-30: 0.53 of Verilator's speed
  - Functions: `_settle_after` 6%, `eval_p0` 4%, `library (library)` 2%
  - 1.0%, line `372678: s6977_t_0 = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s6966_reversed), 1u);`
  - 0.6%, line `452322: const bool t0 = (((_rose & 0x1ULL)) != 0);`
- **HammerBlade** behind Verilator since 2026-12-26, last run 2026-12-29: 0.40 of Verilator's speed
  - Functions: `_settle_after` 7%, `eval_p0` 5%, `_settle_part244` 3%
  - 0.4%, line `30831: }`
  - 0.4%, line `127856: s15566_r_data_o = vsim_ard_w(a15569_mem, static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint8_`
- **XiangShan** behind Verilator since 2026-12-25, last run 2026-12-30: 0.86 of Verilator's speed
  - Functions: `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 8%, `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 6%, `to_ullong` 3%
  - 0.3%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.3%, line `956331: s208998__rdata_WIRE = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(s209234__rdata_T_`
