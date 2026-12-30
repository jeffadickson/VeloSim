# Speed run 2026-12-30

VeloSim `acf9a0fd0d`, front end `6de590fa5a`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.02 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| HammerBlade | amoadd | 127.9K | 50.4K | 2.5x slower (uncertain) | +9% | skipped | same |
| BlackParrot | cmark | 60.0K | 31.9K | 1.9x slower (uncertain) | +21% | skipped | same |
| XiangShan | cmark | 4.3K | 3.7K | 1.2x slower (uncertain) | -5% | skipped | not compared |
| AXI-Crossbar | random bursts, 8 masters, 8 memories | 287.4K | 266.9K | 1.1x slower (uncertain) | -1% | skipped | same |
| XuanTie-E906 | cmark | 126.6K | 138.1K | 1.09x faster (uncertain) | -1% | skipped | same as Verilator -O0 |
| Servant | cmark | 2.83M | 3.09M | 1.09x faster (uncertain) | -4% | skipped | same |
| OpenPiton | dhry | 76.5K | 88.2K | 1.15x faster (uncertain) | +5% | skipped | same |
| XuanTie-C906 | cmark | 56.1K | 66.4K | 1.18x faster (uncertain) | -1% | skipped | same |
| CVFPU | random double and single precision operations | 835.3K | 1.04M | 1.24x faster (uncertain) | -3% | skipped | same |
| HummingbirdV2-E203 | cmark | 338.9K | 428.2K | 1.26x faster (uncertain) | -39% | skipped | same as Verilator -O0 |
| Ibex | sorting, CRC, matrices, primes | 2.19M | 2.82M | 1.29x faster (uncertain) | -2% | skipped | same |
| Vortex | sgemm | 84.5K | 113.8K | 1.35x faster (uncertain) | -2% | skipped | same |
| VeeR-EH1 | cmark | 180.4K | 249.1K | 1.38x faster (uncertain) | +0% | skipped | same |
| XuanTie-E902 | cmark | 333.2K | 468.4K | 1.41x faster (uncertain) | -1% | skipped | same as Verilator -O0 |
| FFT-parallel | 64 points, 1 block per clock | 484.9K | 686.8K | 1.42x faster (uncertain) | -1% | skipped | same |
| PicoRV32 | Dhrystone | 3.82M | 5.44M | 1.42x faster (uncertain) | -2% | skipped | same |
| VeeR-EL2 | cmark | 116.9K | 168.2K | 1.44x faster (uncertain) | -2% | skipped | same |
| NoC-8x8 | random flits through 64 routers | 48.7K | 71.3K | 1.46x faster (uncertain) | -2% | skipped | same |
| biRISC-V | sorting, CRC, matrices, primes | 1.13M | 1.68M | 1.48x faster (uncertain) | -2% | skipped | same |
| XuanTie-C910 | cmark | 4.1K | 6.2K | 1.51x faster (uncertain) | -6% | skipped | same |
| JPEG | decodes a 256 x 192 picture | 1.82M | 2.83M | 1.55x faster (uncertain) | -2% | skipped | same |
| VeeR-EH2 | cmark | 51.0K | 79.5K | 1.56x faster (uncertain) | -4% | skipped | same |
| FFT-stream | 1024 points, 1 sample per clock | 3.60M | 6.01M | 1.67x faster (uncertain) | -3% | skipped | same |
| RV32I | Fibonacci loop | 4.32M | 7.56M | 1.75x faster (uncertain) | +0% | skipped | same |
| Ethernet10G | random packets, two clocks | 1.52M | 2.71M | 1.78x faster (uncertain) | -3% | skipped | same |
| Caliptra | sha3 | 835 | 1.6K | 1.90x faster (uncertain) | -18% | skipped | same |
| FIR-bank | 32 taps, 16 channels | 2.76M | 5.57M | 2.02x faster (uncertain) | +1% | skipped | same |
| AES | encrypts and decrypts blocks | 2.98M | 6.41M | 2.15x faster (uncertain) | -3% | skipped | same |
| OpenTitan | cmark | 9.6K | 22.8K | 2.38x faster (uncertain) | +3% | skipped | not compared |
| ChaCha20 | key stream blocks | 4.40M | 10.95M | 2.49x faster (uncertain) | -2% | skipped | same |
| SDRAM | random bursts | 3.70M | 9.25M | 2.50x faster (uncertain) | +0% | skipped | same |
| SHA256 | hashes blocks | 4.80M | 12.47M | 2.59x faster (uncertain) | -2% | skipped | same |
| ModExp | 1,024-bit exponentiations | 2.91M | 11.01M | 3.79x faster (uncertain) | -3% | skipped | same |
| FIR-direct | 64 taps, 1 channel | 4.03M | 18.71M | 4.65x faster (uncertain) | -2% | skipped | same |
| NVDLA | conv | 1.2K | 9.0K | 7.30x faster (uncertain) | +3% | skipped | differ |

## Where VeloSim is behind, worst first

- **HammerBlade**, 0.39 of Verilator's speed. Functions: `_settle_after` 7%, `eval_p0` 6%, `_settle_part244` 2%
  - 0.4%, line `357113: s24098_cache_pkt_4 = static_cast<uint32_t>((s24210_r_data_o).extract_u64(28, 32));`
  - 0.4%, line `44906: ++_sva_pass_count;`
  - 0.3%, line `358964: s25519_data_i = vsim_rt::Wide<96>::zero().put_u64(0, 32, static_cast<uint64_t>(static_cast<uint64_t>(static_cast<uint32_t>(static_cast<uint32_t>((static_cast<uint64_t>(static_cast<uint8_t>(static_cast<uint8_t>((vsim_slice_shr(static_cast<ui`
  - 0.3%, line `38450: ++_sva_pass_count;`
  - 0.3%, line `50019: ++_sva_pass_count;`
  - 0.3%, line `48566: ++_sva_pass_count;`
- **BlackParrot**, 0.53 of Verilator's speed. Functions: `_settle_after` 6%, `eval_p0` 4%, `library (library)` 2%
  - 1.0%, line `372678: s6977_t_0 = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s6966_reversed), 1u);`
  - 0.6%, line `452322: const bool t0 = (((_rose & 0x1ULL)) != 0);`
  - 0.6%, line `374307: s6496_rs1_rev = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s5912_val_o), 1u);`
  - 0.5%, line `542: else return std::less<K>{}(x, y);`
  - 0.5%, line `286: Wide sar(uint64_t s) const { const bool neg = top_bit(); if (s >= Bits) return neg ? ones() : Wide(); Wide r = shr(s); if (neg && s > 0) r = r | ones().shl(Bits - s); return r; }`
  - 0.5%, line `54439: ++_sva_pass_count;`
- **XiangShan**, 0.86 of Verilator's speed. Functions: `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 8%, `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 6%, `to_ullong` 3%
  - 0.3%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (static_cast<uint64_t>(s79266_data_next_1) << 1) | (static_cast<uint64_t>(s79267_data_next_2) << 2) | (static_cast<uint64_t>(s79268_data_next_3) `
  - 0.3%, line `956331: s208998__rdata_WIRE = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(s209234__rdata_T_725), static_cast<int64_t>(0)) & 0x7ULL) | ((static_cast<uint64_t>(s209142__isIllegalAddr_illegalAddr_T_2) != 0) ? (vsim_slice_shr(static_`
  - 0.1%, line `1686870: if (((static_cast<uint64_t>(s323614_enable_5) & static_cast<uint64_t>(static_cast<uint64_t>(R0.s321926_timers_5) < 0xaULL)) != 0)) {`
  - 0.1%, line `473191: }`
  - 0.1%, line `1538770: _now277822_ = static_cast<uint8_t>(((static_cast<uint64_t>((static_cast<uint64_t>(s277981__GEN_0) != 0)) != 0) ? (static_cast<uint64_t>(s277979_read_by_0_1) & static_cast<uint64_t>(R0.s274778_r_14_strict)) : ((static_cast<uint64_t>(s277982_`
  - 0.1%, line `1489923: _now165617_ = static_cast<uint8_t>((((((((((((((((((((static_cast<uint64_t>(s166395_io_out) >> 0) & 1ULL) != 0) ? static_cast<uint64_t>(R0.s165671_payload_0_pdest) : 0x0ULL) | ((((static_cast<uint64_t>(s166395_io_out) >> 1) & 1ULL) != 0) ? `
- **AXI-Crossbar**, 0.93 of Verilator's speed. Functions: `eval_p0` 12%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 5%, `_settle_after` 4%
  - 0.6%, line `80447: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x1000ULL)) != 0)) { try { seq745(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.5%, line `9849: _settle();`
  - 0.5%, line `80451: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10000ULL)) != 0)) { try { seq751(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.4%, line `73642: _run[5] &= 0x3fULL;`
  - 0.4%, line `73669: if (_run[8]) _settle_part8();`
  - 0.3%, line `80445: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x400ULL)) != 0)) { try { seq742(); } catch (const ModelExit&) { if (_finished) throw; } }`

## Notes

- NVDLA waveforms: verilate: stopped after 900 s

## Waveform tools

- FIR-direct (1.1 MB): wavetools same in 0.04 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- FIR-bank (83.9 MB): wavetools same in 0.83 s, WaveForge same in 0.19 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-stream (11.5 MB): wavetools same in 0.19 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-parallel (242.1 MB): wavetools same in 2.68 s, WaveForge same in 0.93 s. Values written twice at one time: VeloSim 0, Verilator 0
- RV32I (3.4 MB): wavetools same in 0.07 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- PicoRV32 (2.9 MB): wavetools same in 0.06 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- Servant (1.6 MB): wavetools same in 0.08 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH1 (26.1 MB): wavetools same in 1.13 s, WaveForge same in 0.36 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E902 (59.8 MB): wavetools same in 1.78 s, WaveForge same in 0.54 s. Values written twice at one time: VeloSim 0, Verilator 0
- AES (4.8 MB): wavetools same in 0.07 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- SHA256 (7.7 MB): wavetools same in 0.13 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- ChaCha20 (22.0 MB): wavetools same in 0.27 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- CVFPU (78.8 MB): wavetools same in 0.80 s, WaveForge same in 0.18 s. Values written twice at one time: VeloSim 0, Verilator 0
- JPEG (3.2 MB): wavetools same in 0.09 s, WaveForge same in 0.03 s. Values written twice at one time: VeloSim 0, Verilator 0
- SDRAM (0.2 MB): wavetools same in 0.04 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ethernet10G (12.9 MB): wavetools same in 0.21 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- ModExp (20.7 MB): wavetools same in 0.17 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- NoC-8x8 (170.2 MB): wavetools same in 1.64 s, WaveForge same in 0.75 s. Values written twice at one time: VeloSim 0, Verilator 0
- AXI-Crossbar (325.9 MB): wavetools same in 2.48 s, WaveForge same in 0.88 s. Values written twice at one time: VeloSim 0, Verilator 0
- biRISC-V (10.6 MB): wavetools same in 0.17 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ibex (13.1 MB): wavetools same in 0.24 s, WaveForge same in 0.07 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C910 (63.0 MB): wavetools same in 16.01 s, WaveForge same in 5.33 s. Values written twice at one time: VeloSim 0, Verilator 0
- HummingbirdV2-E203 (3.8 MB): wavetools same in 0.53 s, WaveForge same in 0.30 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EL2 (62.2 MB): wavetools same in 3.35 s, WaveForge same in 0.81 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH2 (152.3 MB): wavetools same in 6.55 s, WaveForge same in 1.86 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E906 (98.6 MB): wavetools same in 6.32 s, WaveForge same in 1.86 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C906 (17.5 MB): wavetools same in 1.64 s, WaveForge same in 0.60 s. Values written twice at one time: VeloSim 0, Verilator 0
- Vortex (26.1 MB): wavetools same in 0.49 s, WaveForge same in 0.19 s. Values written twice at one time: VeloSim 0, Verilator 0
- Caliptra (103.5 MB): wavetools same in 7.82 s, WaveForge same in 2.32 s. Values written twice at one time: VeloSim 0, Verilator 0
- BlackParrot (85.2 MB): wavetools same in 3.09 s, WaveForge same in 1.44 s. Values written twice at one time: VeloSim 0, Verilator 0
- HammerBlade (82.6 MB): wavetools same in 1.54 s, WaveForge same in 0.71 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenPiton (24.5 MB): wavetools same in 1.14 s, WaveForge same in 0.48 s. Values written twice at one time: VeloSim 0, Verilator 0

## VeloSim's hot spots

- **FIR-direct**: `eval_p0` 33% (was 28%), `_settle_plain0` 28% (was 27%), `_settle_after` 7% (was 8%), `seq0` 7% (was 6%), `_osc_tick` 6% (was 7%)
  - 27.8%, line `421: _settle_plain(_moved);`
  - 12.6%, line `615: commit0();`
  - 4.4%, line `599: const bool t0 = (c0 && !prev_e0_0);`
- **FIR-bank**: `eval_p0` 55% (was 54%), `commit0` 24% (was 25%), `_settle_plain0` 7% (was 3%), `seq0` 2% (was 2%), `put` 2% (was 2%)
  - 16.7%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 5.5%, line `93: first = N;`
  - 3.5%, line `1727: try { seq7(); } catch (const ModelExit&) { if (_finished) throw; }`
- **FFT-stream**: `_settle_plain0` 28% (was 27%), `void Vt::_seq_group0_0<false>` 24% (was 26%), `commit0` 17% (was 18%), `eval_p0` 8% (was 7%), `seq0` 4% (was 3%)
  - 3.2%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 2.4%, line `93: first = N;`
  - 1.8%, line `82: bool empty() const { return first >= end; }`
- **FFT-parallel**: `_settle_plain0` 76% (was 76%), `seq0` 7% (was 6%), `eval_p0` 6% (was 8%), `library (library)` 6% (was 5%), `put` 2% (was 1%)
  - 2.3%, line `2593: q_a1_ir.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
  - 2.1%, line `2594: q_a2_ii.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
  - 1.2%, line `2592: s12_s = static_cast<uint32_t>((static_cast<uint64_t>(s12_s) ^ (vsim_shl(static_cast<uint64_t>(s12_s), 0x`
- **RV32I**: `eval_p0` 16% (was 17%), `eval` 12% (was 11%), `_settle_plain0` 9% (was 11%), `_coro_check_triggers` 8% (was 6%), `_coro_settle` 8% (was 9%)
  - 5.7%, line `409: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clo`
  - 5.0%, line `873: const bool _wait = _held || !_coro_quiet();`
  - 2.9%, line `295: _settle();`
- **PicoRV32**: `_settle_plain0` 18% (was 19%), `eval_p0` 17% (was 16%), `commit0` 13% (was 12%), `eval` 9% (was 9%), `_seq_group0_0` 9% (was 8%)
  - 9.5%, line `3690: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.5%, line `928: _coro_sched.call_after(_coro_now(), 5000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
  - 2.4%, line `3725: const bool _wait = _held || !_coro_quiet();`
- **Servant**: `_settle_plain0` 29% (was 29%), `commit0` 14% (was 16%), `eval_p0` 11% (was 12%), `void Vt::_seq_group0_0<false>` 9% (was 8%), `_coro_settle` 6% (was 7%)
  - 8.7%, line `2685: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.1%, line `1011: _coro_sched.call_after(_coro_now(), 31ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
  - 2.8%, line `2686: if (!q_a64_mem.empty()) {`
- **VeeR-EH1**: `_settle_part27` 6% (was 5%), `mark_readers<unsigned short, 3776UL, 1426UL, 1430UL>` 4% (was 5%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 163ul, 1426ul, 1430ul>` 4% (was 4%), `_settle_part20` 4% (was 4%), `eval_p0` 4% (was 4%)
  - 2.2%, line `69963: N0.s26546_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a26545_mem, static_cast<ui`
  - 1.2%, line `46605: s22352_dec_csr_rddata_d = static_cast<uint32_t>(((static_cast<uint64_t>((((static_cast<uint64_t>(static`
  - 0.6%, line `41816: s19549_gpr_in.set_u64(_t27247, 32, ((((vsim_bit(static_cast<uint64_t>(s19550_w0v), (((int64_t{_i27231})`
- **XuanTie-E902**: `eval_p0` 10% (was 12%), `_settle_part15` 7% (was 6%), `_settle_part0` 6% (was 5%), `_settle_part26` 5% (was 5%), `_settle_part20` 4% (was 4%)
  - 1.5%, line `91752: const uint64_t _levels = static_cast<uint64_t>(c0) | static_cast<uint64_t>(c1) << 1 | static_cast<uint6`
  - 0.9%, line `6541: _settle();`
  - 0.6%, line `6735: _coro_sched.call_after(_coro_now(), 50ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
- **AES**: `eval_p0` 18% (was 17%), `_settle_plain0` 18% (was 21%), `commit0` 13% (was 12%), `_settle_part0` 8% (was 8%), `_settle_after` 6% (was 5%)
  - 7.2%, line `3410: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 7.1%, line `3447: if (t2) { _seq_group0_0(); }`
  - 2.1%, line `3411: if (!q_a211_key_mem.empty()) {`
- **SHA256**: `eval_p0` 32% (was 33%), `_settle_plain0` 21% (was 21%), `commit0` 21% (was 20%), `_settle_after` 8% (was 8%), `_osc_tick` 4% (was 4%)
  - 14.4%, line `2381: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.6%, line `2178: _choose_version();`
  - 2.9%, line `82: bool empty() const { return first >= end; }`
- **ChaCha20**: `_settle_plain0` 38% (was 38%), `eval_p0` 36% (was 34%), `_settle_after` 6% (was 6%), `_osc_tick` 5% (was 4%), `void Vt::_seq_group0_0<false>` 3% (was 3%)
  - 13.2%, line `3226: commit0();`
  - 4.2%, line `3010: _choose_version();`
  - 2.8%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
- **CVFPU**: `_settle_plain0` 39% (was 35%), `_settle_plain1` 26% (was 26%), `_settle_plain2` 7% (was 7%), `_settle_plain3` 5% (was 5%), `eval_p0` 4% (was 3%)
  - 1.7%, line `24787: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 0.9%, line `23456: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_check`
  - 0.6%, line `20982: s2799_in_tmp = static_cast<uint64_t>(vsim_bits_back(static_cast<uint64_t>(static_cast<uint64_t>(s2687_e`
- **JPEG**: `eval_p0` 23% (was 24%), `_settle_plain0` 18% (was 19%), `commit0` 14% (was 14%), `void Vt::_seq_group0_3<false>` 8% (was 7%), `_settle_plain1` 7% (was 7%)
  - 6.2%, line `11871: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.1%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 2.0%, line `82: bool empty() const { return first >= end; }`
- **SDRAM**: `_settle_plain0` 22% (was 23%), `eval_p0` 20% (was 18%), `commit0` 10% (was 10%), `void Vt::_seq_group0_75<false>` 9% (was 8%), `void Vt::_seq_group0_1<false>` 8% (was 8%)
  - 7.0%, line `1423: for (const Nba& w : q_a252_mem) a252_mem[w.idx] = static_cast<uint16_t>((static_cast<uint64_t>(a252_mem[`
  - 4.4%, line `2026: R0.s258_stage = static_cast<uint16_t>(((static_cast<uint64_t>(s260_read) != 0) ? vsim_ard(a252_mem, stat`
  - 3.7%, line `1415: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
- **Ethernet10G**: `eval_p0` 16% (was 17%), `_settle_plain0` 14% (was 15%), `eval` 12% (was 11%), `commit0` 12% (was 11%), `seq0` 4% (was 4%)
  - 6.4%, line `5566: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.7%, line `2245: _coro_sched.call_after(_coro_now(), 25000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this,`
  - 2.0%, line `391: for (size_t n = 0; n < m.sums.size(); ++n) sum = static_cast<T>(sum ^ m.sums[n][v.w[n / 16u] >> (n % 16u `
- **ModExp**: `eval_p0` 35% (was 32%), `_settle_plain0` 17% (was 16%), `void Vt::_seq_group0_0<false>` 16% (was 18%), `add_carry` 8% (was 8%), `_settle_after` 5% (was 6%)
  - 14.8%, line `908: commit0();`
  - 8.9%, line `680: s26_plus_b = (R0.s25_acc + (((R0.s28_shift).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uin`
  - 8.1%, line `681: s27_plus_n = (s26_plus_b + (((s26_plus_b).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uint3`
- **NoC-8x8**: `_shared0` 31% (was 32%), `_settle_plain0` 20% (was 20%), `commit0` 14% (was 13%), `_clocked22` 1% (was 0%), `_clocked37` 1% (was 0%)
  - 9.0%, line `98: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 3.5%, line `89: bool empty() const { return first >= end; }`
  - 0.5%, line `100: first = N;`
- **AXI-Crossbar**: `eval_p0` 12% (was 10%), `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 5% (was 7%), `_settle_after` 4% (was 5%), `_settle_part27` 4% (was 5%), `_settle_part16` 3% (was 0%)
  - 0.6%, line `80447: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x1000ULL)) != 0)) { try { seq745(); } catch (const ModelExit`
  - 0.5%, line `9849: _settle();`
  - 0.5%, line `80451: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10000ULL)) != 0)) { try { seq751(); } catch (const ModelExi`
- **biRISC-V**: `_settle_plain0` 33% (was 33%), `commit0` 11% (was 12%), `eval_p0` 9% (was 8%), `_seq_group0_167` 6% (was 6%), `void Vt::_seq_group0_1<false>` 5% (was 4%)
  - 4.0%, line `11512: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.8%, line `8204: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
  - 1.6%, line `8230: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
- **Ibex**: `_settle_plain2` 34% (was 34%), `_settle_plain1` 16% (was 17%), `eval_p0` 13% (was 13%), `_settle_plain0` 11% (was 9%), `_settle_plain3` 5% (was 4%)
  - 1.4%, line `17534: _settle_plain(_moved);`
  - 1.0%, line `18043: if (t3) { try { seq28(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.8%, line `18047: _startup_peer_pending = false;`
- **XiangShan**: `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 8% (was 3%), `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 6% (was 11%), `to_ullong` 3% (was 3%), `_clocked130` 2% (was 3%), `_clocked382` 2% (was 3%)
  - 0.3%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.3%, line `956331: s208998__rdata_WIRE = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(s209234__rdata_T_`
  - 0.1%, line `1686870: if (((static_cast<uint64_t>(s323614_enable_5) & static_cast<uint64_t>(static_cast<uint64_t>(R0.s32192`
- **XuanTie-C910**: `_settle_after` 5% (was 5%), `mark_readers<unsigned short, 63808UL, 20391UL, 27628UL>` 5% (was 2%), `to_ullong` 2% (was 1%), `list_changes<true, Vt::NbaRegs0>` 2% (was 2%), `void vsim_rt::mark_changed<true, Vt::NbaRegs0, 20391ul, 27628ul>` 2% (was 1%)
  - 0.4%, line `316: r.w[wi] = (r.w[wi] & ~(m << off)) | (v << off);`
  - 0.2%, line `996847: s151524_r20_preg_expand.set_wide(_t856607, vsim_rt::Wide<96>::zero().put_u64(0, 1, ((static_cast<uint6`
  - 0.2%, line `1852879: if ((((_fell0[0] & 0x10ULL) | (_rose0[1] & 0x200000000000ULL)) != 0)) { try { seq8819(); } catch (con`
- **HummingbirdV2-E203**: `_settle_part38` 10% (was 7%), `_settle_part37` 8% (was 6%), `_settle_part39` 7% (was 8%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 136ul, 1200ul, 993ul>` 7% (was 7%), `_settle_part35` 6% (was 10%)
  - 0.8%, line `13836: _settle();`
  - 0.8%, line `140585: if (!_finishing && _coro_sched.has_timed_at(_now)) { _coro_sched.resume_timed(_now); _coro_settle(); c`
  - 0.7%, line `89: bool empty() const { return first >= end; }`
- **VeeR-EL2**: `_settle_part33` 5% (was 4%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 287ul, 2260ul, 1481ul>` 4% (was 3%), `_settle_part28` 4% (was 3%), `_settle_part5` 4% (was 0%), `eval_p0` 4% (was 3%)
  - 1.7%, line `111477: N0.s41844_rdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a41863_mem, static_cast<uin`
  - 1.1%, line `70348: s31621_gpr_in.set_u64(_t29246, 32, ((((vsim_bit(static_cast<uint64_t>(s31622_w0v), (((int64_t{_i29230})`
  - 1.1%, line `49919: for (int32_t _i27678 = 0; _i27678 <= 255; _i27678 += 1) {`
- **VeeR-EH2**: `_settle_part77` 6% (was 7%), `eval_p0` 4% (was 3%), `mark_readers<unsigned short, 9728UL, 4227UL, 4427UL>` 3% (was 4%), `_settle_part79` 3% (was 3%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 594ul, 4227ul, 4427ul>` 3% (was 3%)
  - 0.5%, line `131831: s44332_w3v = static_cast<uint32_t>((static_cast<uint64_t>(s44332_w3v) & ~_t54245) | (((static_cast<uin`
  - 0.4%, line `184580: _now75549_ = static_cast<uint8_t>(((((~((static_cast<uint64_t>(s39730_mcountinhibit) >> 4) & 1ULL)) & `
  - 0.4%, line `204271: if (!_finishing && _coro_sched.has_timed_at(_now)) { _coro_sched.resume_timed(_now); _coro_settle(); c`
- **XuanTie-E906**: `eval_p0` 7% (was 6%), `_settle_after` 4% (was 6%), `mark_readers<unsigned short, 4480UL, 2828UL, 4025UL>` 4% (was 4%), `_settle_part3` 3% (was 3%), `_settle_part31` 3% (was 3%)
  - 0.7%, line `242150: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.5%, line `225356: }`
  - 0.5%, line `19206: _settle();`
- **XuanTie-C906**: `commit0` 8% (was 6%), `_settle_after` 4% (was 2%), `_settle_part113` 4% (was 4%), `_dispatch0_0` 3% (was 3%), `mark_readers<unsigned short, 8832UL, 4532UL, 5528UL>` 2% (was 2%)
  - 0.3%, line `240689: if (_run[41]) _settle_part41();`
  - 0.3%, line `308855: N0.s38880_apb_cur_state = static_cast<uint8_t>(((static_cast<uint64_t>(static_cast<uint64_t>(static_ca`
  - 0.3%, line `309060: N0.s49431_PortADataOut = static_cast<uint8_t>(vsim_ard(a49430_mem, static_cast<int64_t>(static_cast<ui`
- **Vortex**: `mark_readers<unsigned short, 12672UL, 1209UL, 1116UL>` 5% (was 3%), `snap0` 4% (was 3%), `library (library)` 4% (was 3%), `eval_p0` 3% (was 3%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 76ul, 1209ul, 1116ul>` 3% (was 3%)
  - 1.1%, line `488: template <class T, size_t N> static inline uint64_t vsim_ard(const std::array<T, N>& a, int64_t i, int64_`
  - 1.1%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.4%, line `126983: s12680_operands_i = static_cast<uint32_t>((s12674_local_operands).extract_u64(0, 32));`
- **Caliptra**: `vsim_rt::VProcActiveGuard::VProcActiveGuard` 6% (was 6%), `_settle_after` 5% (was 5%), `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 3308ul, 9697ul, 7426ul>` 2% (was 0%), `_sf_clear131956` 2% (was 0%), `commit0` 2% (was 3%)
  - 0.6%, line `43: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
  - 0.6%, line `737176: if ((static_cast<uint64_t>((static_cast<uint64_t>(((vsim_slice_shr(static_cast<uint64_t>(s151381_field`
  - 0.5%, line `1018883: if ((static_cast<uint64_t>((static_cast<uint64_t>(((vsim_slice_shr(static_cast<uint64_t>(s151381_fiel`
- **NVDLA**: `_settle_after` 16% (was 14%), `std::vector<unsigned int, std::allocator<unsigned int> >::_M_fill_assign` 5% (was 5%), `list_changes<true, Vt::NbaRegs0>` 5% (was 3%), `to_ullong` 4% (was 5%), `eval_p0` 3% (was 4%)
  - 2.0%, line `213: uint64_t bit(int64_t i) const { return (i >= 0 && i < static_cast<int64_t>(Bits)) ? ((w[i >> 6] >> (i & 6`
  - 1.3%, line `2641044: s334081_r0_dout_tmp.set_u64(_t784427, 1, ((((R0.s334080_collision_ff).bit(vsim_sext(static_cast<uint6`
  - 1.0%, line `226: else { for (unsigned i = 0; i < Words; ++i) r.w[i] = a.w[i] & b.w[i]; }`
- **BlackParrot**: `_settle_after` 6% (was 6%), `eval_p0` 4% (was 5%), `library (library)` 2% (was 2%), `_settle_part336` 2% (was 1%), `_settle_part334` 1% (was 1%)
  - 1.0%, line `372678: s6977_t_0 = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s6966_reversed), 1u);`
  - 0.6%, line `452322: const bool t0 = (((_rose & 0x1ULL)) != 0);`
  - 0.6%, line `374307: s6496_rs1_rev = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s5912_val_o), 1u);`
- **HammerBlade**: `_settle_after` 7% (was 7%), `eval_p0` 6% (was 5%), `_settle_part244` 2% (was 3%), `_settle_part245` 2% (was 2%), `_settle_part330` 1% (was 0%)
  - 0.4%, line `357113: s24098_cache_pkt_4 = static_cast<uint32_t>((s24210_r_data_o).extract_u64(28, 32));`
  - 0.4%, line `44906: ++_sva_pass_count;`
  - 0.3%, line `358964: s25519_data_i = vsim_rt::Wide<96>::zero().put_u64(0, 32, static_cast<uint64_t>(static_cast<uint64_t>(s`
- **OpenPiton**: `commit0` 8% (was 7%), `_settle_part91` 6% (was 6%), `_settle_after` 5% (was 5%), `_settle_part92` 4% (was 3%), `library (library)` 4% (was 3%)
  - 3.6%, line `89: bool empty() const { return first >= end; }`
  - 1.3%, line `205810: q_a12073_btb_q.push_back({static_cast<uint32_t>(_k), _src[_sk]});`
  - 0.7%, line `299: uint64_t get64(int64_t pos) const { if (pos < 0) return pos <= -64 ? 0ULL : (w[0] << static_cast<unsigned`
- **OpenTitan**: `_settle_part564` 11% (was 0%), `library (library)` 10% (was 7%), `_settle_part563` 9% (was 0%), `_settle_after` 6% (was 8%), `_settle_part567` 4% (was 12%)
  - 0.4%, line `464193: s240698_state_update = fn548_bivium_update_state(s240698_state_update);`
  - 0.4%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.4%, line `1219444: for (int32_t _i990627 = 0; _i990627 <= 23; _i990627 += 1) {`

## Uncertain timings

- FIR-direct: Windows was 29% busy before the runs, Windows was 29% busy after the runs, Windows was up to 41% busy between the runs
- FIR-bank: Windows was 16% busy before the runs, Windows was 18% busy after the runs, Windows was up to 28% busy between the runs
- FFT-stream: Windows was 26% busy before the runs, Windows was 38% busy after the runs, Windows was up to 47% busy between the runs
- FFT-parallel: Windows was 18% busy before the runs, Windows was 24% busy after the runs, Windows was up to 44% busy between the runs
- RV32I: Windows was 36% busy before the runs, Windows was 26% busy after the runs, Windows was up to 28% busy between the runs, Verilator's runs went from 3.55M to 4.46M
- PicoRV32: Windows was 21% busy before the runs, Windows was 22% busy after the runs, Windows was up to 39% busy between the runs
- Servant: Windows was 26% busy before the runs, Windows was 18% busy after the runs, Windows was up to 29% busy between the runs
- VeeR-EH1: Windows was 33% busy before the runs, Windows was 27% busy after the runs, Windows was up to 32% busy between the runs
- XuanTie-E902: Windows was 27% busy after the runs, Windows was up to 32% busy between the runs
- AES: Windows was 41% busy before the runs, Windows was up to 34% busy between the runs, Verilator's runs went from 2.64M to 3.04M
- SHA256: Windows was 27% busy before the runs, Windows was 29% busy after the runs, Windows was up to 36% busy between the runs
- ChaCha20: Windows was 16% busy before the runs, Windows was 26% busy after the runs, Windows was up to 32% busy between the runs
- CVFPU: Windows was 20% busy before the runs, Windows was 32% busy after the runs, Windows was up to 26% busy between the runs
- JPEG: Windows was 29% busy before the runs, Windows was 20% busy after the runs, Windows was up to 31% busy between the runs
- SDRAM: Windows was 20% busy after the runs, Windows was up to 33% busy between the runs
- Ethernet10G: Windows was 22% busy before the runs, Windows was up to 32% busy between the runs
- ModExp: Windows was 22% busy before the runs, Windows was 33% busy after the runs, Windows was up to 24% busy between the runs
- NoC-8x8: Windows was 28% busy before the runs, Windows was 42% busy after the runs, Windows was up to 30% busy between the runs
- AXI-Crossbar: Windows was 24% busy before the runs, Windows was up to 28% busy between the runs
- biRISC-V: Windows was 21% busy before the runs, Windows was 17% busy after the runs, Windows was up to 38% busy between the runs
- Ibex: Windows was 23% busy before the runs, Windows was 16% busy after the runs, Windows was up to 29% busy between the runs
- XiangShan: Windows was 33% busy before the runs, Windows was 31% busy after the runs, Windows was up to 37% busy between the runs
- XuanTie-C910: Windows was 35% busy before the runs, Windows was 19% busy after the runs, Windows was up to 35% busy between the runs, Verilator's runs went from 3.5K to 4.3K
- HummingbirdV2-E203: Windows was 28% busy before the runs, Windows was 41% busy after the runs, Windows was up to 57% busy between the runs, VeloSim's runs went from 377.1K to 687.1K, Verilator's runs went from 271.1K to 473.5K
- VeeR-EL2: Windows was 18% busy before the runs, Windows was 49% busy after the runs, Windows was up to 30% busy between the runs
- VeeR-EH2: Windows was 23% busy before the runs, Windows was 25% busy after the runs, Windows was up to 27% busy between the runs
- XuanTie-E906: Windows was 30% busy before the runs, Windows was 22% busy after the runs, Windows was up to 32% busy between the runs
- XuanTie-C906: Windows was 27% busy before the runs, Windows was 25% busy after the runs, Windows was up to 26% busy between the runs
- Vortex: Windows was 20% busy before the runs, Windows was 22% busy after the runs, Windows was up to 37% busy between the runs
- Caliptra: Windows was 26% busy before the runs, Windows was up to 29% busy between the runs
- NVDLA: Windows was 33% busy before the runs, Windows was 26% busy after the runs, Windows was up to 30% busy between the runs
- BlackParrot: Windows was 27% busy after the runs, Windows was up to 30% busy between the runs
- HammerBlade: Windows was 21% busy before the runs, Windows was 24% busy after the runs, Windows was up to 28% busy between the runs
- OpenPiton: Windows was 20% busy before the runs, Windows was 29% busy after the runs, Windows was up to 35% busy between the runs, Verilator's runs went from 57.8K to 77.4K
- OpenTitan: Windows was 34% busy before the runs, Windows was 23% busy after the runs, Windows was up to 32% busy between the runs

The run was still going when this was written.
