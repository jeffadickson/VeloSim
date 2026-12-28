# Speed run 2026-12-28

VeloSim `0eb17aa398`, front end `ed034cee8c`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.08 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| HammerBlade | amoadd | 129.0K | 50.6K | 2.5x slower (uncertain) | +1% | skipped | same |
| XiangShan | cmark | 4.8K | 3.8K | 1.2x slower (uncertain) | -17% | skipped | not compared |
| AXI-Crossbar | random bursts, 8 masters, 8 memories | 292.2K | 265.0K | 1.1x slower (uncertain) | -2% | skipped | same |
| XuanTie-E906 | cmark | 126.7K | 134.0K | 1.06x faster (uncertain) | -7% | skipped | same as Verilator -O0 |
| Servant | cmark | 2.79M | 3.21M | 1.15x faster (uncertain) | +3% | skipped | same |
| XuanTie-C906 | cmark | 57.0K | 67.2K | 1.18x faster (uncertain) | -3% | skipped | same |
| OpenPiton | dhry | 79.5K | 93.7K | 1.18x faster (uncertain) | -4% | skipped | same |
| CVFPU | random double and single precision operations | 844.8K | 1.06M | 1.26x faster (uncertain) | -1% | skipped | same |
| Ibex | sorting, CRC, matrices, primes | 2.21M | 2.82M | 1.28x faster (uncertain) | -3% | skipped | same |
| XuanTie-C910 | cmark | 5.0K | 6.6K | 1.31x faster (uncertain) | +2% | skipped | same |
| NoC-8x8 | random flits through 64 routers | 49.2K | 65.9K | 1.34x faster (uncertain) | -2% | skipped | same |
| Vortex | sgemm | 84.9K | 115.4K | 1.36x faster (uncertain) | +1% | skipped | same |
| VeeR-EH1 | cmark | 187.9K | 255.5K | 1.36x faster (uncertain) | -1% | skipped | same |
| FFT-parallel | 64 points, 1 block per clock | 502.2K | 693.5K | 1.38x faster (uncertain) | -3% | skipped | same |
| XuanTie-E902 | cmark | 342.3K | 475.2K | 1.39x faster (uncertain) | -2% | skipped | same as Verilator -O0 |
| HummingbirdV2-E203 | cmark | 512.1K | 713.2K | 1.39x faster (uncertain) | +1% | skipped | same as Verilator -O0 |
| PicoRV32 | Dhrystone | 3.88M | 5.44M | 1.40x faster (uncertain) | -2% | skipped | same |
| VeeR-EL2 | cmark | 118.1K | 172.8K | 1.46x faster (uncertain) | -2% | skipped | same |
| VeeR-EH2 | cmark | 53.5K | 81.2K | 1.52x faster (uncertain) | -2% | skipped | same |
| JPEG | decodes a 256 x 192 picture | 1.85M | 2.86M | 1.54x faster (uncertain) | -1% | skipped | same |
| biRISC-V | sorting, CRC, matrices, primes | 1.12M | 1.76M | 1.57x faster (uncertain) | -0% | skipped | same |
| FFT-stream | 1024 points, 1 sample per clock | 3.65M | 5.98M | 1.64x faster (uncertain) | -3% | skipped | same |
| Ethernet10G | random packets, two clocks | 1.54M | 2.70M | 1.75x faster (uncertain) | -2% | skipped | same |
| RV32I | Fibonacci loop | 4.48M | 7.91M | 1.77x faster (uncertain) | -0% | skipped | same |
| FIR-bank | 32 taps, 16 channels | 2.77M | 5.72M | 2.07x faster (uncertain) | +8% | skipped | same |
| AES | encrypts and decrypts blocks | 3.04M | 6.50M | 2.14x faster (uncertain) | -2% | skipped | same |
| OpenTitan | cmark | 9.7K | 23.1K | 2.37x faster (uncertain) | -3% | skipped | differ |
| SDRAM | random bursts | 3.81M | 9.24M | 2.42x faster (uncertain) | -3% | skipped | same |
| ChaCha20 | key stream blocks | 4.46M | 11.09M | 2.49x faster (uncertain) | -1% | skipped | same |
| SHA256 | hashes blocks | 4.85M | 12.55M | 2.58x faster (uncertain) | -3% | skipped | same |
| ModExp | 1,024-bit exponentiations | 2.83M | 11.25M | 3.98x faster (uncertain) | -1% | skipped | same |
| FIR-direct | 64 taps, 1 channel | 4.08M | 18.76M | 4.60x faster (uncertain) | +9% | skipped | same |
| NVDLA | conv | 1.3K | 9.2K | 7.10x faster (uncertain) | +4% | skipped | differ |

## Slower than the last time

- **XuanTie-C910**: 1.31 of Verilator's speed, 1.50 the last time
- **XiangShan**: 0.80 of Verilator's speed, 0.91 the last time
- **XuanTie-E906**: 1.06 of Verilator's speed, 1.14 the last time

## Where VeloSim is behind, worst first

- **HammerBlade**, 0.39 of Verilator's speed. Functions: `_settle_after` 8%, `eval_p0` 4%, `_settle_part244` 2%
  - 0.8%, line `363818: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | _run[251] | _run[252] | _run[253] | _run[254] | _run[255] | _run[256] | _run[257] | _run[258] | _run[259] | _run[260] | _run[261] | _run[2`
  - 0.4%, line `363962: if (_live) _apply_live_forces();`
  - 0.3%, line `54956: ++_sva_pass_count;`
  - 0.3%, line `54596: ++_sva_pass_count;`
  - 0.3%, line `363494: if (_moved & 0x8000000000000000ULL) { _run[243] |= 0x400ULL; _run[244] |= 0x5dULL; _run[245] |= 0x7ULL; _run[328] |= 0x80ULL; _run[330] |= 0x108ULL; _run[333] |= 0x108ULL; _run[336] |= 0x108ULL; _run[339] |= 0x8ULL; _run[340] |= 0x1000ULL; `
  - 0.3%, line `56130: }`
- **XiangShan**, 0.80 of Verilator's speed. Functions: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 11%, `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 3%, `to_ullong` 3%
  - 0.3%, line `1377546: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (static_cast<uint64_t>(s79266_data_next_1) << 1) | (static_cast<uint64_t>(s79267_data_next_2) << 2) | (static_cast<uint64_t>(s79268_data_next_3) `
  - 0.2%, line `1288588: if (((static_cast<uint64_t>(_now32840_) & static_cast<uint64_t>(static_cast<uint64_t>(_now32839_) == 0x0ULL)) != 0)) {`
  - 0.2%, line `600372: if ((static_cast<uint64_t>(s256258__GEN_6) != 0)) {`
  - 0.2%, line `1538740: _now255702_ = static_cast<uint64_t>((static_cast<uint64_t>(((((static_cast<uint64_t>(R0.s58634_outputEntries_1_bits_inst) >> 30) & 1ULL) | (((static_cast<uint64_t>(R0.s58634_outputEntries_1_bits_inst) >> 29) & 1ULL) << 1) | (((static_cast<u`
  - 0.1%, line `1541559: _now250375_ = static_cast<uint8_t>(((static_cast<uint64_t>(R0.s248542_state) != 0) ? static_cast<uint64_t>(R0.s248538_walkPtrVec_1_value) : static_cast<uint64_t>(R0.s252608_deqPtrVec_1_value)));`
  - 0.1%, line `1334501: if ((((static_cast<uint64_t>(s55683_io_ftqInter_toFtq_pdWb_valid) & static_cast<uint64_t>(_now61775_)) & static_cast<uint64_t>(_now61785_)) != 0)) {`
- **AXI-Crossbar**, 0.91 of Verilator's speed. Functions: `eval_p0` 10%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 7%, `_settle_part27` 4%
  - 0.6%, line `80439: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10ULL)) != 0)) { try { seq733(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.5%, line `79929: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.5%, line `73642: _run[5] &= 0x3fULL;`
  - 0.4%, line `73663: for (int _it = 0; _run[4] | _run[5] | _run[6] | _run[7] | _run[8] | _run[9] | _run[10] | _run[11] | _run[12] | _run[13] | _run[14] | _run[15] | _run[16] | _run[17] | _run[18] | _run[19] | _run[20] | _run[21] | _run[22] | _run[23] | _run[24]`
  - 0.4%, line `80443: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x100ULL)) != 0)) { try { seq739(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.4%, line `80451: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10000ULL)) != 0)) { try { seq751(); } catch (const ModelExit&) { if (_finished) throw; } }`

## Notes

- NVDLA waveforms: verilate: stopped after 900 s
- OpenTitan waveforms: 0 chip_sim_tb.u_dut.top_earlgrey.spi_device_passthrough_req [12:0] 0010100000001 != 0010100000000 (not compared with Verilator -O0: compile: stopped after 2400 s)

## Failures

- **Caliptra**: elaborate: elaboration error: VFE_UNRESOLVED_RANGE /home/jeffd/velosim-speed/src/rtlmeter/designs/Caliptra/src/caliptra-rtl/axi_dma_req_if.sv:29 the range of a vector isn't constant, or takes too long to calculate
- **BlackParrot**: elaborate: elaboration error: VFE_UNRESOLVED_RANGE /home/jeffd/velosim-speed/src/rtlmeter/designs/BlackParrot/src/bp/bp_processor.sv:228 the range of a vector isn't constant, or takes too long to calculate

## Waveform tools

- FIR-direct (1.1 MB): wavetools same in 0.03 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- FIR-bank (83.9 MB): wavetools same in 0.84 s, WaveForge same in 0.19 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-stream (11.5 MB): wavetools same in 0.19 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-parallel (242.1 MB): wavetools same in 2.82 s, WaveForge same in 0.95 s. Values written twice at one time: VeloSim 0, Verilator 0
- RV32I (3.4 MB): wavetools same in 0.08 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- PicoRV32 (2.9 MB): wavetools same in 0.06 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- Servant (1.6 MB): wavetools same in 0.08 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH1 (26.1 MB): wavetools same in 1.10 s, WaveForge same in 0.32 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E902 (59.8 MB): wavetools same in 1.70 s, WaveForge same in 0.51 s. Values written twice at one time: VeloSim 0, Verilator 0
- AES (4.8 MB): wavetools same in 0.09 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- SHA256 (7.7 MB): wavetools same in 0.12 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- ChaCha20 (22.0 MB): wavetools same in 0.25 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- CVFPU (78.8 MB): wavetools same in 0.80 s, WaveForge same in 0.19 s. Values written twice at one time: VeloSim 0, Verilator 0
- JPEG (3.2 MB): wavetools same in 0.09 s, WaveForge same in 0.03 s. Values written twice at one time: VeloSim 0, Verilator 0
- SDRAM (0.2 MB): wavetools same in 0.06 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ethernet10G (12.9 MB): wavetools same in 0.20 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- ModExp (20.7 MB): wavetools same in 0.17 s, WaveForge same in 0.03 s. Values written twice at one time: VeloSim 0, Verilator 0
- NoC-8x8 (170.2 MB): wavetools same in 1.66 s, WaveForge same in 0.73 s. Values written twice at one time: VeloSim 0, Verilator 0
- AXI-Crossbar (325.9 MB): wavetools same in 2.42 s, WaveForge same in 0.81 s. Values written twice at one time: VeloSim 0, Verilator 0
- biRISC-V (10.6 MB): wavetools same in 0.17 s, WaveForge same in 0.06 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ibex (13.1 MB): wavetools same in 0.19 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C910 (63.0 MB): wavetools same in 16.38 s, WaveForge same in 5.35 s. Values written twice at one time: VeloSim 0, Verilator 0
- HummingbirdV2-E203 (3.8 MB): wavetools same in 0.53 s, WaveForge same in 0.32 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EL2 (62.2 MB): wavetools same in 3.06 s, WaveForge same in 0.76 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH2 (152.3 MB): wavetools same in 6.36 s, WaveForge same in 1.90 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E906 (98.6 MB): wavetools same in 5.87 s, WaveForge same in 1.88 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C906 (17.5 MB): wavetools same in 1.61 s, WaveForge same in 0.58 s. Values written twice at one time: VeloSim 0, Verilator 0
- Vortex (26.1 MB): wavetools same in 0.51 s, WaveForge same in 0.19 s. Values written twice at one time: VeloSim 0, Verilator 0
- HammerBlade (82.6 MB): wavetools same in 1.40 s, WaveForge same in 0.63 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenPiton (24.5 MB): wavetools same in 1.03 s, WaveForge same in 0.44 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenTitan (164.6 MB): wavetools differ in 10.48 s, WaveForge differ in 5.49 s. Values written twice at one time: VeloSim 0, Verilator 0

## VeloSim's hot spots

- **FIR-direct**: `eval_p0` 34% (was 34%), `_settle_plain0` 28% (was 28%), `seq0` 7% (was 5%), `_settle_after` 7% (was 7%), `_osc_tick` 6% (was 7%)
  - 28.0%, line `421: _settle_plain(_moved);`
  - 13.1%, line `615: commit0();`
  - 4.2%, line `599: const bool t0 = (c0 && !prev_e0_0);`
- **FIR-bank**: `eval_p0` 57% (was 8%), `commit0` 27% (was 23%), `_settle_plain0` 4% (was 6%), `put` 2% (was 0%), `_osc_tick` 2% (was 0%)
  - 19.2%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 5.8%, line `93: first = N;`
  - 2.3%, line `416: q_a7_x.put((int64_t{_i195}), vsim_shr((vsim_shr(static_cast<uint64_t>(R0.s9_random), static_cast<uint64_t`
- **FFT-stream**: `void Vt::_seq_group0_0<false>` 27% (was 27%), `_settle_plain0` 24% (was 27%), `commit0` 19% (was 20%), `eval_p0` 10% (was 7%), `_settle_after` 3% (was 3%)
  - 2.9%, line `93: first = N;`
  - 2.0%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 1.3%, line `2025: for (const Nba& w : q_a33_delay_r) a33_delay_r[w.idx] = static_cast<uint32_t>((static_cast<uint64_t>(a33`
- **FFT-parallel**: `_settle_plain0` 74% (was 73%), `eval_p0` 8% (was 7%), `seq0` 6% (was 7%), `library (library)` 6% (was 7%), `put` 2% (was 0%)
  - 2.7%, line `2594: q_a2_ii.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
  - 2.3%, line `2593: q_a1_ir.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
  - 1.2%, line `2592: s12_s = static_cast<uint32_t>((static_cast<uint64_t>(s12_s) ^ (vsim_shl(static_cast<uint64_t>(s12_s), 0x`
- **RV32I**: `eval_p0` 19% (was 19%), `eval` 14% (was 15%), `_settle_plain0` 9% (was 9%), `_coro_settle` 8% (was 5%), `_settle` 6% (was 0%)
  - 6.6%, line `409: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clo`
  - 4.5%, line `875: const bool _wait = _held || !_coro_quiet();`
  - 3.1%, line `906: _settle();`
- **PicoRV32**: `eval_p0` 20% (was 18%), `_settle_plain0` 18% (was 18%), `commit0` 12% (was 16%), `eval` 11% (was 12%), `_seq_group0_0` 10% (was 9%)
  - 8.0%, line `3688: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.6%, line `928: _coro_sched.call_after(_coro_now(), 5000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
  - 3.3%, line `3758: _settle();`
- **Servant**: `_settle_plain0` 30% (was 33%), `commit0` 16% (was 14%), `eval_p0` 10% (was 10%), `void Vt::_seq_group0_0<false>` 8% (was 8%), `eval` 7% (was 7%)
  - 11.2%, line `2685: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.0%, line `2686: if (!q_a64_mem.empty()) {`
  - 2.5%, line `1011: _coro_sched.call_after(_coro_now(), 31ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
- **VeeR-EH1**: `_settle_part27` 6% (was 5%), `mark_readers<unsigned short, 3776UL, 1426UL, 1430UL>` 5% (was 6%), `_settle_part20` 4% (was 3%), `_settle_part21` 4% (was 4%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 163ul, 1426ul, 1430ul>` 3% (was 2%)
  - 1.1%, line `69963: N0.s26546_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a26545_mem, static_cast<ui`
  - 0.5%, line `41813: s19552_w2v = static_cast<uint32_t>((static_cast<uint64_t>(s19552_w2v) & ~_t27243) | (((static_cast<uint`
  - 0.5%, line `41816: s19549_gpr_in.set_u64(_t27247, 32, ((((vsim_bit(static_cast<uint64_t>(s19550_w0v), (((int64_t{_i27231})`
- **XuanTie-E902**: `eval_p0` 8% (was 7%), `_settle_part15` 7% (was 6%), `_settle_part0` 6% (was 6%), `_settle_part26` 5% (was 5%), `_settle_part17` 4% (was 4%)
  - 0.9%, line `6735: _coro_sched.call_after(_coro_now(), 50ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
  - 0.7%, line `6541: _settle();`
  - 0.6%, line `91753: const uint64_t _levels = static_cast<uint64_t>(c0) | static_cast<uint64_t>(c1) << 1 | static_cast<uint6`
- **AES**: `_settle_plain0` 20% (was 16%), `eval_p0` 17% (was 16%), `commit0` 13% (was 14%), `_settle_part0` 9% (was 10%), `_settle_after` 6% (was 7%)
  - 8.5%, line `3410: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 5.7%, line `3447: if (t2) { _seq_group0_0(); }`
  - 2.0%, line `744: lv112_ws1 = static_cast<uint64_t>(fn97_mixw(static_cast<uint64_t>(lv108_w1)));`
- **SHA256**: `eval_p0` 33% (was 29%), `_settle_plain0` 20% (was 23%), `commit0` 19% (was 22%), `_settle_after` 8% (was 8%), `int exercise<Vt>` 4% (was 4%)
  - 13.1%, line `2381: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.6%, line `2178: _choose_version();`
  - 2.5%, line `2395: const bool t1 = (c0 && !prev_e0_0);`
- **ChaCha20**: `_settle_plain0` 38% (was 38%), `eval_p0` 35% (was 31%), `_settle_after` 5% (was 6%), `_osc_tick` 4% (was 3%), `int exercise<Vt>` 4% (was 3%)
  - 13.7%, line `3226: commit0();`
  - 3.9%, line `3010: _choose_version();`
  - 3.4%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
- **CVFPU**: `_settle_plain0` 35% (was 36%), `_settle_plain1` 23% (was 25%), `_settle_plain3` 5% (was 4%), `_settle_plain2` 4% (was 6%), `_sva_tick` 4% (was 4%)
  - 1.5%, line `24787: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.3%, line `21183: s2752_pre_round_abs = static_cast<uint64_t>(((static_cast<uint64_t>(s2715_dst_is_int_q) != 0) ? (vsim_p`
  - 1.1%, line `15802: s695_in_tmp = vsim_bits_back(vsim_rt::Wide<109>((s594_sum_0)));`
- **JPEG**: `eval_p0` 23% (was 25%), `_settle_plain0` 20% (was 17%), `commit0` 13% (was 16%), `void Vt::_seq_group0_3<false>` 7% (was 7%), `_settle_plain1` 7% (was 8%)
  - 5.3%, line `11871: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.2%, line `82: bool empty() const { return first >= end; }`
  - 1.9%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
- **SDRAM**: `_settle_plain0` 22% (was 22%), `eval_p0` 19% (was 19%), `commit0` 11% (was 8%), `void Vt::_seq_group0_75<false>` 9% (was 7%), `void Vt::_seq_group0_1<false>` 7% (was 9%)
  - 7.0%, line `1423: for (const Nba& w : q_a252_mem) a252_mem[w.idx] = static_cast<uint16_t>((static_cast<uint64_t>(a252_mem[`
  - 4.8%, line `1415: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.8%, line `2026: R0.s258_stage = static_cast<uint16_t>(((static_cast<uint64_t>(s260_read) != 0) ? vsim_ard(a252_mem, stat`
- **Ethernet10G**: `_settle_plain0` 18% (was 15%), `eval_p0` 16% (was 15%), `commit0` 11% (was 13%), `eval` 11% (was 12%), `void Vt::_seq_group0_0<false>` 4% (was 4%)
  - 4.8%, line `5564: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.1%, line `2245: _coro_sched.call_after(_coro_now(), 25000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this,`
  - 2.5%, line `391: for (size_t n = 0; n < m.sums.size(); ++n) sum = static_cast<T>(sum ^ m.sums[n][v.w[n / 16u] >> (n % 16u `
- **ModExp**: `eval_p0` 33% (was 34%), `void Vt::_seq_group0_0<false>` 18% (was 17%), `_settle_plain0` 16% (was 19%), `add_carry` 8% (was 8%), `_settle_after` 4% (was 5%)
  - 14.7%, line `908: commit0();`
  - 11.0%, line `680: s26_plus_b = (R0.s25_acc + (((R0.s28_shift).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uin`
  - 7.7%, line `681: s27_plus_n = (s26_plus_b + (((s26_plus_b).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uint3`
- **NoC-8x8**: `_shared0` 28% (was 28%), `_settle_plain0` 19% (was 20%), `commit0` 12% (was 13%), `_clocked29` 1% (was 0%), `_clocked41` 1% (was 0%)
  - 2.1%, line `40: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
  - 0.7%, line `23703: v18 = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(v1), static_cast<int64_t>(vsim_sex`
  - 0.4%, line `23629: v17 = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(v1), static_cast<int64_t>(vsim_sex`
- **AXI-Crossbar**: `eval_p0` 10% (was 9%), `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 7% (was 6%), `_settle_part27` 4% (was 5%), `_settle_after` 4% (was 4%), `_settle_part20` 2% (was 2%)
  - 0.6%, line `80439: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10ULL)) != 0)) { try { seq733(); } catch (const ModelExit&)`
  - 0.5%, line `79929: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.5%, line `73642: _run[5] &= 0x3fULL;`
- **biRISC-V**: `_settle_plain0` 37% (was 34%), `commit0` 11% (was 11%), `eval_p0` 7% (was 8%), `void Vt::_seq_group0_1<false>` 5% (was 5%), `_seq_group0_167` 5% (was 5%)
  - 3.5%, line `11512: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.3%, line `82: bool empty() const { return first >= end; }`
  - 1.1%, line `8544: s1066_invalid_w = static_cast<uint8_t>(static_cast<uint64_t>((static_cast<uint64_t>(s1022_valid1_o) != 0`
- **Ibex**: `_settle_plain2` 36% (was 33%), `_settle_plain1` 17% (was 18%), `eval_p0` 11% (was 11%), `_settle_plain0` 9% (was 10%), `void Vt::_seq_group0_0<false>` 4% (was 5%)
  - 1.1%, line `17534: _settle_plain(_moved);`
  - 1.1%, line `17990: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 0.9%, line `16845: s1598_shift_result_rev = static_cast<uint32_t>(vsim_bits_back(static_cast<uint64_t>(static_cast<uint64_`
- **XiangShan**: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 11% (was 4%), `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 3% (was 10%), `to_ullong` 3% (was 0%), `_clocked130` 2% (was 3%), `_settle_after` 2% (was 1%)
  - 0.3%, line `1377546: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1288588: if (((static_cast<uint64_t>(_now32840_) & static_cast<uint64_t>(static_cast<uint64_t>(_now32839_) == `
  - 0.2%, line `600372: if ((static_cast<uint64_t>(s256258__GEN_6) != 0)) {`
- **XuanTie-C910**: `_settle_after` 5% (was 6%), `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1725ul, 20391ul, 27628ul>` 3% (was 1%), `_dispatch0_0` 2% (was 2%), `mark_readers<unsigned short, 63808UL, 20391UL, 27628UL>` 2% (was 4%), `commit0` 2% (was 2%)
  - 0.5%, line `40: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
  - 0.1%, line `1825206: if ((static_cast<uint64_t>(!(static_cast<uint64_t>(s2_rst_b) != 0)) != 0)) {`
  - 0.1%, line `1703563: if ((static_cast<uint64_t>(!(static_cast<uint64_t>(s191146_idu_rst_b) != 0)) != 0)) {`
- **HummingbirdV2-E203**: `_settle_part35` 10% (was 9%), `_settle_part38` 9% (was 8%), `_settle_part40` 8% (was 5%), `_settle_part37` 7% (was 7%), `_settle_part32` 7% (was 7%)
  - 0.7%, line `112952: { const auto _t82357 = (((vsim_rt::rep_u64<85>(static_cast<uint64_t>(static_cast<uint8_t>(static_cast<`
  - 0.7%, line `13837: _settle();`
  - 0.7%, line `13972: _coro_sched.call_after(_coro_now(), 2ULL, [](void* m) { static_cast<_Self*>(m)->_clock_1(); }, this, _c`
- **VeeR-EL2**: `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 287ul, 2260ul, 1481ul>` 4% (was 0%), `_settle_part33` 4% (was 4%), `_settle_part30` 4% (was 3%), `_settle_part17` 4% (was 0%), `_settle_part28` 3% (was 3%)
  - 2.5%, line `111479: N0.s41844_rdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a41863_mem, static_cast<uin`
  - 0.9%, line `49896: for (int32_t _i27679 = 0; _i27679 <= 255; _i27679 += 1) {`
  - 0.8%, line `542: else return std::less<K>{}(x, y);`
- **VeeR-EH2**: `_settle_part77` 7% (was 7%), `_settle_part79` 4% (was 3%), `eval_p0` 4% (was 3%), `mark_readers<unsigned short, 9728UL, 4227UL, 4427UL>` 3% (was 3%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 594ul, 4227ul, 4427ul>` 3% (was 2%)
  - 0.6%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.6%, line `135306: s39627_csr_rddata_d = static_cast<uint32_t>(((static_cast<uint64_t>(((((s39226_tlu_csr_pkt_d).extract_`
  - 0.6%, line `131834: s44328_gpr_in.set_u64(_t54249, 32, (((((vsim_bit(static_cast<uint64_t>(s44329_w0v), (((int64_t{_i54228`
- **XuanTie-E906**: `eval_p0` 6% (was 8%), `_settle_after` 5% (was 5%), `mark_readers<unsigned short, 4480UL, 2828UL, 4025UL>` 4% (was 4%), `_settle_part89` 4% (was 3%), `_settle_part3` 3% (was 3%)
  - 0.3%, line `225348: if (_run[97]) _settle_part97();`
  - 0.3%, line `225355: if (_run[104]) _settle_part104();`
  - 0.3%, line `98078: s7691_ctrl_dep_div_stall = static_cast<uint8_t>(((((((static_cast<uint64_t>(static_cast<uint8_t>(static`
- **XuanTie-C906**: `_dispatch0_0` 4% (was 4%), `_settle_after` 4% (was 4%), `mark_readers<unsigned short, 8832UL, 4532UL, 5528UL>` 3% (was 2%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 586ul, 4532ul, 5528ul>` 3% (was 2%), `_settle_part89` 3% (was 2%)
  - 0.3%, line `28133: if (q.empty() || q.back().idx != i) q.push_back({i, vsim_rt::Wide<256>::zero(), vsim_rt::Wide<256>::zer`
  - 0.3%, line `240722: if (_run[74]) _settle_part74();`
  - 0.3%, line `305011: if ((static_cast<uint64_t>(!(static_cast<uint64_t>(s38974_ciu_rst_b) != 0)) != 0)) {`
- **Vortex**: `snap0` 4% (was 3%), `mark_readers<unsigned short, 12672UL, 1209UL, 1116UL>` 4% (was 2%), `library (library)` 3% (was 3%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 76ul, 1209ul, 1116ul>` 3% (was 2%), `eval_p0` 3% (was 0%)
  - 0.6%, line `488: template <class T, size_t N> static inline uint64_t vsim_ard(const std::array<T, N>& a, int64_t i, int64_`
  - 0.5%, line `126986: N0.s12710_inp_pipe_operands_q = static_cast<vsim_rt::Wide<96>>((N0.s12710_inp_pipe_operands_q & _pendi`
  - 0.3%, line `135603: for (int _it = 0; _run[16] | _run[17] | _run[18] | _run[19] | _run[20] | _run[21] | _run[22] | _run[23`
- **NVDLA**: `_settle_after` 13% (was 15%), `std::vector<unsigned int, std::allocator<unsigned int> >::_M_fill_assign` 7% (was 7%), `list_changes<true, Vt::NbaRegs0>` 5% (was 5%), `void vsim_rt::mark_changed<true, Vt::NbaRegs0, 48592ul, 45642ul>` 3% (was 1%), `eval_p0` 3% (was 4%)
  - 1.7%, line `213: uint64_t bit(int64_t i) const { return (i >= 0 && i < static_cast<int64_t>(Bits)) ? ((w[i >> 6] >> (i & 6`
  - 1.5%, line `2634172: s33230_r0_dout_tmp.set_u64(_t708362, 1, ((((R0.s33229_collision_ff).bit(vsim_sext(static_cast<uint64_`
  - 0.8%, line `2641044: s334081_r0_dout_tmp.set_u64(_t784427, 1, ((((R0.s334080_collision_ff).bit(vsim_sext(static_cast<uint6`
- **HammerBlade**: `_settle_after` 8% (was 8%), `eval_p0` 4% (was 4%), `_settle_part244` 2% (was 2%), `_settle_part245` 2% (was 3%), `library (library)` 2% (was 1%)
  - 0.8%, line `363818: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | `
  - 0.4%, line `363962: if (_live) _apply_live_forces();`
  - 0.3%, line `54956: ++_sva_pass_count;`
- **OpenPiton**: `_settle_part91` 6% (was 0%), `_settle_after` 6% (was 5%), `commit0` 5% (was 7%), `_settle_part92` 4% (was 0%), `library (library)` 4% (was 4%)
  - 1.4%, line `205952: q_a12073_btb_q.push_back({static_cast<uint32_t>(_k), _src[_sk]});`
  - 0.7%, line `40: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
  - 0.6%, line `191019: for (const Nba& w : q_a12089_bht_q) a12089_bht_q[w.idx] = static_cast<uint8_t>((static_cast<uint64_t>(`
- **OpenTitan**: `_settle_part567` 11% (was 10%), `_settle_part566` 8% (was 11%), `_settle_after` 8% (was 6%), `library (library)` 8% (was 8%), `_settle_part570` 4% (was 3%)
  - 0.6%, line `1229970: { const uint64_t _new = -static_cast<uint64_t>((!(_was369938 == s310190_tl_d_i_1) | !(_was369939 == s`
  - 0.4%, line `1229972: { const uint64_t _new = -static_cast<uint64_t>((!(_was380283 == s316356_tl_d_i_1) | !(_was380284 == s`
  - 0.4%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`

## Uncertain timings

- FIR-direct: Windows was 25% busy before the runs, Windows was 35% busy after the runs, Windows was up to 39% busy between the runs
- FIR-bank: Windows was 26% busy before the runs, Windows was 24% busy after the runs, Windows was up to 36% busy between the runs
- FFT-stream: Windows was 29% busy before the runs, Windows was 27% busy after the runs, Windows was up to 29% busy between the runs
- FFT-parallel: Windows was 26% busy before the runs, Windows was 23% busy after the runs, Windows was up to 34% busy between the runs
- RV32I: Windows was 38% busy before the runs, Windows was 36% busy after the runs, Windows was up to 41% busy between the runs
- PicoRV32: Windows was 17% busy before the runs, Windows was 29% busy after the runs, Windows was up to 28% busy between the runs
- Servant: Windows was 18% busy before the runs, Windows was 19% busy after the runs, Windows was up to 25% busy between the runs
- VeeR-EH1: Windows was 36% busy before the runs, Windows was 41% busy after the runs, Windows was up to 33% busy between the runs
- XuanTie-E902: Windows was 24% busy before the runs, Windows was 36% busy after the runs, Windows was up to 33% busy between the runs
- AES: Windows was 24% busy before the runs, Windows was 35% busy after the runs, Windows was up to 34% busy between the runs
- SHA256: Windows was 17% busy before the runs, Windows was up to 30% busy between the runs
- ChaCha20: Windows was 25% busy before the runs, Windows was 29% busy after the runs, Windows was up to 35% busy between the runs
- CVFPU: Windows was 21% busy before the runs, Windows was 25% busy after the runs, Windows was up to 30% busy between the runs
- JPEG: Windows was 35% busy before the runs, Windows was 24% busy after the runs, Windows was up to 36% busy between the runs
- SDRAM: Windows was 26% busy before the runs, Windows was 19% busy after the runs, Windows was up to 31% busy between the runs
- Ethernet10G: Windows was 26% busy before the runs, Windows was 26% busy after the runs, Windows was up to 34% busy between the runs
- ModExp: Windows was 17% busy before the runs, Windows was 19% busy after the runs, Windows was up to 33% busy between the runs
- NoC-8x8: Windows was 18% busy before the runs, Windows was 29% busy after the runs, Windows was up to 40% busy between the runs
- AXI-Crossbar: Windows was 19% busy before the runs, Windows was 25% busy after the runs, Windows was up to 33% busy between the runs
- biRISC-V: Windows was 27% busy before the runs, Windows was 27% busy after the runs, Windows was up to 41% busy between the runs
- Ibex: Windows was 16% busy before the runs, Windows was 19% busy after the runs, Windows was up to 33% busy between the runs
- XiangShan: Windows was 26% busy before the runs, Windows was 24% busy after the runs, Windows was up to 41% busy between the runs, VeloSim's runs went from 3.2K to 4.0K, Verilator's runs went from 4.1K to 4.9K
- XuanTie-C910: Windows was 31% busy before the runs, Windows was 34% busy after the runs, Windows was up to 30% busy between the runs
- HummingbirdV2-E203: Windows was 17% busy before the runs, Windows was 27% busy after the runs, Windows was up to 36% busy between the runs
- VeeR-EL2: Windows was 16% busy before the runs, Windows was 38% busy after the runs, Windows was up to 36% busy between the runs
- VeeR-EH2: Windows was 16% busy before the runs, Windows was 24% busy after the runs, Windows was up to 29% busy between the runs
- XuanTie-E906: Windows was 31% busy before the runs, Windows was 25% busy after the runs, Windows was up to 22% busy between the runs
- XuanTie-C906: Windows was 42% busy before the runs, Windows was 26% busy after the runs, Windows was up to 26% busy between the runs
- Vortex: Windows was 21% busy before the runs, Windows was 18% busy after the runs, Windows was up to 45% busy between the runs
- NVDLA: Windows was 26% busy before the runs, Windows was 27% busy after the runs, Windows was up to 44% busy between the runs
- HammerBlade: Windows was 29% busy before the runs, Windows was 19% busy after the runs, Windows was up to 29% busy between the runs
- OpenPiton: Windows was 34% busy before the runs, Windows was 26% busy after the runs, Windows was up to 32% busy between the runs
- OpenTitan: Windows was 43% busy before the runs, Windows was 16% busy after the runs, Windows was up to 33% busy between the runs
