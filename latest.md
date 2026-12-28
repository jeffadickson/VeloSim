# Speed run 2026-12-28

VeloSim `0eb17aa398`, front end `ed034cee8c`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.08 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| Servant | cmark | 2.79M | 3.21M | 1.15x faster (uncertain) | +3% | skipped | not compared |
| VeeR-EH1 | cmark | 187.9K | 255.5K | 1.36x faster (uncertain) | -1% | skipped | not compared |
| FFT-parallel | 64 points, 1 block per clock | 502.2K | 693.5K | 1.38x faster (uncertain) | -3% | skipped | not compared |
| XuanTie-E902 | cmark | 342.3K | 475.2K | 1.39x faster (uncertain) | -2% | skipped | not compared |
| PicoRV32 | Dhrystone | 3.88M | 5.44M | 1.40x faster (uncertain) | -2% | skipped | not compared |
| FFT-stream | 1024 points, 1 sample per clock | 3.65M | 5.98M | 1.64x faster (uncertain) | -3% | skipped | not compared |
| RV32I | Fibonacci loop | 4.48M | 7.91M | 1.77x faster (uncertain) | -0% | skipped | not compared |
| FIR-bank | 32 taps, 16 channels | 2.77M | 5.72M | 2.07x faster (uncertain) | +8% | skipped | not compared |
| FIR-direct | 64 taps, 1 channel | 4.08M | 18.76M | 4.60x faster (uncertain) | +9% | skipped | not compared |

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

The run was still going when this was written.
