# Speed run 2026-12-24

VeloSim `93b22341ea`, front end `be200c2797`, Verilator 5.050. Optiplex7090, Intel(R) Core(TM) i5-10505 CPU @ 3.20GHz, load 2.98 at the start.
Two-state models, 1 thread(s), clang++-19 with `-O3 -fvectorize -fslp-vectorize`. Simulated cycles per second without start-up, median of 3 runs. Slowest first.

| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Waveforms |
|---|---|---|---|---|---|---|

## Failures

- **FIR-direct**: compile: /usr/lib/gcc/x86_64-linux-gnu/14/../../../../include/c++/14/coroutine:132:43: error: use of undeclared identifier '__builtin_coro_done'
- **RV32I**: compile: /usr/lib/gcc/x86_64-linux-gnu/14/../../../../include/c++/14/coroutine:132:43: error: use of undeclared identifier '__builtin_coro_done'
- **PicoRV32**: compile: /usr/lib/gcc/x86_64-linux-gnu/14/../../../../include/c++/14/coroutine:132:43: error: use of undeclared identifier '__builtin_coro_done'

The run was still going when this was written.
