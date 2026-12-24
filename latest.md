# Speed run 2026-12-24

VeloSim `4320751d89`, front end `1cc966a1d3`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 1.24 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 3 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Waveforms |
|---|---|---|---|---|---|---|
| RV32I | Fibonacci loop | 1.79M | 621.6K | 2.9x slower | first time | differ |
| PicoRV32 | Dhrystone | 1.04M | 488.2K | 2.1x slower | first time | differ |
| FIR-direct | 64 taps, 1 channel | 1.23M | 2.46M | 1.99x faster | first time | differ |

## Notes

- FIR-direct waveforms: 0 fir_direct_tb.x [15:0] 0 != 0000000000000000
- RV32I waveforms: 0 rv32i_tb.imem_waddr [7:0] 0 != 00000000
- PicoRV32 waveforms: 0 picorv32_tb.mem_rdata [31:0] 0 != 00000000000000000000000000000000

## VeloSim's hot spots

- **FIR-direct**: `seq1` 45%, `eval_p0` 22%, `commit0` 12%, `_settle_part0` 10%, `seq0` 5%
  - 16.5%: `for (const Nba& w : q_a19_line) a19_line[w.idx] = static_cast<uint16_t>((static_cast<uint64_t>(a19_line[w.idx]`
  - 8.4%: `template <class T, size_t N> static inline uint64_t vsim_ard(const std::array<T, N>& a, int64_t i, int64_t lo)`
  - 5.6%: `s20_sum = static_cast<uint64_t>(((static_cast<uint64_t>(s20_sum) + (((static_cast<uint64_t>(vsim_sext(vsim_ard`
- **RV32I**: `_coro_settle` 11%, `vsim_rt::VCoroHandle::resume` 10%, `eval_p0` 9%, `library (library)` 7%, `vsim_rt::VProc::process_owner` 5%
  - 3.6%: `if (_t.any != _seen_any || _t.running == vsim_rt::TOUCH_ANY) _moved |= 0x4000000000000000ULL;`
  - 2.4%: `if (_t.clock != _seen_clock || _t.running == vsim_rt::TOUCH_CLOCK) _moved |= 0x2000000000000000ULL;`
  - 1.6%: `if (!_finishing && _coro_sched.resume_deferred()) _s = true;`
- **PicoRV32**: `library (library)` 10%, `eval_p0` 10%, `_settle_part0` 10%, `_coro_settle` 9%, `vsim_rt::VCoroHandle::resume` 6%
  - 2.3%: `}`
  - 2.0%: `if (_t.clock != _seen_clock || _t.running == vsim_rt::TOUCH_CLOCK) _moved |= 0x2000000000000000ULL;`
  - 2.0%: `if (_t.any != _seen_any || _t.running == vsim_rt::TOUCH_ANY) _moved |= 0x4000000000000000ULL;`

## Uncertain timings

- FIR-direct, VeloSim: runs from 2.03M to 2.60M
- FIR-direct, Verilator: runs from 1.10M to 1.33M
- RV32I, VeloSim: runs from 489.4K to 773.2K
- RV32I, Verilator: runs from 1.23M to 1.89M
- PicoRV32, VeloSim: runs from 340.8K to 504.2K
- PicoRV32, Verilator: runs from 811.3K to 1.14M
