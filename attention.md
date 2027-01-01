# To look at after the speed run 2027-01-01

5 open. The run is still going.

- **NVDLA** waveforms differ since 2026-12-26, last run 2026-12-31: verilate: stopped after 900 s
- **AXI-Crossbar** behind Verilator since 2026-12-25, last run 2027-01-01: 0.90 of Verilator's speed
  - Functions: `eval_p0` 12%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 7%, `_settle_after` 6%
  - 0.6%, line `80447: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x1000ULL)) != 0)) { try { seq745(); } catch (const ModelExit`
  - 0.5%, line `73663: for (int _it = 0; _run[4] | _run[5] | _run[6] | _run[7] | _run[8] | _run[9] | _run[10] | _run[11] | _ru`
- **BlackParrot** behind Verilator since 2026-12-29, last run 2026-12-31: 0.54 of Verilator's speed
  - Functions: `_settle_after` 6%, `eval_p0` 5%, `_settle_part336` 2%
  - 0.9%, line `286: Wide sar(uint64_t s) const { const bool neg = top_bit(); if (s >= Bits) return neg ? ones() : Wide(); Wid`
  - 0.9%, line `452324: const bool t0 = (((_rose & 0x1ULL)) != 0);`
- **HammerBlade** behind Verilator since 2026-12-26, last run 2026-12-31: 0.39 of Verilator's speed
  - Functions: `_settle_after` 8%, `eval_p0` 5%, `_settle_part244` 2%
  - 0.4%, line `380078: const bool t4 = (((_fell & 0x4ULL)) != 0);`
  - 0.4%, line `380077: const bool t3 = (((_rose & 0x4ULL)) != 0);`
- **XiangShan** behind Verilator since 2026-12-25, last run 2027-01-01: 0.82 of Verilator's speed
  - Functions: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 12%, `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 3%, `to_ullong` 2%
  - 0.4%, line `1538502: _now255320_ = static_cast<uint8_t>(static_cast<uint64_t>(((static_cast<uint64_t>((static_cast<uint64_`
  - 0.3%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
