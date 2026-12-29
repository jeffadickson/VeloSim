# Speed run 2026-12-29

VeloSim `e25c61e5f3`, front end `2c674f54b2`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.08 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| HammerBlade | amoadd | 116.2K | 46.3K | 2.5x slower (uncertain) | -9% | skipped | same |
| BlackParrot | cmark | 50.5K | 26.3K | 1.9x slower (uncertain) | first time | skipped | same |
| XiangShan | cmark | 4.6K | 3.9K | 1.2x slower (uncertain) | +2% | skipped | same |
| AXI-Crossbar | random bursts, 8 masters, 8 memories | 293.5K | 270.6K | 1.1x slower (uncertain) | +2% | skipped | same |
| XuanTie-E906 | cmark | 128.0K | 140.0K | 1.09x faster (uncertain) | +4% | skipped | same as Verilator -O0 |
| OpenPiton | dhry | 75.4K | 83.9K | 1.11x faster (uncertain) | -10% | skipped | same |
| Servant | cmark | 2.86M | 3.23M | 1.13x faster (uncertain) | +1% | skipped | same |
| XuanTie-C906 | cmark | 58.0K | 67.1K | 1.16x faster (uncertain) | -0% | skipped | same |
| CVFPU | random double and single precision operations | 856.8K | 1.06M | 1.24x faster (uncertain) | +0% | skipped | same |
| VeeR-EH1 | cmark | 191.0K | 247.9K | 1.30x faster (uncertain) | -3% | skipped | same |
| XuanTie-E902 | cmark | 356.9K | 473.9K | 1.33x faster (uncertain) | -0% | skipped | same as Verilator -O0 |
| Ibex | sorting, CRC, matrices, primes | 2.17M | 2.88M | 1.33x faster (uncertain) | +2% | skipped | same |
| HummingbirdV2-E203 | cmark | 524.4K | 698.9K | 1.33x faster (uncertain) | -2% | skipped | same as Verilator -O0 |
| Vortex | sgemm | 83.9K | 116.5K | 1.39x faster (uncertain) | +1% | skipped | same |
| FFT-parallel | 64 points, 1 block per clock | 499.2K | 695.9K | 1.39x faster (uncertain) | +0% | skipped | same |
| PicoRV32 | Dhrystone | 3.86M | 5.56M | 1.44x faster (uncertain) | +2% | skipped | same |
| VeeR-EL2 | cmark | 117.3K | 172.4K | 1.47x faster (uncertain) | -0% | skipped | same |
| NoC-8x8 | random flits through 64 routers | 49.1K | 72.8K | 1.48x faster (uncertain) | +10% | skipped | same |
| biRISC-V | sorting, CRC, matrices, primes | 1.15M | 1.72M | 1.50x faster (uncertain) | -2% | skipped | same |
| JPEG | decodes a 256 x 192 picture | 1.88M | 2.89M | 1.53x faster (uncertain) | +1% | skipped | same |
| VeeR-EH2 | cmark | 54.0K | 83.0K | 1.54x faster (uncertain) | +2% | skipped | same |
| RV32I | Fibonacci loop | 4.61M | 7.53M | 1.63x faster (uncertain) | -5% | skipped | same |
| FFT-stream | 1024 points, 1 sample per clock | 3.66M | 6.18M | 1.69x faster (uncertain) | +3% | skipped | same |
| Ethernet10G | random packets, two clocks | 1.55M | 2.79M | 1.80x faster (uncertain) | +4% | skipped | same |
| FIR-bank | 32 taps, 16 channels | 2.84M | 5.53M | 1.95x faster (uncertain) | -3% | skipped | same |
| AES | encrypts and decrypts blocks | 3.02M | 6.61M | 2.19x faster (uncertain) | +2% | skipped | same |
| SDRAM | random bursts | 3.85M | 9.24M | 2.40x faster (uncertain) | -0% | skipped | same |
| OpenTitan | cmark | 9.0K | 22.2K | 2.45x faster (uncertain) | -4% | skipped | differ |
| ChaCha20 | key stream blocks | 4.44M | 11.14M | 2.51x faster (uncertain) | +0% | skipped | same |
| SHA256 | hashes blocks | 4.78M | 12.78M | 2.67x faster (uncertain) | +2% | skipped | same |
| ModExp | 1,024-bit exponentiations | 2.94M | 11.40M | 3.88x faster (uncertain) | +1% | skipped | same |
| FIR-direct | 64 taps, 1 channel | 4.12M | 19.02M | 4.62x faster (uncertain) | +1% | skipped | same |
| NVDLA | conv | 1.2K | 8.7K | 7.25x faster (uncertain) | -5% | skipped | differ |

## Slower than the last time

- **RV32I**: 1.63 of Verilator's speed, 1.77 the last time

## Where VeloSim is behind, worst first

- **HammerBlade**, 0.40 of Verilator's speed. Functions: `_settle_after` 7%, `eval_p0` 5%, `_settle_part244` 3%
  - 0.4%, line `30831: }`
  - 0.4%, line `127856: s15566_r_data_o = vsim_ard_w(a15569_mem, static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint8_t>(static_cast<uint8_t>(((static_cast<uint64_t>(vsim_sext(0x4ULL, 32) > vsim_sext(0x0ULL, 32)) != 0) ? static_cast<uint64_t>(R0.s15536_ptr`
  - 0.3%, line `55274: }`
  - 0.3%, line `28671: }`
  - 0.3%, line `361188: ++_sva_pass_count;`
  - 0.3%, line `363820: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | _run[251] | _run[252] | _run[253] | _run[254] | _run[255] | _run[256] | _run[257] | _run[258] | _run[259] | _run[260] | _run[261] | _run[2`
- **BlackParrot**, 0.52 of Verilator's speed. Functions: `_settle_after` 6%, `eval_p0` 5%, `_settle_part24` 2%
  - 1.3%, line `452322: const bool t0 = (((_rose & 0x1ULL)) != 0);`
  - 0.6%, line `372678: s6977_t_0 = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s6966_reversed), 1u);`
  - 0.5%, line `286: Wide sar(uint64_t s) const { const bool neg = top_bit(); if (s >= Bits) return neg ? ones() : Wide(); Wide r = shr(s); if (neg && s > 0) r = r | ones().shl(Bits - s); return r; }`
  - 0.5%, line `452323: const bool t1 = (((_fell & 0x1ULL)) != 0);`
  - 0.4%, line `87388: s13901_rs1_rev = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s13858_data_o_325), 1u);`
  - 0.4%, line `374307: s6496_rs1_rev = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s5912_val_o), 1u);`
- **XiangShan**, 0.85 of Verilator's speed. Functions: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 11%, `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 3%, `to_ullong` 3%
  - 0.4%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (static_cast<uint64_t>(s79266_data_next_1) << 1) | (static_cast<uint64_t>(s79267_data_next_2) << 2) | (static_cast<uint64_t>(s79268_data_next_3) `
  - 0.2%, line `1420978: N0.s111917_allocated_0 = static_cast<uint8_t>((((~(static_cast<uint64_t>(s112315__GEN_95) & static_cast<uint64_t>(s112316__GEN_96))) & 0x1ULL) & ((static_cast<uint64_t>(s112283__GEN_63) != 0) ? (((~(static_cast<uint64_t>(s112284__GEN_64) | `
  - 0.2%, line `1299595: if ((((static_cast<uint64_t>(s38627_updateValids_0) & static_cast<uint64_t>(_now38972_)) & static_cast<uint64_t>((vsim_slice_shr(static_cast<uint64_t>(R0.s28321_predictors_io_update_REG_bits_pc), static_cast<int64_t>(1)) & 0x7fULL) == 0x7aU`
  - 0.2%, line `1558865: if (((static_cast<uint64_t>(s256254__intRat_io_archWritePorts_1_wen_T_1) & static_cast<uint64_t>(static_cast<uint64_t>(s251459_io_rdata_1_ldest) == 0x0ULL)) != 0)) {`
  - 0.2%, line `531509: if ((static_cast<uint64_t>(s171936__GEN_8) != 0)) {`
  - 0.1%, line `493989: void seq2044() {`
- **AXI-Crossbar**, 0.92 of Verilator's speed. Functions: `eval_p0` 10%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 7%, `_settle_part27` 5%
  - 0.5%, line `73663: for (int _it = 0; _run[4] | _run[5] | _run[6] | _run[7] | _run[8] | _run[9] | _run[10] | _run[11] | _run[12] | _run[13] | _run[14] | _run[15] | _run[16] | _run[17] | _run[18] | _run[19] | _run[20] | _run[21] | _run[22] | _run[23] | _run[24]`
  - 0.5%, line `80449: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x4000ULL)) != 0)) { try { seq748(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.4%, line `80439: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10ULL)) != 0)) { try { seq733(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.4%, line `10081: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clock_0_touches);`
  - 0.4%, line `79976: if ((_now & 0x100ULL)) _clocked8();`
  - 0.4%, line `9849: _settle();`

## Notes

- NVDLA waveforms: verilate: stopped after 900 s
- OpenTitan waveforms: 0 chip_sim_tb.u_dut.top_earlgrey.spi_device_passthrough_req [12:0] 0010100000001 != 0010100000000 (not compared with Verilator -O0: compile: no time left tonight)

## Failures

- **Caliptra**: generate: stopped after 600 s

## Waveform tools

- FIR-direct (1.1 MB): wavetools same in 0.04 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- FIR-bank (83.9 MB): wavetools same in 0.84 s, WaveForge same in 0.20 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-stream (11.5 MB): wavetools same in 0.19 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-parallel (242.1 MB): wavetools same in 2.69 s, WaveForge same in 0.90 s. Values written twice at one time: VeloSim 0, Verilator 0
- RV32I (3.4 MB): wavetools same in 0.07 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- PicoRV32 (2.9 MB): wavetools same in 0.06 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- Servant (1.6 MB): wavetools same in 0.10 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH1 (26.1 MB): wavetools same in 1.11 s, WaveForge same in 0.33 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E902 (59.8 MB): wavetools same in 1.68 s, WaveForge same in 0.49 s. Values written twice at one time: VeloSim 0, Verilator 0
- AES (4.8 MB): wavetools same in 0.09 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- SHA256 (7.7 MB): wavetools same in 0.12 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- ChaCha20 (22.0 MB): wavetools same in 0.26 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- CVFPU (78.8 MB): wavetools same in 0.79 s, WaveForge same in 0.18 s. Values written twice at one time: VeloSim 0, Verilator 0
- JPEG (3.2 MB): wavetools same in 0.09 s, WaveForge same in 0.03 s. Values written twice at one time: VeloSim 0, Verilator 0
- SDRAM (0.2 MB): wavetools same in 0.04 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ethernet10G (12.9 MB): wavetools same in 0.20 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- ModExp (20.7 MB): wavetools same in 0.16 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- NoC-8x8 (170.2 MB): wavetools same in 1.63 s, WaveForge same in 0.73 s. Values written twice at one time: VeloSim 0, Verilator 0
- AXI-Crossbar (325.9 MB): wavetools same in 2.40 s, WaveForge same in 0.78 s. Values written twice at one time: VeloSim 0, Verilator 0
- biRISC-V (10.6 MB): wavetools same in 0.17 s, WaveForge same in 0.06 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ibex (13.1 MB): wavetools same in 0.20 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- XiangShan (139.6 MB): wavetools same in 5.99 s, WaveForge same in 2.81 s. Values written twice at one time: VeloSim 0, Verilator 0
- HummingbirdV2-E203 (3.8 MB): wavetools same in 0.52 s, WaveForge same in 0.29 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EL2 (62.2 MB): wavetools same in 3.04 s, WaveForge same in 0.75 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH2 (152.3 MB): wavetools same in 6.31 s, WaveForge same in 1.78 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E906 (98.6 MB): wavetools same in 6.11 s, WaveForge same in 1.80 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C906 (17.5 MB): wavetools same in 1.66 s, WaveForge same in 0.56 s. Values written twice at one time: VeloSim 0, Verilator 0
- Vortex (26.1 MB): wavetools same in 0.49 s, WaveForge same in 0.19 s. Values written twice at one time: VeloSim 0, Verilator 0
- BlackParrot (85.2 MB): wavetools same in 3.65 s, WaveForge same in 1.74 s. Values written twice at one time: VeloSim 0, Verilator 0
- HammerBlade (82.6 MB): wavetools same in 1.46 s, WaveForge same in 0.61 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenPiton (24.5 MB): wavetools same in 1.17 s, WaveForge same in 0.48 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenTitan (164.6 MB): wavetools differ in 11.84 s, WaveForge differ in 5.63 s. Values written twice at one time: VeloSim 0, Verilator 0

## VeloSim's hot spots

- **FIR-direct**: `eval_p0` 28% (was 34%), `_settle_plain0` 27% (was 28%), `_settle_after` 8% (was 7%), `_osc_tick` 7% (was 6%), `copy_registers<Vt::NbaRegs0>` 7% (was 2%)
  - 27.3%, line `421: _settle_plain(_moved);`
  - 12.2%, line `615: commit0();`
  - 5.4%, line `414: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_checks(`
- **FIR-bank**: `eval_p0` 54% (was 57%), `commit0` 25% (was 27%), `_settle_after` 6% (was 2%), `_settle_plain0` 3% (was 4%), `_osc_tick` 3% (was 2%)
  - 17.6%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 5.1%, line `93: first = N;`
  - 2.4%, line `416: q_a7_x.put((int64_t{_i195}), vsim_shr((vsim_shr(static_cast<uint64_t>(R0.s9_random), static_cast<uint64_t`
- **FFT-stream**: `_settle_plain0` 27% (was 24%), `void Vt::_seq_group0_0<false>` 26% (was 27%), `commit0` 18% (was 19%), `eval_p0` 7% (was 10%), `seq0` 3% (was 3%)
  - 3.0%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 2.7%, line `93: first = N;`
  - 1.8%, line `82: bool empty() const { return first >= end; }`
- **FFT-parallel**: `_settle_plain0` 76% (was 74%), `eval_p0` 8% (was 8%), `seq0` 6% (was 6%), `library (library)` 5% (was 6%), `vsim_shl` 1% (was 0%)
  - 2.0%, line `2593: q_a1_ir.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
  - 2.0%, line `2594: q_a2_ii.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
  - 1.4%, line `2592: s12_s = static_cast<uint32_t>((static_cast<uint64_t>(s12_s) ^ (vsim_shl(static_cast<uint64_t>(s12_s), 0x`
- **RV32I**: `eval_p0` 17% (was 19%), `eval` 11% (was 14%), `_settle_plain0` 11% (was 9%), `_coro_settle` 9% (was 8%), `_coro_check_triggers` 6% (was 6%)
  - 6.2%, line `409: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clo`
  - 4.6%, line `873: const bool _wait = _held || !_coro_quiet();`
  - 2.4%, line `680: s65_wb_data = static_cast<uint32_t>(((static_cast<uint64_t>(s49_is_lui) != 0) ? static_cast<uint64_t>(s38`
- **PicoRV32**: `_settle_plain0` 19% (was 18%), `eval_p0` 16% (was 20%), `commit0` 12% (was 12%), `eval` 9% (was 11%), `seq6` 8% (was 8%)
  - 8.9%, line `3690: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.6%, line `928: _coro_sched.call_after(_coro_now(), 5000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
  - 3.2%, line `801: _settle();`
- **Servant**: `_settle_plain0` 29% (was 30%), `commit0` 16% (was 16%), `eval_p0` 12% (was 10%), `void Vt::_seq_group0_0<false>` 8% (was 8%), `_coro_settle` 7% (was 7%)
  - 11.1%, line `2685: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.8%, line `2686: if (!q_a64_mem.empty()) {`
  - 2.6%, line `1011: _coro_sched.call_after(_coro_now(), 31ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
- **VeeR-EH1**: `_settle_part27` 5% (was 6%), `mark_readers<unsigned short, 3776UL, 1426UL, 1430UL>` 5% (was 5%), `_settle_part10` 4% (was 3%), `_settle_part19` 4% (was 3%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 163ul, 1426ul, 1430ul>` 4% (was 3%)
  - 2.3%, line `69963: N0.s26546_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a26545_mem, static_cast<ui`
  - 1.3%, line `46605: s22352_dec_csr_rddata_d = static_cast<uint32_t>(((static_cast<uint64_t>((((static_cast<uint64_t>(static`
  - 0.8%, line `41816: s19549_gpr_in.set_u64(_t27247, 32, ((((vsim_bit(static_cast<uint64_t>(s19550_w0v), (((int64_t{_i27231})`
- **XuanTie-E902**: `eval_p0` 12% (was 8%), `_settle_part15` 6% (was 7%), `_settle_part0` 5% (was 6%), `_settle_part26` 5% (was 5%), `_settle_part19` 5% (was 4%)
  - 1.7%, line `91752: const uint64_t _levels = static_cast<uint64_t>(c0) | static_cast<uint64_t>(c1) << 1 | static_cast<uint6`
  - 0.8%, line `91733: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.7%, line `6735: _coro_sched.call_after(_coro_now(), 50ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
- **AES**: `_settle_plain0` 21% (was 20%), `eval_p0` 17% (was 17%), `commit0` 12% (was 13%), `_settle_part0` 8% (was 9%), `_seq_group0_0` 5% (was 5%)
  - 8.5%, line `3410: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 6.6%, line `3447: if (t2) { _seq_group0_0(); }`
  - 3.0%, line `745: lv113_ws2 = static_cast<uint64_t>(fn97_mixw(static_cast<uint64_t>(lv109_w2)));`
- **SHA256**: `eval_p0` 33% (was 33%), `_settle_plain0` 21% (was 20%), `commit0` 20% (was 19%), `_settle_after` 8% (was 8%), `seq1` 4% (was 4%)
  - 14.7%, line `2381: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.9%, line `2178: _choose_version();`
  - 2.8%, line `82: bool empty() const { return first >= end; }`
- **ChaCha20**: `_settle_plain0` 38% (was 38%), `eval_p0` 34% (was 35%), `_settle_after` 6% (was 5%), `_osc_tick` 4% (was 4%), `int exercise<Vt>` 3% (was 4%)
  - 13.6%, line `3226: commit0();`
  - 3.8%, line `3010: _choose_version();`
  - 3.0%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
- **CVFPU**: `_settle_plain0` 35% (was 35%), `_settle_plain1` 26% (was 23%), `_settle_plain2` 7% (was 4%), `_settle_plain3` 5% (was 5%), `_sva_tick` 3% (was 4%)
  - 1.3%, line `24787: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 0.9%, line `15802: s695_in_tmp = vsim_bits_back(vsim_rt::Wide<109>((s594_sum_0)));`
  - 0.7%, line `20655: s823_is_up_cast = static_cast<uint8_t>(static_cast<uint64_t>(fn3_fp_width(static_cast<uint64_t>(s87_dst`
- **JPEG**: `eval_p0` 24% (was 23%), `_settle_plain0` 19% (was 20%), `commit0` 14% (was 13%), `void Vt::_seq_group0_3<false>` 7% (was 7%), `_settle_plain1` 7% (was 7%)
  - 4.4%, line `11871: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.0%, line `82: bool empty() const { return first >= end; }`
  - 2.5%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
- **SDRAM**: `_settle_plain0` 23% (was 22%), `eval_p0` 18% (was 19%), `commit0` 10% (was 11%), `void Vt::_seq_group0_75<false>` 8% (was 9%), `void Vt::_seq_group0_1<false>` 8% (was 7%)
  - 4.9%, line `1423: for (const Nba& w : q_a252_mem) a252_mem[w.idx] = static_cast<uint16_t>((static_cast<uint64_t>(a252_mem[`
  - 4.1%, line `2026: R0.s258_stage = static_cast<uint16_t>(((static_cast<uint64_t>(s260_read) != 0) ? vsim_ard(a252_mem, stat`
  - 3.6%, line `1415: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
- **Ethernet10G**: `eval_p0` 17% (was 16%), `_settle_plain0` 15% (was 18%), `commit0` 11% (was 11%), `eval` 11% (was 11%), `seq0` 4% (was 4%)
  - 5.9%, line `5566: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.7%, line `2245: _coro_sched.call_after(_coro_now(), 25000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this,`
  - 2.4%, line `5631: const bool _wait = _held || !_coro_quiet();`
- **ModExp**: `eval_p0` 32% (was 33%), `void Vt::_seq_group0_0<false>` 18% (was 18%), `_settle_plain0` 16% (was 16%), `add_carry` 8% (was 8%), `_settle_after` 6% (was 4%)
  - 16.8%, line `908: commit0();`
  - 11.2%, line `680: s26_plus_b = (R0.s25_acc + (((R0.s28_shift).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uin`
  - 6.7%, line `278: for (unsigned i = 0; i + ws < Words; ++i) { uint64_t v = w[i + ws] >> bs; if (bs && i + ws + 1 < Words) v`
- **NoC-8x8**: `_shared0` 32% (was 28%), `_settle_plain0` 20% (was 19%), `commit0` 13% (was 12%), `library (library)` 1% (was 0%), `_clocked43` 1% (was 0%)
  - 7.9%, line `98: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 3.8%, line `89: bool empty() const { return first >= end; }`
  - 0.9%, line `23628: v17 = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(v1), static_cast<int64_t>(vsim_sex`
- **AXI-Crossbar**: `eval_p0` 10% (was 10%), `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 7% (was 7%), `_settle_part27` 5% (was 4%), `_settle_after` 5% (was 4%), `_settle_part20` 3% (was 2%)
  - 0.5%, line `73663: for (int _it = 0; _run[4] | _run[5] | _run[6] | _run[7] | _run[8] | _run[9] | _run[10] | _run[11] | _ru`
  - 0.5%, line `80449: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x4000ULL)) != 0)) { try { seq748(); } catch (const ModelExit`
  - 0.4%, line `80439: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10ULL)) != 0)) { try { seq733(); } catch (const ModelExit&)`
- **biRISC-V**: `_settle_plain0` 33% (was 37%), `commit0` 12% (was 11%), `eval_p0` 8% (was 7%), `_seq_group0_167` 6% (was 5%), `void Vt::_seq_group0_83<false>` 4% (was 4%)
  - 3.6%, line `11512: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.6%, line `8204: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
  - 1.1%, line `11513: if (!q_a2_mem.empty()) {`
- **Ibex**: `_settle_plain2` 34% (was 36%), `_settle_plain1` 17% (was 17%), `eval_p0` 13% (was 11%), `_settle_plain0` 9% (was 9%), `_settle_plain3` 4% (was 4%)
  - 1.1%, line `17534: _settle_plain(_moved);`
  - 1.0%, line `19688: _osc_tick(); if (_finished) return; if (!_finished) eval_p0();`
  - 0.9%, line `17997: }`
- **XiangShan**: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 11% (was 11%), `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 3% (was 3%), `to_ullong` 3% (was 3%), `_clocked382` 3% (was 1%), `_clocked130` 3% (was 2%)
  - 0.4%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1420978: N0.s111917_allocated_0 = static_cast<uint8_t>((((~(static_cast<uint64_t>(s112315__GEN_95) & static_ca`
  - 0.2%, line `1299595: if ((((static_cast<uint64_t>(s38627_updateValids_0) & static_cast<uint64_t>(_now38972_)) & static_cas`
- **HummingbirdV2-E203**: `_settle_part35` 10% (was 10%), `_settle_part39` 8% (was 7%), `_settle_part38` 7% (was 9%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 136ul, 1200ul, 993ul>` 7% (was 6%), `_dispatch0_0` 6% (was 7%)
  - 1.8%, line `111087: s5529_read_csr_dat = static_cast<uint32_t>(((((((((((((((((((((((((0x0ULL | ((static_cast<uint64_t>(st`
  - 1.3%, line `13836: _settle();`
  - 1.0%, line `13971: _coro_sched.call_after(_coro_now(), 2ULL, [](void* m) { static_cast<_Self*>(m)->_clock_1(); }, this, _c`
- **VeeR-EL2**: `_settle_part7` 4% (was 3%), `_settle_part33` 4% (was 4%), `_settle_part29` 3% (was 0%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 287ul, 2260ul, 1481ul>` 3% (was 4%), `_settle_part22` 3% (was 3%)
  - 2.4%, line `111477: N0.s41844_rdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a41863_mem, static_cast<uin`
  - 1.2%, line `49919: for (int32_t _i27678 = 0; _i27678 <= 255; _i27678 += 1) {`
  - 0.8%, line `49896: for (int32_t _i27679 = 0; _i27679 <= 255; _i27679 += 1) {`
- **VeeR-EH2**: `_settle_part77` 7% (was 7%), `mark_readers<unsigned short, 9728UL, 4227UL, 4427UL>` 4% (was 3%), `eval_p0` 3% (was 4%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 594ul, 4227ul, 4427ul>` 3% (was 3%), `_settle_part79` 3% (was 4%)
  - 0.9%, line `204215: N0.s73490_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a73489_mem, static_cast<u`
  - 0.7%, line `131764: s43787_gpr_in.set_u64(_t54194, 32, (((((vsim_bit(static_cast<uint64_t>(s43788_w0v), (((int64_t{_i54173`
  - 0.4%, line `118481: s50492_buf_age_in = static_cast<uint64_t>((static_cast<uint64_t>(s50492_buf_age_in) & 0x7fffffffffffff`
- **XuanTie-E906**: `eval_p0` 6% (was 6%), `_settle_after` 6% (was 5%), `mark_readers<unsigned short, 4480UL, 2828UL, 4025UL>` 4% (was 4%), `_settle_part89` 3% (was 4%), `_settle_part3` 3% (was 3%)
  - 0.5%, line `225356: }`
  - 0.5%, line `242150: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.4%, line `242163: const uint8_t c7 = static_cast<uint8_t>(static_cast<uint64_t>(s25262_sync_sys_apb_rst_b) & 1u);`
- **XuanTie-C906**: `commit0` 6% (was 2%), `_settle_part113` 4% (was 2%), `_dispatch0_0` 3% (was 4%), `eval_p0` 3% (was 2%), `_settle_part89` 2% (was 3%)
  - 0.3%, line `309087: N0.s49437_PortADataOut = static_cast<uint8_t>(vsim_ard(a49436_mem, static_cast<int64_t>(static_cast<ui`
  - 0.3%, line `337167: if ((((_fell0[0] & 0x8ULL) | (_rose0[1] & 0x10ULL)) != 0)) {`
  - 0.3%, line `334794: N0.s49309_PortADataOut = static_cast<uint8_t>(vsim_ard(a49308_mem, static_cast<int64_t>(static_cast<ui`
- **Vortex**: `eval_p0` 3% (was 3%), `library (library)` 3% (was 3%), `_settle_after` 3% (was 3%), `mark_readers<unsigned short, 12672UL, 1209UL, 1116UL>` 3% (was 4%), `snap0` 3% (was 4%)
  - 1.6%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.5%, line `488: template <class T, size_t N> static inline uint64_t vsim_ard(const std::array<T, N>& a, int64_t i, int64_`
  - 0.3%, line `12697: }`
- **NVDLA**: `_settle_after` 14% (was 13%), `std::vector<unsigned int, std::allocator<unsigned int> >::_M_fill_assign` 5% (was 7%), `to_ullong` 5% (was 2%), `eval_p0` 4% (was 3%), `list_changes<true, Vt::NbaRegs0>` 3% (was 5%)
  - 1.4%, line `2641044: s334081_r0_dout_tmp.set_u64(_t784427, 1, ((((R0.s334080_collision_ff).bit(vsim_sext(static_cast<uint6`
  - 1.4%, line `213: uint64_t bit(int64_t i) const { return (i >= 0 && i < static_cast<int64_t>(Bits)) ? ((w[i >> 6] >> (i & 6`
  - 1.2%, line `2634172: s33230_r0_dout_tmp.set_u64(_t708362, 1, ((((R0.s33229_collision_ff).bit(vsim_sext(static_cast<uint64_`
- **BlackParrot**: `_settle_after` 6%, `eval_p0` 5%, `_settle_part24` 2%, `library (library)` 2%, `_settle_part381` 2%
  - 1.3%, line `452322: const bool t0 = (((_rose & 0x1ULL)) != 0);`
  - 0.6%, line `372678: s6977_t_0 = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s6966_reversed), 1u);`
  - 0.5%, line `286: Wide sar(uint64_t s) const { const bool neg = top_bit(); if (s >= Bits) return neg ? ones() : Wide(); Wid`
- **HammerBlade**: `_settle_after` 7% (was 8%), `eval_p0` 5% (was 4%), `_settle_part244` 3% (was 2%), `_settle_part245` 2% (was 2%), `_settle_part328` 1% (was 0%)
  - 0.4%, line `30831: }`
  - 0.4%, line `127856: s15566_r_data_o = vsim_ard_w(a15569_mem, static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint8_`
  - 0.3%, line `55274: }`
- **OpenPiton**: `commit0` 7% (was 5%), `_settle_part91` 6% (was 6%), `_settle_after` 5% (was 6%), `eval_p0` 4% (was 3%), `library (library)` 3% (was 4%)
  - 3.1%, line `89: bool empty() const { return first >= end; }`
  - 1.2%, line `205810: q_a12073_btb_q.push_back({static_cast<uint32_t>(_k), _src[_sk]});`
  - 0.4%, line `164911: _run[72] &= 0x7ffULL;`
- **OpenTitan**: `_settle_part567` 12% (was 11%), `_settle_part566` 8% (was 8%), `_settle_after` 8% (was 8%), `library (library)` 7% (was 8%), `_settle_part570` 4% (was 4%)
  - 0.6%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.6%, line `1229979: { const uint64_t _new = -static_cast<uint64_t>((!(_was369947 == s310199_tl_d_i_1) | !(_was369948 == s`
  - 0.6%, line `464262: s240690_key_o.set_u64(_t800709, 1, fn554_bivium_generate_key_stream(s240694_state_update));`

## Uncertain timings

- FIR-direct: Windows was 30% busy before the runs, Windows was 35% busy after the runs, Windows was up to 38% busy between the runs
- FIR-bank: Windows was 33% busy before the runs, Windows was 26% busy after the runs, Windows was up to 29% busy between the runs
- FFT-stream: Windows was 25% busy before the runs, Windows was 41% busy after the runs, Windows was up to 39% busy between the runs
- FFT-parallel: Windows was 24% busy before the runs, Windows was 24% busy after the runs, Windows was up to 40% busy between the runs
- RV32I: Windows was 35% busy before the runs, Windows was 23% busy after the runs, Windows was up to 37% busy between the runs
- PicoRV32: Windows was 17% busy before the runs, Windows was 46% busy after the runs, Windows was up to 30% busy between the runs
- Servant: Windows was 27% busy before the runs, Windows was 38% busy after the runs, Windows was up to 35% busy between the runs
- VeeR-EH1: Windows was 24% busy before the runs, Windows was 16% busy after the runs, Windows was up to 36% busy between the runs
- XuanTie-E902: Windows was 26% busy before the runs, Windows was 21% busy after the runs, Windows was up to 34% busy between the runs
- AES: Windows was 26% busy before the runs, Windows was 16% busy after the runs, Windows was up to 25% busy between the runs
- SHA256: Windows was 25% busy before the runs, Windows was 32% busy after the runs, Windows was up to 32% busy between the runs, Verilator's runs went from 4.05M to 4.84M
- ChaCha20: Windows was 30% busy before the runs, Windows was 24% busy after the runs, Windows was up to 32% busy between the runs
- CVFPU: Windows was 38% busy before the runs, Windows was 29% busy after the runs, Windows was up to 27% busy between the runs
- JPEG: Windows was 30% busy before the runs, Windows was 36% busy after the runs, Windows was up to 33% busy between the runs
- SDRAM: Windows was 36% busy before the runs, Windows was 29% busy after the runs, Windows was up to 35% busy between the runs
- Ethernet10G: Windows was 30% busy before the runs, Windows was 25% busy after the runs, Windows was up to 34% busy between the runs
- ModExp: Windows was 25% busy before the runs, Windows was 19% busy after the runs, Windows was up to 35% busy between the runs
- NoC-8x8: Windows was 16% busy before the runs, Windows was 30% busy after the runs, Windows was up to 24% busy between the runs
- AXI-Crossbar: Windows was 29% busy before the runs, Windows was 29% busy after the runs, Windows was up to 27% busy between the runs
- biRISC-V: Windows was 20% busy before the runs, Windows was up to 35% busy between the runs
- Ibex: Windows was 18% busy before the runs, Windows was 30% busy after the runs, Windows was up to 29% busy between the runs
- XiangShan: Windows was 23% busy before the runs, Windows was 29% busy after the runs, Windows was up to 29% busy between the runs, VeloSim's runs went from 3.4K to 4.0K
- HummingbirdV2-E203: Windows was 33% busy before the runs, Windows was 28% busy after the runs, Windows was up to 29% busy between the runs
- VeeR-EL2: Windows was 20% busy before the runs, Windows was 35% busy after the runs, Windows was up to 43% busy between the runs
- VeeR-EH2: Windows was 29% busy before the runs, Windows was up to 31% busy between the runs
- XuanTie-E906: Windows was 32% busy before the runs, Windows was 28% busy after the runs, Windows was up to 32% busy between the runs
- XuanTie-C906: Windows was 33% busy before the runs, Windows was 20% busy after the runs, Windows was up to 39% busy between the runs
- Vortex: Windows was 26% busy before the runs, Windows was 20% busy after the runs, Windows was up to 30% busy between the runs
- NVDLA: Windows was 43% busy before the runs, Windows was 41% busy after the runs, Windows was up to 53% busy between the runs, Verilator's runs went from 964 to 1.2K
- BlackParrot: Windows was 25% busy before the runs, Windows was 23% busy after the runs, Windows was up to 52% busy between the runs, VeloSim's runs went from 25.5K to 30.8K, Verilator's runs went from 47.4K to 58.5K
- HammerBlade: Windows was 41% busy before the runs, Windows was 30% busy after the runs, Windows was up to 47% busy between the runs, Verilator's runs went from 101.5K to 126.6K
- OpenPiton: Windows was 35% busy before the runs, Windows was 33% busy after the runs, Windows was up to 52% busy between the runs
- OpenTitan: Windows was 27% busy before the runs, Windows was 26% busy after the runs, Windows was up to 32% busy between the runs, VeloSim's runs went from 11.8K to 22.9K, Verilator's runs went from 6.9K to 9.6K

## Not run tonight

- XuanTie-C910
