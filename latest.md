# Speed run 2027-01-02

VeloSim `8280287180`, front end `caf42db6aa`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.0 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| HammerBlade | amoadd | 123.5K | 50.7K | 2.4x slower (uncertain) | +9% | skipped | same |
| BlackParrot | cmark | 59.7K | 31.7K | 1.9x slower (uncertain) | +7% | skipped | same |
| XiangShan | cmark | 4.6K | 3.6K | 1.3x slower (uncertain) | +7% | skipped | same |
| AXI-Crossbar | random bursts, 8 masters, 8 memories | 282.2K | 256.1K | 1.1x slower (uncertain) | +2% | skipped | same |
| OpenPiton | dhry | 79.5K | 87.5K | 1.10x faster (uncertain) | +4% | skipped | same |
| Servant | cmark | 2.78M | 3.09M | 1.11x faster (uncertain) | +0% | skipped | same |
| XuanTie-E906 | cmark | 118.2K | 134.5K | 1.14x faster (uncertain) | +2% | skipped | same as Verilator -O0 |
| XuanTie-C906 | cmark | 54.1K | 64.4K | 1.19x faster (uncertain) | +3% | skipped | same |
| CVFPU | random double and single precision operations | 841.4K | 1.05M | 1.25x faster (uncertain) | +2% | skipped | same |
| Ibex | sorting, CRC, matrices, primes | 2.08M | 2.82M | 1.35x faster (uncertain) | +2% | skipped | same |
| Vortex | sgemm | 83.7K | 114.2K | 1.36x faster (uncertain) | +4% | skipped | same |
| HummingbirdV2-E203 | cmark | 487.2K | 670.7K | 1.38x faster (uncertain) | +1% | skipped | same as Verilator -O0 |
| FFT-parallel | 64 points, 1 block per clock | 481.8K | 669.9K | 1.39x faster (uncertain) | -1% | skipped | same |
| VeeR-EH1 | cmark | 175.0K | 249.8K | 1.43x faster (uncertain) | +3% | skipped | same |
| XuanTie-E902 | cmark | 329.0K | 470.2K | 1.43x faster (uncertain) | +2% | skipped | same as Verilator -O0 |
| VeeR-EL2 | cmark | 117.1K | 168.2K | 1.44x faster (uncertain) | +1% | skipped | same |
| NoC-8x8 | random flits through 64 routers | 48.5K | 70.0K | 1.44x faster (uncertain) | +0% | skipped | same |
| biRISC-V | sorting, CRC, matrices, primes | 1.11M | 1.63M | 1.47x faster (uncertain) | -0% | skipped | same |
| PicoRV32 | Dhrystone | 3.70M | 5.46M | 1.47x faster (uncertain) | +1% | skipped | same |
| VeeR-EH2 | cmark | 51.1K | 77.8K | 1.52x faster (uncertain) | +1% | skipped | same |
| JPEG | decodes a 256 x 192 picture | 1.83M | 2.78M | 1.52x faster (uncertain) | +2% | skipped | same |
| XuanTie-C910 | cmark | 4.1K | 6.8K | 1.66x faster (uncertain) | +17% | skipped | same |
| RV32I | Fibonacci loop | 4.48M | 7.45M | 1.67x faster (uncertain) | +2% | skipped | same |
| FFT-stream | 1024 points, 1 sample per clock | 3.56M | 5.94M | 1.67x faster (uncertain) | +1% | skipped | same |
| Ethernet10G | random packets, two clocks | 1.50M | 2.73M | 1.81x faster (uncertain) | -0% | skipped | same |
| Caliptra | sha3 | 804 | 1.5K | 1.83x faster (uncertain) | +12% | skipped | same |
| FIR-bank | 32 taps, 16 channels | 2.78M | 5.66M | 2.04x faster (uncertain) | +3% | skipped | same |
| AES | encrypts and decrypts blocks | 2.98M | 6.32M | 2.12x faster (uncertain) | +1% | skipped | same |
| OpenTitan | cmark | 9.7K | 23.3K | 2.41x faster (uncertain) | +7% | skipped | same |
| ChaCha20 | key stream blocks | 4.48M | 10.82M | 2.41x faster (uncertain) | +1% | skipped | same |
| SDRAM | random bursts | 3.64M | 8.98M | 2.46x faster (uncertain) | +2% | skipped | same |
| SHA256 | hashes blocks | 4.78M | 12.12M | 2.53x faster (uncertain) | +1% | skipped | same |
| ModExp | 1,024-bit exponentiations | 2.91M | 11.00M | 3.78x faster (uncertain) | +3% | skipped | same |
| FIR-direct | 64 taps, 1 channel | 4.01M | 18.94M | 4.72x faster (uncertain) | +4% | skipped | same |
| NVDLA | conv | 1.3K | 9.3K | 7.36x faster (uncertain) | +15% | skipped | differ |

## Slower than the last time

- **XuanTie-C910**: 1.66 of Verilator's speed, 1.86 the last time
- **NVDLA**: 7.36 of Verilator's speed, 8.04 the last time

## Where VeloSim is behind, worst first

- **HammerBlade**, 0.41 of Verilator's speed. Functions: `_settle_after` 9%, `eval_p0` 5%, `_settle_part245` 2%
  - 0.4%, line `14642: vsim_rt::VCoro _coro_per_4(std::shared_ptr<vsim_rt::VProc> _proc) {`
  - 0.4%, line `380077: const bool _vsTrig3 = (((_rose & 0x4ULL)) != 0);`
  - 0.4%, line `363822: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | _run[251] | _run[252] | _run[253] | _run[254] | _run[255] | _run[256] | _run[257] | _run[258] | _run[259] | _run[260] | _run[261] | _run[2`
  - 0.4%, line `272688: void _settle_part243() {`
  - 0.3%, line `374999: if (_force_from13 == 1000000) { fv13 = static_cast<uint64_t>(static_cast<uint64_t>(s12_trace_arg) == 0x1ULL); const auto _new = static_cast<uint8_t>(fv13); if (!(s13_trace_en == _new)) { s13_trace_en = _new; _live_moved = true; } }`
  - 0.3%, line `381256: return _left;`
- **BlackParrot**, 0.53 of Verilator's speed. Functions: `eval_p0` 6%, `_settle_after` 4%, `_settle_part396` 2%
  - 0.9%, line `452324: const bool _vsTrig0 = (((_rose & 0x1ULL)) != 0);`
  - 0.5%, line `30259: }`
  - 0.4%, line `544: else return std::less<K>{}(x, y);`
  - 0.4%, line `392038: s12273_t_0 = static_cast<uint64_t>(vsim_stream_rl_u64<56>((static_cast<uint64_t>(s12262_reversed)), 1u));`
  - 0.4%, line `372680: s6977_t_0 = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s6966_reversed), 1u);`
  - 0.4%, line `286: Wide sar(uint64_t s) const { const bool neg = top_bit(); if (s >= Bits) return neg ? ones() : Wide(); Wide r = shr(s); if (neg && s > 0) r = r | ones().shl(Bits - s); return r; }`
- **XiangShan**, 0.79 of Verilator's speed. Functions: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 11%, `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 4%, `to_ullong` 3%
  - 0.4%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (static_cast<uint64_t>(s79266_data_next_1) << 1) | (static_cast<uint64_t>(s79267_data_next_2) << 2) | (static_cast<uint64_t>(s79268_data_next_3) `
  - 0.2%, line `1538746: _now275404_ = static_cast<uint8_t>(((static_cast<uint64_t>((static_cast<uint64_t>(s275563__GEN_0) != 0)) != 0) ? (static_cast<uint64_t>(s275561_read_by_0_1) & static_cast<uint64_t>(R0.s274724_r_2_strict)) : ((static_cast<uint64_t>(s275564__`
  - 0.2%, line `1538518: _now255319_ = static_cast<uint8_t>((static_cast<uint64_t>((static_cast<uint64_t>(_now255466_) != 0)) | (static_cast<uint64_t>((static_cast<uint64_t>(_now255467_) != 0)) << 1) | (static_cast<uint64_t>((static_cast<uint64_t>(_now255468_) != 0`
  - 0.2%, line `316: r.w[wi] = (r.w[wi] & ~(m << off)) | (v << off);`
  - 0.2%, line `1642606: if ((static_cast<uint64_t>(static_cast<uint64_t>(s291520__GEN_29) == 0x0ULL) != 0)) {`
  - 0.2%, line `1478821: _now154707_ = static_cast<uint8_t>((((((((((((static_cast<uint64_t>(s154277__io_grant_0_bits_output) >> 0) & 1ULL) != 0) ? static_cast<uint64_t>(R0.s154781_payload_0_cf_pd_brType) : 0x0ULL) | ((((static_cast<uint64_t>(s154277__io_grant_0_bi`
- **AXI-Crossbar**, 0.91 of Verilator's speed. Functions: `eval_p0` 11%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6%, `_settle_part27` 5%
  - 1.1%, line `79929: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.6%, line `9849: _settle();`
  - 0.5%, line `80445: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x400ULL)) != 0)) { try { seq742(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.4%, line `10081: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clock_0_touches);`
  - 0.3%, line `80441: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x40ULL)) != 0)) { try { seq736(); } catch (const ModelExit&) { if (_finished) throw; } }`
  - 0.3%, line `73676: if (_run[15]) _settle_part15();`

## Notes

- The results branch could not be read (git ls-remote: fatal: unable to access 'https://github.com/jeffadickson/VeloSim/': Could not resolve host: github.com).
- NVDLA waveforms: verilate: stopped after 900 s

## Waveform tools

- FIR-direct (1.1 MB): wavetools same in 0.04 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- FIR-bank (83.9 MB): wavetools same in 0.86 s, WaveForge same in 0.18 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-stream (11.5 MB): wavetools same in 0.19 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- FFT-parallel (242.1 MB): wavetools same in 2.83 s, WaveForge same in 0.98 s. Values written twice at one time: VeloSim 0, Verilator 0
- RV32I (3.4 MB): wavetools same in 0.07 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- PicoRV32 (2.9 MB): wavetools same in 0.06 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- Servant (1.6 MB): wavetools same in 0.11 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH1 (26.1 MB): wavetools same in 1.10 s, WaveForge same in 0.38 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E902 (59.8 MB): wavetools same in 1.83 s, WaveForge same in 0.59 s. Values written twice at one time: VeloSim 0, Verilator 0
- AES (4.8 MB): wavetools same in 0.07 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- SHA256 (7.7 MB): wavetools same in 0.12 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- ChaCha20 (22.0 MB): wavetools same in 0.26 s, WaveForge same in 0.05 s. Values written twice at one time: VeloSim 0, Verilator 0
- CVFPU (78.8 MB): wavetools same in 0.80 s, WaveForge same in 0.20 s. Values written twice at one time: VeloSim 0, Verilator 0
- JPEG (3.2 MB): wavetools same in 0.09 s, WaveForge same in 0.03 s. Values written twice at one time: VeloSim 0, Verilator 0
- SDRAM (0.2 MB): wavetools same in 0.04 s, WaveForge same in 0.01 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ethernet10G (12.9 MB): wavetools same in 0.20 s, WaveForge same in 0.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- ModExp (20.7 MB): wavetools same in 0.16 s, WaveForge same in 0.02 s. Values written twice at one time: VeloSim 0, Verilator 0
- NoC-8x8 (170.2 MB): wavetools same in 1.78 s, WaveForge same in 0.76 s. Values written twice at one time: VeloSim 0, Verilator 0
- AXI-Crossbar (325.9 MB): wavetools same in 2.49 s, WaveForge same in 0.83 s. Values written twice at one time: VeloSim 0, Verilator 0
- biRISC-V (10.6 MB): wavetools same in 0.17 s, WaveForge same in 0.06 s. Values written twice at one time: VeloSim 0, Verilator 0
- Ibex (13.1 MB): wavetools same in 0.20 s, WaveForge same in 0.06 s. Values written twice at one time: VeloSim 0, Verilator 0
- XiangShan (139.6 MB): wavetools same in 6.35 s, WaveForge same in 3.06 s. Values written twice at one time: VeloSim 0, Verilator 0
- HummingbirdV2-E203 (3.8 MB): wavetools same in 0.55 s, WaveForge same in 0.33 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EL2 (62.2 MB): wavetools same in 3.15 s, WaveForge same in 0.76 s. Values written twice at one time: VeloSim 0, Verilator 0
- VeeR-EH2 (152.3 MB): wavetools same in 6.63 s, WaveForge same in 1.90 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-E906 (98.6 MB): wavetools same in 6.28 s, WaveForge same in 2.04 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C906 (17.5 MB): wavetools same in 1.69 s, WaveForge same in 0.58 s. Values written twice at one time: VeloSim 0, Verilator 0
- Vortex (26.1 MB): wavetools same in 0.48 s, WaveForge same in 0.19 s. Values written twice at one time: VeloSim 0, Verilator 0
- Caliptra (103.5 MB): wavetools same in 7.04 s, WaveForge same in 2.49 s. Values written twice at one time: VeloSim 0, Verilator 0
- BlackParrot (85.2 MB): wavetools same in 3.04 s, WaveForge same in 1.40 s. Values written twice at one time: VeloSim 0, Verilator 0
- HammerBlade (82.6 MB): wavetools same in 1.42 s, WaveForge same in 0.64 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenPiton (24.5 MB): wavetools same in 1.03 s, WaveForge same in 0.44 s. Values written twice at one time: VeloSim 0, Verilator 0
- OpenTitan (164.6 MB): wavetools same in 10.61 s, WaveForge same in 5.45 s. Values written twice at one time: VeloSim 0, Verilator 0
- XuanTie-C910 (63.0 MB): wavetools same in 15.92 s, WaveForge same in 5.15 s. Values written twice at one time: VeloSim 0, Verilator 0

## VeloSim's hot spots

- **FIR-direct**: `eval_p0` 32% (was 32%), `_settle_plain0` 29% (was 30%), `seq0` 8% (was 6%), `_settle_after` 7% (was 7%), `_osc_tick` 7% (was 6%)
  - 29.5%, line `421: _settle_plain(_moved);`
  - 10.6%, line `615: commit0();`
  - 4.5%, line `599: const bool _vsTrig0 = (_vsClock0 && !prev_e0_0);`
- **FIR-bank**: `eval_p0` 52% (was 56%), `commit0` 28% (was 26%), `_settle_plain0` 8% (was 7%), `seq0` 2% (was 2%), `_settle_after` 2% (was 2%)
  - 20.3%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 5.5%, line `93: first = N;`
  - 2.0%, line `82: bool empty() const { return first >= end; }`
- **FFT-stream**: `_settle_plain0` 26% (was 29%), `void Vt::_seq_group0_0<false>` 25% (was 22%), `commit0` 19% (was 20%), `eval_p0` 9% (was 9%), `void Vt::_seq_group0_80<false>` 4% (was 3%)
  - 3.6%, line `93: first = N;`
  - 3.5%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 1.9%, line `82: bool empty() const { return first >= end; }`
- **FFT-parallel**: `_settle_plain0` 72% (was 76%), `eval_p0` 7% (was 6%), `seq0` 7% (was 7%), `library (library)` 6% (was 5%), `commit0` 1% (was 1%)
  - 2.4%, line `2594: q_a2_ii.put((int64_t{_i1037}), (static_cast<uint64_t>(vsim_sext((vsim_slice_shr(static_cast<uint64_t>(s1`
  - 1.4%, line `2592: s12_s = static_cast<uint32_t>((static_cast<uint64_t>(s12_s) ^ (vsim_shl(static_cast<uint64_t>(s12_s), 0x`
  - 1.4%, line `2591: s12_s = static_cast<uint32_t>((static_cast<uint64_t>(s12_s) ^ vsim_shr(static_cast<uint64_t>(s12_s), 0x1`
- **RV32I**: `eval_p0` 18% (was 17%), `eval` 12% (was 13%), `_settle_plain0` 11% (was 10%), `_coro_settle` 8% (was 8%), `_coro_check_triggers` 7% (was 7%)
  - 6.3%, line `409: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clo`
  - 3.8%, line `873: const bool _wait = _held || !_coro_quiet();`
  - 3.5%, line `295: _settle();`
- **PicoRV32**: `_settle_plain0` 19% (was 19%), `eval_p0` 18% (was 18%), `commit0` 14% (was 15%), `eval` 10% (was 11%), `_seq_group0_0` 8% (was 9%)
  - 9.9%, line `3690: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.8%, line `928: _coro_sched.call_after(_coro_now(), 5000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
  - 2.8%, line `3756: _settle();`
- **Servant**: `_settle_plain0` 28% (was 29%), `commit0` 15% (was 14%), `eval_p0` 11% (was 11%), `void Vt::_seq_group0_0<false>` 9% (was 10%), `eval` 6% (was 6%)
  - 8.8%, line `2685: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.8%, line `2686: if (!q_a64_mem.empty()) {`
  - 2.5%, line `1011: _coro_sched.call_after(_coro_now(), 31ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _c`
- **VeeR-EH1**: `_settle_part27` 4% (was 3%), `mark_readers<unsigned short, 3776UL, 1426UL, 1430UL>` 4% (was 6%), `_settle_part19` 4% (was 4%), `_settle_part10` 4% (was 3%), `_settle_part20` 4% (was 3%)
  - 2.0%, line `69965: N0.s26546_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a26545_mem, static_cast<ui`
  - 1.4%, line `46607: s22352_dec_csr_rddata_d = static_cast<uint32_t>(((static_cast<uint64_t>((((static_cast<uint64_t>(static`
  - 0.5%, line `41797: s19550_w0v = static_cast<uint32_t>((static_cast<uint64_t>(s19550_w0v) & ~_t27233) | (((static_cast<uint`
- **XuanTie-E902**: `_settle_part15` 7% (was 6%), `_settle_part0` 7% (was 7%), `eval_p0` 6% (was 11%), `_settle_part19` 5% (was 4%), `_settle_part16` 5% (was 4%)
  - 1.1%, line `91752: const uint64_t _levels = static_cast<uint64_t>(_vsClock0) | static_cast<uint64_t>(_vsClock1) << 1 | sta`
  - 0.9%, line `6541: _settle();`
  - 0.5%, line `6555: if (!_cprev_1_e0 && _cur_e0) _hit = true;`
- **AES**: `_settle_plain0` 21% (was 21%), `eval_p0` 17% (was 18%), `commit0` 13% (was 12%), `_settle_part0` 7% (was 8%), `get64` 5% (was 4%)
  - 9.4%, line `3410: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 5.0%, line `3447: if (_vsTrig2) { _seq_group0_0(); }`
  - 2.6%, line `3171: _choose_version();`
- **SHA256**: `eval_p0` 32% (was 31%), `_settle_plain0` 22% (was 21%), `commit0` 20% (was 19%), `_settle_after` 7% (was 9%), `int exercise<Vt>` 5% (was 6%)
  - 14.0%, line `2381: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.0%, line `2178: _choose_version();`
  - 2.7%, line `2400: if (!(_vsTrig0 || _vsTrig1 || _vsTrig2 || _vsTrig3)) break;`
- **ChaCha20**: `_settle_plain0` 38% (was 37%), `eval_p0` 35% (was 32%), `_settle_after` 5% (was 10%), `_osc_tick` 4% (was 3%), `int exercise<Vt>` 3% (was 3%)
  - 13.5%, line `3226: commit0();`
  - 3.7%, line `3010: _choose_version();`
  - 2.2%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
- **CVFPU**: `_settle_plain0` 39% (was 39%), `_settle_plain1` 26% (was 26%), `_settle_plain2` 6% (was 7%), `_settle_plain3` 5% (was 5%), `_sva_tick` 4% (was 4%)
  - 1.9%, line `24787: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.2%, line `25838: _osc_tick(); if (_finished) return; _sva_tick(); if (!_finished) eval_p0(); if (!_finished) _sva_observ`
  - 1.2%, line `24788: }`
- **JPEG**: `eval_p0` 22% (was 27%), `_settle_plain0` 20% (was 15%), `commit0` 14% (was 15%), `void Vt::_seq_group0_3<false>` 7% (was 7%), `void Vt::_seq_group0_95<false>` 7% (was 6%)
  - 6.3%, line `11871: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.4%, line `91: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 2.1%, line `11499: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_check`
- **SDRAM**: `_settle_plain0` 20% (was 22%), `eval_p0` 19% (was 20%), `commit0` 11% (was 10%), `void Vt::_seq_group0_1<false>` 9% (was 9%), `void Vt::_seq_group0_81<false>` 8% (was 8%)
  - 6.1%, line `1423: for (const Nba& w : q_a252_mem) a252_mem[w.idx] = static_cast<uint16_t>((static_cast<uint64_t>(a252_mem[`
  - 4.0%, line `1415: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.5%, line `2026: R0.s258_stage = static_cast<uint16_t>(((static_cast<uint64_t>(s260_read) != 0) ? vsim_ard(a252_mem, stat`
- **Ethernet10G**: `eval_p0` 17% (was 16%), `_settle_plain0` 16% (was 15%), `commit0` 12% (was 6%), `eval` 11% (was 11%), `seq0` 6% (was 4%)
  - 6.4%, line `5566: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 2.6%, line `2245: _coro_sched.call_after(_coro_now(), 25000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this,`
  - 2.1%, line `6282: if (!_finishing && _coro_sched.has_timed_at(_now)) { _coro_sched.resume_timed(_now); _coro_settle(); con`
- **ModExp**: `eval_p0` 34% (was 33%), `_settle_plain0` 18% (was 18%), `void Vt::_seq_group0_0<false>` 16% (was 17%), `add_carry` 8% (was 8%), `_settle_after` 5% (was 4%)
  - 17.3%, line `908: commit0();`
  - 10.0%, line `680: s26_plus_b = (R0.s25_acc + (((R0.s28_shift).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uin`
  - 7.9%, line `681: s27_plus_n = (s26_plus_b + (((s26_plus_b).bit(static_cast<int64_t>(static_cast<int32_t>(static_cast<uint3`
- **NoC-8x8**: `_shared0` 33% (was 32%), `_settle_plain0` 18% (was 21%), `commit0` 11% (was 11%), `library (library)` 2% (was 2%), `eval_p0` 1% (was 1%)
  - 6.5%, line `98: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 3.8%, line `89: bool empty() const { return first >= end; }`
  - 0.8%, line `23702: v18 = static_cast<uint64_t>(((((vsim_slice_shr(static_cast<uint64_t>(v1), static_cast<int64_t>(vsim_sex`
- **AXI-Crossbar**: `eval_p0` 11% (was 12%), `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6% (was 7%), `_settle_part27` 5% (was 3%), `_settle_part20` 4% (was 3%), `_settle_after` 3% (was 6%)
  - 1.1%, line `79929: bool _launched = _coro_nba_pending; // By a process that suspends`
  - 0.6%, line `9849: _settle();`
  - 0.5%, line `80445: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x400ULL)) != 0)) { try { seq742(); } catch (const ModelExit&`
- **biRISC-V**: `_settle_plain0` 36% (was 39%), `commit0` 11% (was 10%), `eval_p0` 8% (was 7%), `_seq_group0_180` 5% (was 4%), `void Vt::_seq_group0_89<false>` 5% (was 4%)
  - 3.6%, line `11512: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 1.9%, line `8204: s937_i0 = static_cast<uint32_t>(((static_cast<uint64_t>(s937_i0) + 0x1ULL) & 0xffffffffULL));`
  - 1.1%, line `8544: s1066_invalid_w = static_cast<uint8_t>(static_cast<uint64_t>((static_cast<uint64_t>(s1022_valid1_o) != 0`
- **Ibex**: `_settle_plain2` 36% (was 36%), `_settle_plain1` 16% (was 18%), `eval_p0` 12% (was 12%), `_settle_plain0` 9% (was 10%), `void Vt::_seq_group0_0<false>` 4% (was 3%)
  - 1.3%, line `17534: _settle_plain(_moved);`
  - 1.3%, line `19688: _osc_tick(); if (_finished) return; if (!_finished) eval_p0();`
  - 1.1%, line `18038: try { seq14(); } catch (const ModelExit&) { if (_finished) throw; } }`
- **XiangShan**: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 11% (was 12%), `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 4% (was 3%), `to_ullong` 3% (was 2%), `_clocked382` 2% (was 2%), `_clocked130` 2% (was 2%)
  - 0.4%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`
  - 0.2%, line `1538746: _now275404_ = static_cast<uint8_t>(((static_cast<uint64_t>((static_cast<uint64_t>(s275563__GEN_0) != `
  - 0.2%, line `1538518: _now255319_ = static_cast<uint8_t>((static_cast<uint64_t>((static_cast<uint64_t>(_now255466_) != 0)) `
- **HummingbirdV2-E203**: `_settle_part37` 8% (was 8%), `_settle_part39` 8% (was 7%), `_settle_part38` 7% (was 9%), `_settle_part35` 7% (was 8%), `_settle_part32` 6% (was 6%)
  - 0.7%, line `111087: s5529_read_csr_dat = static_cast<uint32_t>(((((((((((((((((((((((((0x0ULL | ((static_cast<uint64_t>(st`
  - 0.7%, line `13971: _coro_sched.call_after(_coro_now(), 2ULL, [](void* m) { static_cast<_Self*>(m)->_clock_1(); }, this, _c`
  - 0.6%, line `121063: if (_marked & 0xff0000000000ULL) _now = (_now & 0xffff00ffffffffffULL) | static_cast<uint64_t>(static_`
- **VeeR-EL2**: `_settle_part29` 4% (was 3%), `_settle_part5` 3% (was 0%), `_settle_part22` 3% (was 3%), `_settle_part7` 3% (was 3%), `eval_p0` 3% (was 4%)
  - 2.2%, line `111479: N0.s41844_rdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a41863_mem, static_cast<uin`
  - 0.9%, line `70350: s31621_gpr_in.set_u64(_t29246, 32, ((((vsim_bit(static_cast<uint64_t>(s31622_w0v), (((int64_t{_i29230})`
  - 0.9%, line `49921: for (int32_t _i27678 = 0; _i27678 <= 255; _i27678 += 1) {`
- **VeeR-EH2**: `_settle_part77` 6% (was 6%), `eval_p0` 4% (was 3%), `mark_readers<unsigned short, 9728UL, 4227UL, 4427UL>` 3% (was 3%), `_settle_part79` 3% (was 3%), `void vsim_rt::commit_groups<false, Vt::NbaRegs0, 594ul, 4227ul, 4427ul>` 2% (was 3%)
  - 0.7%, line `131766: s43787_gpr_in.set_u64(_t54194, 32, (((((vsim_bit(static_cast<uint64_t>(s43788_w0v), (((int64_t{_i54173`
  - 0.7%, line `204217: N0.s73490_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a73489_mem, static_cast<u`
  - 0.7%, line `184578: _now75548_ = static_cast<uint8_t>(((((~((static_cast<uint64_t>(s39730_mcountinhibit) >> 3) & 1ULL)) & `
- **XuanTie-E906**: `eval_p0` 7% (was 5%), `_settle_after` 6% (was 5%), `mark_readers<unsigned short, 4480UL, 2828UL, 4025UL>` 4% (was 4%), `_settle_part3` 4% (was 3%), `_settle_part1` 3% (was 3%)
  - 0.4%, line `19206: _settle();`
  - 0.4%, line `242163: const uint8_t _vsClock7 = static_cast<uint8_t>(static_cast<uint64_t>(s25262_sync_sys_apb_rst_b) & 1u);`
  - 0.3%, line `251274: _now9649_ = static_cast<uint8_t>((static_cast<uint64_t>(s9642_reg_write_en_x) | static_cast<uint64_t>(`
- **XuanTie-C906**: `commit0` 7% (was 6%), `_dispatch0_0` 4% (was 3%), `_settle_part113` 4% (was 4%), `_settle_after` 3% (was 3%), `mark_readers<unsigned short, 8832UL, 4532UL, 5528UL>` 3% (was 3%)
  - 0.3%, line `268675: }`
  - 0.3%, line `339772: if (!_finishing && _coro_sched.has_timed_at(_now)) { _coro_sched.resume_timed(_now); _coro_settle(); c`
  - 0.3%, line `239448: void _settle_part113() {`
- **Vortex**: `mark_readers<unsigned short, 12672UL, 1209UL, 1116UL>` 4% (was 4%), `library (library)` 4% (was 3%), `_settle_after` 3% (was 2%), `snap0` 3% (was 3%), `eval_p0` 3% (was 3%)
  - 1.1%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 1.0%, line `488: template <class T, size_t N> static inline uint64_t vsim_ard(const std::array<T, N>& a, int64_t i, int64_`
  - 0.6%, line `135584: _run[17] &= 0x7ffULL;`
- **Caliptra**: `_settle_after` 6% (was 4%), `vsim_rt::VProcActiveGuard::VProcActiveGuard` 5% (was 6%), `_sva_tick` 3% (was 2%), `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 3308ul, 9697ul, 7426ul>` 3% (was 4%), `seq2730` 2% (was 1%)
  - 0.8%, line `43: [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }`
  - 0.8%, line `1625859: for (int _it = 0; _run[229] | _run[230] | _run[231] | _run[232] | _run[233] | _run[234] | _run[235] |`
  - 0.4%, line `355059: _coro_nba_pending = true;`
- **NVDLA**: `_settle_after` 15% (was 15%), `std::vector<unsigned int, std::allocator<unsigned int> >::_M_fill_assign` 7% (was 6%), `list_changes<true, Vt::NbaRegs0>` 6% (was 5%), `void vsim_rt::mark_changed<true, Vt::NbaRegs0, 48592ul, 45642ul>` 4% (was 2%), `eval_p0` 4% (was 4%)
  - 1.4%, line `213: uint64_t bit(int64_t i) const { return (i >= 0 && i < static_cast<int64_t>(Bits)) ? ((w[i >> 6] >> (i & 6`
  - 0.9%, line `236: friend Wide operator~(const Wide& a) { Wide r; for (unsigned i = 0; i < Words; ++i) r.w[i] = ~a.w[i]; r.n`
  - 0.8%, line `2641046: s334081_r0_dout_tmp.set_u64(_t784427, 1, ((((R0.s334080_collision_ff).bit(vsim_sext(static_cast<uint6`
- **BlackParrot**: `eval_p0` 6% (was 6%), `_settle_after` 4% (was 4%), `_settle_part396` 2% (was 0%), `_settle_part24` 2% (was 2%), `library (library)` 2% (was 2%)
  - 0.9%, line `452324: const bool _vsTrig0 = (((_rose & 0x1ULL)) != 0);`
  - 0.5%, line `30259: }`
  - 0.4%, line `544: else return std::less<K>{}(x, y);`
- **HammerBlade**: `_settle_after` 9% (was 8%), `eval_p0` 5% (was 4%), `_settle_part245` 2% (was 2%), `commit0` 1% (was 1%), `_settle_part244` 1% (was 1%)
  - 0.4%, line `14642: vsim_rt::VCoro _coro_per_4(std::shared_ptr<vsim_rt::VProc> _proc) {`
  - 0.4%, line `380077: const bool _vsTrig3 = (((_rose & 0x4ULL)) != 0);`
  - 0.4%, line `363822: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | `
- **OpenPiton**: `commit0` 7% (was 6%), `_settle_after` 6% (was 5%), `_settle_part91` 5% (was 6%), `eval_p0` 4% (was 3%), `mark_readers<unsigned short, 8832UL, 2041UL, 2187UL>` 4% (was 3%)
  - 3.3%, line `89: bool empty() const { return first >= end; }`
  - 1.0%, line `205810: q_a12073_btb_q.push_back({static_cast<uint32_t>(_k), _src[_sk]});`
  - 0.6%, line `191289: bool _launched = _coro_nba_pending; // By a process that suspends`
- **OpenTitan**: `library (library)` 10% (was 10%), `_settle_part564` 9% (was 12%), `_settle_part563` 8% (was 9%), `_settle_after` 7% (was 6%), `_settle_part567` 4% (was 4%)
  - 0.6%, line `464194: s240694_key_o.set_u64(_t800709, 1, fn554_bivium_generate_key_stream(s240698_state_update));`
  - 0.5%, line `321: w[wi] = (w[wi] & ~(m << off)) | (v << off);`
  - 0.4%, line `316: r.w[wi] = (r.w[wi] & ~(m << off)) | (v << off);`
- **XuanTie-C910**: `_settle_after` 5% (was 4%), `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1725ul, 20391ul, 27628ul>` 4% (was 2%), `mark_readers<unsigned short, 63808UL, 20391UL, 27628UL>` 3% (was 4%), `list_changes<true, Vt::NbaRegs0>` 2% (was 2%), `commit0` 2% (was 1%)
  - 0.2%, line `82: wrote(w.idx, w.idx);`
  - 0.2%, line `1091876: void _settle_part556() {`
  - 0.2%, line `1836429: void _seq_group0_109() {`

## Uncertain timings

- FIR-direct: Windows was 31% busy before the runs, Windows was 24% busy after the runs, Windows was up to 21% busy between the runs
- FIR-bank: Windows was 40% busy before the runs, Windows was 42% busy after the runs, Windows was up to 40% busy between the runs
- FFT-stream: Windows was 28% busy before the runs, Windows was 24% busy after the runs, Windows was up to 37% busy between the runs
- FFT-parallel: Windows was 28% busy before the runs, Windows was 16% busy after the runs, Windows was up to 22% busy between the runs
- RV32I: Windows was 21% busy before the runs, Windows was 44% busy after the runs, Windows was up to 52% busy between the runs
- PicoRV32: Windows was 16% busy before the runs, Windows was 21% busy after the runs, Windows was up to 38% busy between the runs
- Servant: Windows was 24% busy before the runs, Windows was 19% busy after the runs, Windows was up to 32% busy between the runs
- VeeR-EH1: Windows was 16% busy before the runs, Windows was 21% busy after the runs, Windows was up to 27% busy between the runs
- XuanTie-E902: Windows was 33% busy before the runs, Windows was up to 27% busy between the runs
- AES: Windows was 23% busy before the runs, Windows was 22% busy after the runs, Windows was up to 25% busy between the runs
- SHA256: Windows was 18% busy before the runs, Windows was 31% busy after the runs, Windows was up to 39% busy between the runs
- ChaCha20: Windows was 26% busy before the runs, Windows was 29% busy after the runs, Windows was up to 28% busy between the runs
- CVFPU: Windows was 25% busy before the runs, Windows was 21% busy after the runs, Windows was up to 29% busy between the runs
- JPEG: Windows was 25% busy before the runs, Windows was up to 28% busy between the runs
- SDRAM: Windows was 29% busy before the runs, Windows was 25% busy after the runs, Windows was up to 34% busy between the runs
- Ethernet10G: Windows was 18% busy before the runs, Windows was 20% busy after the runs, Windows was up to 28% busy between the runs
- ModExp: Windows was 30% busy before the runs, Windows was 26% busy after the runs, Windows was up to 23% busy between the runs
- NoC-8x8: Windows was 20% busy before the runs, Windows was 20% busy after the runs, Windows was up to 26% busy between the runs
- AXI-Crossbar: Windows was 36% busy before the runs, Windows was 21% busy after the runs, Windows was up to 30% busy between the runs
- biRISC-V: Windows was 32% busy before the runs, Windows was 35% busy after the runs, Windows was up to 31% busy between the runs
- Ibex: Windows was 33% busy before the runs, Windows was 27% busy after the runs, Windows was up to 32% busy between the runs
- XiangShan: Windows was 23% busy before the runs, Windows was up to 22% busy between the runs, VeloSim's runs went from 3.1K to 3.8K, Verilator's runs went from 3.9K to 4.8K
- HummingbirdV2-E203: Windows was 20% busy before the runs, Windows was 24% busy after the runs, Windows was up to 29% busy between the runs
- VeeR-EL2: Windows was 26% busy before the runs, Windows was 18% busy after the runs, Windows was up to 23% busy between the runs
- VeeR-EH2: Windows was 19% busy before the runs, Windows was 27% busy after the runs, Windows was up to 26% busy between the runs
- XuanTie-E906: Windows was 36% busy before the runs, Windows was 16% busy after the runs, Windows was up to 31% busy between the runs, Verilator's runs went from 107.5K to 124.8K
- XuanTie-C906: Windows was 25% busy before the runs, Windows was 16% busy after the runs, Windows was up to 35% busy between the runs
- Vortex: Windows was 18% busy before the runs, Windows was 30% busy after the runs, Windows was up to 28% busy between the runs
- Caliptra: Windows was 20% busy before the runs, Windows was up to 35% busy between the runs
- NVDLA: Windows was 35% busy before the runs, Windows was 21% busy after the runs, Windows was up to 47% busy between the runs
- BlackParrot: Windows was 26% busy after the runs, Windows was up to 26% busy between the runs
- HammerBlade: Windows was 22% busy before the runs, Windows was 18% busy after the runs, Windows was up to 30% busy between the runs
- OpenPiton: Windows was 22% busy before the runs, Windows was 17% busy after the runs, Windows was up to 26% busy between the runs
- OpenTitan: Windows was 36% busy after the runs, Windows was up to 28% busy between the runs
- XuanTie-C910: Windows was 18% busy before the runs, Windows was up to 30% busy between the runs, VeloSim's runs went from 5.3K to 7.0K, Verilator's runs went from 3.6K to 4.2K
