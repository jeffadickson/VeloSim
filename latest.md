# Speed run 2027-01-01

VeloSim `32dc657d3c`, front end `caf42db6aa`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.03 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| HammerBlade | amoadd | 116.4K | 46.3K | 2.5x slower (uncertain) | -7% | skipped | same |
| BlackParrot | cmark | 55.5K | 29.5K | 1.9x slower (uncertain) | -9% | skipped | same |
| XiangShan | cmark | 4.1K | 3.4K | 1.2x slower (uncertain) | -15% | skipped | not compared |
| AXI-Crossbar | random bursts, 8 masters, 8 memories | 279.2K | 252.3K | 1.1x slower (uncertain) | -4% | skipped | same |
| XuanTie-E906 | cmark | 122.9K | 132.2K | 1.08x faster (uncertain) | -5% | skipped | same as Verilator -O0 |
| Servant | cmark | 2.74M | 3.07M | 1.12x faster (uncertain) | -2% | skipped | same |
| XuanTie-C906 | cmark | 55.5K | 62.7K | 1.13x faster (uncertain) | -6% | skipped | same |
| OpenPiton | dhry | 72.3K | 84.3K | 1.16x faster (uncertain) | -4% | skipped | same |
| CVFPU | random double and single precision operations | 809.9K | 1.03M | 1.27x faster (uncertain) | -4% | skipped | same |
| Ibex | sorting, CRC, matrices, primes | 2.11M | 2.76M | 1.31x faster (uncertain) | -3% | skipped | same |
| HummingbirdV2-E203 | cmark | 502.4K | 663.2K | 1.32x faster (uncertain) | -5% | skipped | same as Verilator -O0 |
| Vortex | sgemm | 80.1K | 109.9K | 1.37x faster (uncertain) | -2% | skipped | same |
| VeeR-EH1 | cmark | 175.4K | 242.5K | 1.38x faster (uncertain) | -5% | skipped | same |
| XuanTie-E902 | cmark | 331.5K | 458.9K | 1.38x faster (uncertain) | -5% | skipped | same as Verilator -O0 |
| FFT-parallel | 64 points, 1 block per clock | 475.4K | 674.6K | 1.42x faster (uncertain) | -2% | skipped | same |
| PicoRV32 | Dhrystone | 3.69M | 5.42M | 1.47x faster (uncertain) | -2% | skipped | same |
| NoC-8x8 | random flits through 64 routers | 47.5K | 69.8K | 1.47x faster (uncertain) | -3% | skipped | same |
| VeeR-EL2 | cmark | 112.3K | 165.8K | 1.48x faster (uncertain) | -3% | skipped | same |
| biRISC-V | sorting, CRC, matrices, primes | 1.11M | 1.64M | 1.48x faster (uncertain) | -6% | skipped | same |
| JPEG | decodes a 256 x 192 picture | 1.81M | 2.74M | 1.51x faster (uncertain) | -4% | skipped | same |
| VeeR-EH2 | cmark | 49.5K | 76.9K | 1.55x faster (uncertain) | -7% | skipped | same |
| FFT-stream | 1024 points, 1 sample per clock | 3.47M | 5.87M | 1.69x faster (uncertain) | -4% | skipped | same |
| RV32I | Fibonacci loop | 4.29M | 7.30M | 1.70x faster (uncertain) | -3% | skipped | same |
| Caliptra | sha3 | 732 | 1.3K | 1.81x faster (uncertain) | -19% | skipped | differ |
| Ethernet10G | random packets, two clocks | 1.48M | 2.73M | 1.84x faster (uncertain) | -3% | skipped | same |
| XuanTie-C910 | cmark | 3.1K | 5.8K | 1.86x faster (uncertain) | -17% | skipped | not compared |
| FIR-bank | 32 taps, 16 channels | 2.72M | 5.49M | 2.02x faster (uncertain) | -2% | skipped | same |
| AES | encrypts and decrypts blocks | 2.89M | 6.29M | 2.17x faster (uncertain) | -3% | skipped | same |
| SDRAM | random bursts | 3.61M | 8.77M | 2.43x faster (uncertain) | -4% | skipped | same |
| ChaCha20 | key stream blocks | 4.35M | 10.66M | 2.45x faster (uncertain) | -2% | skipped | same |
| OpenTitan | cmark | 8.7K | 21.7K | 2.49x faster (uncertain) | -4% | skipped | same |
| SHA256 | hashes blocks | 4.66M | 12.03M | 2.58x faster (uncertain) | -3% | skipped | same |
| ModExp | 1,024-bit exponentiations | 2.81M | 10.66M | 3.79x faster (uncertain) | -4% | skipped | same |
| FIR-direct | 64 taps, 1 channel | 3.90M | 18.21M | 4.67x faster (uncertain) | -2% | skipped | same |
| NVDLA | conv | 1.0K | 8.1K | 8.04x faster (uncertain) | -13% | skipped | differ |

## Slower than the last time

- **Caliptra**: 1.81 of Verilator's speed, 1.94 the last time

## Where VeloSim is behind, worst first

- **HammerBlade**, 0.40 of Verilator's speed. Functions: `_settle_after` 8%, `eval_p0` 4%, `_settle_part245` 2%
  - 0.6%, line `363822: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | _run[251] | _run[252] | _run[253] | _run[254] | _run[255] | _run[256] | _run[257] | _run[258] | _run[259] | _run[260] | _run[261] | _run[2`
  - 0.4%, line `31465: ++_sva_pass_count;`
  - 0.4%, line `53661: }`
  - 0.3%, line `29467: ++_sva_pass_count;`
  - 0.3%, line `363229: s29816_yumi_i = static_cast<uint8_t>(((static_cast<uint64_t>(s29168_yumi_o) >> 1) & 1ULL));`
  - 0.3%, line `45751: }`
- **BlackParrot**, 0.53 of Verilator's speed. Functions: `eval_p0` 6%, `_settle_after` 4%, `void vsim_rt::mark_changed<false, Vt::NbaRegs0, 1717ul, 1716ul>` 2%
  - 1.2%, line `452325: const bool _vsTrig1 = (((_fell & 0x1ULL)) != 0);`
  - 0.7%, line `87390: s13901_rs1_rev = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s13858_data_o_325), 1u);`
  - 0.6%, line `452324: const bool _vsTrig0 = (((_rose & 0x1ULL)) != 0);`
  - 0.5%, line `286: Wide sar(uint64_t s) const { const bool neg = top_bit(); if (s >= Bits) return neg ? ones() : Wide(); Wide r = shr(s); if (neg && s > 0) r = r | ones().shl(Bits - s); return r; }`
  - 0.5%, line `369947: s7473_t_0 = static_cast<uint64_t>(vsim_stream_rl_u64<53>((static_cast<uint64_t>(s7462_reversed)), 1u));`
  - 0.4%, line `52952: }`
- **XiangShan**, 0.82 of Verilator's speed. Functions: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 12%, `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 3%, `to_ullong` 2%
  - 0.4%, line `1538502: _now255320_ = static_cast<uint8_t>(static_cast<uint64_t>(((static_cast<uint64_t>((static_cast<uint64_t>(s255419__cs_decoder_decoded_andMatrixOutputs_T_237) == 0xfffffULL)) | (static_cast<uint64_t>((static_cast<uint64_t>(s255417__cs_decoder_`
  - 0.3%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (static_cast<uint64_t>(s79266_data_next_1) << 1) | (static_cast<uint64_t>(s79267_data_next_2) << 2) | (static_cast<uint64_t>(s79268_data_next_3) `
  - 0.2%, line `1375649: _now83442_ = static_cast<uint8_t>(((((((((((((((((((((((R0.s78839_data).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uint32_t>(0xf00ULL)))) | (0x0ULL << 1)) + ((R0.s78839_data).bit(static_cast<int64_t>(static_cast<int32_t>(stat`
  - 0.2%, line `263048: void seq709() {`
  - 0.2%, line `834784: const auto _was250100 = s250054_intrEnable;`
  - 0.2%, line `1538742: _now275001_ = static_cast<uint8_t>(((static_cast<uint64_t>((static_cast<uint64_t>(s275160__GEN_0) != 0)) != 0) ? (static_cast<uint64_t>(s275158_read_by_0_1) & static_cast<uint64_t>(R0.s274715_r_strict)) : ((static_cast<uint64_t>(s275161__io`
- **AXI-Crossbar**, 0.90 of Verilator's speed. Functions: `eval_p0` 12%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 7%, `_settle_after` 6%
  - 0.6%, line `80447: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x1000ULL)) != 0)) { try { seq745(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.5%, line `73663: for (int _it = 0; _run[4] | _run[5] | _run[6] | _run[7] | _run[8] | _run[9] | _run[10] | _run[11] | _run[12] | _run[13] | _run[14] | _run[15] | _run[16] | _run[17] | _run[18] | _run[19] | _run[20] | _run[21] | _run[22] | _run[23] | _run[24]`
  - 0.5%, line `80449: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x4000ULL)) != 0)) { try { seq748(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.5%, line `9849: _settle();`
  - 0.4%, line `79929: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.4%, line `80441: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x40ULL)) != 0)) { try { seq736(); } catch (const ModelExit&) { if (_finished) throw; } }`

## Notes

- Caliptra waveforms: elaborate: stopped after 300 s
- NVDLA waveforms: verilate: stopped after 900 s

## Waveform tools

- FIR-direct (1.1 MB): wavetools same in 0.03 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- FIR-bank (83.9 MB): wavetools same in 0.92 s, WaveForge same in 0.20 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-stream (11.5 MB): wavetools same in 0.20 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-parallel (242.1 MB): wavetools same in 2.97 s, WaveForge same in 0.96 s. Values written twice at one time: VeloSim 0, Verilator 0
- RV32I (3.4 MB): wavetools same in 0.06 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- PicoRV32 (2.9 MB): wavetools same in 0.07 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- Servant (1.6 MB): wavetools same in 0.09 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH1 (26.1 MB): wavetools same in 1.13 s, WaveForge same in 0.38 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E902 (59.8 MB): wavetools same in 1.95 s, WaveForge same in 0.55 s. Values written twice at one time: VeloSim 0, Verilator 0
- AES (4.8 MB): wavetools same in 0.08 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- SHA256 (7.7 MB): wavetools same in 0.11 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- ChaCha20 (22.0 MB): wavetools same in 0.26 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- CVFPU (78.8 MB): wavetools same in 0.83 s, WaveForge same in 0.21 s. Values written twice at one time: VeloSim 0, Verilator 0
- JPEG (3.2 MB): wavetools same in 0.08 s, WaveForge same in 0.03 s. Values written twice at one time: VeloSim 0, Verilator 0
- SDRAM (0.2 MB): wavetools same in 0.05 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ethernet10G (12.9 MB): wavetools same in 0.21 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- ModExp (20.7 MB): wavetools same in 0.17 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- NoC-8x8 (170.2 MB): wavetools same in 1.98 s, WaveForge same in 0.77 s. Values written twice at one time: VeloSim 0, Verilator 0
- AXI-Crossbar (325.9 MB): wavetools same in 2.59 s, WaveForge same in 0.81 s. Values written twice at one time: VeloSim 0, Verilator 0
- biRISC-V (10.6 MB): wavetools same in 0.20 s, WaveForge same in 0.07 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ibex (13.1 MB): wavetools same in 0.20 s, WaveForge same in 0.06 s. Values written twice at one time: VeloSim 0, Verilator 0
- HummingbirdV2-E203 (3.8 MB): wavetools same in 0.52 s, WaveForge same in 0.31 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EL2 (62.2 MB): wavetools same in 3.16 s, WaveForge same in 0.78 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH2 (152.3 MB): wavetools same in 6.76 s, WaveForge same in 1.89 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E906 (98.6 MB): wavetools same in 6.49 s, WaveForge same in 1.96 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C906 (17.5 MB): wavetools same in 1.66 s, WaveForge same in 0.62 s. Values written twice at one time: VeloSim 0, Verilator 0
- Vortex (26.1 MB): wavetools same in 0.51 s, WaveForge same in 0.23 s. Values written twice at one time: VeloSim 0, Verilator 0
- BlackParrot (85.2 MB): wavetools same in 3.44 s, WaveForge same in 1.59 s. Values written twice at one time: VeloSim 0, Verilator 0
- HammerBlade (82.6 MB): wavetools same in 1.64 s, WaveForge same in 0.73 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenPiton (24.5 MB): wavetools same in 1.13 s, WaveForge same in 0.54 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenTitan (164.6 MB): wavetools same in 11.93 s, WaveForge same in 5.72 s. Values written twice at one time: VeloSim 0, Verilator 0

## VeloSim's hot spots

- **FIR-direct**: `eval_p0` 32% (was 34%), `_settle_plain0` 30% (was 29%), `_settle_after` 7% (was 7%), `seq0` 6% (was 7%), `_osc_tick` 6% (was 5%)
  - 30.0%, line `421: _settle_plain(_moved);`
  - 11.7%, line `615: commit0();`
  - 5.2%, line `414: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_checks(`
- **FIR-bank**: `eval_p0` 56% (was 58%), `commit0` 26% (was 24%), `_settle_plain0` 7% (was 6%), `_settle_after` 2% (was 2%), `_osc_tick` 2% (was 1%)
  - 16.8%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 7.1%, line `93: first = N;`
  - 1.6%, line `416: q_a7_x.put((int64_t{_i195}), vsim_shr((vsim_shr(static_cast<uint64_t>(R0.s9_random), static_cast<uint64_t`
- **FFT-stream**: `_settle_plain0` 29% (was 27%), `void Vt::_seq_group0_0<false>` 22% (was 25%), `commit0` 20% (was 19%), `eval_p0` 9% (was 9%), `void Vt::_seq_group0_80<false>` 3% (was 0%)
  - 3.5%, line `93: first = N;`
  - 2.1%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 1.5%, line `2067: for (const Nba& w : q_a136_delay_i) a136_delay_i[w.idx] = static_cast<uint32_t>((static_cast<uint64_t>(a`
- **FFT-parallel**: `_settle_plain0` 76% (was 75%), `seq0` 7% (was 7%), `eval_p0` 6% (was 7%), `library (library)` 5% (was 6%), `_settle_after` 1% (was 1%)
  - 2.5%, line `2594: q_a2_ii.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
  - 1.7%, line `2593: q_a1_ir.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
  - 1.2%, line `2591: s12_s = static_cast<uint32_t>((static_cast<uint64_t>(s12_s) ^ vsim_shr(static_cast<uint64_t>(s12_s), 0x1`
- **RV32I**: `eval_p0` 17% (was 18%), `eval` 13% (was 14%), `_settle_plain0` 10% (was 12%), `_coro_settle` 8% (was 8%), `_coro_check_triggers` 7% (was 5%)
  - 4.5%, line `680: s65_wb_data = static_cast<uint32_t>(((static_cast<uint64_t>(s49_is_lui) != 0) ? static_cast<uint64_t>(s38`
  - 4.3%, line `873: const bool _wait = _held || !_coro_quiet();`
  - 4.2%, line `409: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clo`
- **PicoRV32**: `_settle_plain0` 19% (was 18%), `eval_p0` 18% (was 14%), `commit0` 15% (was 12%), `eval` 11% (was 11%), `_seq_group0_0` 9% (was 8%)
  - 9.5%, line `3690: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.4%, line `928: _coro_sched.call_after(_coro_now(), 5000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
  - 2.9%, line `3691: if (!q_a4_memory.empty()) {`
- **Servant**: `_settle_plain0` 29% (was 26%), `commit0` 14% (was 16%), `eval_p0` 11% (was 10%), `void Vt::_seq_group0_0<false>` 10% (was 9%), `_coro_settle` 7% (was 6%)
  - 10.8%, line `2685: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.2%, line `2686: if (!q_a64_mem.empty()) {`
  - 2.1%, line `1011: _coro_sched.call_after(_coro_now(), 31ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
- **VeeR-EH1**: `mark_readers<unsigned short, 3776UL, 1426UL, 1430UL>` 6% (was 6%), `_settle_part19` 4% (was 3%), `_settle_part27` 3% (was 6%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 163ul, 1426ul, 1430ul>` 3% (was 3%), `_settle_part9` 3% (was 3%)
  - 1.4%, line `46607: s22352_dec_csr_rddata_d = static_cast<uint32_t>(((static_cast<uint64_t>((((static_cast<uint64_t>(static`
  - 1.3%, line `69965: N0.s26546_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a26545_mem, static_cast<ui`
  - 0.4%, line `544: else return std::less<K>{}(x, y);`
- **XuanTie-E902**: `eval_p0` 11% (was 10%), `_settle_part0` 7% (was 6%), `_settle_part15` 6% (was 7%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 89ul, 942ul, 1455ul>` 4% (was 4%), `_settle_part19` 4% (was 3%)
  - 1.0%, line `91752: const uint64_t _levels = static_cast<uint64_t>(_vsClock0) | static_cast<uint64_t>(_vsClock1) << 1 | sta`
  - 0.6%, line `91755: const bool _vsTrig0 = (((_rose & 0x1ULL) | (_fell & 0x2ULL)) != 0);`
  - 0.6%, line `6735: _coro_sched.call_after(_coro_now(), 50ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
- **AES**: `_settle_plain0` 21% (was 22%), `eval_p0` 18% (was 16%), `commit0` 12% (was 12%), `_settle_part0` 8% (was 7%), `_settle_after` 5% (was 4%)
  - 7.7%, line `3410: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 6.2%, line `3447: if (_vsTrig2) { _seq_group0_0(); }`
  - 2.4%, line `743: lv111_ws0 = static_cast<uint64_t>(fn97_mixw(static_cast<uint64_t>(lv107_w0)));`
- **SHA256**: `eval_p0` 31% (was 29%), `_settle_plain0` 21% (was 20%), `commit0` 19% (was 21%), `_settle_after` 9% (was 7%), `int exercise<Vt>` 6% (was 7%)
  - 12.7%, line `2381: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 5.6%, line `2178: _choose_version();`
  - 2.7%, line `2400: if (!(_vsTrig0 || _vsTrig1 || _vsTrig2 || _vsTrig3)) break;`
- **ChaCha20**: `_settle_plain0` 37% (was 33%), `eval_p0` 32% (was 35%), `_settle_after` 10% (was 6%), `seq1` 4% (was 3%), `int exercise<Vt>` 3% (was 6%)
  - 11.7%, line `3226: commit0();`
  - 3.5%, line `3007: _seen_touches = vsim_rt::g_touches.count;`
  - 3.5%, line `3010: _choose_version();`
- **CVFPU**: `_settle_plain0` 39% (was 42%), `_settle_plain1` 26% (was 24%), `_settle_plain2` 7% (was 5%), `_settle_plain3` 5% (was 5%), `_sva_tick` 4% (was 4%)
  - 1.6%, line `24787: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.2%, line `20655: s823_is_up_cast = static_cast<uint8_t>(static_cast<uint64_t>(fn3_fp_width(static_cast<uint64_t>(s87_dst`
  - 1.0%, line `25838: _osc_tick(); if (_finished) return; _sva_tick(); if (!_finished) eval_p0(); if (!_finished) _sva_observ`
- **JPEG**: `eval_p0` 27% (was 24%), `commit0` 15% (was 14%), `_settle_plain0` 15% (was 18%), `_settle_plain1` 8% (was 8%), `void Vt::_seq_group0_3<false>` 7% (was 7%)
  - 5.9%, line `11871: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.8%, line `82: bool empty() const { return first >= end; }`
  - 2.7%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
- **SDRAM**: `_settle_plain0` 22% (was 21%), `eval_p0` 20% (was 21%), `commit0` 10% (was 11%), `void Vt::_seq_group0_1<false>` 9% (was 8%), `void Vt::_seq_group0_81<false>` 8% (was 0%)
  - 6.0%, line `1423: for (const Nba& w : q_a252_mem) a252_mem[w.idx] = static_cast<uint16_t>((static_cast<uint64_t>(a252_mem[`
  - 4.6%, line `2026: R0.s258_stage = static_cast<uint16_t>(((static_cast<uint64_t>(s260_read) != 0) ? vsim_ard(a252_mem, stat`
  - 2.9%, line `1213: _choose_version();`
- **Ethernet10G**: `eval_p0` 16% (was 16%), `_settle_plain0` 15% (was 17%), `eval` 11% (was 11%), `copy_registers<Vt::NbaRegs0>` 6% (was 0%), `commit0` 6% (was 11%)
  - 6.9%, line `5566: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.7%, line `2245: _coro_sched.call_after(_coro_now(), 25000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this,`
  - 2.4%, line `6261: _coro_check_triggers();`
- **ModExp**: `eval_p0` 33% (was 34%), `_settle_plain0` 18% (was 16%), `void Vt::_seq_group0_0<false>` 17% (was 18%), `add_carry` 8% (was 8%), `_settle_after` 4% (was 5%)
  - 17.4%, line `908: commit0();`
  - 12.9%, line `680: s26_plus_b = (R0.s25_acc + (((R0.s28_shift).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uin`
  - 7.3%, line `278: for (unsigned i = 0; i + ws < Words; ++i) { uint64_t v = w[i + ws] >> bs; if (bs && i + ws + 1 < Words) v`
- **NoC-8x8**: `_shared0` 32% (was 32%), `_settle_plain0` 21% (was 20%), `commit0` 11% (was 14%), `library (library)` 2% (was 2%), `eval_p0` 1% (was 0%)
  - 6.2%, line `98: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 3.2%, line `89: bool empty() const { return first >= end; }`
  - 0.7%, line `23628: v17 = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(v1), static_cast<int64_t>(vsim_sex`
- **AXI-Crossbar**: `eval_p0` 12% (was 13%), `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 7% (was 6%), `_settle_after` 6% (was 4%), `_settle_part27` 3% (was 4%), `_settle_part20` 3% (was 3%)
  - 0.6%, line `80447: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x1000ULL)) != 0)) { try { seq745(); } catch (const ModelExit`
  - 0.5%, line `73663: for (int _it = 0; _run[4] | _run[5] | _run[6] | _run[7] | _run[8] | _run[9] | _run[10] | _run[11] | _ru`
  - 0.5%, line `80449: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x4000ULL)) != 0)) { try { seq748(); } catch (const ModelExit`
- **biRISC-V**: `_settle_plain0` 39% (was 36%), `commit0` 10% (was 10%), `eval_p0` 7% (was 7%), `_seq_group0_179` 5% (was 0%), `seq77` 4% (was 7%)
  - 4.1%, line `11512: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.1%, line `8204: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
  - 1.4%, line `8230: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
- **Ibex**: `_settle_plain2` 36% (was 36%), `_settle_plain1` 18% (was 17%), `eval_p0` 12% (was 13%), `_settle_plain0` 10% (was 9%), `_settle_plain3` 4% (was 3%)
  - 1.1%, line `19688: _osc_tick(); if (_finished) return; if (!_finished) eval_p0();`
  - 1.1%, line `17534: _settle_plain(_moved);`
  - 0.8%, line `16845: s1598_shift_result_rev = static_cast<uint32_t>(vsim_bits_back(static_cast<uint64_t>(static_cast<uint64_`
- **XiangShan**: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 12% (was 8%), `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 3% (was 8%), `to_ullong` 2% (was 3%), `_clocked130` 2% (was 2%), `_clocked823` 2% (was 2%)
  - 0.4%, line `1538502: _now255320_ = static_cast<uint8_t>(static_cast<uint64_t>(((static_cast<uint64_t>((static_cast<uint64_`
  - 0.3%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1375649: _now83442_ = static_cast<uint8_t>(((((((((((((((((((((((R0.s78839_data).bit(static_cast<int64_t>(stat`
- **HummingbirdV2-E203**: `_settle_part38` 9% (was 7%), `_settle_part35` 8% (was 8%), `_settle_part37` 8% (was 6%), `_settle_part39` 7% (was 9%), `_dispatch0_0` 7% (was 7%)
  - 1.0%, line `13971: _coro_sched.call_after(_coro_now(), 2ULL, [](void* m) { static_cast<_Self*>(m)->_clock_1(); }, this, _c`
  - 0.7%, line `13836: _settle();`
  - 0.7%, line `140567: if ((_left != 1 && (_left || _coro_nba_pending || _coro_sched.busy)) || _sva_ticked || _sva_pending) _`
- **VeeR-EL2**: `_settle_part33` 4% (was 4%), `_settle_part30` 4% (was 3%), `eval_p0` 4% (was 3%), `_settle_part22` 3% (was 3%), `mark_readers<unsigned short, 5312UL, 2260UL, 1481UL>` 3% (was 0%)
  - 2.7%, line `111479: N0.s41844_rdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a41863_mem, static_cast<uin`
  - 0.8%, line `49921: for (int32_t _i27678 = 0; _i27678 <= 255; _i27678 += 1) {`
  - 0.7%, line `49898: for (int32_t _i27679 = 0; _i27679 <= 255; _i27679 += 1) {`
- **VeeR-EH2**: `_settle_part77` 6% (was 6%), `mark_readers<unsigned short, 9728UL, 4227UL, 4427UL>` 3% (was 4%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 594ul, 4227ul, 4427ul>` 3% (was 2%), `_settle_after` 3% (was 3%), `eval_p0` 3% (was 5%)
  - 0.8%, line `204217: N0.s73490_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a73489_mem, static_cast<u`
  - 0.5%, line `184578: _now75548_ = static_cast<uint8_t>(((((~((static_cast<uint64_t>(s39730_mcountinhibit) >> 3) & 1ULL)) & `
  - 0.4%, line `184037: _now40472_ = static_cast<uint32_t>((static_cast<uint64_t>(static_cast<uint8_t>(static_cast<uint8_t>(((`
- **XuanTie-E906**: `eval_p0` 5% (was 7%), `_settle_after` 5% (was 4%), `_settle_part89` 4% (was 3%), `mark_readers<unsigned short, 4480UL, 2828UL, 4025UL>` 4% (was 5%), `_settle_part1` 3% (was 3%)
  - 0.6%, line `19206: _settle();`
  - 0.3%, line `225356: }`
  - 0.3%, line `19686: if ((static_cast<uint64_t>(vsim_umod(static_cast<uint64_t>(static_cast<uint64_t>(R0.s9_cycle_count)), 0`
- **XuanTie-C906**: `commit0` 6% (was 7%), `_settle_part113` 4% (was 4%), `_settle_after` 3% (was 4%), `_dispatch0_0` 3% (was 4%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 586ul, 4532ul, 5528ul>` 3% (was 2%)
  - 0.4%, line `298699: if ((static_cast<uint64_t>(!(static_cast<uint64_t>(s38974_ciu_rst_b) != 0)) != 0)) {`
  - 0.3%, line `268904: if (_marked & 0xff00ULL) _now = (_now & 0xffffffffffff00ffULL) | static_cast<uint64_t>(static_cast<uin`
  - 0.3%, line `302755: if ((static_cast<uint64_t>(!(static_cast<uint64_t>(s38974_ciu_rst_b) != 0)) != 0)) {`
- **Vortex**: `mark_readers<unsigned short, 12672UL, 1209UL, 1116UL>` 4% (was 3%), `library (library)` 3% (was 4%), `snap0` 3% (was 3%), `eval_p0` 3% (was 4%), `_settle_after` 2% (was 3%)
  - 1.1%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.4%, line `164765: void _clocked30() {`
  - 0.3%, line `40: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
- **Caliptra**: `vsim_rt::VProcActiveGuard::VProcActiveGuard` 6% (was 7%), `_settle_after` 4% (was 6%), `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 3308ul, 9697ul, 7426ul>` 4% (was 2%), `_sva_tick` 2% (was 1%), `seq2730` 1% (was 0%)
  - 0.5%, line `1625859: for (int _it = 0; _run[229] | _run[230] | _run[231] | _run[232] | _run[233] | _run[234] | _run[235] |`
  - 0.5%, line `856314: if ((static_cast<uint64_t>((static_cast<uint64_t>(((vsim_slice_shr(static_cast<uint64_t>(s151381_field`
  - 0.5%, line `996547: if ((static_cast<uint64_t>((static_cast<uint64_t>(((vsim_slice_shr(static_cast<uint64_t>(s151381_field`
- **NVDLA**: `_settle_after` 15% (was 14%), `std::vector<unsigned int, std::allocator<unsigned int> >::_M_fill_assign` 6% (was 6%), `list_changes<true, Vt::NbaRegs0>` 5% (was 5%), `eval_p0` 4% (was 4%), `to_ullong` 4% (was 4%)
  - 1.6%, line `213: uint64_t bit(int64_t i) const { return (i >= 0 && i < static_cast<int64_t>(Bits)) ? ((w[i >> 6] >> (i & 6`
  - 1.2%, line `236: friend Wide operator~(const Wide& a) { Wide r; for (unsigned i = 0; i < Words; ++i) r.w[i] = ~a.w[i]; r.n`
  - 0.8%, line `2641046: s334081_r0_dout_tmp.set_u64(_t784427, 1, ((((R0.s334080_collision_ff).bit(vsim_sext(static_cast<uint6`
- **BlackParrot**: `eval_p0` 6% (was 5%), `_settle_after` 4% (was 6%), `void vsim_rt::mark_changed<false, Vt::NbaRegs0, 1717ul, 1716ul>` 2% (was 1%), `_settle_part334` 2% (was 2%), `_settle_part24` 2% (was 2%)
  - 1.2%, line `452325: const bool _vsTrig1 = (((_fell & 0x1ULL)) != 0);`
  - 0.7%, line `87390: s13901_rs1_rev = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s13858_data_o_325), `
  - 0.6%, line `452324: const bool _vsTrig0 = (((_rose & 0x1ULL)) != 0);`
- **HammerBlade**: `_settle_after` 8% (was 8%), `eval_p0` 4% (was 5%), `_settle_part245` 2% (was 1%), `mark_readers<unsigned short, 2816UL, 1287UL, 1792UL>` 2% (was 0%), `_settle_part326` 1% (was 1%)
  - 0.6%, line `363822: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | `
  - 0.4%, line `31465: ++_sva_pass_count;`
  - 0.4%, line `53661: }`
- **OpenPiton**: `commit0` 6% (was 9%), `_settle_part91` 6% (was 6%), `_settle_after` 5% (was 6%), `_settle_part92` 4% (was 2%), `library (library)` 4% (was 4%)
  - 2.9%, line `89: bool empty() const { return first >= end; }`
  - 1.4%, line `205810: q_a12073_btb_q.push_back({static_cast<uint32_t>(_k), _src[_sk]});`
  - 0.6%, line `155211: const auto _was12766 = s12455_mem_n;`
- **OpenTitan**: `_settle_part564` 12% (was 12%), `library (library)` 10% (was 9%), `_settle_part563` 9% (was 8%), `_settle_after` 6% (was 7%), `_settle_part567` 4% (was 4%)
  - 0.6%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.4%, line `464194: s240694_key_o.set_u64(_t800709, 1, fn554_bivium_generate_key_stream(s240698_state_update));`
  - 0.4%, line `1231746: { const uint64_t _new = -static_cast<uint64_t>((!(_was380983 == s316696_tl_d_i_1) | !(_was380984 == s`
- **XuanTie-C910**: `_settle_after` 4% (was 6%), `mark_readers<unsigned short, 63808UL, 20391UL, 27628UL>` 4% (was 3%), `list_changes<true, Vt::NbaRegs0>` 2% (was 2%), `_dispatch0_0` 2% (was 2%), `to_ullong` 2% (was 2%)
  - 0.2%, line `316: r.w[wi] = (r.w[wi] & ~(m << off)) | (v << off);`
  - 0.2%, line `1559878: N0.s4676_PortADataOut = static_cast<uint8_t>(vsim_ard(a4675_mem, static_cast<int64_t>(static_cast<uin`
  - 0.1%, line `354: if (64u % w == 0u) { for (unsigned i = w; i < 64u; i *= 2u) v |= v << i; for (unsigned i = 0; i < Wide<T>`

## Uncertain timings

- FIR-direct: Windows was 37% busy before the runs, Windows was 29% busy after the runs, Windows was up to 47% busy between the runs
- FIR-bank: Windows was 39% busy before the runs, Windows was 25% busy after the runs, Windows was up to 38% busy between the runs
- FFT-stream: Windows was 33% busy before the runs, Windows was 27% busy after the runs, Windows was up to 38% busy between the runs, Verilator's runs went from 2.65M to 3.53M
- FFT-parallel: Windows was 37% busy before the runs, Windows was 30% busy after the runs, Windows was up to 46% busy between the runs
- RV32I: Windows was 33% busy before the runs, Windows was 40% busy after the runs, Windows was up to 43% busy between the runs
- PicoRV32: Windows was 26% busy before the runs, Windows was 21% busy after the runs, Windows was up to 56% busy between the runs
- Servant: Windows was 32% busy before the runs, Windows was 29% busy after the runs, Windows was up to 44% busy between the runs
- VeeR-EH1: Windows was 24% busy before the runs, Windows was 26% busy after the runs, Windows was up to 38% busy between the runs
- XuanTie-E902: Windows was 29% busy before the runs, Windows was 31% busy after the runs, Windows was up to 44% busy between the runs
- AES: Windows was 25% busy before the runs, Windows was 37% busy after the runs, Windows was up to 46% busy between the runs
- SHA256: Windows was 31% busy before the runs, Windows was 31% busy after the runs, Windows was up to 39% busy between the runs
- ChaCha20: Windows was 44% busy before the runs, Windows was 31% busy after the runs, Windows was up to 39% busy between the runs
- CVFPU: Windows was 52% busy before the runs, Windows was 35% busy after the runs, Windows was up to 39% busy between the runs
- JPEG: Windows was 26% busy before the runs, Windows was 47% busy after the runs, Windows was up to 56% busy between the runs, Verilator's runs went from 1.37M to 1.83M
- SDRAM: Windows was 33% busy before the runs, Windows was 27% busy after the runs, Windows was up to 34% busy between the runs
- Ethernet10G: Windows was 27% busy before the runs, Windows was 38% busy after the runs, Windows was up to 33% busy between the runs
- ModExp: Windows was 34% busy before the runs, Windows was 29% busy after the runs, Windows was up to 39% busy between the runs
- NoC-8x8: Windows was 30% busy before the runs, Windows was 36% busy after the runs, Windows was up to 58% busy between the runs
- AXI-Crossbar: Windows was 29% busy before the runs, Windows was 38% busy after the runs, Windows was up to 39% busy between the runs
- biRISC-V: Windows was 32% busy before the runs, Windows was 39% busy after the runs, Windows was up to 54% busy between the runs
- Ibex: Windows was 33% busy before the runs, Windows was 32% busy after the runs, Windows was up to 40% busy between the runs
- XiangShan: Windows was 36% busy before the runs, Windows was 43% busy after the runs, Windows was up to 36% busy between the runs
- HummingbirdV2-E203: Windows was 29% busy before the runs, Windows was 31% busy after the runs, Windows was up to 40% busy between the runs
- VeeR-EL2: Windows was 43% busy before the runs, Windows was 38% busy after the runs, Windows was up to 41% busy between the runs
- VeeR-EH2: Windows was 34% busy before the runs, Windows was 32% busy after the runs, Windows was up to 40% busy between the runs
- XuanTie-E906: Windows was 43% busy before the runs, Windows was 40% busy after the runs, Windows was up to 43% busy between the runs
- XuanTie-C906: Windows was 29% busy before the runs, Windows was 43% busy after the runs, Windows was up to 44% busy between the runs
- Vortex: Windows was 41% busy before the runs, Windows was 30% busy after the runs, Windows was up to 40% busy between the runs
- Caliptra: Windows was 87% busy before the runs, Windows was 55% busy after the runs, Windows was up to 47% busy between the runs, VeloSim's runs went from 1.2K to 1.5K, Verilator's runs went from 669 to 773
- NVDLA: Windows was 38% busy before the runs, Windows was 33% busy after the runs, Windows was up to 43% busy between the runs
- BlackParrot: Windows was 31% busy before the runs, Windows was 37% busy after the runs, Windows was up to 37% busy between the runs
- HammerBlade: Windows was 26% busy before the runs, Windows was 29% busy after the runs, Windows was up to 34% busy between the runs, Verilator's runs went from 102.9K to 122.6K
- OpenPiton: Windows was 29% busy before the runs, Windows was 22% busy after the runs, Windows was up to 38% busy between the runs
- OpenTitan: Windows was 27% busy before the runs, Windows was 37% busy after the runs, Windows was up to 29% busy between the runs
- XuanTie-C910: Windows was 41% busy before the runs, Windows was 38% busy after the runs, Windows was up to 49% busy between the runs, Verilator's runs went from 2.2K to 3.3K

The run was still going when this was written.
