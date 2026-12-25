# Speed run 2026-12-25

VeloSim `5d4c058478`, front end `d243e930e6`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.11 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| OpenPiton | dhry | 73.5K | 2.0K | 37.2x slower (uncertain) | first time | recalculated: combinational logic uses objects | same |
| AXI-Crossbar | random bursts, 8 masters, 8 memories | 298.0K | 62.1K | 4.8x slower (uncertain) | first time | skipped | same |
| XiangShan | cmark | 1.6K | 458 | 3.4x slower (uncertain) | first time | skipped | differ |
| Vortex | sgemm | 23.4K | 7.0K | 3.3x slower (uncertain) | first time | skipped | differ |
| XuanTie-C906 | cmark | 27.9K | 16.9K | 1.7x slower (uncertain) | first time | skipped | same |
| HummingbirdV2-E203 | cmark | 469.3K | 303.6K | 1.5x slower (uncertain) | first time | skipped | same |
| XuanTie-E906 | cmark | 93.0K | 72.2K | 1.3x slower (uncertain) | first time | skipped | same |
| NoC-8x8 | random flits through 64 routers | 50.2K | 52.7K | 1.05x faster (uncertain) | first time | skipped | same |
| CVFPU | random double and single precision operations | 868.9K | 939.0K | 1.08x faster (uncertain) | first time | skipped | same |
| VeeR-EH1 | cmark | 191.3K | 219.9K | 1.15x faster (uncertain) | first time | skipped | same |
| Servant | cmark | 2.84M | 3.30M | 1.16x faster (uncertain) | first time | skipped | same |
| VeeR-EH2 | cmark | 45.7K | 54.6K | 1.19x faster (uncertain) | first time | skipped | same |
| VeeR-EL2 | cmark | 96.7K | 116.0K | 1.20x faster (uncertain) | first time | skipped | same |
| XuanTie-E902 | cmark | 347.8K | 424.0K | 1.22x faster (uncertain) | first time | skipped | same |
| Ibex | sorting, CRC, matrices, primes | 1.65M | 2.23M | 1.35x faster (uncertain) | first time | skipped | same |
| PicoRV32 | Dhrystone | 3.92M | 5.34M | 1.36x faster (uncertain) | +994% | skipped | same |
| FFT-parallel | 64 points, 1 block per clock | 498.7K | 700.1K | 1.40x faster (uncertain) | first time | skipped | same |
| Ethernet10G | random packets, two clocks | 1.59M | 2.30M | 1.45x faster (uncertain) | first time | skipped | same |
| XuanTie-C910 | cmark | 461 | 693 | 1.50x faster (uncertain) | first time | skipped | same |
| biRISC-V | sorting, CRC, matrices, primes | 1.14M | 1.72M | 1.50x faster (uncertain) | first time | skipped | same |
| JPEG | decodes a 256 x 192 picture | 1.91M | 2.87M | 1.51x faster (uncertain) | first time | skipped | same |
| FIR-bank | 32 taps, 16 channels | 2.80M | 4.56M | 1.63x faster (uncertain) | first time | skipped | same |
| FFT-stream | 1024 points, 1 sample per clock | 3.60M | 6.05M | 1.68x faster (uncertain) | first time | skipped | same |
| RV32I | Fibonacci loop | 4.53M | 7.63M | 1.68x faster (uncertain) | +1127% | skipped | same |
| AES | encrypts and decrypts blocks | 3.09M | 6.59M | 2.13x faster (uncertain) | first time | skipped | same |
| ChaCha20 | key stream blocks | 4.65M | 11.24M | 2.42x faster (uncertain) | first time | skipped | same |
| SDRAM | random bursts | 3.84M | 9.44M | 2.46x faster (uncertain) | first time | skipped | same |
| SHA256 | hashes blocks | 4.93M | 13.10M | 2.66x faster (uncertain) | first time | skipped | same |
| ModExp | 1,024-bit exponentiations | 3.02M | 11.38M | 3.76x faster (uncertain) | first time | skipped | same |
| FIR-direct | 64 taps, 1 channel | 3.90M | 16.67M | 4.27x faster (uncertain) | +578% | skipped | same |

## Where VeloSim is behind, worst first

- **OpenPiton**, 0.03 of Verilator's speed. Functions: `_comb_part0_141` 4%, `vsim_rt::Wide<364u> vsim_rt::Wide<2912u>::extract<364u>` 3%, `library (library)` 2%
  - 1.2%, line `99338: s18462_in_tmp.set_u64(_t91004, 1, ((0x1ULL != 0) ? (s18456_in_i).bit((int64_t{_i91003} * -1 + 108)) : (s18456_in_i).bit((int64_t{_i91003}))));`
  - 1.0%, line `302: uint64_t get64(int64_t pos) const { if (pos < 0) return (-pos >= 64) ? 0ULL : (w[0] << static_cast<unsigned>(-pos)); if (pos >= static_cast<int64_t>(Bits)) return 0; const unsigned wi = static_cast<unsigned>(pos >> 6), off = static_cast<uns`
  - 0.6%, line `304: template <unsigned OB> Wide<OB> extract(int64_t lo) const { Wide<OB> r;`
  - 0.6%, line `114877: if ((_old1934 == s1623_transducer_l15_rqtype) && (_old1935 == s1624_transducer_l15_amo_op) && (_old1936 == s1625_transducer_l15_nc) && (_old1938 == s1627_transducer_l15_threadid) && (_old1939 == s1628_transducer_l15_prefetch) && (_old1940 =`
  - 0.4%, line `131646: s25002_data_internal = static_cast<uint64_t>(static_cast<uint64_t>(static_cast<uint64_t>(static_cast<uint64_t>(vsim_ard(a25004_storage_data_f, static_cast<int64_t>(static_cast<uint64_t>(R0.s25005_head_ptr_f)), 0)))));`
  - 0.4%, line `245: else { uint64_t d = 0; for (unsigned i = 0; i < Words; ++i) d |= a.w[i] ^ b.w[i]; return d == 0; }`
- **AXI-Crossbar**, 0.21 of Verilator's speed. Functions: `vsim_rt::Wide<96u> vsim_rt::Wide<768u>::extract<96u>` 5%, `eval_p0` 4%, `void vsim_rt::Wide<1953u>::set_wide<74u>` 4%
  - 1.3%, line `336: uint64_t rest = to[0] & below(off);`
  - 0.4%, line `339: if (off + tail <= 64) to[n - 1] = (to[n - 1] & ~below(off + tail)) | rest;`
  - 0.4%, line `304: template <unsigned OB> Wide<OB> extract(int64_t lo) const { Wide<OB> r;`
  - 0.3%, line `39509: s64_mst_ports_req_o.set_wide(_t34077, s6837_slv_req_i);`
  - 0.3%, line `39475: if (!(_was2065 == s1972_mst_reqs_o)) { _run[13] |= 0x80ULL; _run[16] |= 0x4000ULL; _run[20] |= 0x80ULL; _run[23] |= 0x4000ULL; _run[27] |= 0x80ULL; _run[30] |= 0x4000ULL; }`
  - 0.3%, line `66274: { const uint64_t _new = -static_cast<uint64_t>((!(_was8786 == s8693_mst_req_o)) != 0); _run[42] |= _new & 0x200ULL; }`
- **XiangShan**, 0.29 of Verilator's speed. Functions: `library (library)` 2%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 55986ul, 18317ul>` 2%, `vsim_rt::differing_bytes` 1%
  - 0.7%, line `219: uint64_t bit(int64_t i) const { return (i >= 0 && i < static_cast<int64_t>(Bits)) ? ((w[i >> 6] >> (i & 63)) & 1ULL) : 0ULL; }`
  - 0.5%, line `318: r.w[wi] = (r.w[wi] & ~(m << off)) | (v << off);`
  - 0.4%, line `925811: s166395_io_out = static_cast<uint16_t>((static_cast<uint64_t>(((static_cast<uint64_t>(R0.s166396_age_0_0) | (static_cast<uint64_t>(R0.s166397_age_0_1) << 1) | (static_cast<uint64_t>(R0.s166398_age_0_2) << 2) | (static_cast<uint64_t>(R0.s166`
  - 0.3%, line `943964: s282469__GEN = vsim_rt::Wide<2048>::zero().put_wide(0, vsim_rt::Wide<128>::zero().put_u64(0, 2, static_cast<uint64_t>(R0.s281436_data_0)).put_u64(2, 2, static_cast<uint64_t>(R0.s281437_data_1)).put_u64(4, 2, static_cast<uint64_t>(R0.s281438`
  - 0.2%, line `745424: p0 = vsim_rt::Wide<4096>::zero().put_u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (static_cast<uint64_t>(s79266_data_next_1) << 1) | (static_cast<uint64_t>(s79267_data_next_2) << 2) | (static_cast<uint64_t>(s79268_data_next_3) <<`
  - 0.2%, line `302: uint64_t get64(int64_t pos) const { if (pos < 0) return (-pos >= 64) ? 0ULL : (w[0] << static_cast<unsigned>(-pos)); if (pos >= static_cast<int64_t>(Bits)) return 0; const unsigned wi = static_cast<unsigned>(pos >> 6), off = static_cast<uns`
- **Vortex**, 0.30 of Verilator's speed. Functions: `eval_p0` 10%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 1191ul, 932ul>` 4%, `library (library)` 4%
  - 0.3%, line `52438: s6162_rdata_w = ((static_cast<uint64_t>((static_cast<uint64_t>(R0.s6152_prev_write) != 0) && (static_cast<uint64_t>(static_cast<uint64_t>(R0.s6151_prev_waddr) == static_cast<uint64_t>(s6160_raddr)) != 0)) != 0) ? R0.s6150_prev_data : vsim_a`
  - 0.2%, line `173822: const uint64_t _levelsw3 = static_cast<uint64_t>(c192) | static_cast<uint64_t>(c193) << 1 | static_cast<uint64_t>(c194) << 2 | static_cast<uint64_t>(c195) << 3 | static_cast<uint64_t>(c196) << 4 | static_cast<uint64_t>(c197) << 5 | static_c`
  - 0.2%, line `302: uint64_t get64(int64_t pos) const { if (pos < 0) return (-pos >= 64) ? 0ULL : (w[0] << static_cast<unsigned>(-pos)); if (pos >= static_cast<int64_t>(Bits)) return 0; const unsigned wi = static_cast<unsigned>(pos >> 6), off = static_cast<uns`
  - 0.2%, line `135403: s3168_rdata_w = vsim_ard_w(a3155_ram, static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint8_t>(static_cast<uint8_t>(static_cast<uint64_t>(R0.s3153_rd_ptr_r))))), 0);`
  - 0.2%, line `332: for (unsigned k = 0; k + 1 < n; ++k) to[k] = v.w[k];`
  - 0.2%, line `173820: const uint64_t _levelsw1 = static_cast<uint64_t>(c64) | static_cast<uint64_t>(c65) << 1 | static_cast<uint64_t>(c66) << 2 | static_cast<uint64_t>(c67) << 3 | static_cast<uint64_t>(c68) << 4 | static_cast<uint64_t>(c69) << 5 | static_cast<ui`
- **XuanTie-C906**, 0.60 of Verilator's speed. Functions: `eval_p0` 31%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 4429ul, 2946ul>` 3%, `_settle_after` 3%
  - 1.7%, line `261916: if (!(t0 || t1 || t2 || t3 || t4 || t5 || t6 || t7 || t8 || t9 || t10 || t11 || t12 || t13 || t14 || t15 || t16 || t17 || t18 || t19 || t20 || t21 || t22 || t23 || t24 || t25 || t26 || t27 || t28 || t29 || t30 || t31 || t32 || t33 || t34 ||`
  - 1.1%, line `261774: const bool t193 = (((_fell & 0x8ULL) | (_rosew3 & 0x1ULL)) != 0);`
  - 1.1%, line `306711: N0.s25027_PortADataOut = static_cast<uint8_t>(vsim_ard(a25026_mem, static_cast<int64_t>(static_cast<uint64_t>(s24934_addr)), 0));`
  - 0.7%, line `261567: const uint64_t _levelsw2 = static_cast<uint64_t>(c128) | static_cast<uint64_t>(c129) << 1 | static_cast<uint64_t>(c130) << 2 | static_cast<uint64_t>(c131) << 3 | static_cast<uint64_t>(c132) << 4 | static_cast<uint64_t>(c133) << 5 | static_c`
  - 0.7%, line `261565: const uint64_t _levels = static_cast<uint64_t>(c0) | static_cast<uint64_t>(c1) << 1 | static_cast<uint64_t>(c2) << 2 | static_cast<uint64_t>(c3) << 3 | static_cast<uint64_t>(c4) << 4 | static_cast<uint64_t>(c5) << 5 | static_cast<uint64_t>(`
  - 0.5%, line `261569: const uint64_t _levelsw4 = static_cast<uint64_t>(c256) | static_cast<uint64_t>(c257) << 1 | static_cast<uint64_t>(c258) << 2 | static_cast<uint64_t>(c259) << 3 | static_cast<uint64_t>(c260) << 4 | static_cast<uint64_t>(c261) << 5 | static_c`
- **HummingbirdV2-E203**, 0.65 of Verilator's speed. Functions: `_sva_tick` 16%, `eval_p0` 14%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 1163ul, 780ul>` 9%
  - 2.6%, line `137154: const uint64_t _levels = static_cast<uint64_t>(c0) | static_cast<uint64_t>(c1) << 1 | static_cast<uint64_t>(c2) << 2 | static_cast<uint64_t>(c3) << 3 | static_cast<uint64_t>(c4) << 4 | static_cast<uint64_t>(c5) << 5 | static_cast<uint64_t>(`
  - 0.6%, line `16422: _coro_check_triggers();`
  - 0.5%, line `122249: { const auto _t82554 = (((vsim_rt::rep_u64<85>(static_cast<uint64_t>(static_cast<uint8_t>(static_cast<uint8_t>((static_cast<uint64_t>(s4183_alu_op) & static_cast<uint64_t>(s3443_dec_rdwen))))), 1, 85) & vsim_rt::Wide<85>::zero().put_u64(0, `
  - 0.4%, line `152174: if (!_finished) { snap0(); _coro_sched.resume_timed(_now); _coro_settle(); }`
  - 0.4%, line `151721: if ((static_cast<uint64_t>(static_cast<uint64_t>(s8622_vld_set) == 0x1ULL) != 0)) {`
  - 0.4%, line `10794: if (_sva_done_fails17 != _sva17.fails) _sva_pending = true;`
- **XuanTie-E906**, 0.78 of Verilator's speed. Functions: `void vsim_rt::mark_changed<Vt::NbaRegs0, 2748ul, 2335ul>` 5%, `eval_p0` 5%, `_settle_after` 4%
  - 0.6%, line `274846: if (!_finished) { for (unsigned _dl = 0; _dl < 1000000u && !_finished; ++_dl) {`
  - 0.4%, line `222840: if (_run[114]) _settle_part114();`
  - 0.4%, line `64525: if ((_t116210 == 0x1ULL)) {`
  - 0.4%, line `19129: _settle();`
  - 0.4%, line `243816: if (t11) { _seq_group0_35();`
  - 0.4%, line `213498: s23215_xx_dbg_info.set_wide(_t120073, vsim_rt::Wide<298>::zero().put_u64(0, 27, static_cast<uint64_t>(static_cast<uint64_t>(static_cast<uint32_t>(static_cast<uint32_t>(((static_cast<uint64_t>((static_cast<uint64_t>(static_cast<uint64_t>(sta`

## Notes

- Vortex waveforms: 7010 tb.mem_rsp[0].data_d [511:0] 00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000
- The results branch could not be read (git ls-remote: fatal: unable to access 'https://github.com/jeffadickson/VeloSim/': Could not resolve host: github.com).
- XiangShan waveforms: 0 tb.top.l_soc.misc.debugModule.debug.dmOuter.dmiBypass.bar.bypass_reg 0 != 1

## Failures

- **Caliptra**: run: not finished after 150 s
- **NVDLA**: generate: stopped after 300 s
- **BlackParrot**: run: not finished after 150 s
- **HammerBlade**: check: output differs: 'spmd_testbench.clock_gen with cycle_time_p        1000', Verilator 'MACHINE SETTINGS:'
- **OpenTitan**: generate: stopped after 300 s

## Waveform tools

- FIR-direct (1.1 MB): wavetools same in 0.04 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- FIR-bank (83.9 MB): wavetools same in 0.84 s, WaveForge same in 0.19 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-stream (11.5 MB): wavetools same in 0.19 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-parallel (242.1 MB): wavetools same in 2.67 s, WaveForge same in 0.96 s. Values written twice at one time: VeloSim 0, Verilator 0
- RV32I (3.4 MB): wavetools same in 0.07 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- PicoRV32 (2.9 MB): wavetools same in 0.06 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- Servant (1.6 MB): wavetools same in 0.09 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH1 (26.1 MB): wavetools same in 1.10 s, WaveForge same in 0.33 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E902 (23.7 MB): wavetools same in 0.70 s, WaveForge same in 0.21 s. Values written twice at one time: VeloSim 0, Verilator 0
- AES (4.8 MB): wavetools same in 0.08 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- SHA256 (7.7 MB): wavetools same in 0.11 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- ChaCha20 (22.0 MB): wavetools same in 0.26 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- CVFPU (78.8 MB): wavetools same in 0.81 s, WaveForge same in 0.20 s. Values written twice at one time: VeloSim 0, Verilator 0
- JPEG (3.2 MB): wavetools same in 0.08 s, WaveForge same in 0.03 s. Values written twice at one time: VeloSim 0, Verilator 0
- SDRAM (0.2 MB): wavetools same in 0.08 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ethernet10G (12.9 MB): wavetools same in 0.21 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- ModExp (20.7 MB): wavetools same in 0.15 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- NoC-8x8 (170.2 MB): wavetools same in 1.68 s, WaveForge same in 0.73 s. Values written twice at one time: VeloSim 0, Verilator 0
- AXI-Crossbar (325.9 MB): wavetools same in 2.39 s, WaveForge same in 0.78 s. Values written twice at one time: VeloSim 0, Verilator 0
- biRISC-V (10.6 MB): wavetools same in 0.18 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ibex (13.1 MB): wavetools same in 0.20 s, WaveForge same in 0.06 s. Values written twice at one time: VeloSim 0, Verilator 0
- HummingbirdV2-E203 (3.0 MB): wavetools same in 0.52 s, WaveForge same in 0.33 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EL2 (62.2 MB): wavetools same in 3.62 s, WaveForge same in 0.79 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH2 (152.3 MB): wavetools same in 12.94 s, WaveForge same in 2.52 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E906 (29.1 MB): wavetools same in 3.48 s, WaveForge same in 0.96 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C906 (17.5 MB): wavetools same in 4.82 s, WaveForge same in 2.18 s. Values written twice at one time: VeloSim 0, Verilator 0
- Vortex (31.2 MB): wavetools differ in 0.76 s, WaveForge differ in 0.32 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenPiton (46.7 MB): wavetools same in 1.68 s, WaveForge same in 0.83 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C910 (63.0 MB): wavetools same in 35.23 s, WaveForge same in 9.28 s. Values written twice at one time: VeloSim 0, Verilator 0
- XiangShan (215.0 MB): wavetools differ in 13.43 s, WaveForge differ in 5.85 s. Values written twice at one time: VeloSim 0, Verilator 0

## VeloSim's hot spots

- **FIR-direct**: `eval_p0` 31% (was 22%), `_settle_plain0` 29% (was 0%), `_settle_after` 7% (was 0%), `seq0` 7% (was 5%), `_osc_tick` 6% (was 1%)
  - 30.8%, line `391: _settle_plain(_moved);`
  - 11.4%, line `564: commit0();`
  - 5.2%, line `384: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_checks(`
- **FIR-bank**: `commit0` 24%, `eval_p0` 9%, `_settle_plain0` 6%, `seq14` 4%, `seq10` 4%
  - 16.0%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 12.7%, line `66: void put(int64_t i, uint64_t v) { next[static_cast<size_t>(i)] = static_cast<T>(v); }`
  - 5.8%, line `91: first = N;`
- **FFT-stream**: `_settle_plain0` 28%, `void Vt::_seq_group0_0<false>` 26%, `commit0` 17%, `eval_p0` 7%, `_settle_after` 3%
  - 3.2%, line `91: first = N;`
  - 2.3%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 2.3%, line `80: bool empty() const { return first >= end; }`
- **FFT-parallel**: `_settle_plain0` 76%, `seq0` 7%, `eval_p0` 6%, `library (library)` 5%, `_settle_after` 1%
  - 0.9%, line `18610: try { seq49(); } catch (const ModelExit&) { if (_finished) throw; }`
  - 0.7%, line `16057: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_check`
  - 0.3%, line `18767: _osc_tick(); if (_finished) return; if (!_finished) eval_p0();`
- **RV32I**: `eval_p0` 19% (was 9%), `eval` 16% (was 0%), `_settle_plain0` 9% (was 0%), `_coro_settle` 8% (was 11%), `_coro_check_triggers` 8% (was 0%)
  - 6.3%, line `377: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clo`
  - 5.3%, line `838: const bool _wait = _held || !_coro_quiet();`
  - 3.4%, line `269: _settle();`
- **PicoRV32**: `eval_p0` 21% (was 10%), `_settle_plain0` 17% (was 0%), `commit0` 14% (was 0%), `eval` 9% (was 0%), `_seq_group0_0` 8% (was 0%)
  - 9.6%, line `3725: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.4%, line `890: _coro_sched.call_after(_coro_now(), 5000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
  - 3.3%, line `3760: const bool _wait = _held || !_coro_quiet();`
- **Servant**: `_settle_plain0` 32%, `commit0` 13%, `eval_p0` 12%, `void Vt::_seq_group0_0<false>` 12%, `eval` 7%
  - 9.1%, line `2701: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.1%, line `969: _coro_sched.call_after(_coro_now(), 31ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _cl`
  - 1.9%, line `844: if (!_coro_sched.busy) {`
- **VeeR-EH1**: `void vsim_rt::mark_changed<Vt::NbaRegs0, 1428ul, 1441ul>` 10%, `_settle_part18` 4%, `_settle_part30` 4%, `library (library)` 3%, `_settle_part58` 3%
  - 1.1%, line `46259: s22352_dec_csr_rddata_d = static_cast<uint32_t>(((static_cast<uint64_t>((((static_cast<uint64_t>(static`
  - 1.0%, line `65282: N0.s26546_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a26545_mem, static_cast<ui`
  - 0.4%, line `39485: s15660_din_new = static_cast<uint8_t>((((~static_cast<uint64_t>(s15248_stbuf_reset_2)) & 0x1ULL) & ((st`
- **XuanTie-E902**: `void vsim_rt::mark_changed<Vt::NbaRegs0, 931ul, 801ul>` 7%, `eval_p0` 6%, `_settle_part0` 5%, `_settle_part18` 5%, `_settle_part30` 4%
  - 0.7%, line `5953: _settle();`
  - 0.6%, line `102450: N0.s11394_PortADataOut = static_cast<uint8_t>(vsim_ard(a11393_mem, static_cast<int64_t>(static_cast<ui`
  - 0.5%, line `92309: if (_levels == prev_e0) break;`
- **AES**: `_settle_plain0` 17%, `eval_p0` 15%, `commit0` 13%, `_settle_part0` 10%, `_seq_group0_0` 6%
  - 8.4%, line `3430: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 7.2%, line `3466: if (t2) { _seq_group0_0(); }`
  - 2.3%, line `3708: if (_finishing) _finished = true;`
- **SHA256**: `eval_p0` 34%, `_settle_plain0` 21%, `commit0` 18%, `_settle_after` 8%, `_osc_tick` 5%
  - 14.6%, line `2380: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.7%, line `2143: _choose_version();`
  - 2.5%, line `2392: const bool t0 = _wait_pc0 == 0ULL && ((!c0 && _wait_last0));`
- **ChaCha20**: `_settle_plain0` 36%, `eval_p0` 30%, `_settle_after` 6%, `void Vt::_seq_group0_0<false>` 4%, `int exercise<Vt>` 4%
  - 18.9%, line `3199: commit0();`
  - 3.7%, line `2975: _choose_version();`
  - 2.2%, line `2164: s112_block_state = vsim_rt::Wide<512>::zero().put_u64(0, 32, static_cast<uint64_t>(a111_lsb_block_state[`
- **CVFPU**: `_settle_plain0` 28%, `_settle_plain3` 16%, `_settle_plain4` 5%, `_settle_plain2` 4%, `_sva_tick` 4%
  - 1.4%, line `29658: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 0.6%, line `2540: N0.s59_a = static_cast<uint64_t>(fn78_step(static_cast<uint64_t>(R0.s59_a)));`
  - 0.6%, line `27811: s95_result_o = static_cast<uint64_t>((s124_data_nodes_0).extract_u64(13, 64));`
- **JPEG**: `eval_p0` 26%, `_settle_plain0` 18%, `commit0` 14%, `_settle_plain1` 8%, `void Vt::_seq_group0_3<false>` 6%
  - 6.6%, line `12784: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.5%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 2.1%, line `80: bool empty() const { return first >= end; }`
- **SDRAM**: `_settle_plain0` 22%, `eval_p0` 18%, `commit0` 9%, `void Vt::_seq_group0_1<false>` 8%, `void Vt::_seq_group0_75<false>` 8%
  - 5.3%, line `1406: for (const Nba& w : q_a252_mem) a252_mem[w.idx] = static_cast<uint16_t>((static_cast<uint64_t>(a252_mem[`
  - 3.9%, line `1177: _choose_version();`
  - 3.8%, line `2007: R0.s258_stage = static_cast<uint16_t>(((static_cast<uint64_t>(s260_read) != 0) ? vsim_ard(a252_mem, stat`
- **Ethernet10G**: `_settle_part0` 18%, `eval_p0` 15%, `commit0` 13%, `eval` 11%, `_settle_after` 4%
  - 5.7%, line `5976: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.2%, line `2221: _coro_sched.call_after(_coro_now(), 25000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this,`
  - 2.2%, line `4720: s1241_full = static_cast<uint8_t>(static_cast<uint64_t>(static_cast<uint64_t>(R0.s1147_wr_ptr_gray_reg) `
- **ModExp**: `eval_p0` 32%, `_settle_plain0` 17%, `void Vt::_seq_group0_0<false>` 17%, `add_carry` 10%, `_osc_tick` 4%
  - 15.7%, line `859: commit0();`
  - 11.2%, line `645: s26_plus_b = (R0.s25_acc + (((R0.s28_shift).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uin`
  - 7.8%, line `646: s27_plus_n = (s26_plus_b + (((s26_plus_b).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uint3`
- **NoC-8x8**: `_shared0` 37%, `_settle_plain0` 21%, `commit0` 7%, `_seq_group0_0` 2%, `_seq_group0_2` 2%
  - 2.0%, line `40: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
  - 0.3%, line `91989: if ((static_cast<uint64_t>((static_cast<uint64_t>(s4433_get) != 0) && (static_cast<uint64_t>(!(static_c`
  - 0.2%, line `91165: if ((static_cast<uint64_t>((static_cast<uint64_t>(s3914_put) != 0) && (static_cast<uint64_t>(!(static_c`
- **AXI-Crossbar**: `vsim_rt::Wide<96u> vsim_rt::Wide<768u>::extract<96u>` 5%, `eval_p0` 4%, `void vsim_rt::Wide<1953u>::set_wide<74u>` 4%, `_settle_part30` 3%, `_settle_part23` 3%
  - 1.3%, line `336: uint64_t rest = to[0] & below(off);`
  - 0.4%, line `339: if (off + tail <= 64) to[n - 1] = (to[n - 1] & ~below(off + tail)) | rest;`
  - 0.4%, line `304: template <unsigned OB> Wide<OB> extract(int64_t lo) const { Wide<OB> r;`
- **biRISC-V**: `_settle_plain0` 43%, `commit0` 9%, `eval_p0` 7%, `_seq_group0_167` 5%, `seq82` 5%
  - 2.7%, line `11791: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.5%, line `8449: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
  - 0.9%, line `8475: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
- **Ibex**: `_settle_plain2` 37%, `_settle_plain1` 23%, `eval_p0` 11%, `_settle_plain0` 6%, `void Vt::_seq_group0_0<false>` 4%
  - 2.7%, line `17453: _settle_plain3(_moved);`
  - 1.3%, line `17460: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_check`
  - 1.0%, line `18210: const bool t2 = (((_rose & 0x2ULL) | (_fell & 0x4ULL)) != 0);`
- **HummingbirdV2-E203**: `_sva_tick` 16%, `eval_p0` 14%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 1163ul, 780ul>` 9%, `library (library)` 5%, `_settle_part52` 4%
  - 2.6%, line `137154: const uint64_t _levels = static_cast<uint64_t>(c0) | static_cast<uint64_t>(c1) << 1 | static_cast<uint`
  - 0.6%, line `16422: _coro_check_triggers();`
  - 0.5%, line `122249: { const auto _t82554 = (((vsim_rt::rep_u64<85>(static_cast<uint64_t>(static_cast<uint8_t>(static_cast<`
- **VeeR-EL2**: `void vsim_rt::mark_changed<Vt::NbaRegs0, 2266ul, 1309ul>` 8%, `_settle_part26` 6%, `_settle_part43` 4%, `library (library)` 4%, `_settle_part20` 3%
  - 2.0%, line `38072: N0.s41844_rdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a41863_mem, static_cast<uint`
  - 0.7%, line `517: else return std::less<K>{}(x, y);`
  - 0.3%, line `57409: void _settle_part21() {`
- **VeeR-EH2**: `void vsim_rt::mark_changed<Vt::NbaRegs0, 4241ul, 4165ul>` 7%, `_settle_part108` 6%, `_settle_part111` 3%, `_settle_after` 3%, `library (library)` 3%
  - 1.4%, line `184780: N0.s73490_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a73489_mem, static_cast<u`
  - 0.6%, line `169657: const uint64_t _levels = static_cast<uint64_t>(c0) | static_cast<uint64_t>(c1) << 1 | static_cast<uint`
  - 0.4%, line `517: else return std::less<K>{}(x, y);`
- **XuanTie-E906**: `void vsim_rt::mark_changed<Vt::NbaRegs0, 2748ul, 2335ul>` 5%, `eval_p0` 5%, `_settle_after` 4%, `_settle_part2` 3%, `library (library)` 3%
  - 0.6%, line `274846: if (!_finished) { for (unsigned _dl = 0; _dl < 1000000u && !_finished; ++_dl) {`
  - 0.4%, line `222840: if (_run[114]) _settle_part114();`
  - 0.4%, line `64525: if ((_t116210 == 0x1ULL)) {`
- **XuanTie-C906**: `eval_p0` 31%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 4429ul, 2946ul>` 3%, `_settle_after` 3%, `library (library)` 2%, `_seq_group0_362` 2%
  - 1.7%, line `261916: if (!(t0 || t1 || t2 || t3 || t4 || t5 || t6 || t7 || t8 || t9 || t10 || t11 || t12 || t13 || t14 || t`
  - 1.1%, line `261774: const bool t193 = (((_fell & 0x8ULL) | (_rosew3 & 0x1ULL)) != 0);`
  - 1.1%, line `306711: N0.s25027_PortADataOut = static_cast<uint8_t>(vsim_ard(a25026_mem, static_cast<int64_t>(static_cast<ui`
- **Vortex**: `eval_p0` 10%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 1191ul, 932ul>` 4%, `library (library)` 4%, `_settle_part48` 3%, `_settle_part47` 2%
  - 0.3%, line `52438: s6162_rdata_w = ((static_cast<uint64_t>((static_cast<uint64_t>(R0.s6152_prev_write) != 0) && (static_ca`
  - 0.2%, line `173822: const uint64_t _levelsw3 = static_cast<uint64_t>(c192) | static_cast<uint64_t>(c193) << 1 | static_cas`
  - 0.2%, line `302: uint64_t get64(int64_t pos) const { if (pos < 0) return (-pos >= 64) ? 0ULL : (w[0] << static_cast<unsign`
- **OpenPiton**: `_comb_part0_141` 4%, `vsim_rt::Wide<364u> vsim_rt::Wide<2912u>::extract<364u>` 3%, `library (library)` 2%, `eval_p0` 2%, `_comb_part0_63` 2%
  - 1.2%, line `99338: s18462_in_tmp.set_u64(_t91004, 1, ((0x1ULL != 0) ? (s18456_in_i).bit((int64_t{_i91003} * -1 + 108)) : (`
  - 1.0%, line `302: uint64_t get64(int64_t pos) const { if (pos < 0) return (-pos >= 64) ? 0ULL : (w[0] << static_cast<unsign`
  - 0.6%, line `304: template <unsigned OB> Wide<OB> extract(int64_t lo) const { Wide<OB> r;`
- **XuanTie-C910**: `eval_p0` 5%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 34117ul, 28362ul>` 5%, `_settle_after` 3%, `library (library)` 2%, `commit0` 1%
  - 0.4%, line `40: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
  - 0.2%, line `2083690: if (!(t0 || t1 || t2 || t3 || t4 || t5 || t6 || t7 || t8 || t9 || t10 || t11 || t12 || t13 || t14 || `
  - 0.1%, line `2462652: N0.s432801_PortADataOut = static_cast<uint8_t>(vsim_ard(a432800_mem, static_cast<int64_t>(static_cast`
- **XiangShan**: `library (library)` 2%, `void vsim_rt::mark_changed<Vt::NbaRegs0, 55986ul, 18317ul>` 2%, `vsim_rt::differing_bytes` 1%, `_sense0_9` 1%, `_settle_part398` 0%
  - 0.7%, line `219: uint64_t bit(int64_t i) const { return (i >= 0 && i < static_cast<int64_t>(Bits)) ? ((w[i >> 6] >> (i & 6`
  - 0.5%, line `318: r.w[wi] = (r.w[wi] & ~(m << off)) | (v << off);`
  - 0.4%, line `925811: s166395_io_out = static_cast<uint16_t>((static_cast<uint64_t>(((static_cast<uint64_t>(R0.s166396_age_0`

## Uncertain timings

- FIR-direct: Windows was 44% busy before the runs, Windows was 27% busy after the runs, Windows was up to 63% busy between the runs
- FIR-bank: Windows was 27% busy before the runs, Windows was up to 46% busy between the runs, VeloSim's runs went from 3.68M to 5.19M
- FFT-stream: Windows was 28% busy before the runs, Windows was 33% busy after the runs, Windows was up to 26% busy between the runs
- FFT-parallel: Windows was 16% busy before the runs, Windows was up to 24% busy between the runs
- RV32I: Windows was 17% busy before the runs, Windows was up to 25% busy between the runs
- PicoRV32: Windows was 19% busy before the runs, Windows was 22% busy after the runs, Windows was up to 55% busy between the runs
- Servant: Windows was 20% busy before the runs, Windows was up to 23% busy between the runs
- VeeR-EH1: Windows was 17% busy before the runs, Windows was 33% busy after the runs, Windows was up to 26% busy between the runs
- XuanTie-E902: Windows was up to 25% busy between the runs
- AES: Windows was 16% busy before the runs, Windows was 16% busy after the runs, Windows was up to 24% busy between the runs
- SHA256: Windows was 23% busy before the runs, Windows was 21% busy after the runs, Windows was up to 25% busy between the runs
- ChaCha20: Windows was 20% busy before the runs, Windows was 33% busy after the runs, Windows was up to 26% busy between the runs
- CVFPU: Windows was 19% busy before the runs, Windows was 24% busy after the runs, Windows was up to 21% busy between the runs
- JPEG: Windows was 23% busy before the runs, Windows was 27% busy after the runs, Windows was up to 28% busy between the runs
- SDRAM: Windows was 22% busy after the runs, Windows was up to 40% busy between the runs
- Ethernet10G: Windows was 22% busy before the runs, Windows was 22% busy after the runs, Windows was up to 33% busy between the runs
- ModExp: Windows was 17% busy before the runs, Windows was 19% busy after the runs, Windows was up to 30% busy between the runs
- NoC-8x8: Windows was 20% busy before the runs, Windows was 18% busy after the runs, Windows was up to 30% busy between the runs
- AXI-Crossbar: Windows was 30% busy after the runs, Windows was up to 25% busy between the runs
- biRISC-V: Windows was 20% busy before the runs, Windows was up to 32% busy between the runs
- Ibex: Windows was 30% busy before the runs, Windows was 31% busy after the runs, Windows was up to 69% busy between the runs, VeloSim's runs went from 1.69M to 2.59M, Verilator's runs went from 1.49M to 1.92M
- HummingbirdV2-E203: Windows was 38% busy before the runs, Windows was 27% busy after the runs, Windows was up to 46% busy between the runs, Verilator's runs went from 295.8K to 483.6K
- VeeR-EL2: Windows was 29% busy before the runs, Windows was 20% busy after the runs, Windows was up to 55% busy between the runs, Verilator's runs went from 72.0K to 114.0K
- VeeR-EH2: Windows was 38% busy before the runs, Windows was 29% busy after the runs, Windows was up to 66% busy between the runs, VeloSim's runs went from 52.2K to 63.1K, Verilator's runs went from 36.3K to 48.0K
- XuanTie-E906: Windows was 61% busy before the runs, Windows was 40% busy after the runs, Windows was up to 60% busy between the runs, VeloSim's runs went from 54.6K to 78.3K, Verilator's runs went from 81.9K to 111.2K
- XuanTie-C906: Windows was 91% busy before the runs, Windows was 96% busy after the runs, Windows was up to 91% busy between the runs, Verilator's runs went from 25.9K to 30.7K
- Vortex: Windows was 39% busy before the runs, Windows was 100% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 4.9K to 9.1K, Verilator's runs went from 15.4K to 43.7K
- OpenPiton: Windows was 26% busy before the runs, Windows was 28% busy after the runs, Windows was up to 37% busy between the runs, Verilator's runs went from 58.9K to 75.9K
- XuanTie-C910: Windows was 28% busy before the runs, Windows was 87% busy after the runs, Windows was up to 99% busy between the runs, VeloSim's runs went from 499 to 2.8K, Verilator's runs went from 380 to 3.6K
- XiangShan: Windows was 60% busy before the runs, Windows was 47% busy after the runs, Windows was up to 91% busy between the runs, VeloSim's runs went from 217 to 549, Verilator's runs went from 1.4K to 2.9K
