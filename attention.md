# To look at after the speed run 2027-01-02

5 open. The run is still going.

- **NVDLA** waveforms differ since 2026-12-26, last run 2027-01-02: verilate: stopped after 900 s
- **AXI-Crossbar** behind Verilator since 2026-12-25, last run 2027-01-02: 0.91 of Verilator's speed
  - Functions: `eval_p0` 11%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6%, `_settle_part27` 5%
  - 1.1%, line `79929: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.6%, line `9849: _settle();`
- **BlackParrot** behind Verilator since 2026-12-29, last run 2027-01-02: 0.53 of Verilator's speed
  - Functions: `eval_p0` 6%, `_settle_after` 4%, `_settle_part396` 2%
  - 0.9%, line `452324: const bool _vsTrig0 = (((_rose & 0x1ULL)) != 0);`
  - 0.5%, line `30259: }`
- **HammerBlade** behind Verilator since 2026-12-26, last run 2027-01-01: 0.40 of Verilator's speed
  - Functions: `_settle_after` 8%, `eval_p0` 4%, `_settle_part245` 2%
  - 0.6%, line `363822: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | `
  - 0.4%, line `31465: ++_sva_pass_count;`
- **XiangShan** behind Verilator since 2026-12-25, last run 2027-01-02: 0.79 of Verilator's speed
  - Functions: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 11%, `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 4%, `to_ullong` 3%
  - 0.4%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1538746: _now275404_ = static_cast<uint8_t>(((static_cast<uint64_t>((static_cast<uint64_t>(s275563__GEN_0) != `
