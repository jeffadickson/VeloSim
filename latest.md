# Speed run 2026-12-25

VeloSim `5d4c058478`, front end `d243e930e6`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.11 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 5 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |
|---|---|---|---|---|---|---|---|
| VeeR-EH1 | cmark | 191.3K | 219.9K | 1.15x faster (uncertain) | first time | skipped | not compared |
| Servant | cmark | 2.84M | 3.30M | 1.16x faster (uncertain) | first time | skipped | not compared |
| XuanTie-E902 | cmark | 347.8K | 424.0K | 1.22x faster (uncertain) | first time | skipped | not compared |
| PicoRV32 | Dhrystone | 3.92M | 5.34M | 1.36x faster (uncertain) | +994% | skipped | not compared |
| FFT-parallel | 64 points, 1 block per clock | 498.7K | 700.1K | 1.40x faster (uncertain) | first time | skipped | not compared |
| FIR-bank | 32 taps, 16 channels | 2.80M | 4.56M | 1.63x faster (uncertain) | first time | skipped | not compared |
| FFT-stream | 1024 points, 1 sample per clock | 3.60M | 6.05M | 1.68x faster (uncertain) | first time | skipped | not compared |
| RV32I | Fibonacci loop | 4.53M | 7.63M | 1.68x faster (uncertain) | +1127% | skipped | not compared |
| FIR-direct | 64 taps, 1 channel | 3.90M | 16.67M | 4.27x faster (uncertain) | +578% | skipped | not compared |

## VeloSim's hot spots

- **FIR-direct**: `eval_p0` 31% (was 22%), `_settle_plain0` 29% (was 0%), `_settle_after` 7% (was 0%), `seq0` 7% (was 5%), `_osc_tick` 6% (was 1%)
  - 30.8%, line `391: _settle_plain(_moved);`
  - 11.4%, line `564: commit0();`
  - 5.2%, line `384: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_checks(`
- **FIR-bank**: `commit0` 24%, `eval_p0` 9%, `_settle_plain0` 6%, `seq14` 4%, `seq10` 4%
  - 16.0%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 12.7%, line `66: void put(int64_t i, uint64_t v) { next[static_cast<size_t>(i)] = static_cast<T>(v); }`
  - 5.8%, line `91: first = N;`
- **FFT-stream**: `_settle_plain0` 28%, `void Vt::_seq_group0_0<false>` 26%, `commit0` 17%, `eval_p0` 7%, `_settle_after` 3%
  - 3.2%, line `91: first = N;`
  - 2.3%, line `89: if constexpr (Whole && sizeof(next) <= 256) now = next;`
  - 2.3%, line `80: bool empty() const { return first >= end; }`
- **FFT-parallel**: `_settle_plain0` 76%, `seq0` 7%, `eval_p0` 6%, `library (library)` 5%, `_settle_after` 1%
  - 0.9%, line `18610: try { seq49(); } catch (const ModelExit&) { if (_finished) throw; }`
  - 0.7%, line `16057: if (const bool _on = _timer.step(!_due && !_woken, _ctx ? _ctx->time() : 0); _on != _checks) _use_check`
  - 0.3%, line `18767: _osc_tick(); if (_finished) return; if (!_finished) eval_p0();`
- **RV32I**: `eval_p0` 19% (was 9%), `eval` 16% (was 0%), `_settle_plain0` 9% (was 0%), `_coro_settle` 8% (was 11%), `_coro_check_triggers` 8% (was 0%)
  - 6.3%, line `377: _coro_sched.call_after(_coro_now(), 5ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _clo`
  - 5.3%, line `838: const bool _wait = _held || !_coro_quiet();`
  - 3.4%, line `269: _settle();`
- **PicoRV32**: `eval_p0` 21% (was 10%), `_settle_plain0` 17% (was 0%), `commit0` 14% (was 0%), `eval` 9% (was 0%), `_seq_group0_0` 8% (was 0%)
  - 9.6%, line `3725: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 4.4%, line `890: _coro_sched.call_after(_coro_now(), 5000ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _`
  - 3.3%, line `3760: const bool _wait = _held || !_coro_quiet();`
- **Servant**: `_settle_plain0` 32%, `commit0` 13%, `eval_p0` 12%, `void Vt::_seq_group0_0<false>` 12%, `eval` 7%
  - 9.1%, line `2701: vsim_rt::copy_registers<NbaRegs0>(R0, N0);`
  - 3.1%, line `969: _coro_sched.call_after(_coro_now(), 31ULL, [](void* m) { static_cast<_Self*>(m)->_clock_0(); }, this, _cl`
  - 1.9%, line `844: if (!_coro_sched.busy) {`
- **VeeR-EH1**: `void vsim_rt::mark_changed<Vt::NbaRegs0, 1428ul, 1441ul>` 10%, `_settle_part18` 4%, `_settle_part30` 4%, `library (library)` 3%, `_settle_part58` 3%
  - 1.1%, line `46259: s22352_dec_csr_rddata_d = static_cast<uint32_t>(((static_cast<uint64_t>((((static_cast<uint64_t>(static`
  - 1.0%, line `65282: N0.s26546_memdata = static_cast<uint64_t>((static_cast<uint64_t>(vsim_map_rd(a26545_mem, static_cast<ui`
  - 0.4%, line `39485: s15660_din_new = static_cast<uint8_t>((((~static_cast<uint64_t>(s15248_stbuf_reset_2)) & 0x1ULL) & ((st`
- **XuanTie-E902**: `void vsim_rt::mark_changed<Vt::NbaRegs0, 931ul, 801ul>` 7%, `eval_p0` 6%, `_settle_part0` 5%, `_settle_part18` 5%, `_settle_part30` 4%
  - 0.7%, line `5953: _settle();`
  - 0.6%, line `102450: N0.s11394_PortADataOut = static_cast<uint8_t>(vsim_ard(a11393_mem, static_cast<int64_t>(static_cast<ui`
  - 0.5%, line `92309: if (_levels == prev_e0) break;`

## Uncertain timings

- FIR-direct: Windows was 44% busy before the runs, Windows was 27% busy after the runs, Windows was up to 63% busy between the runs
- FIR-bank: Windows was 27% busy before the runs, Windows was up to 46% busy between the runs, VeloSim's runs went from 3.68M to 5.19M
- FFT-stream: Windows was 28% busy before the runs, Windows was 33% busy after the runs, Windows was up to 26% busy between the runs
- FFT-parallel: Windows was 16% busy before the runs, Windows was up to 24% busy between the runs
- RV32I: Windows was 17% busy before the runs, Windows was up to 25% busy between the runs
- PicoRV32: Windows was 19% busy before the runs, Windows was 22% busy after the runs, Windows was up to 55% busy between the runs
- Servant: Windows was 20% busy before the runs, Windows was up to 23% busy between the runs
- VeeR-EH1: Windows was 17% busy before the runs, Windows was 33% busy after the runs, Windows was up to 26% busy between the runs
- XuanTie-E902: Windows was up to 25% busy between the runs

The run was still going when this was written.
