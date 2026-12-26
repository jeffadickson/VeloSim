# Speed run 2026-12-26

VeloSim `c8a28dbe9c`, front end `ab5645b50c`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.0 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| HammerBlade | amoadd | 129.0K | 49.7K | 2.6x slower (uncertain) | first time | skipped | same |
| XiangShan | cmark | 4.4K | 3.2K | 1.4x slower (uncertain) | +591% | skipped | not compared |
| AXI-Crossbar | random bursts, 8 masters, 8 memories | 285.4K | 265.4K | 1.1x slower (uncertain) | +327% | skipped | same |
| FFT-stream | 1024 points, 1 sample per clock | 2.23M | 2.31M | 1.04x faster (uncertain) | -62% | skipped | same |
| Servant | cmark | 1.03M | 1.06M | 1.04x faster (uncertain) | -68% | skipped | same |
| XuanTie-E906 | cmark | 129.2K | 134.5K | 1.04x faster (uncertain) | +86% | skipped | differ |
| VeeR-EH1 | cmark | 71.8K | 86.4K | 1.20x faster (uncertain) | -61% | skipped | same |
| XuanTie-C906 | cmark | 56.7K | 68.6K | 1.21x faster (uncertain) | +307% | skipped | same |
| OpenPiton | dhry | 79.9K | 97.3K | 1.22x faster (uncertain) | +4822% | skipped | same |
| CVFPU | random double and single precision operations | 796.2K | 994.3K | 1.25x faster (uncertain) | +6% | skipped | same |
| Ibex | sorting, CRC, matrices, primes | 2.19M | 2.84M | 1.30x faster (uncertain) | +27% | skipped | same |
| Vortex | sgemm | 84.3K | 109.9K | 1.30x faster (uncertain) | +1468% | skipped | differ |
| HummingbirdV2-E203 | cmark | 522.0K | 686.3K | 1.31x faster (uncertain) | +126% | skipped | differ |
| NoC-8x8 | random flits through 64 routers | 47.4K | 63.5K | 1.34x faster (uncertain) | +21% | skipped | same |
| PicoRV32 | Dhrystone | 1.31M | 1.79M | 1.36x faster (uncertain) | -67% | skipped | same |
| VeeR-EL2 | cmark | 119.0K | 169.2K | 1.42x faster (uncertain) | +46% | skipped | same |
| XuanTie-E902 | cmark | 200.1K | 292.9K | 1.46x faster (uncertain) | -31% | skipped | differ |
| VeeR-EH2 | cmark | 53.3K | 78.4K | 1.47x faster (uncertain) | +43% | skipped | same |
| biRISC-V | sorting, CRC, matrices, primes | 1.15M | 1.73M | 1.50x faster (uncertain) | +1% | skipped | same |
| XuanTie-C910 | cmark | 4.3K | 6.4K | 1.50x faster (uncertain) | +828% | skipped | not compared |
| JPEG | decodes a 256 x 192 picture | 845.7K | 1.41M | 1.67x faster (uncertain) | -51% | skipped | same |
| FFT-parallel | 64 points, 1 block per clock | 352.4K | 616.6K | 1.75x faster (uncertain) | -12% | skipped | same |
| FIR-bank | 32 taps, 16 channels | 1.19M | 2.13M | 1.79x faster (uncertain) | -53% | skipped | same |
| RV32I | Fibonacci loop | 3.23M | 5.98M | 1.85x faster (uncertain) | -22% | skipped | same |
| Ethernet10G | random packets, two clocks | 529.4K | 1.03M | 1.94x faster (uncertain) | -55% | skipped | same |
| ChaCha20 | key stream blocks | 2.01M | 4.56M | 2.27x faster (uncertain) | -59% | skipped | same |
| OpenTitan | cmark | 9.8K | 22.9K | 2.34x faster (uncertain) | first time | skipped | differ |
| SDRAM | random bursts | 1.51M | 3.57M | 2.37x faster (uncertain) | -62% | skipped | same |
| AES | encrypts and decrypts blocks | 1.37M | 3.38M | 2.47x faster (uncertain) | -49% | skipped | same |
| SHA256 | hashes blocks | 2.15M | 5.80M | 2.70x faster (uncertain) | -56% | skipped | same |
| ModExp | 1,024-bit exponentiations | 2.41M | 9.06M | 3.76x faster (uncertain) | -20% | skipped | same |
| FIR-direct | 64 taps, 1 channel | 1.54M | 7.40M | 4.81x faster (uncertain) | -56% | skipped | same |
| NVDLA | conv | 1.3K | 8.8K | 6.78x faster (uncertain) | first time | skipped | differ |

## Slower than the last time

- **FFT-stream**: 1.04 of Verilator's speed, 1.68 the last time
- **Servant**: 1.04 of Verilator's speed, 1.16 the last time

## Where VeloSim is behind, worst first

- **HammerBlade**, 0.39 of Verilator's speed. Functions: `_settle_after` 8%, `eval_p0` 5%, `_settle_part245` 2%
  - 0.5%, line `363818: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | _run[251] | _run[252] | _run[253] | _run[254] | _run[255] | _run[256] | _run[257] | _run[258] | _run[259] | _run[260] | _run[261] | _run[2`
  - 0.4%, line `55880: }`
  - 0.4%, line `33639: }`
  - 0.4%, line `363960: _apply_live_forces();`
  - 0.3%, line `50862: }`
  - 0.3%, line `54883: }`
- **XiangShan**, 0.72 of Verilator's speed. Functions: `mark_readers<unsigned int, 195392UL, 67258UL, 23144UL>` 9%, `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1128ul, 67258ul, 23144ul>` 4%, `vsim_rt::differing_bytes` 4%
  - 0.2%, line `1288543: if (((static_cast<uint64_t>(_now32840_) & static_cast<uint64_t>(static_cast<uint64_t>(_now32839_) == 0x0ULL)) != 0)) {`
  - 0.2%, line `1538563: _now255319_ = static_cast<uint8_t>((static_cast<uint64_t>((static_cast<uint64_t>(_now255466_) != 0)) | (static_cast<uint64_t>((static_cast<uint64_t>(_now255467_) != 0)) << 1) | (static_cast<uint64_t>((static_cast<uint64_t>(_now255468_) != 0`
  - 0.2%, line `919969: s278983_io_rdata_0_strict = static_cast<uint8_t>(((static_cast<uint64_t>((static_cast<uint64_t>(s279124__GEN) != 0)) != 0) ? (static_cast<uint64_t>(s279122_read_by_0) & static_cast<uint64_t>(R0.s274805_r_20_strict)) : ((static_cast<uint64_t`
  - 0.2%, line `920104: { const uint64_t _new = -static_cast<uint64_t>((!(_was279237 == s279191__io_rdata_1_T_6) | !(_was279238 == s279192__io_rdata_1_T_7) | !(_was279239 == s279193__io_rdata_1_T_8) | !(_was279240 == s279194__io_rdata_1_T_9) | !(_was279241 == s279`
  - 0.2%, line `1730625: _now349987_ = static_cast<uint8_t>(((((((((((((((static_cast<uint64_t>(R0.s338110_req_valid) & ((static_cast<uint64_t>(R0.s338094_req_channel) >> 0) & 1ULL)) & static_cast<uint64_t>(s337940_io_status_bits_is_miss)) | (0x0ULL << 1)) + (((sta`
  - 0.1%, line `752687: if (((((~static_cast<uint64_t>(s350090_o_reset)) & 0x1ULL) & static_cast<uint64_t>(static_cast<uint64_t>(R0.s330648_timers_11) > 0x270fULL)) != 0)) {`
- **AXI-Crossbar**, 0.93 of Verilator's speed. Functions: `eval_p0` 8%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6%, `_settle_part27` 4%
  - 0.7%, line `80442: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x400ULL)) != 0)) { try { seq742(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.5%, line `80448: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10000ULL)) != 0)) { try { seq751(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.5%, line `79928: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.5%, line `80436: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10ULL)) != 0)) { try { seq733(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.5%, line `80446: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x4000ULL)) != 0)) { try { seq748(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.5%, line `73690: if (_run[26]) _settle_part26();`

## Notes

- XuanTie-E902 waveforms: 0 tb.x_uart_mnt.sout_flop 1 != 0
- HummingbirdV2-E203 waveforms: 0 tb_top.u_e203_soc_top.io_pads_qspi0_cs_0_o_oval 1 != 0
- XuanTie-E906 waveforms: 0 tb.x_uart_mnt.sout_flop 1 != 0
- Vortex waveforms: 7010 tb.mem_rsp[0].data_d [511:0] 00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000
- NVDLA waveforms: verilate: stopped after 900 s
- OpenTitan waveforms: 0 chip_sim_tb.u_dut.top_earlgrey.spi_device_passthrough_req [12:0] 0010100000001 != 0010100000000

## Failures

- **Caliptra**: check: output differs: '  >>> SoC: Ready for Fuses deasserted after polling           1 times', Verilator '* TESTCASE PASSED'
- **BlackParrot**: check: 5420 cycles, Verilator 5481

## Waveform tools

- FIR-direct (1.1 MB): wavetools same in 0.05 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- FIR-bank (83.9 MB): wavetools same in 0.92 s, WaveForge same in 0.22 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-stream (11.5 MB): wavetools same in 0.24 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-parallel (242.1 MB): wavetools same in 2.94 s, WaveForge same in 1.16 s. Values written twice at one time: VeloSim 0, Verilator 0
- RV32I (3.4 MB): wavetools same in 0.08 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- PicoRV32 (2.9 MB): wavetools same in 0.06 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- Servant (1.6 MB): wavetools same in 0.09 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH1 (26.1 MB): wavetools same in 1.23 s, WaveForge same in 0.35 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E902 (23.7 MB): wavetools differ in 1.84 s, WaveForge differ in 0.21 s. Values written twice at one time: VeloSim 0, Verilator 0
- AES (4.8 MB): wavetools same in 0.17 s, WaveForge same in 0.03 s. Values written twice at one time: VeloSim 0, Verilator 0
- SHA256 (7.7 MB): wavetools same in 0.38 s, WaveForge same in 0.06 s. Values written twice at one time: VeloSim 0, Verilator 0
- ChaCha20 (22.0 MB): wavetools same in 0.34 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- CVFPU (78.8 MB): wavetools same in 2.08 s, WaveForge same in 0.53 s. Values written twice at one time: VeloSim 0, Verilator 0
- JPEG (3.2 MB): wavetools same in 0.14 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- SDRAM (0.2 MB): wavetools same in 0.10 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ethernet10G (12.9 MB): wavetools same in 0.45 s, WaveForge same in 0.09 s. Values written twice at one time: VeloSim 0, Verilator 0
- ModExp (20.7 MB): wavetools same in 0.17 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- NoC-8x8 (170.2 MB): wavetools same in 1.87 s, WaveForge same in 0.88 s. Values written twice at one time: VeloSim 0, Verilator 0
- AXI-Crossbar (325.9 MB): wavetools same in 2.48 s, WaveForge same in 0.81 s. Values written twice at one time: VeloSim 0, Verilator 0
- biRISC-V (10.6 MB): wavetools same in 0.21 s, WaveForge same in 0.06 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ibex (13.1 MB): wavetools same in 0.20 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- HummingbirdV2-E203 (3.0 MB): wavetools differ in 0.43 s, WaveForge differ in 0.23 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EL2 (62.2 MB): wavetools same in 3.24 s, WaveForge same in 0.75 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH2 (152.3 MB): wavetools same in 6.14 s, WaveForge same in 1.90 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E906 (29.1 MB): wavetools differ in 1.61 s, WaveForge differ in 0.50 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C906 (17.5 MB): wavetools same in 1.65 s, WaveForge same in 0.58 s. Values written twice at one time: VeloSim 0, Verilator 0
- Vortex (26.1 MB): wavetools differ in 0.52 s, WaveForge differ in 0.20 s. Values written twice at one time: VeloSim 0, Verilator 0
- HammerBlade (82.6 MB): wavetools same in 1.39 s, WaveForge same in 0.63 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenPiton (24.5 MB): wavetools same in 1.03 s, WaveForge same in 0.45 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenTitan (164.6 MB): wavetools differ in 10.75 s, WaveForge differ in 5.54 s. Values written twice at one time: VeloSim 0, Verilator 0

## VeloSim's hot spots

- **FIR-direct**: `eval_p0` 33% (was 31%), `_settle_plain0` 23% (was 29%), `_settle_after` 12% (was 7%), `seq0` 6% (was 7%), `int exercise<Vt>` 6% (was 4%)
  - 27.7%, line `414: _settle_plain(_moved);`
  - 9.2%, line `604: commit0();`
  - 3.9%, line `591: const bool t0 = (c0 && !prev_e0_0);`
- **FIR-bank**: `commit0` 22% (was 24%), `eval_p0` 11% (was 9%), `seq10` 4% (was 4%), `seq16` 4% (was 0%), `_settle_plain0` 4% (was 6%)
  - 14.7%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 14.4%, line `66: void put(int64_t i, uint64_t v) { next[static_cast<size_t>(i)] = static_cast<T>(v); }`
  - 4.4%, line `91: first = N;`
- **FFT-stream**: `void Vt::_seq_group0_0<false>` 27% (was 26%), `_settle_plain0` 27% (was 28%), `commit0` 19% (was 17%), `eval_p0` 8% (was 7%), `_settle_after` 3% (was 3%)
  - 3.6%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 3.4%, line `91: first = N;`
  - 2.5%, line `80: bool empty() const { return first >= end; }`
- **FFT-parallel**: `_settle_plain0` 74% (was 76%), `eval_p0` 8% (was 6%), `seq0` 7% (was 7%), `library (library)` 5% (was 5%), `_settle_after` 1% (was 1%)
  - 0.8%, line `3986: q_a20_r.put(int64_t{290}, static_cast<uint64_t>(s2087_sr));`
  - 0.4%, line `16088: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_check`
  - 0.4%, line `17630: try { seq176(); } catch (const ModelExit&) { if (_finished) throw; }`
- **RV32I**: `eval_p0` 18% (was 19%), `eval` 15% (was 16%), `_settle_plain0` 14% (was 9%), `_coro_check_triggers` 10% (was 8%), `void Vt::_seq_group0_0<false>` 6% (was 4%)
  - 4.6%, line `671: s65_wb_data = static_cast<uint32_t>(((static_cast<uint64_t>(s49_is_lui) != 0) ? static_cast<uint64_t>(s38`
  - 4.6%, line `862: const bool _wait = _held || !_coro_quiet();`
  - 4.3%, line `400: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clo`
- **PicoRV32**: `eval_p0` 19% (was 21%), `_settle_plain0` 17% (was 17%), `commit0` 12% (was 14%), `eval` 10% (was 9%), `seq6` 8% (was 0%)
  - 8.5%, line `3690: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.3%, line `930: _coro_sched.call_after(_coro_now(), 5000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
  - 3.5%, line `3725: const bool _wait = _held || !_coro_quiet();`
- **Servant**: `_settle_plain0` 20% (was 32%), `commit0` 19% (was 13%), `eval_p0` 12% (was 12%), `eval` 7% (was 7%), `void Vt::_seq_group0_0<false>` 6% (was 12%)
  - 10.1%, line `2687: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.4%, line `1013: _coro_sched.call_after(_coro_now(), 31ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
  - 4.2%, line `2688: if (!q_a64_mem.empty()) {`
- **VeeR-EH1**: `mark_readers<unsigned short, 3776UL, 1426UL, 1430UL>` 5% (was 0%), `_settle_part27` 5% (was 0%), `_settle_part20` 4% (was 0%), `_settle_part10` 4% (was 0%), `_settle_part19` 3% (was 0%)
  - 1.8%, line `69963: N0.s26546_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a26545_mem, static_cast<ui`
  - 0.8%, line `41820: s19549_gpr_in.set_u64(_t27247, 32, ((((vsim_bit(static_cast<uint64_t>(s19550_w0v), (((int64_t{_i27231})`
  - 0.5%, line `551: else return std::less<K>{}(x, y);`
- **XuanTie-E902**: `eval_p0` 9% (was 6%), `_settle_part15` 6% (was 0%), `_settle_part0` 6% (was 5%), `_settle_part20` 4% (was 3%), `_settle_part16` 4% (was 0%)
  - 1.1%, line `6545: _settle();`
  - 0.9%, line `91754: const uint64_t _levels = static_cast<uint64_t>(c0) | static_cast<uint64_t>(c1) << 1 | static_cast<uint6`
  - 0.4%, line `106330: void eval() {`
- **AES**: `_settle_plain0` 23% (was 17%), `eval_p0` 18% (was 15%), `commit0` 10% (was 13%), `_settle_part0` 7% (was 10%), `_settle_after` 6% (was 5%)
  - 7.2%, line `3414: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 5.5%, line `3450: if (t2) { _seq_group0_0(); }`
  - 2.8%, line `749: lv113_ws2 = static_cast<uint64_t>(fn97_mixw(static_cast<uint64_t>(lv109_w2)));`
- **SHA256**: `eval_p0` 28% (was 34%), `_settle_plain0` 24% (was 21%), `commit0` 20% (was 18%), `_settle_after` 6% (was 8%), `int exercise<Vt>` 5% (was 4%)
  - 13.7%, line `2385: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.7%, line `2182: _choose_version();`
  - 3.2%, line `80: bool empty() const { return first >= end; }`
- **ChaCha20**: `_settle_plain0` 37% (was 36%), `eval_p0` 30% (was 30%), `_settle_after` 6% (was 6%), `void Vt::_seq_group0_0<false>` 5% (was 4%), `int exercise<Vt>` 4% (was 4%)
  - 18.0%, line `3228: commit0();`
  - 3.3%, line `3014: _choose_version();`
  - 1.8%, line `3231: }`
- **CVFPU**: `_settle_plain0` 37% (was 28%), `_settle_plain1` 22% (was 0%), `_settle_plain2` 6% (was 4%), `_settle_plain3` 4% (was 16%), `_sva_tick` 4% (was 4%)
  - 1.5%, line `24791: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 0.9%, line `23460: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_check`
  - 0.8%, line `25840: _osc_tick(); if (_finished) return; _sva_tick(); if (!_finished) eval_p0(); if (!_finished) _sva_observ`
- **JPEG**: `eval_p0` 21% (was 26%), `_settle_plain0` 17% (was 18%), `commit0` 14% (was 14%), `void Vt::_seq_group0_3<false>` 11% (was 6%), `_settle_plain1` 8% (was 8%)
  - 5.2%, line `11864: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.5%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 2.3%, line `80: bool empty() const { return first >= end; }`
- **SDRAM**: `_settle_plain0` 24% (was 22%), `eval_p0` 15% (was 18%), `commit0` 10% (was 9%), `void Vt::_seq_group0_75<false>` 9% (was 8%), `void Vt::_seq_group0_1<false>` 8% (was 8%)
  - 5.7%, line `1416: for (const Nba& w : q_a252_mem) a252_mem[w.idx] = static_cast<uint16_t>((static_cast<uint64_t>(a252_mem[`
  - 4.6%, line `2017: R0.s258_stage = static_cast<uint16_t>(((static_cast<uint64_t>(s260_read) != 0) ? vsim_ard(a252_mem, stat`
  - 3.1%, line `1206: _choose_version();`
- **Ethernet10G**: `eval_p0` 16% (was 15%), `eval` 14% (was 11%), `_settle_plain0` 13% (was 0%), `commit0` 10% (was 13%), `void Vt::_seq_group0_82<false>` 5% (was 0%)
  - 5.9%, line `5566: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.7%, line `400: for (size_t n = 0; n < m.sums.size(); ++n) sum = static_cast<T>(sum ^ m.sums[n][v.w[n / 16u] >> (n % 16u `
  - 2.5%, line `2088: _coro_check_triggers();`
- **ModExp**: `eval_p0` 32% (was 32%), `_settle_plain0` 16% (was 17%), `_settle_after` 14% (was 4%), `void Vt::_seq_group0_0<false>` 13% (was 17%), `add_carry` 7% (was 10%)
  - 15.3%, line `910: commit0();`
  - 8.8%, line `684: s26_plus_b = (R0.s25_acc + (((R0.s28_shift).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uin`
  - 7.9%, line `685: s27_plus_n = (s26_plus_b + (((s26_plus_b).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uint3`
- **NoC-8x8**: `_shared0` 29% (was 37%), `_settle_plain0` 17% (was 21%), `commit0` 12% (was 7%), `library (library)` 1% (was 2%), `_clocked44` 1% (was 0%)
  - 1.7%, line `40: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
  - 0.7%, line `23705: v18 = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(v1), static_cast<int64_t>(vsim_sex`
  - 0.6%, line `23557: v16 = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(v1), static_cast<int64_t>(vsim_sex`
- **AXI-Crossbar**: `eval_p0` 8% (was 4%), `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6% (was 0%), `_settle_part27` 4% (was 3%), `_settle_after` 4% (was 0%), `_settle_part20` 3% (was 0%)
  - 0.7%, line `80442: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x400ULL)) != 0)) { try { seq742(); } catch (const ModelExit&`
  - 0.5%, line `80448: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10000ULL)) != 0)) { try { seq751(); } catch (const ModelExi`
  - 0.5%, line `79928: bool _launched = _coro_nba_pending; // By a process that suspends`
- **biRISC-V**: `_settle_plain0` 38% (was 43%), `commit0` 9% (was 9%), `eval_p0` 7% (was 7%), `void Vt::_seq_group0_83<false>` 5% (was 3%), `_seq_group0_167` 5% (was 5%)
  - 2.9%, line `11516: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.6%, line `8208: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
  - 1.2%, line `8234: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
- **Ibex**: `_settle_plain2` 40% (was 37%), `_settle_plain1` 16% (was 23%), `eval_p0` 10% (was 11%), `_settle_plain0` 9% (was 6%), `void Vt::_seq_group0_82<false>` 3% (was 2%)
  - 1.4%, line `19690: _osc_tick(); if (_finished) return; if (!_finished) eval_p0();`
  - 1.3%, line `17538: _settle_plain(_moved);`
  - 0.9%, line `17994: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
- **XiangShan**: `mark_readers<unsigned int, 195392UL, 67258UL, 23144UL>` 9% (was 0%), `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1128ul, 67258ul, 23144ul>` 4% (was 0%), `vsim_rt::differing_bytes` 4% (was 1%), `_clocked821` 2% (was 0%), `_clocked130` 2% (was 0%)
  - 0.2%, line `1288543: if (((static_cast<uint64_t>(_now32840_) & static_cast<uint64_t>(static_cast<uint64_t>(_now32839_) == `
  - 0.2%, line `1538563: _now255319_ = static_cast<uint8_t>((static_cast<uint64_t>((static_cast<uint64_t>(_now255466_) != 0)) `
  - 0.2%, line `919969: s278983_io_rdata_0_strict = static_cast<uint8_t>(((static_cast<uint64_t>((static_cast<uint64_t>(s27912`
- **HummingbirdV2-E203**: `_settle_part35` 9% (was 0%), `_settle_part38` 7% (was 0%), `_settle_part32` 7% (was 0%), `_dispatch0_0` 7% (was 0%), `_settle_part39` 6% (was 0%)
  - 0.8%, line `13974: _coro_sched.call_after(_coro_now(), 2ULL, [](void* m) { static_cast<_Self*>(m)->_clock_1(); }, this, _c`
  - 0.7%, line `112950: { const auto _t82357 = (((vsim_rt::rep_u64<85>(static_cast<uint64_t>(static_cast<uint8_t>(static_cast<`
  - 0.6%, line `122210: _now2042_ = static_cast<uint8_t>((((((static_cast<uint64_t>(0x0ULL) & static_cast<uint64_t>(s2002_ir_v`
- **VeeR-EL2**: `_settle_part33` 4% (was 0%), `_settle_part4` 4% (was 0%), `eval_p0` 3% (was 0%), `mark_readers<unsigned short, 5312UL, 2260UL, 1481UL>` 3% (was 0%), `_settle_part22` 3% (was 0%)
  - 1.8%, line `111458: N0.s41844_rdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a41863_mem, static_cast<uin`
  - 0.4%, line `551: else return std::less<K>{}(x, y);`
  - 0.4%, line `106632: _now32563_ = static_cast<uint32_t>(((static_cast<uint64_t>(((((((((((((((((static_cast<uint64_t>(stati`
- **VeeR-EH2**: `_settle_part77` 6% (was 0%), `mark_readers<unsigned short, 9728UL, 4227UL, 4427UL>` 4% (was 0%), `eval_p0` 3% (was 2%), `_settle_after` 3% (was 3%), `_settle_part79` 2% (was 0%)
  - 0.6%, line `203585: N0.s73490_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a73489_mem, static_cast<u`
  - 0.3%, line `18999: _coro_check_triggers();`
  - 0.3%, line `131158: s43787_gpr_in.set_u64(_t53910, 32, (((((vsim_bit(static_cast<uint64_t>(s43788_w0v), (((int64_t{_i53889`
- **XuanTie-E906**: `_settle_after` 5% (was 4%), `eval_p0` 4% (was 5%), `mark_readers<unsigned short, 4480UL, 2828UL, 4025UL>` 4% (was 0%), `_settle_part1` 3% (was 2%), `_settle_part9` 3% (was 0%)
  - 0.6%, line `19210: _settle();`
  - 0.4%, line `251718: if ((static_cast<uint64_t>((static_cast<uint64_t>(s10367_bju_ex1_depd_lsu_cmplt) != 0) || (static_cast`
  - 0.4%, line `245454: N0.s2471_PortADataOut = static_cast<uint8_t>(vsim_ard(a2470_mem, static_cast<int64_t>(static_cast<uint`
- **XuanTie-C906**: `_dispatch0_0` 4% (was 0%), `_settle_part113` 3% (was 0%), `_settle_after` 3% (was 3%), `eval_p0` 2% (was 31%), `commit0` 2% (was 0%)
  - 0.2%, line `337175: if ((((_rose0[0] & 0x80000000000ULL) | (_fell0[0] & 0x8ULL)) != 0)) {`
  - 0.2%, line `268970: const bool t321 = _first_change0 || !(cc3 == prev_c0_3) || !(cc4 == prev_c0_4) || !(cc5 == prev_c0_5) `
  - 0.2%, line `269015: if (_coro_quiet()) {`
- **Vortex**: `vsim_rt::differing_bytes` 4% (was 0%), `snap0` 4% (was 0%), `library (library)` 3% (was 4%), `mark_readers<unsigned short, 12672UL, 1209UL, 1116UL>` 3% (was 0%), `_settle_after` 3% (was 2%)
  - 1.2%, line `330: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.4%, line `132864: N0.s9403_mid_pipe_input_mant_q = static_cast<vsim_rt::Wide<96>>((N0.s9403_mid_pipe_input_mant_q & _pen`
  - 0.4%, line `132861: s9387_destination_exp = static_cast<uint16_t>(((((static_cast<uint64_t>(vsim_sext(static_cast<uint64_t`
- **NVDLA**: `_settle_after` 15%, `std::vector<unsigned int, std::allocator<unsigned int> >::_M_fill_assign` 8%, `vsim_rt::differing_bytes` 7%, `list_changes<true, Vt::NbaRegs0>` 4%, `eval_p0` 2%
  - 1.5%, line `2641023: s334081_r0_dout_tmp.set_u64(_t784415, 1, ((((R0.s334080_collision_ff).bit(vsim_sext(static_cast<uint6`
  - 1.4%, line `2634151: s33230_r0_dout_tmp.set_u64(_t708350, 1, ((((R0.s33229_collision_ff).bit(vsim_sext(static_cast<uint64_`
  - 1.1%, line `238: else { for (unsigned i = 0; i < Words; ++i) r.w[i] = a.w[i] & b.w[i]; }`
- **HammerBlade**: `_settle_after` 8%, `eval_p0` 5%, `_settle_part245` 2%, `_settle_part244` 2%, `mark_readers<unsigned short, 2816UL, 1287UL, 1792UL>` 1%
  - 0.5%, line `363818: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | `
  - 0.4%, line `55880: }`
  - 0.4%, line `33639: }`
- **OpenPiton**: `commit0` 6% (was 0%), `_settle_part87` 5% (was 0%), `_settle_after` 5% (was 0%), `_settle_part86` 4% (was 0%), `mark_readers<unsigned short, 8896UL, 2038UL, 2177UL>` 4% (was 0%)
  - 1.5%, line `202955: q_a12073_btb_q.push_back({static_cast<uint32_t>(_k), _src[_sk]});`
  - 0.8%, line `24659: _settle();`
  - 0.7%, line `330: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
- **OpenTitan**: `_settle_part566` 11%, `_settle_after` 9%, `library (library)` 8%, `_settle_part565` 7%, `_settle_part569` 4%
  - 0.5%, line `1698222: { const auto _t944689 = fn306_prim_secded_inv_72_64_enc(((s271266_key_state_d).extract<512>(vsim_sext`
  - 0.4%, line `1231684: { const uint64_t _new = -static_cast<uint64_t>((!(_was380967 == s316680_tl_d_i_1) | !(_was380968 == s`
  - 0.3%, line `346: if (off + tail <= 64) to[n - 1] = (to[n - 1] & ~below(off + tail)) | rest;`
- **XuanTie-C910**: `_settle_after` 6% (was 3%), `mark_readers<unsigned short, 63808UL, 20391UL, 27628UL>` 4% (was 0%), `vsim_rt::differing_bytes` 3% (was 1%), `commit0` 2% (was 1%), `_dispatch0_0` 2% (was 0%)
  - 0.5%, line `40: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
  - 0.2%, line `1582953: N0.s24350_ctrl_ir_hpcp_inst1_type = static_cast<uint8_t>(((static_cast<uint64_t>(static_cast<uint64_t`
  - 0.1%, line `1833587: }`

## Uncertain timings

- FIR-direct: Windows was 97% busy before the runs, Windows was 93% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 6.04M to 7.47M, Verilator's runs went from 1.29M to 1.61M
- FIR-bank: Windows was 99% busy before the runs, Windows was 76% busy after the runs, Windows was up to 99% busy between the runs, VeloSim's runs went from 1.74M to 2.51M, Verilator's runs went from 983.8K to 1.39M
- FFT-stream: Windows was 62% busy before the runs, Windows was 45% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 1.91M to 5.25M, Verilator's runs went from 1.22M to 3.18M
- FFT-parallel: Windows was 55% busy before the runs, Windows was 93% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 236.1K to 630.1K, Verilator's runs went from 278.5K to 438.0K
- RV32I: Windows was 100% busy before the runs, Windows was 78% busy after the runs, Windows was up to 93% busy between the runs, VeloSim's runs went from 4.83M to 6.74M, Verilator's runs went from 3.09M to 3.95M
- PicoRV32: Windows was 97% busy before the runs, Windows was 100% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 1.41M to 3.50M, Verilator's runs went from 1.16M to 2.86M
- Servant: Windows was 96% busy before the runs, Windows was 93% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 999.6K to 1.20M, Verilator's runs went from 796.4K to 1.11M
- VeeR-EH1: Windows was 59% busy before the runs, Windows was 67% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 53.9K to 181.1K, Verilator's runs went from 40.3K to 128.0K
- XuanTie-E902: Windows was 76% busy before the runs, Windows was 56% busy after the runs, Windows was up to 94% busy between the runs, VeloSim's runs went from 243.6K to 372.6K, Verilator's runs went from 116.9K to 284.5K
- AES: Windows was 100% busy before the runs, Windows was 58% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 2.47M to 4.05M, Verilator's runs went from 957.9K to 2.13M
- SHA256: Windows was 96% busy before the runs, Windows was 99% busy after the runs, Windows was up to 97% busy between the runs, VeloSim's runs went from 4.50M to 10.28M, Verilator's runs went from 1.42M to 4.24M
- ChaCha20: Windows was 91% busy before the runs, Windows was 88% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 2.67M to 5.63M, Verilator's runs went from 1.26M to 2.58M
- CVFPU: Windows was 66% busy before the runs, Windows was 100% busy after the runs, Windows was up to 58% busy between the runs, VeloSim's runs went from 845.3K to 1.01M, Verilator's runs went from 426.3K to 811.7K
- JPEG: Windows was 93% busy before the runs, Windows was 82% busy after the runs, Windows was up to 94% busy between the runs, VeloSim's runs went from 1.24M to 1.75M, Verilator's runs went from 762.5K to 970.7K
- SDRAM: Windows was 64% busy before the runs, Windows was 99% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 3.23M to 7.32M, Verilator's runs went from 1.38M to 2.08M
- Ethernet10G: Windows was 97% busy before the runs, Windows was 82% busy after the runs, Windows was up to 100% busy between the runs, VeloSim's runs went from 948.0K to 1.38M, Verilator's runs went from 500.5K to 750.3K
- ModExp: Windows was 97% busy before the runs, Windows was 47% busy after the runs, Windows was up to 55% busy between the runs, VeloSim's runs went from 5.71M to 9.97M, Verilator's runs went from 2.01M to 2.51M
- NoC-8x8: Windows was 42% busy before the runs, Windows was 30% busy after the runs, Windows was up to 52% busy between the runs
- AXI-Crossbar: Windows was 38% busy before the runs, Windows was 27% busy after the runs, Windows was up to 25% busy between the runs
- biRISC-V: Windows was 18% busy after the runs, Windows was up to 26% busy between the runs
- Ibex: Windows was 17% busy before the runs, Windows was 30% busy after the runs, Windows was up to 30% busy between the runs
- XiangShan: Windows was 27% busy before the runs, Windows was up to 52% busy between the runs, VeloSim's runs went from 2.9K to 3.9K, Verilator's runs went from 3.0K to 4.7K
- HummingbirdV2-E203: Windows was 27% busy before the runs, Windows was 30% busy after the runs, Windows was up to 25% busy between the runs
- VeeR-EL2: Windows was 35% busy after the runs, Windows was up to 30% busy between the runs
- VeeR-EH2: Windows was 25% busy before the runs, Windows was 19% busy after the runs, Windows was up to 24% busy between the runs
- XuanTie-E906: Windows was 34% busy before the runs, Windows was 26% busy after the runs, Windows was up to 24% busy between the runs
- XuanTie-C906: Windows was 30% busy before the runs, Windows was 20% busy after the runs, Windows was up to 25% busy between the runs
- Vortex: Windows was 19% busy before the runs, Windows was 26% busy after the runs, Windows was up to 27% busy between the runs
- NVDLA: Windows was 31% busy before the runs, Windows was 26% busy after the runs, Windows was up to 44% busy between the runs
- HammerBlade: Windows was 18% busy before the runs, Windows was up to 28% busy between the runs
- OpenPiton: Windows was 17% busy before the runs, Windows was 35% busy after the runs, Windows was up to 35% busy between the runs
- OpenTitan: Windows was 25% busy before the runs, Windows was 25% busy after the runs, Windows was up to 39% busy between the runs
- XuanTie-C910: Windows was 23% busy before the runs, Windows was 21% busy after the runs, Windows was up to 42% busy between the runs

The run was still going when this was written.
