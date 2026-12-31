# Speed run 2026-12-31

VeloSim `b61956af78`, front end `7f97ca3c62`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.03 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| HammerBlade | amoadd | 127.6K | 49.9K | 2.6x slower (uncertain) | -1% | skipped | same |
| BlackParrot | cmark | 60.4K | 32.6K | 1.9x slower (uncertain) | +2% | skipped | same |
| XiangShan | cmark | 4.6K | 4.0K | 1.2x slower (uncertain) | +7% | skipped | not compared |
| AXI-Crossbar | random bursts, 8 masters, 8 memories | 291.8K | 263.6K | 1.1x slower (uncertain) | -1% | skipped | same |
| XuanTie-E906 | cmark | 129.3K | 139.0K | 1.08x faster (uncertain) | +1% | skipped | same as Verilator -O0 |
| Servant | cmark | 2.87M | 3.14M | 1.10x faster (uncertain) | +2% | skipped | same |
| OpenPiton | dhry | 77.4K | 88.1K | 1.14x faster (uncertain) | -0% | skipped | same |
| XuanTie-C906 | cmark | 57.0K | 66.9K | 1.17x faster (uncertain) | +1% | skipped | same |
| CVFPU | random double and single precision operations | 849.2K | 1.07M | 1.26x faster (uncertain) | +4% | skipped | same |
| Ibex | sorting, CRC, matrices, primes | 2.21M | 2.85M | 1.29x faster (uncertain) | +1% | skipped | same |
| HummingbirdV2-E203 | cmark | 528.7K | 696.4K | 1.32x faster (uncertain) | +63% | skipped | same as Verilator -O0 |
| Vortex | sgemm | 84.1K | 112.1K | 1.33x faster (uncertain) | -2% | skipped | same |
| VeeR-EH1 | cmark | 184.3K | 254.8K | 1.38x faster (uncertain) | +2% | skipped | same |
| FFT-parallel | 64 points, 1 block per clock | 496.0K | 687.6K | 1.39x faster (uncertain) | +0% | skipped | same |
| VeeR-EL2 | cmark | 118.6K | 170.7K | 1.44x faster (uncertain) | +1% | skipped | same |
| PicoRV32 | Dhrystone | 3.82M | 5.54M | 1.45x faster (uncertain) | +2% | skipped | same |
| XuanTie-E902 | cmark | 331.5K | 481.2K | 1.45x faster (uncertain) | +3% | skipped | same as Verilator -O0 |
| NoC-8x8 | random flits through 64 routers | 49.4K | 72.0K | 1.46x faster (uncertain) | +1% | skipped | same |
| JPEG | decodes a 256 x 192 picture | 1.89M | 2.86M | 1.51x faster (uncertain) | +1% | skipped | same |
| XuanTie-C910 | cmark | 4.6K | 7.0K | 1.52x faster (uncertain) | +13% | skipped | same |
| biRISC-V | sorting, CRC, matrices, primes | 1.12M | 1.74M | 1.55x faster (uncertain) | +3% | skipped | same |
| VeeR-EH2 | cmark | 52.1K | 82.4K | 1.58x faster (uncertain) | +4% | skipped | same |
| RV32I | Fibonacci loop | 4.57M | 7.49M | 1.64x faster (uncertain) | -1% | skipped | same |
| FFT-stream | 1024 points, 1 sample per clock | 3.62M | 6.09M | 1.68x faster (uncertain) | +1% | skipped | same |
| Ethernet10G | random packets, two clocks | 1.52M | 2.82M | 1.86x faster (uncertain) | +4% | skipped | same |
| Caliptra | sha3 | 835 | 1.6K | 1.94x faster (uncertain) | +3% | skipped | same |
| FIR-bank | 32 taps, 16 channels | 2.87M | 5.59M | 1.95x faster (uncertain) | +0% | skipped | same |
| AES | encrypts and decrypts blocks | 3.04M | 6.51M | 2.14x faster (uncertain) | +2% | skipped | same |
| OpenTitan | cmark | 9.8K | 22.7K | 2.31x faster (uncertain) | -0% | skipped | same |
| ChaCha20 | key stream blocks | 4.53M | 10.90M | 2.41x faster (uncertain) | -0% | skipped | same |
| SDRAM | random bursts | 3.69M | 9.17M | 2.48x faster (uncertain) | -1% | skipped | same |
| SHA256 | hashes blocks | 4.88M | 12.41M | 2.54x faster (uncertain) | -0% | skipped | same |
| ModExp | 1,024-bit exponentiations | 2.98M | 11.09M | 3.72x faster (uncertain) | +1% | skipped | same |
| FIR-direct | 64 taps, 1 channel | 4.14M | 18.63M | 4.49x faster (uncertain) | -0% | skipped | same |
| NVDLA | conv | 1.2K | 9.3K | 7.48x faster (uncertain) | +3% | skipped | differ |

## Where VeloSim is behind, worst first

- **HammerBlade**, 0.39 of Verilator's speed. Functions: `_settle_after` 8%, `eval_p0` 5%, `_settle_part244` 2%
  - 0.4%, line `380078: const bool t4 = (((_fell & 0x4ULL)) != 0);`
  - 0.4%, line `380077: const bool t3 = (((_rose & 0x4ULL)) != 0);`
  - 0.4%, line `272688: void _settle_part243() {`
  - 0.4%, line `29608: ++_sva_pass_count;`
  - 0.4%, line `33512: }`
  - 0.3%, line `44908: ++_sva_pass_count;`
- **BlackParrot**, 0.54 of Verilator's speed. Functions: `_settle_after` 6%, `eval_p0` 5%, `_settle_part336` 2%
  - 0.9%, line `286: Wide sar(uint64_t s) const { const bool neg = top_bit(); if (s >= Bits) return neg ? ones() : Wide(); Wide r = shr(s); if (neg && s > 0) r = r | ones().shl(Bits - s); return r; }`
  - 0.9%, line `452324: const bool t0 = (((_rose & 0x1ULL)) != 0);`
  - 0.9%, line `87390: s13901_rs1_rev = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s13858_data_o_325), 1u);`
  - 0.4%, line `544: else return std::less<K>{}(x, y);`
  - 0.4%, line `374309: s6496_rs1_rev = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s5912_val_o), 1u);`
  - 0.3%, line `453954: try { seq2294(); } catch (const ModelExit&) { if (_finished) throw; }`
- **XiangShan**, 0.86 of Verilator's speed. Functions: `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 8%, `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 8%, `to_ullong` 3%
  - 0.3%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (static_cast<uint64_t>(s79266_data_next_1) << 1) | (static_cast<uint64_t>(s79267_data_next_2) << 2) | (static_cast<uint64_t>(s79268_data_next_3) `
  - 0.2%, line `1538646: _now255702_ = static_cast<uint64_t>((static_cast<uint64_t>(((((static_cast<uint64_t>(R0.s58634_outputEntries_1_bits_inst) >> 30) & 1ULL) | (((static_cast<uint64_t>(R0.s58634_outputEntries_1_bits_inst) >> 29) & 1ULL) << 1) | (((static_cast<u`
  - 0.2%, line `1285999: _now30554_ = vsim_rt::Wide<288>::zero().put_u64(0, 32, (static_cast<uint64_t>(R0.s27960_ghv_0) | (static_cast<uint64_t>(R0.s27961_ghv_1) << 1) | (static_cast<uint64_t>(R0.s27962_ghv_2) << 2) | (static_cast<uint64_t>(R0.s27963_ghv_3) << 3) |`
  - 0.2%, line `922269: s295305__GEN_0 = vsim_rt::Wide<768>::zero().put_u64(0, 6, 0x0ULL).put_u64(6, 6, static_cast<uint64_t>(s255124_io_perf_0_value)).put_u64(12, 6, static_cast<uint64_t>(s255125_io_perf_1_value)).put_u64(18, 6, static_cast<uint64_t>(s255126_io_p`
  - 0.2%, line `1538570: _now255476_ = static_cast<uint8_t>(static_cast<uint64_t>(((static_cast<uint64_t>(((((static_cast<uint64_t>(R0.s58613_outputEntries_0_bits_inst) >> 31) & 1ULL) | (((static_cast<uint64_t>(R0.s58613_outputEntries_0_bits_inst) >> 30) & 1ULL) <<`
  - 0.1%, line `231181: if (((((~static_cast<uint64_t>(s350090_o_reset)) & 0x1ULL) & ((~(((~static_cast<uint64_t>(s337893_io_deq_valid)) & 0x1ULL) | ((~((static_cast<uint64_t>(s4666__GEN_1) >> 0) & 1ULL)) & 0x1ULL))) & 0x1ULL)) != 0)) {`
- **AXI-Crossbar**, 0.90 of Verilator's speed. Functions: `eval_p0` 13%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6%, `_settle_part27` 4%
  - 0.8%, line `79929: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.5%, line `73642: _run[5] &= 0x3fULL;`
  - 0.5%, line `80449: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x4000ULL)) != 0)) { try { seq748(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.5%, line `80439: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10ULL)) != 0)) { try { seq733(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.4%, line `80262: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x80ULL)) != 0)) {`
  - 0.4%, line `73683: if (_run[22]) _settle_part22();`

## Notes

- NVDLA waveforms: verilate: stopped after 900 s

## Waveform tools

- FIR-direct (1.1 MB): wavetools same in 0.04 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- FIR-bank (83.9 MB): wavetools same in 0.84 s, WaveForge same in 0.18 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-stream (11.5 MB): wavetools same in 0.19 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-parallel (242.1 MB): wavetools same in 2.71 s, WaveForge same in 0.98 s. Values written twice at one time: VeloSim 0, Verilator 0
- RV32I (3.4 MB): wavetools same in 0.07 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- PicoRV32 (2.9 MB): wavetools same in 0.07 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- Servant (1.6 MB): wavetools same in 0.09 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH1 (26.1 MB): wavetools same in 1.07 s, WaveForge same in 0.32 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E902 (59.8 MB): wavetools same in 1.69 s, WaveForge same in 0.56 s. Values written twice at one time: VeloSim 0, Verilator 0
- AES (4.8 MB): wavetools same in 0.08 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- SHA256 (7.7 MB): wavetools same in 0.12 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- ChaCha20 (22.0 MB): wavetools same in 0.26 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- CVFPU (78.8 MB): wavetools same in 0.78 s, WaveForge same in 0.21 s. Values written twice at one time: VeloSim 0, Verilator 0
- JPEG (3.2 MB): wavetools same in 0.09 s, WaveForge same in 0.03 s. Values written twice at one time: VeloSim 0, Verilator 0
- SDRAM (0.2 MB): wavetools same in 0.05 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ethernet10G (12.9 MB): wavetools same in 0.21 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- ModExp (20.7 MB): wavetools same in 0.16 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- NoC-8x8 (170.2 MB): wavetools same in 1.64 s, WaveForge same in 0.74 s. Values written twice at one time: VeloSim 0, Verilator 0
- AXI-Crossbar (325.9 MB): wavetools same in 2.37 s, WaveForge same in 0.80 s. Values written twice at one time: VeloSim 0, Verilator 0
- biRISC-V (10.6 MB): wavetools same in 0.17 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ibex (13.1 MB): wavetools same in 0.20 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- HummingbirdV2-E203 (3.8 MB): wavetools same in 0.51 s, WaveForge same in 0.27 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EL2 (62.2 MB): wavetools same in 3.12 s, WaveForge same in 0.72 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH2 (152.3 MB): wavetools same in 6.68 s, WaveForge same in 1.77 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E906 (98.6 MB): wavetools same in 6.47 s, WaveForge same in 1.98 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C906 (17.5 MB): wavetools same in 1.70 s, WaveForge same in 0.57 s. Values written twice at one time: VeloSim 0, Verilator 0
- Vortex (26.1 MB): wavetools same in 0.48 s, WaveForge same in 0.20 s. Values written twice at one time: VeloSim 0, Verilator 0
- Caliptra (103.5 MB): wavetools same in 6.80 s, WaveForge same in 2.33 s. Values written twice at one time: VeloSim 0, Verilator 0
- BlackParrot (85.2 MB): wavetools same in 2.96 s, WaveForge same in 1.40 s. Values written twice at one time: VeloSim 0, Verilator 0
- HammerBlade (82.6 MB): wavetools same in 1.43 s, WaveForge same in 0.70 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenPiton (24.5 MB): wavetools same in 1.07 s, WaveForge same in 0.44 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenTitan (164.6 MB): wavetools same in 10.48 s, WaveForge same in 5.42 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C910 (63.0 MB): wavetools same in 15.99 s, WaveForge same in 4.97 s. Values written twice at one time: VeloSim 0, Verilator 0

## VeloSim's hot spots

- **FIR-direct**: `eval_p0` 34% (was 33%), `_settle_plain0` 29% (was 28%), `_settle_after` 7% (was 7%), `seq0` 7% (was 7%), `_osc_tick` 5% (was 6%)
  - 29.3%, line `421: _settle_plain(_moved);`
  - 11.3%, line `615: commit0();`
  - 5.7%, line `599: const bool t0 = (c0 && !prev_e0_0);`
- **FIR-bank**: `eval_p0` 58% (was 55%), `commit0` 24% (was 24%), `_settle_plain0` 6% (was 7%), `vsim_rt::SettleTimer::step` 2% (was 1%), `put` 2% (was 2%)
  - 17.7%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 5.2%, line `93: first = N;`
  - 2.3%, line `416: q_a7_x.put((int64_t{_i195}), vsim_shr((vsim_shr(static_cast<uint64_t>(R0.s9_random), static_cast<uint64_t`
- **FFT-stream**: `_settle_plain0` 27% (was 28%), `void Vt::_seq_group0_0<false>` 25% (was 24%), `commit0` 19% (was 17%), `eval_p0` 9% (was 8%), `_settle_after` 3% (was 3%)
  - 3.6%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 2.3%, line `93: first = N;`
  - 1.4%, line `82: bool empty() const { return first >= end; }`
- **FFT-parallel**: `_settle_plain0` 75% (was 76%), `seq0` 7% (was 7%), `eval_p0` 7% (was 6%), `library (library)` 6% (was 6%), `put` 1% (was 2%)
  - 2.0%, line `2594: q_a2_ii.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
  - 1.9%, line `2592: s12_s = static_cast<uint32_t>((static_cast<uint64_t>(s12_s) ^ (vsim_shl(static_cast<uint64_t>(s12_s), 0x`
  - 0.9%, line `2593: q_a1_ir.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
- **RV32I**: `eval_p0` 18% (was 16%), `eval` 14% (was 12%), `_settle_plain0` 12% (was 9%), `_coro_settle` 8% (was 8%), `_coro_check_triggers` 5% (was 8%)
  - 6.1%, line `409: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clo`
  - 3.8%, line `873: const bool _wait = _held || !_coro_quiet();`
  - 2.9%, line `680: s65_wb_data = static_cast<uint32_t>(((static_cast<uint64_t>(s49_is_lui) != 0) ? static_cast<uint64_t>(s38`
- **PicoRV32**: `_settle_plain0` 18% (was 18%), `eval_p0` 14% (was 17%), `commit0` 12% (was 13%), `eval` 11% (was 9%), `seq6` 10% (was 8%)
  - 7.9%, line `3690: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.5%, line `928: _coro_sched.call_after(_coro_now(), 5000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
  - 4.2%, line `3756: _settle();`
- **Servant**: `_settle_plain0` 26% (was 29%), `commit0` 16% (was 14%), `eval_p0` 10% (was 11%), `void Vt::_seq_group0_0<false>` 9% (was 9%), `eval` 7% (was 6%)
  - 11.9%, line `2685: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.2%, line `2686: if (!q_a64_mem.empty()) {`
  - 1.9%, line `2447: _choose_version();`
- **VeeR-EH1**: `mark_readers<unsigned short, 3776UL, 1426UL, 1430UL>` 6% (was 4%), `_settle_part27` 6% (was 6%), `_settle_part10` 4% (was 4%), `_settle_part19` 3% (was 2%), `_settle_part20` 3% (was 4%)
  - 2.1%, line `69965: N0.s26546_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a26545_mem, static_cast<ui`
  - 1.9%, line `46607: s22352_dec_csr_rddata_d = static_cast<uint32_t>(((static_cast<uint64_t>((((static_cast<uint64_t>(static`
  - 0.7%, line `41797: s19550_w0v = static_cast<uint32_t>((static_cast<uint64_t>(s19550_w0v) & ~_t27233) | (((static_cast<uint`
- **XuanTie-E902**: `eval_p0` 10% (was 10%), `_settle_part15` 7% (was 7%), `_settle_part0` 6% (was 6%), `_settle_part17` 4% (was 0%), `_settle_part26` 4% (was 5%)
  - 0.6%, line `92256: if ((_now & 0x20000ULL)) _clocked81();`
  - 0.6%, line `86308: { const uint64_t _new = -static_cast<uint64_t>((_moved & 0x4000000000000000ULL) != 0); _run[26] |= _new`
  - 0.5%, line `6541: _settle();`
- **AES**: `_settle_plain0` 22% (was 18%), `eval_p0` 16% (was 18%), `commit0` 12% (was 13%), `_settle_part0` 7% (was 8%), `get64` 4% (was 4%)
  - 7.9%, line `3410: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 6.1%, line `3447: if (t2) { _seq_group0_0(); }`
  - 2.5%, line `744: lv112_ws1 = static_cast<uint64_t>(fn97_mixw(static_cast<uint64_t>(lv108_w1)));`
- **SHA256**: `eval_p0` 29% (was 32%), `commit0` 21% (was 21%), `_settle_plain0` 20% (was 21%), `_settle_after` 7% (was 8%), `int exercise<Vt>` 7% (was 3%)
  - 14.6%, line `2381: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 5.8%, line `2178: _choose_version();`
  - 3.6%, line `82: bool empty() const { return first >= end; }`
- **ChaCha20**: `eval_p0` 35% (was 36%), `_settle_plain0` 33% (was 38%), `_settle_after` 6% (was 6%), `int exercise<Vt>` 6% (was 3%), `_osc_tick` 4% (was 5%)
  - 12.0%, line `3226: commit0();`
  - 4.6%, line `3010: _choose_version();`
  - 2.6%, line `3346: if (_finishing) _finished = true;`
- **CVFPU**: `_settle_plain0` 42% (was 39%), `_settle_plain1` 24% (was 26%), `_settle_plain3` 5% (was 5%), `_settle_plain2` 5% (was 7%), `_sva_tick` 4% (was 3%)
  - 1.3%, line `24787: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.1%, line `25838: _osc_tick(); if (_finished) return; _sva_tick(); if (!_finished) eval_p0(); if (!_finished) _sva_observ`
  - 0.8%, line `20982: s2799_in_tmp = static_cast<uint64_t>(vsim_bits_back(static_cast<uint64_t>(static_cast<uint64_t>(s2687_e`
- **JPEG**: `eval_p0` 24% (was 23%), `_settle_plain0` 18% (was 18%), `commit0` 14% (was 14%), `_settle_plain1` 8% (was 7%), `void Vt::_seq_group0_3<false>` 7% (was 8%)
  - 6.5%, line `11871: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.3%, line `82: bool empty() const { return first >= end; }`
  - 1.5%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
- **SDRAM**: `eval_p0` 21% (was 20%), `_settle_plain0` 21% (was 22%), `commit0` 11% (was 10%), `void Vt::_seq_group0_1<false>` 8% (was 8%), `void Vt::_seq_group0_75<false>` 7% (was 9%)
  - 6.8%, line `1423: for (const Nba& w : q_a252_mem) a252_mem[w.idx] = static_cast<uint16_t>((static_cast<uint64_t>(a252_mem[`
  - 3.7%, line `1213: _choose_version();`
  - 3.6%, line `1415: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
- **Ethernet10G**: `_settle_plain0` 17% (was 14%), `eval_p0` 16% (was 16%), `eval` 11% (was 12%), `commit0` 11% (was 12%), `seq0` 5% (was 4%)
  - 5.7%, line `5566: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.6%, line `2245: _coro_sched.call_after(_coro_now(), 25000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this,`
  - 2.4%, line `5631: const bool _wait = _held || !_coro_quiet();`
- **ModExp**: `eval_p0` 34% (was 35%), `void Vt::_seq_group0_0<false>` 18% (was 16%), `_settle_plain0` 16% (was 17%), `add_carry` 8% (was 8%), `_settle_after` 5% (was 5%)
  - 16.1%, line `908: commit0();`
  - 10.4%, line `680: s26_plus_b = (R0.s25_acc + (((R0.s28_shift).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uin`
  - 7.4%, line `681: s27_plus_n = (s26_plus_b + (((s26_plus_b).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uint3`
- **NoC-8x8**: `_shared0` 32% (was 31%), `_settle_plain0` 20% (was 20%), `commit0` 14% (was 14%), `library (library)` 2% (was 1%), `vsim_pick<unsigned long, unsigned long, unsigned long, unsigned long>` 1% (was 0%)
  - 8.6%, line `98: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 4.2%, line `89: bool empty() const { return first >= end; }`
  - 0.6%, line `100: first = N;`
- **AXI-Crossbar**: `eval_p0` 13% (was 12%), `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6% (was 5%), `_settle_part27` 4% (was 4%), `_settle_after` 4% (was 4%), `_settle_part20` 3% (was 2%)
  - 0.8%, line `79929: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.5%, line `73642: _run[5] &= 0x3fULL;`
  - 0.5%, line `80449: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x4000ULL)) != 0)) { try { seq748(); } catch (const ModelExit`
- **biRISC-V**: `_settle_plain0` 36% (was 33%), `commit0` 10% (was 11%), `eval_p0` 7% (was 9%), `seq77` 7% (was 4%), `void Vt::_seq_group0_1<false>` 5% (was 5%)
  - 2.7%, line `11512: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.4%, line `8204: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
  - 1.4%, line `8190: if ((static_cast<uint64_t>(vsim_ard(a925_btb_pc_q, vsim_sext(static_cast<uint64_t>(s937_i0), 32), 0) == `
- **Ibex**: `_settle_plain2` 36% (was 34%), `_settle_plain1` 17% (was 16%), `eval_p0` 13% (was 13%), `_settle_plain0` 9% (was 11%), `void Vt::_seq_group0_0<false>` 4% (was 3%)
  - 0.9%, line `17534: _settle_plain(_moved);`
  - 0.9%, line `17990: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 0.9%, line `17552: }`
- **XiangShan**: `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 8% (was 8%), `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 8% (was 6%), `to_ullong` 3% (was 3%), `_clocked130` 2% (was 2%), `_clocked823` 2% (was 2%)
  - 0.3%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1538646: _now255702_ = static_cast<uint64_t>((static_cast<uint64_t>(((((static_cast<uint64_t>(R0.s58634_output`
  - 0.2%, line `1285999: _now30554_ = vsim_rt::Wide<288>::zero().put_u64(0, 32, (static_cast<uint64_t>(R0.s27960_ghv_0) | (sta`
- **HummingbirdV2-E203**: `_settle_part39` 9% (was 7%), `_settle_part35` 8% (was 6%), `_dispatch0_0` 7% (was 6%), `_settle_part38` 7% (was 10%), `_settle_part32` 7% (was 6%)
  - 0.9%, line `121059: if (_marked & 0xff00ULL) _now = (_now & 0xffffffffffff00ffULL) | static_cast<uint64_t>(static_cast<uin`
  - 0.8%, line `111087: s5529_read_csr_dat = static_cast<uint32_t>(((((((((((((((((((((((((0x0ULL | ((static_cast<uint64_t>(st`
  - 0.8%, line `114964: }`
- **VeeR-EL2**: `_settle_part33` 4% (was 5%), `_settle_part4` 3% (was 0%), `_settle_part30` 3% (was 3%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 287ul, 2260ul, 1481ul>` 3% (was 4%), `_settle_part7` 3% (was 4%)
  - 2.5%, line `111479: N0.s41844_rdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a41863_mem, static_cast<uin`
  - 1.1%, line `49898: for (int32_t _i27679 = 0; _i27679 <= 255; _i27679 += 1) {`
  - 1.0%, line `49921: for (int32_t _i27678 = 0; _i27678 <= 255; _i27678 += 1) {`
- **VeeR-EH2**: `_settle_part77` 6% (was 6%), `eval_p0` 5% (was 4%), `mark_readers<unsigned short, 9728UL, 4227UL, 4427UL>` 4% (was 3%), `_settle_part79` 3% (was 3%), `_settle_after` 3% (was 2%)
  - 0.9%, line `204217: N0.s73490_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a73489_mem, static_cast<u`
  - 0.6%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.5%, line `544: else return std::less<K>{}(x, y);`
- **XuanTie-E906**: `eval_p0` 7% (was 7%), `mark_readers<unsigned short, 4480UL, 2828UL, 4025UL>` 5% (was 4%), `_settle_after` 4% (was 4%), `_settle_part3` 4% (was 3%), `_settle_part89` 3% (was 2%)
  - 0.5%, line `242150: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.3%, line `244772: N0.s2278_PortADataOut = static_cast<uint8_t>(vsim_ard(a2277_mem, static_cast<int64_t>(static_cast<uint`
  - 0.3%, line `19242: return !_finished && !_coro_busy();`
- **XuanTie-C906**: `commit0` 7% (was 8%), `_dispatch0_0` 4% (was 3%), `_settle_after` 4% (was 4%), `_settle_part113` 4% (was 4%), `eval_p0` 2% (was 2%)
  - 0.5%, line `309168: N0.s49455_PortADataOut = static_cast<uint8_t>(vsim_ard(a49454_mem, static_cast<int64_t>(static_cast<ui`
  - 0.3%, line `161019: s4264_ifu_dtu_exe_addr0 = static_cast<uint64_t>(((static_cast<uint64_t>(static_cast<uint64_t>(static_c`
  - 0.3%, line `334929: N0.s49339_PortADataOut = static_cast<uint8_t>(vsim_ard(a49338_mem, static_cast<int64_t>(static_cast<ui`
- **Vortex**: `eval_p0` 4% (was 3%), `library (library)` 4% (was 4%), `_settle_after` 3% (was 2%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 76ul, 1209ul, 1116ul>` 3% (was 3%), `snap0` 3% (was 4%)
  - 1.4%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.6%, line `488: template <class T, size_t N> static inline uint64_t vsim_ard(const std::array<T, N>& a, int64_t i, int64_`
  - 0.3%, line `157630: if (_stores & 0x40000000000ULL) {`
- **Caliptra**: `vsim_rt::VProcActiveGuard::VProcActiveGuard` 7% (was 6%), `_settle_after` 6% (was 5%), `commit0` 2% (was 2%), `_sf_clear131956` 2% (was 2%), `_dispatch0_19` 2% (was 1%)
  - 0.9%, line `1625859: for (int _it = 0; _run[229] | _run[230] | _run[231] | _run[232] | _run[233] | _run[234] | _run[235] |`
  - 0.6%, line `324: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.5%, line `1037500: if ((static_cast<uint64_t>((static_cast<uint64_t>(((vsim_slice_shr(static_cast<uint64_t>(s151381_fiel`
- **NVDLA**: `_settle_after` 14% (was 16%), `std::vector<unsigned int, std::allocator<unsigned int> >::_M_fill_assign` 6% (was 5%), `list_changes<true, Vt::NbaRegs0>` 5% (was 5%), `to_ullong` 4% (was 4%), `eval_p0` 4% (was 3%)
  - 2.1%, line `213: uint64_t bit(int64_t i) const { return (i >= 0 && i < static_cast<int64_t>(Bits)) ? ((w[i >> 6] >> (i & 6`
  - 1.4%, line `236: friend Wide operator~(const Wide& a) { Wide r; for (unsigned i = 0; i < Words; ++i) r.w[i] = ~a.w[i]; r.n`
  - 1.1%, line `2641046: s334081_r0_dout_tmp.set_u64(_t784427, 1, ((((R0.s334080_collision_ff).bit(vsim_sext(static_cast<uint6`
- **BlackParrot**: `_settle_after` 6% (was 6%), `eval_p0` 5% (was 4%), `_settle_part336` 2% (was 2%), `_settle_part334` 2% (was 1%), `_settle_part24` 2% (was 1%)
  - 0.9%, line `286: Wide sar(uint64_t s) const { const bool neg = top_bit(); if (s >= Bits) return neg ? ones() : Wide(); Wid`
  - 0.9%, line `452324: const bool t0 = (((_rose & 0x1ULL)) != 0);`
  - 0.9%, line `87390: s13901_rs1_rev = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s13858_data_o_325), `
- **HammerBlade**: `_settle_after` 8% (was 7%), `eval_p0` 5% (was 6%), `_settle_part244` 2% (was 2%), `commit0` 1% (was 1%), `_settle_part245` 1% (was 2%)
  - 0.4%, line `380078: const bool t4 = (((_fell & 0x4ULL)) != 0);`
  - 0.4%, line `380077: const bool t3 = (((_rose & 0x4ULL)) != 0);`
  - 0.4%, line `272688: void _settle_part243() {`
- **OpenPiton**: `commit0` 9% (was 8%), `_settle_part91` 6% (was 6%), `_settle_after` 6% (was 5%), `library (library)` 4% (was 4%), `mark_readers<unsigned short, 8832UL, 2041UL, 2187UL>` 4% (was 3%)
  - 3.6%, line `89: bool empty() const { return first >= end; }`
  - 1.2%, line `205810: q_a12073_btb_q.push_back({static_cast<uint32_t>(_k), _src[_sk]});`
  - 0.5%, line `164911: _run[72] &= 0x7ffULL;`
- **OpenTitan**: `_settle_part564` 12% (was 11%), `library (library)` 9% (was 10%), `_settle_part563` 8% (was 9%), `_settle_after` 7% (was 6%), `_settle_part567` 4% (was 4%)
  - 0.7%, line `1229870: { const uint64_t _new = -static_cast<uint64_t>((!(_was380299 == s316372_tl_d_i_1) | !(_was380300 == s`
  - 0.6%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.4%, line `335: for (unsigned k = 0; k + 1 < n; ++k) { to[k] = rest | (v.w[k] << off); rest = v.w[k] >> (64 - off); }`
- **XuanTie-C910**: `_settle_after` 6% (was 5%), `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1725ul, 20391ul, 27628ul>` 4% (was 1%), `mark_readers<unsigned short, 63808UL, 20391UL, 27628UL>` 3% (was 5%), `list_changes<true, Vt::NbaRegs0>` 2% (was 2%), `to_ullong` 2% (was 2%)
  - 0.2%, line `1850080: if (const uint64_t _now = _run[900] & 0x3e0000001fbfffULL; _now) {`
  - 0.2%, line `1708036: if ((static_cast<uint64_t>(!(static_cast<uint64_t>(s191146_idu_rst_b) != 0)) != 0)) {`
  - 0.2%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`

## Uncertain timings

- FIR-direct: Windows was 29% busy before the runs, Windows was 34% busy after the runs, Windows was up to 29% busy between the runs, Verilator's runs went from 3.28M to 4.16M
- FIR-bank: Windows was 25% busy before the runs, Windows was 25% busy after the runs, Windows was up to 35% busy between the runs
- FFT-stream: Windows was 24% busy before the runs, Windows was 29% busy after the runs, Windows was up to 37% busy between the runs
- FFT-parallel: Windows was 31% busy before the runs, Windows was 29% busy after the runs, Windows was up to 40% busy between the runs
- RV32I: Windows was 30% busy before the runs, Windows was 25% busy after the runs, Windows was up to 30% busy between the runs
- PicoRV32: Windows was 42% busy before the runs, Windows was 29% busy after the runs, Windows was up to 32% busy between the runs
- Servant: Windows was 18% busy before the runs, Windows was 25% busy after the runs, Windows was up to 31% busy between the runs
- VeeR-EH1: Windows was 18% busy before the runs, Windows was 26% busy after the runs, Windows was up to 30% busy between the runs
- XuanTie-E902: Windows was 27% busy before the runs, Windows was 22% busy after the runs, Windows was up to 30% busy between the runs
- AES: Windows was 23% busy before the runs, Windows was 26% busy after the runs, Windows was up to 24% busy between the runs
- SHA256: Windows was 30% busy before the runs, Windows was 22% busy after the runs, Windows was up to 31% busy between the runs
- ChaCha20: Windows was 32% busy before the runs, Windows was 38% busy after the runs, Windows was up to 29% busy between the runs
- CVFPU: Windows was 31% busy before the runs, Windows was up to 32% busy between the runs
- JPEG: Windows was 21% busy before the runs, Windows was 40% busy after the runs, Windows was up to 38% busy between the runs
- SDRAM: Windows was 18% busy before the runs, Windows was 21% busy after the runs, Windows was up to 23% busy between the runs, Verilator's runs went from 3.10M to 3.75M
- Ethernet10G: Windows was 29% busy before the runs, Windows was 35% busy after the runs, Windows was up to 32% busy between the runs
- ModExp: Windows was 29% busy before the runs, Windows was 16% busy after the runs, Windows was up to 29% busy between the runs
- NoC-8x8: Windows was 23% busy before the runs, Windows was 36% busy after the runs, Windows was up to 44% busy between the runs
- AXI-Crossbar: Windows was 28% busy before the runs, Windows was 29% busy after the runs, Windows was up to 33% busy between the runs
- biRISC-V: Windows was 43% busy before the runs, Windows was 26% busy after the runs, Windows was up to 26% busy between the runs, Verilator's runs went from 980.4K to 1.13M
- Ibex: Windows was 50% busy before the runs, Windows was 20% busy after the runs, Windows was up to 40% busy between the runs
- XiangShan: Windows was 24% busy before the runs, Windows was 43% busy after the runs, Windows was up to 27% busy between the runs, VeloSim's runs went from 3.4K to 4.1K, Verilator's runs went from 4.2K to 4.9K
- HummingbirdV2-E203: Windows was 34% busy before the runs, Windows was 19% busy after the runs, Windows was up to 35% busy between the runs
- VeeR-EL2: Windows was 21% busy before the runs, Windows was 29% busy after the runs, Windows was up to 21% busy between the runs
- VeeR-EH2: Windows was 33% busy before the runs, Windows was up to 38% busy between the runs
- XuanTie-E906: Windows was 37% busy before the runs, Windows was 39% busy after the runs, Windows was up to 40% busy between the runs
- XuanTie-C906: Windows was 21% busy before the runs, Windows was 32% busy after the runs, Windows was up to 47% busy between the runs
- Vortex: Windows was 29% busy before the runs, Windows was 19% busy after the runs, Windows was up to 41% busy between the runs
- Caliptra: Windows was 29% busy before the runs, Windows was 26% busy after the runs, Windows was up to 31% busy between the runs, VeloSim's runs went from 1.4K to 1.7K
- NVDLA: Windows was 33% busy before the runs, Windows was 18% busy after the runs, Windows was up to 34% busy between the runs
- BlackParrot: Windows was 32% busy before the runs, Windows was up to 46% busy between the runs
- HammerBlade: Windows was 18% busy before the runs, Windows was 32% busy after the runs, Windows was up to 29% busy between the runs
- OpenPiton: Windows was 31% busy before the runs, Windows was 19% busy after the runs, Windows was up to 34% busy between the runs
- OpenTitan: Windows was 22% busy before the runs, Windows was 23% busy after the runs, Windows was up to 43% busy between the runs
- XuanTie-C910: Windows was 25% busy before the runs, Windows was 37% busy after the runs, Windows was up to 33% busy between the runs
