# Speed run 2026-12-27

VeloSim `7ee7cb92cd`, front end `b5d79d4261`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.05 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| HammerBlade | amoadd | 126.6K | 50.0K | 2.5x slower (uncertain) | +1% | skipped | same |
| XiangShan | cmark | 5.1K | 4.6K | 1.1x slower (uncertain) | +47% | skipped | not compared |
| AXI-Crossbar | random bursts, 8 masters, 8 memories | 295.5K | 269.6K | 1.1x slower (uncertain) | +2% | skipped | same |
| Servant | cmark | 2.86M | 3.12M | 1.09x faster (uncertain) | +193% | skipped | same |
| XuanTie-E906 | cmark | 127.1K | 144.7K | 1.14x faster (uncertain) | +8% | skipped | same as Verilator -O0 |
| XuanTie-C906 | cmark | 58.0K | 69.5K | 1.20x faster (uncertain) | +1% | skipped | same |
| OpenPiton | dhry | 81.0K | 97.5K | 1.20x faster (uncertain) | +0% | skipped | same |
| CVFPU | random double and single precision operations | 869.0K | 1.08M | 1.24x faster (uncertain) | +8% | skipped | same |
| Ibex | sorting, CRC, matrices, primes | 2.19M | 2.90M | 1.32x faster (uncertain) | +2% | skipped | same |
| Vortex | sgemm | 85.3K | 114.3K | 1.34x faster (uncertain) | +4% | skipped | same |
| HummingbirdV2-E203 | cmark | 526.0K | 709.3K | 1.35x faster (uncertain) | +3% | skipped | same as Verilator -O0 |
| NoC-8x8 | random flits through 64 routers | 49.3K | 66.9K | 1.36x faster (uncertain) | +5% | skipped | same |
| VeeR-EH1 | cmark | 186.0K | 258.1K | 1.39x faster (uncertain) | +199% | skipped | same |
| XuanTie-E902 | cmark | 344.6K | 484.5K | 1.41x faster (uncertain) | +65% | skipped | same as Verilator -O0 |
| PicoRV32 | Dhrystone | 3.90M | 5.53M | 1.42x faster (uncertain) | +209% | skipped | same |
| FFT-parallel | 64 points, 1 block per clock | 497.6K | 713.6K | 1.43x faster (uncertain) | +16% | skipped | same |
| VeeR-EL2 | cmark | 118.9K | 176.7K | 1.49x faster (uncertain) | +4% | skipped | same |
| biRISC-V | sorting, CRC, matrices, primes | 1.16M | 1.77M | 1.53x faster (uncertain) | +2% | skipped | same |
| VeeR-EH2 | cmark | 53.6K | 82.6K | 1.54x faster (uncertain) | +5% | skipped | same |
| JPEG | decodes a 256 x 192 picture | 1.88M | 2.90M | 1.54x faster (uncertain) | +106% | skipped | same |
| FFT-stream | 1024 points, 1 sample per clock | 3.67M | 6.15M | 1.67x faster (uncertain) | +166% | skipped | same |
| RV32I | Fibonacci loop | 4.58M | 7.91M | 1.73x faster (uncertain) | +32% | skipped | same |
| Ethernet10G | random packets, two clocks | 1.56M | 2.76M | 1.77x faster (uncertain) | +169% | skipped | same |
| FIR-bank | 32 taps, 16 channels | 2.83M | 5.31M | 1.88x faster (uncertain) | +149% | skipped | same |
| Caliptra | sha3 | 989 | 1.9K | 1.95x faster (uncertain) | first time | skipped | same |
| AES | encrypts and decrypts blocks | 3.07M | 6.67M | 2.17x faster (uncertain) | +98% | skipped | same |
| OpenTitan | cmark | 10.0K | 23.8K | 2.37x faster (uncertain) | +4% | skipped | differ |
| ChaCha20 | key stream blocks | 4.55M | 11.14M | 2.45x faster (uncertain) | +145% | skipped | same |
| SDRAM | random bursts | 3.85M | 9.52M | 2.47x faster (uncertain) | +166% | skipped | same |
| SHA256 | hashes blocks | 4.90M | 12.95M | 2.64x faster (uncertain) | +123% | skipped | same |
| ModExp | 1,024-bit exponentiations | 2.95M | 11.40M | 3.86x faster (uncertain) | +26% | skipped | same |
| FIR-direct | 64 taps, 1 channel | 4.12M | 17.28M | 4.20x faster (uncertain) | +133% | skipped | same |
| NVDLA | conv | 1.4K | 8.9K | 6.51x faster (uncertain) | +0% | skipped | differ |

## Slower than the last time

- **FFT-parallel**: 1.43 of Verilator's speed, 1.75 the last time
- **FIR-direct**: 4.20 of Verilator's speed, 4.81 the last time
- **AES**: 2.17 of Verilator's speed, 2.47 the last time
- **Ethernet10G**: 1.77 of Verilator's speed, 1.94 the last time
- **JPEG**: 1.54 of Verilator's speed, 1.67 the last time

## Where VeloSim is behind, worst first

- **HammerBlade**, 0.39 of Verilator's speed. Functions: `_settle_after` 8%, `eval_p0` 4%, `_settle_part245` 3%
  - 0.4%, line `33642: }`
  - 0.4%, line `42846: }`
  - 0.4%, line `363821: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | _run[251] | _run[252] | _run[253] | _run[254] | _run[255] | _run[256] | _run[257] | _run[258] | _run[259] | _run[260] | _run[261] | _run[2`
  - 0.4%, line `380060: const bool t3 = (((_rose & 0x4ULL)) != 0);`
  - 0.4%, line `45423: ++_sva_pass_count;`
  - 0.3%, line `386410: if ((vsim_bit(static_cast<uint64_t>(s11176_clear_combined), (int64_t{_i348879})) != 0)) {`
- **XiangShan**, 0.91 of Verilator's speed. Functions: `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 10%, `vsim_rt::differing_bytes` 5%, `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 4%
  - 0.4%, line `1377547: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (static_cast<uint64_t>(s79266_data_next_1) << 1) | (static_cast<uint64_t>(s79267_data_next_2) << 2) | (static_cast<uint64_t>(s79268_data_next_3) `
  - 0.2%, line `1538741: _now255702_ = static_cast<uint64_t>((static_cast<uint64_t>(((((static_cast<uint64_t>(R0.s58634_outputEntries_1_bits_inst) >> 30) & 1ULL) | (((static_cast<uint64_t>(R0.s58634_outputEntries_1_bits_inst) >> 29) & 1ULL) << 1) | (((static_cast<u`
  - 0.2%, line `95078: static inline uint64_t vsim_shr(uint64_t a, uint64_t s) { return s >= 64u ? 0ULL : (a >> s); }`
  - 0.2%, line `835223: s255424_cs_selImm = static_cast<uint8_t>((static_cast<uint64_t>(((static_cast<uint64_t>((static_cast<uint64_t>(s255419__cs_decoder_decoded_andMatrixOutputs_T_237) == 0xfffffULL)) | (static_cast<uint64_t>((static_cast<uint64_t>(s255418__cs_d`
  - 0.2%, line `1538837: _now275001_ = static_cast<uint8_t>(((static_cast<uint64_t>((static_cast<uint64_t>(s275160__GEN_0) != 0)) != 0) ? (static_cast<uint64_t>(s275158_read_by_0_1) & static_cast<uint64_t>(R0.s274715_r_strict)) : ((static_cast<uint64_t>(s275161__io`
  - 0.2%, line `1681999: if (((static_cast<uint64_t>(s319901_enable_1) & static_cast<uint64_t>(static_cast<uint64_t>(R0.s319462_bufferTimer_1) == 0x0ULL)) != 0)) {`
- **AXI-Crossbar**, 0.91 of Verilator's speed. Functions: `eval_p0` 9%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6%, `_settle_part27` 5%
  - 0.5%, line `79931: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.5%, line `80445: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x400ULL)) != 0)) { try { seq742(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.5%, line `80451: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10000ULL)) != 0)) { try { seq751(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.4%, line `73681: if (_run[15]) _settle_part15();`
  - 0.4%, line `80441: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x40ULL)) != 0)) { try { seq736(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.4%, line `80443: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x100ULL)) != 0)) { try { seq739(); } catch (const ModelExit&) { if (_finished) throw; } }`

## Notes

- NVDLA waveforms: verilate: stopped after 900 s
- OpenTitan waveforms: 0 chip_sim_tb.u_dut.top_earlgrey.spi_device_passthrough_req [12:0] 0010100000001 != 0010100000000 (not compared with Verilator -O0: compile: no time left tonight)

## Failures

- **BlackParrot**: check: 5420 cycles, Verilator 5481

## Waveform tools

- FIR-direct (1.1 MB): wavetools same in 0.04 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- FIR-bank (83.9 MB): wavetools same in 0.84 s, WaveForge same in 0.23 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-stream (11.5 MB): wavetools same in 0.19 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-parallel (242.1 MB): wavetools same in 2.67 s, WaveForge same in 0.92 s. Values written twice at one time: VeloSim 0, Verilator 0
- RV32I (3.4 MB): wavetools same in 0.07 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- PicoRV32 (2.9 MB): wavetools same in 0.06 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- Servant (1.6 MB): wavetools same in 0.09 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH1 (26.1 MB): wavetools same in 1.01 s, WaveForge same in 0.33 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E902 (59.8 MB): wavetools same in 1.49 s, WaveForge same in 0.50 s. Values written twice at one time: VeloSim 0, Verilator 0
- AES (4.8 MB): wavetools same in 0.07 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- SHA256 (7.7 MB): wavetools same in 0.13 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- ChaCha20 (22.0 MB): wavetools same in 0.26 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- CVFPU (78.8 MB): wavetools same in 0.80 s, WaveForge same in 0.19 s. Values written twice at one time: VeloSim 0, Verilator 0
- JPEG (3.2 MB): wavetools same in 0.08 s, WaveForge same in 0.03 s. Values written twice at one time: VeloSim 0, Verilator 0
- SDRAM (0.2 MB): wavetools same in 0.04 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ethernet10G (12.9 MB): wavetools same in 0.20 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- ModExp (20.7 MB): wavetools same in 0.16 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- NoC-8x8 (170.2 MB): wavetools same in 1.65 s, WaveForge same in 0.68 s. Values written twice at one time: VeloSim 0, Verilator 0
- AXI-Crossbar (325.9 MB): wavetools same in 2.45 s, WaveForge same in 0.74 s. Values written twice at one time: VeloSim 0, Verilator 0
- biRISC-V (10.6 MB): wavetools same in 0.17 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ibex (13.1 MB): wavetools same in 0.20 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- HummingbirdV2-E203 (3.8 MB): wavetools same in 0.49 s, WaveForge same in 0.28 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EL2 (62.2 MB): wavetools same in 2.92 s, WaveForge same in 0.69 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH2 (152.3 MB): wavetools same in 5.73 s, WaveForge same in 1.69 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E906 (98.6 MB): wavetools same in 5.92 s, WaveForge same in 1.96 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C906 (17.5 MB): wavetools same in 1.58 s, WaveForge same in 0.58 s. Values written twice at one time: VeloSim 0, Verilator 0
- Vortex (26.1 MB): wavetools same in 0.46 s, WaveForge same in 0.19 s. Values written twice at one time: VeloSim 0, Verilator 0
- Caliptra (103.5 MB): wavetools same in 6.59 s, WaveForge same in 2.15 s. Values written twice at one time: VeloSim 0, Verilator 0
- HammerBlade (82.6 MB): wavetools same in 1.39 s, WaveForge same in 0.60 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenPiton (24.5 MB): wavetools same in 0.99 s, WaveForge same in 0.43 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenTitan (164.6 MB): wavetools differ in 9.95 s, WaveForge differ in 4.94 s. Values written twice at one time: VeloSim 0, Verilator 0

## VeloSim's hot spots

- **FIR-direct**: `eval_p0` 34% (was 33%), `_settle_plain0` 28% (was 23%), `_settle_after` 7% (was 12%), `_osc_tick` 7% (was 5%), `seq0` 5% (was 6%)
  - 29.8%, line `414: _settle_plain(_moved);`
  - 10.4%, line `604: commit0();`
  - 4.6%, line `407: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_checks(`
- **FIR-bank**: `commit0` 23% (was 22%), `eval_p0` 8% (was 11%), `_settle_plain0` 6% (was 4%), `seq16` 4% (was 4%), `seq18` 4% (was 0%)
  - 15.8%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 13.7%, line `66: void put(int64_t i, uint64_t v) { next[static_cast<size_t>(i)] = static_cast<T>(v); }`
  - 4.7%, line `91: first = N;`
- **FFT-stream**: `void Vt::_seq_group0_0<false>` 27% (was 27%), `_settle_plain0` 27% (was 27%), `commit0` 20% (was 19%), `eval_p0` 7% (was 8%), `_settle_after` 3% (was 3%)
  - 3.4%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 2.5%, line `91: first = N;`
  - 1.9%, line `80: bool empty() const { return first >= end; }`
- **FFT-parallel**: `_settle_plain0` 73% (was 74%), `seq0` 7% (was 7%), `eval_p0` 7% (was 8%), `library (library)` 7% (was 5%), `int exercise<Vt>` 1% (was 1%)
  - 1.7%, line `4058: q_a20_r.put(int64_t{304}, static_cast<uint64_t>(s2195_sr));`
  - 0.4%, line `17634: try { seq180(); } catch (const ModelExit&) { if (_finished) throw; }`
  - 0.4%, line `17632: try { seq178(); } catch (const ModelExit&) { if (_finished) throw; }`
- **RV32I**: `eval_p0` 19% (was 18%), `eval` 15% (was 15%), `_settle_plain0` 9% (was 14%), `_coro_check_triggers` 8% (was 10%), `void Vt::_seq_group0_0<false>` 5% (was 6%)
  - 6.5%, line `400: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clo`
  - 5.3%, line `862: const bool _wait = _held || !_coro_quiet();`
  - 3.1%, line `288: _settle();`
- **PicoRV32**: `_settle_plain0` 18% (was 17%), `eval_p0` 18% (was 19%), `commit0` 16% (was 12%), `eval` 12% (was 10%), `_seq_group0_0` 9% (was 8%)
  - 11.0%, line `3693: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.7%, line `933: _coro_sched.call_after(_coro_now(), 5000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
  - 3.1%, line `3694: if (!q_a4_memory.empty()) {`
- **Servant**: `_settle_plain0` 33% (was 20%), `commit0` 14% (was 19%), `eval_p0` 10% (was 12%), `void Vt::_seq_group0_0<false>` 8% (was 6%), `_coro_settle` 7% (was 6%)
  - 8.4%, line `2690: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.3%, line `2691: if (!q_a64_mem.empty()) {`
  - 2.1%, line `1016: _coro_sched.call_after(_coro_now(), 31ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
- **VeeR-EH1**: `mark_readers<unsigned short, 3776UL, 1426UL, 1430UL>` 6% (was 5%), `_settle_part27` 5% (was 5%), `_settle_part21` 4% (was 3%), `_settle_part10` 4% (was 4%), `_settle_part19` 4% (was 3%)
  - 1.4%, line `69966: N0.s26546_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a26545_mem, static_cast<ui`
  - 0.6%, line `41823: s19549_gpr_in.set_u64(_t27247, 32, ((((vsim_bit(static_cast<uint64_t>(s19550_w0v), (((int64_t{_i27231})`
  - 0.6%, line `333: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
- **XuanTie-E902**: `eval_p0` 7% (was 9%), `_settle_part0` 6% (was 6%), `_settle_part15` 6% (was 6%), `_settle_part26` 5% (was 4%), `_settle_part19` 5% (was 3%)
  - 0.8%, line `91757: const uint64_t _levels = static_cast<uint64_t>(c0) | static_cast<uint64_t>(c1) << 1 | static_cast<uint6`
  - 0.6%, line `6740: _coro_sched.call_after(_coro_now(), 50ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
  - 0.5%, line `86177: { const uint64_t _new = -static_cast<uint64_t>((!(_was12339 == s12339_pre_clk_en) | !(_was12340 == s123`
- **AES**: `eval_p0` 16% (was 18%), `_settle_plain0` 16% (was 23%), `commit0` 14% (was 10%), `_settle_part0` 10% (was 7%), `_settle_after` 7% (was 6%)
  - 10.3%, line `3417: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 5.5%, line `3453: if (t2) { _seq_group0_0(); }`
  - 2.3%, line `3178: _choose_version();`
- **SHA256**: `eval_p0` 29% (was 28%), `_settle_plain0` 23% (was 24%), `commit0` 22% (was 20%), `_settle_after` 8% (was 6%), `seq1` 4% (was 4%)
  - 14.6%, line `2388: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.7%, line `2185: _choose_version();`
  - 3.3%, line `80: bool empty() const { return first >= end; }`
- **ChaCha20**: `_settle_plain0` 38% (was 37%), `eval_p0` 31% (was 30%), `_settle_after` 6% (was 6%), `commit0` 4% (was 4%), `void Vt::_seq_group0_0<false>` 4% (was 5%)
  - 20.5%, line `3231: commit0();`
  - 3.6%, line `3017: _choose_version();`
  - 2.2%, line `2206: s112_block_state = vsim_rt::Wide<512>::zero().put_u64(0, 32, static_cast<uint64_t>(a111_lsb_block_state[`
- **CVFPU**: `_settle_plain0` 36% (was 37%), `_settle_plain1` 25% (was 22%), `_settle_plain2` 6% (was 6%), `eval_p0` 4% (was 3%), `_settle_plain3` 4% (was 4%)
  - 1.1%, line `24794: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 0.9%, line `25843: _osc_tick(); if (_finished) return; _sva_tick(); if (!_finished) eval_p0(); if (!_finished) _sva_observ`
  - 0.8%, line `15980: s631_sum_shifted = ((vsim_rt::Wide<163>::zero().put_wide(0, (s594_sum_0)).put_u64(109, 54, static_cast<`
- **JPEG**: `eval_p0` 25% (was 21%), `_settle_plain0` 17% (was 17%), `commit0` 16% (was 14%), `_settle_plain1` 8% (was 8%), `void Vt::_seq_group0_3<false>` 7% (was 11%)
  - 6.7%, line `11864: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.7%, line `80: bool empty() const { return first >= end; }`
  - 2.2%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
- **SDRAM**: `_settle_plain0` 22% (was 24%), `eval_p0` 19% (was 15%), `void Vt::_seq_group0_1<false>` 9% (was 8%), `commit0` 8% (was 10%), `void Vt::_seq_group0_75<false>` 7% (was 9%)
  - 5.0%, line `1416: for (const Nba& w : q_a252_mem) a252_mem[w.idx] = static_cast<uint16_t>((static_cast<uint64_t>(a252_mem[`
  - 4.2%, line `1408: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.3%, line `1206: _choose_version();`
- **Ethernet10G**: `eval_p0` 15% (was 16%), `_settle_plain0` 15% (was 13%), `commit0` 13% (was 10%), `eval` 12% (was 14%), `seq0` 5% (was 4%)
  - 6.8%, line `5569: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.9%, line `2250: _coro_sched.call_after(_coro_now(), 25000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this,`
  - 2.3%, line `2259: _coro_sched.call_after(_coro_now(), 32000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_1(); }, this,`
- **ModExp**: `eval_p0` 34% (was 32%), `_settle_plain0` 19% (was 16%), `void Vt::_seq_group0_0<false>` 17% (was 13%), `add_carry` 8% (was 7%), `_settle_after` 5% (was 14%)
  - 16.2%, line `913: commit0();`
  - 10.7%, line `687: s26_plus_b = (R0.s25_acc + (((R0.s28_shift).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uin`
  - 9.4%, line `688: s27_plus_n = (s26_plus_b + (((s26_plus_b).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uint3`
- **NoC-8x8**: `_shared0` 28% (was 29%), `_settle_plain0` 20% (was 17%), `commit0` 13% (was 12%), `_clocked14` 1% (was 0%), `library (library)` 1% (was 1%)
  - 2.1%, line `40: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
  - 0.6%, line `23634: v17 = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(v1), static_cast<int64_t>(vsim_sex`
  - 0.4%, line `23708: v18 = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(v1), static_cast<int64_t>(vsim_sex`
- **AXI-Crossbar**: `eval_p0` 9% (was 8%), `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6% (was 6%), `_settle_part27` 5% (was 4%), `_settle_after` 4% (was 4%), `commit0` 3% (was 0%)
  - 0.5%, line `79931: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.5%, line `80445: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x400ULL)) != 0)) { try { seq742(); } catch (const ModelExit&`
  - 0.5%, line `80451: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10000ULL)) != 0)) { try { seq751(); } catch (const ModelExi`
- **biRISC-V**: `_settle_plain0` 34% (was 38%), `commit0` 11% (was 9%), `eval_p0` 8% (was 7%), `void Vt::_seq_group0_83<false>` 6% (was 5%), `_seq_group0_167` 5% (was 5%)
  - 3.2%, line `11519: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.6%, line `8237: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
  - 1.3%, line `8721: s1059_exec_o = static_cast<uint8_t>(static_cast<uint64_t>((static_cast<uint64_t>((static_cast<uint64_t>(`
- **Ibex**: `_settle_plain2` 33% (was 40%), `_settle_plain1` 18% (was 16%), `eval_p0` 11% (was 10%), `_settle_plain0` 10% (was 9%), `void Vt::_seq_group0_0<false>` 5% (was 3%)
  - 1.7%, line `19693: _osc_tick(); if (_finished) return; if (!_finished) eval_p0();`
  - 0.9%, line `17541: _settle_plain(_moved);`
  - 0.9%, line `17534: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_check`
- **XiangShan**: `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 10% (was 0%), `vsim_rt::differing_bytes` 5% (was 4%), `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 4% (was 0%), `_clocked130` 3% (was 2%), `_clocked382` 2% (was 0%)
  - 0.4%, line `1377547: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1538741: _now255702_ = static_cast<uint64_t>((static_cast<uint64_t>(((((static_cast<uint64_t>(R0.s58634_output`
  - 0.2%, line `95078: static inline uint64_t vsim_shr(uint64_t a, uint64_t s) { return s >= 64u ? 0ULL : (a >> s); }`
- **HummingbirdV2-E203**: `_settle_part35` 9% (was 9%), `_settle_part38` 8% (was 7%), `_settle_part39` 8% (was 6%), `_settle_part37` 7% (was 5%), `_settle_part32` 7% (was 7%)
  - 1.0%, line `112953: { const auto _t82357 = (((vsim_rt::rep_u64<85>(static_cast<uint64_t>(static_cast<uint8_t>(static_cast<`
  - 0.7%, line `13704: if (_sva_edge0_ && _ctx->assertions().enabled(1u)) {`
  - 0.6%, line `13977: _coro_sched.call_after(_coro_now(), 2ULL, [](void* m) { static_cast<_Self*>(m)->_clock_1(); }, this, _c`
- **VeeR-EL2**: `_settle_part33` 4% (was 4%), `_settle_part5` 4% (was 0%), `mark_readers<unsigned short, 5312UL, 2260UL, 1481UL>` 4% (was 3%), `_settle_part4` 3% (was 4%), `_settle_part28` 3% (was 3%)
  - 1.9%, line `111465: N0.s41844_rdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a41863_mem, static_cast<uin`
  - 0.6%, line `10652: if (_cprev_0_e0 && !_cur_e0) _hit = true;`
  - 0.4%, line `554: else return std::less<K>{}(x, y);`
- **VeeR-EH2**: `_settle_part77` 7% (was 6%), `mark_readers<unsigned short, 9728UL, 4227UL, 4427UL>` 3% (was 4%), `_settle_part79` 3% (was 2%), `eval_p0` 3% (was 3%), `_settle_after` 2% (was 3%)
  - 0.6%, line `131231: s44328_gpr_in.set_u64(_t53969, 32, (((((vsim_bit(static_cast<uint64_t>(s44329_w0v), (((int64_t{_i53948`
  - 0.6%, line `203592: N0.s73490_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a73489_mem, static_cast<u`
  - 0.6%, line `136232: for (int32_t _i46080 = 0; _i46080 <= 127; _i46080 += 1) {`
- **XuanTie-E906**: `eval_p0` 8% (was 4%), `_settle_after` 5% (was 5%), `mark_readers<unsigned short, 4480UL, 2828UL, 4025UL>` 4% (was 4%), `_settle_part1` 3% (was 3%), `_settle_part2` 3% (was 2%)
  - 0.5%, line `242205: if (!(t0 || t1 || t2 || t3 || t4 || t5 || t6 || t7 || t8 || t9 || t10 || t11 || t12 || t13 || t14 || t`
  - 0.4%, line `19213: _settle();`
  - 0.3%, line `225279: if (_run[23]) _settle_part23();`
- **XuanTie-C906**: `_dispatch0_0` 4% (was 4%), `_settle_after` 4% (was 3%), `_settle_part113` 3% (was 3%), `mark_readers<unsigned short, 8832UL, 4532UL, 5528UL>` 2% (was 2%), `eval_p0` 2% (was 2%)
  - 0.3%, line `301067: if ((static_cast<uint64_t>(!(static_cast<uint64_t>(s38974_ciu_rst_b) != 0)) != 0)) {`
  - 0.3%, line `335163: N0.s49333_PortADataOut = static_cast<uint8_t>(vsim_ard(a49332_mem, static_cast<int64_t>(static_cast<ui`
  - 0.3%, line `28435: _coro_sched.call_after(_coro_now(), 50ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
- **Vortex**: `vsim_rt::differing_bytes` 4% (was 4%), `library (library)` 3% (was 3%), `snap0` 3% (was 4%), `_settle_after` 3% (was 3%), `operator` 2% (was 2%)
  - 1.2%, line `333: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.3%, line `135608: for (int _it = 0; _run[16] | _run[17] | _run[18] | _run[19] | _run[20] | _run[21] | _run[22] | _run[23`
  - 0.3%, line `177769: N0.s10132_out_pipe_result_q.set_u64(_t126881, 32, ((static_cast<uint64_t>(s10620_reg_ena) != 0) ? (R0.`
- **Caliptra**: `vsim_rt::VProcActiveGuard::VProcActiveGuard` 6%, `_settle_after` 5%, `commit0` 3%, `vsim_rt::differing_bytes` 2%, `_settle_part391` 2%
  - 0.8%, line `336: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.8%, line `1622761: for (int _it = 0; _run[227] | _run[228] | _run[229] | _run[230] | _run[231] | _run[232] | _run[233] |`
  - 0.6%, line `43: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
- **NVDLA**: `_settle_after` 15% (was 15%), `std::vector<unsigned int, std::allocator<unsigned int> >::_M_fill_assign` 7% (was 8%), `vsim_rt::differing_bytes` 6% (was 7%), `list_changes<true, Vt::NbaRegs0>` 5% (was 4%), `eval_p0` 4% (was 2%)
  - 1.6%, line `2634177: s33230_r0_dout_tmp.set_u64(_t708362, 1, ((((R0.s33229_collision_ff).bit(vsim_sext(static_cast<uint64_`
  - 1.1%, line `248: friend Wide operator~(const Wide& a) { Wide r; for (unsigned i = 0; i < Words; ++i) r.w[i] = ~a.w[i]; r.n`
  - 0.7%, line `2641049: s334081_r0_dout_tmp.set_u64(_t784427, 1, ((((R0.s334080_collision_ff).bit(vsim_sext(static_cast<uint6`
- **HammerBlade**: `_settle_after` 8% (was 8%), `eval_p0` 4% (was 5%), `_settle_part245` 3% (was 2%), `_settle_part244` 2% (was 2%), `commit0` 2% (was 1%)
  - 0.4%, line `33642: }`
  - 0.4%, line `42846: }`
  - 0.4%, line `363821: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | `
- **OpenPiton**: `commit0` 7% (was 6%), `_settle_after` 5% (was 5%), `_settle_part88` 5% (was 3%), `_settle_part87` 4% (was 5%), `library (library)` 4% (was 4%)
  - 0.9%, line `203126: q_a12073_btb_q.push_back({static_cast<uint32_t>(_k), _src[_sk]});`
  - 0.9%, line `216709: if (!_finished) { snap0(); _coro_sched.resume_timed(_now); _coro_settle(); }`
  - 0.7%, line `50: for (uint32_t i = 0; i < from.size(); ++i) put(i, static_cast<uint64_t>(from[i]));`
- **OpenTitan**: `_settle_part566` 11% (was 11%), `_settle_part567` 10% (was 0%), `library (library)` 8% (was 8%), `_settle_after` 6% (was 9%), `_settle_part581` 3% (was 0%)
  - 0.6%, line `333: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.4%, line `1231853: { const uint64_t _new = -static_cast<uint64_t>((!(_was380967 == s316680_tl_d_i_1) | !(_was380968 == s`
  - 0.3%, line `464259: s240693_state_update = fn548_bivium_update_state(s240693_state_update);`

## Uncertain timings

- FIR-direct: Windows was 16% busy before the runs, Windows was 36% busy after the runs, Windows was up to 33% busy between the runs
- FIR-bank: Windows was 23% busy before the runs, Windows was 27% busy after the runs, Windows was up to 25% busy between the runs
- FFT-stream: Windows was 30% busy before the runs, Windows was 24% busy after the runs, Windows was up to 27% busy between the runs
- FFT-parallel: Windows was 23% busy before the runs, Windows was 28% busy after the runs, Windows was up to 41% busy between the runs
- RV32I: Windows was 36% busy after the runs, Windows was up to 32% busy between the runs
- PicoRV32: Windows was 31% busy before the runs, Windows was 34% busy after the runs, Windows was up to 33% busy between the runs
- Servant: Windows was 26% busy before the runs, Windows was 38% busy after the runs, Windows was up to 29% busy between the runs
- VeeR-EH1: Windows was 21% busy before the runs, Windows was 18% busy after the runs, Windows was up to 41% busy between the runs
- XuanTie-E902: Windows was 18% busy before the runs, Windows was 28% busy after the runs, Windows was up to 35% busy between the runs
- AES: Windows was 25% busy before the runs, Windows was 22% busy after the runs, Windows was up to 40% busy between the runs
- SHA256: Windows was 29% busy before the runs, Windows was 33% busy after the runs, Windows was up to 26% busy between the runs
- ChaCha20: Windows was 21% busy before the runs, Windows was 23% busy after the runs, Windows was up to 31% busy between the runs
- CVFPU: Windows was 25% busy before the runs, Windows was 23% busy after the runs, Windows was up to 24% busy between the runs
- JPEG: Windows was 30% busy before the runs, Windows was 36% busy after the runs, Windows was up to 33% busy between the runs
- SDRAM: Windows was 32% busy before the runs, Windows was up to 26% busy between the runs
- Ethernet10G: Windows was 27% busy before the runs, Windows was 20% busy after the runs, Windows was up to 33% busy between the runs
- ModExp: Windows was 38% busy before the runs, Windows was 23% busy after the runs, Windows was up to 37% busy between the runs
- NoC-8x8: Windows was 39% busy before the runs, Windows was up to 32% busy between the runs
- AXI-Crossbar: Windows was 36% busy before the runs, Windows was 29% busy after the runs, Windows was up to 36% busy between the runs
- biRISC-V: Windows was 21% busy before the runs, Windows was 36% busy after the runs, Windows was up to 31% busy between the runs
- Ibex: Windows was 55% busy before the runs, Windows was 25% busy after the runs, Windows was up to 27% busy between the runs
- XiangShan: Windows was 22% busy before the runs, Windows was 45% busy after the runs, Windows was up to 43% busy between the runs, VeloSim's runs went from 3.3K to 4.8K, Verilator's runs went from 3.2K to 5.2K
- HummingbirdV2-E203: Windows was 27% busy before the runs, Windows was 22% busy after the runs, Windows was up to 21% busy between the runs
- VeeR-EL2: Windows was 17% busy before the runs, Windows was 24% busy after the runs, Windows was up to 27% busy between the runs
- VeeR-EH2: Windows was 33% busy before the runs, Windows was 16% busy after the runs, Windows was up to 33% busy between the runs
- XuanTie-E906: Windows was 25% busy before the runs, Windows was 23% busy after the runs, Windows was up to 24% busy between the runs, Verilator's runs went from 93.5K to 130.5K
- XuanTie-C906: Windows was 24% busy before the runs, Windows was 20% busy after the runs, Windows was up to 36% busy between the runs
- Vortex: Windows was 32% busy before the runs, Windows was 22% busy after the runs, Windows was up to 55% busy between the runs
- Caliptra: Windows was 25% busy before the runs, Windows was 21% busy after the runs, Windows was up to 34% busy between the runs
- NVDLA: Windows was 27% busy before the runs, Windows was 25% busy after the runs, Windows was up to 30% busy between the runs, VeloSim's runs went from 8.1K to 9.5K
- HammerBlade: Windows was 24% busy before the runs, Windows was 21% busy after the runs, Windows was up to 30% busy between the runs
- OpenPiton: Windows was 27% busy before the runs, Windows was 27% busy after the runs, Windows was up to 33% busy between the runs
- OpenTitan: Windows was 25% busy before the runs, Windows was 19% busy after the runs, Windows was up to 28% busy between the runs

## Not run tonight

- XuanTie-C910
