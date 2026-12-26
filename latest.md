# Speed run 2026-12-26

VeloSim `c8a28dbe9c`, front end `ab5645b50c`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.0 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| FFT-stream | 1024 points, 1 sample per clock | 2.23M | 2.31M | 1.04x faster (uncertain) | -62% | skipped | not compared |
| Servant | cmark | 1.03M | 1.06M | 1.04x faster (uncertain) | -68% | skipped | not compared |
| VeeR-EH1 | cmark | 71.8K | 86.4K | 1.20x faster (uncertain) | -61% | skipped | not compared |
| PicoRV32 | Dhrystone | 1.31M | 1.79M | 1.36x faster (uncertain) | -67% | skipped | not compared |
| XuanTie-E902 | cmark | 200.1K | 292.9K | 1.46x faster (uncertain) | -31% | skipped | not compared |
| FFT-parallel | 64 points, 1 block per clock | 352.4K | 616.6K | 1.75x faster (uncertain) | -12% | skipped | not compared |
| FIR-bank | 32 taps, 16 channels | 1.19M | 2.13M | 1.79x faster (uncertain) | -53% | skipped | not compared |
| RV32I | Fibonacci loop | 3.23M | 5.98M | 1.85x faster (uncertain) | -22% | skipped | not compared |
| FIR-direct | 64 taps, 1 channel | 1.54M | 7.40M | 4.81x faster (uncertain) | -56% | skipped | not compared |

## Slower than the last time

- **FFT-stream**: 1.04 of Verilator's speed, 1.68 the last time
- **Servant**: 1.04 of Verilator's speed, 1.16 the last time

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

The run was still going when this was written.
