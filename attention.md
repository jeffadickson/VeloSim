# To look at after the speed run 2026-12-26

14 open. The run is still going.

- **HammerBlade** wrong result since 2026-12-25, last run 2026-12-25: check: output differs: 'spmd_testbench.clock_gen with cycle_time_p 1000', Verilator 'MACHINE SETTINGS:'
- **Vortex** waveforms differ since 2026-12-25, last run 2026-12-25: 7010 tb.mem_rsp[0].data_d [511:0] 00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000
- **XiangShan** waveforms differ since 2026-12-25, last run 2026-12-25: 0 tb.top.l_soc.misc.debugModule.debug.dmOuter.dmiBypass.bar.bypass_reg 0 != 1
- **Caliptra** failed since 2026-12-25, last run 2026-12-25: run: not finished after 150 s
- **NVDLA** failed since 2026-12-25, last run 2026-12-25: generate: stopped after 300 s
- **BlackParrot** failed since 2026-12-25, last run 2026-12-25: run: not finished after 150 s
- **OpenTitan** failed since 2026-12-25, last run 2026-12-25: generate: stopped after 300 s
- **AXI-Crossbar** behind Verilator since 2026-12-25, last run 2026-12-25: 0.21 of Verilator's speed
  - Functions: `vsim_rt::Wide<96u> vsim_rt::Wide<768u>::extract<96u>` 5%, `eval_p0` 4%, `void vsim_rt::Wide<1953u>::set_wide<74u>` 4%
  - 1.3%, line `336: uint64_t rest = to[0] & below(off);`
  - 0.4%, line `339: if (off + tail <= 64) to[n - 1] = (to[n - 1] & ~below(off + tail)) | rest;`
- **HummingbirdV2-E203** behind Verilator since 2026-12-25, last run 2026-12-25: 0.65 of Verilator's speed
  - Functions: `_sva_tick` 16%, `eval_p0` 14%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 1163ul, 780ul>` 9%
  - 2.6%, line `137154: const uint64_t _levels = static_cast<uint64_t>(c0) | static_cast<uint64_t>(c1) << 1 | static_cast<uint`
  - 0.6%, line `16422: _coro_check_triggers();`
- **XuanTie-E906** behind Verilator since 2026-12-25, last run 2026-12-25: 0.78 of Verilator's speed
  - Functions: `void vsim_rt::mark_changed<Vt::NbaRegs0, 2748ul, 2335ul>` 5%, `eval_p0` 5%, `_settle_after` 4%
  - 0.6%, line `274846: if (!_finished) { for (unsigned _dl = 0; _dl < 1000000u && !_finished; ++_dl) {`
  - 0.4%, line `222840: if (_run[114]) _settle_part114();`
- **XuanTie-C906** behind Verilator since 2026-12-25, last run 2026-12-25: 0.60 of Verilator's speed
  - Functions: `eval_p0` 31%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 4429ul, 2946ul>` 3%, `_settle_after` 3%
  - 1.7%, line `261916: if (!(t0 || t1 || t2 || t3 || t4 || t5 || t6 || t7 || t8 || t9 || t10 || t11 || t12 || t13 || t14 || t`
  - 1.1%, line `261774: const bool t193 = (((_fell & 0x8ULL) | (_rosew3 & 0x1ULL)) != 0);`
- **Vortex** behind Verilator since 2026-12-25, last run 2026-12-25: 0.30 of Verilator's speed
  - Functions: `eval_p0` 10%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 1191ul, 932ul>` 4%, `library (library)` 4%
  - 0.3%, line `52438: s6162_rdata_w = ((static_cast<uint64_t>((static_cast<uint64_t>(R0.s6152_prev_write) != 0) && (static_ca`
  - 0.2%, line `173822: const uint64_t _levelsw3 = static_cast<uint64_t>(c192) | static_cast<uint64_t>(c193) << 1 | static_cas`
- **OpenPiton** behind Verilator since 2026-12-25, last run 2026-12-25: 0.03 of Verilator's speed
  - Functions: `_comb_part0_141` 4%, `vsim_rt::Wide<364u> vsim_rt::Wide<2912u>::extract<364u>` 3%, `library (library)` 2%
  - 1.2%, line `99338: s18462_in_tmp.set_u64(_t91004, 1, ((0x1ULL != 0) ? (s18456_in_i).bit((int64_t{_i91003} * -1 + 108)) : (`
  - 1.0%, line `302: uint64_t get64(int64_t pos) const { if (pos < 0) return (-pos >= 64) ? 0ULL : (w[0] << static_cast<unsign`
- **XiangShan** behind Verilator since 2026-12-25, last run 2026-12-25: 0.29 of Verilator's speed
  - Functions: `library (library)` 2%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 55986ul, 18317ul>` 2%, `vsim_rt::differing_bytes` 1%
  - 0.7%, line `219: uint64_t bit(int64_t i) const { return (i >= 0 && i < static_cast<int64_t>(Bits)) ? ((w[i >> 6] >> (i & 6`
  - 0.5%, line `318: r.w[wi] = (r.w[wi] & ~(m << off)) | (v << off);`
