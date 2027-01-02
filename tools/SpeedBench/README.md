# Speed of VeloSim against Verilator

`speed.py` builds the same designs with VeloSim and with Verilator 5.050, runs them, and reports how many clock
cycles each simulates per second. It runs every night at midnight on Jeff's PC and works on any Linux machine.

```sh
python3 -B tools/SpeedBench/speed.py --root ~/velosim-speed --verilator /path/to/verilator --stop-at 03:40 --push
```

| Option | Use |
|---|---|
| `--root` | Folder for everything the script makes: sources, builds, models, results |
| `--designs A,B` | Only these designs |
| `--no-fetch` | Use the sources in `ROOT/src` as they are, for example to try a change |
| `--runs`, `--seconds` | Number and length of the timed runs |
| `--stop-at HH:MM` | Be finished by then. Designs that no longer fit are listed as not run |
| `--no-waves` | Leave out the waveform check |
| `--push` | Also save the results to the `speed-results` branch. The script never pushes anywhere else |

It needs clang-19, cmake, ninja, make, git, Python 3 with PyYAML, the .NET 11 SDK, Verilator 5.050, and for
`--push` a signed-in `gh`. The waveform check uses two tools: `wavediff` 0.1.2 from
[wavetools](https://github.com/hudson-trading/wavetools) as `ROOT/tools/wavediff`, and WaveForge's `wavediff` with its
`libwf_cpp.so` in `ROOT/tools/waveforge/` (built with GCC 16). The report says so if one is missing.

## What makes the comparison fair

- Both models are two-state. The script never asks for a four-state model, and it refuses to time one.
- Both get the same C++ compiler, the same options and one thread. VeloSim's models have no threads yet.
- The time is processor time. The time of a run that stops after one cycle is subtracted, so start-up doesn't count.
- Each run is made long enough to take several seconds on its simulator. A slower simulator therefore covers fewer
  cycles of the same program. Programs that end too early are marked in the report. XiangShan is the exception: both
  simulators run its first 25,000 cycles.
- The two simulators take turns, and the report gives the median.
- The report calls a timing uncertain, and says why, when other programs used the machine meanwhile, when Windows was
  busy before, between or after the runs (under WSL), or when the runs of one simulator differ by more than 15%. Don't tune against
  those numbers. The night's file has the load for every design.
- Before the timing, a short program runs to its end on both. It must print the same text and take the same number of
  cycles. Its speed is not reported.
- The waveform check uses separate models, after the timed runs. It covers the signals that both simulators record,
  except the numbers of opened files, which each simulator chooses itself.
- If the waveforms differ, VeloSim's is compared again with that of a Verilator model built with `-O0`, and only what still
  differs is reported. Where the standard leaves the order open, mostly at time 0, Verilator's optimizations can change
  its answer. Signals that may differ even then are named one by one in `known_waves.yaml`, with the reason.
- Both waveform tools check every pair, which is a test of WaveForge's as well. The report has each verdict and time,
  and WaveForge's count of values that a file writes twice at one time. Those are not differences. If
  they disagree, the two waveforms stay in `ROOT/disagreements/DATE/DESIGN` for five nights.

One difference is expected: on `XuanTie-E902`, `sout_flop` starts at 1 in VeloSim and at 0 in Verilator. Its clock is a
continuous assignment that settles to 1 at time 0. VeloSim takes that as a rising edge and Verilator doesn't.

A design that VeloSim can't build or run stays in the report as a failure, with the reason.

## Settle loops

Combinational logic that feeds itself has to run until nothing changes. A large loop of that kind once took Caliptra
from seconds to a quarter of an hour. The generator lists the loops left in a model, with their size and the signals
that hold them together, in its `--stats` report, and warns about those with 500 statements or more. `loops.json` has the
loops that each design is known to have. The nightly report names any that are new or larger. To check a change to the
generator in one or two minutes, without building models:

```sh
python3 -B tools/SpeedBench/loops.py build/bin/velosim_csharp_uhdm FOLDER
```

`FOLDER` has a folder for each design with its elaborated graph, `s.uhdm`. When a loop shrinks, save the new numbers
with `--record`.

## Designs

The core set runs every night: `FIR-direct`, `FIR-bank`, `FFT-stream`, `FFT-parallel` (in `designs/`), `RV32I`
(`examples/rv32i_core.sv`), `PicoRV32` with Dhrystone, and `Servant`, `VeeR-EH1` and `XuanTie-E902` from
[RTLMeter](https://github.com/verilator/rtlmeter) with CoreMark. After them come the twelve in `designs/open/`, also
every night, and then `XiangShan` with CoreMark. Its models take the longest to build, so its waveforms are compared only
every fourth night. Verilator's models are kept between nights. RTLMeter's other designs fill the time that is left, those
not run for the longest time first.

`designs/open/designs.yaml` lists open source designs that stress other things than processors do: ciphers, floating point,
a JPEG decoder, a memory controller, a network controller, an AXI crossbar and a network of routers. The script clones their
repositories at fixed commits. If one can't be cloned, its designs are left out and the report says so. The testbenches here
are our own, and so are the whole of `ModExp` and `NoC-8x8`. Don't copy the designs' sources into this repository: the
SDRAM controller is under the GPL. To add a design, write a testbench that repeats its work until `+max_cycles` and ends
by itself after the short amount given in `check`, then add it to the list.

The processors run `designs/open/firmware.c`, built with clang-19 as `--target=riscv32-unknown-elf -mabi=ilp32 -O2
-ffreestanding -fno-builtin -nostdlib -fuse-ld=lld-19 -T link.ld`, with `-march=rv32imc_zicsr -DN=1024` for Ibex and
`-march=rv32im_zicsr -DN=16384` for biRISC-V.

`designs/dhry.hex` is the Dhrystone program from the PicoRV32 repository (`ef203c2`), built with its own C library and
`-O3 -march=rv32im_zicsr`. The only change is that it reads the number of passes from address `0x3fff0`, where
`picorv32_tb.v` puts the value of `+iterations`.

## Looking for wrong results

`compare_state.py` runs the same designs on both simulators and compares results instead of speed: all text, all files
written, the number of clock cycles, and at 10% and at the end of the run the value of every register, memory element (of
memories with up to 2,048) and stored wire. VeloSim's model is the optimized one that is timed. It has one more function,
which writes those values to a file (`velosim_csharp_uhdm --save-state`).

    python3 -B tools/SpeedBench/compare_state.py --root ~/velosim-speed --verilator /path/to/verilator --no-fetch

The results go to `ROOT/state-results/latest.md` and `latest.json`. The exit status is 1 if a design differs. Wires that the
optimizer removed are not compared, nor are registers that nothing reads. The two simulators may legally differ in the
order of simultaneous events, so a difference needs a look before it counts as a bug. The same text in another order, and
bits that change when VeloSim runs with another random seed, are listed as notes and don't count as differences.

With `--stop-at HH:MM` there may not be time for every design. Each run starts with the designs whose last turn is longest
ago (`ROOT/state-results/turns.json`), so all of them get their turn over a few nights. The report names the commits that
were compared and the designs that were left out, each with the date, commit and result of its last comparison.

## Results

Every night also records VeloSim's hot spots: the share of time per function of the model, and its busiest lines. They
come from one more run after the timing, with `sampler.cpp` loaded into the same program, so no profiler is needed.
VeloSim's models are compiled with line numbers for this, which doesn't change their machine code.

The report starts with what needs work. "Slower than the last time" lists designs whose speed against Verilator fell by more
than 7% since their last run on this machine. "Where VeloSim is behind" lists the designs that Verilator runs faster,
worst first, with the functions and the statements of the generated model that take the most time. Time in a small helper
counts for the statement that calls it. The number before a statement is its line in `ROOT/work/DESIGN/velosim/Vt.h`.

`ROOT/results/latest.md` is the report of the last night and `ROOT/results/nights/` has the numbers of every night. The
column "Since the last night" compares with the last run of that design on the same machine. "Unchanged logic" says
whether VeloSim's model skips logic whose inputs didn't change, or why it recalculates everything.

`ROOT/results/attention.md` is the short list of what someone should look at, made by `attention.py`. It says "0 open" on
a good night. It lists wrong results, waveforms that differ, builds and runs that failed, designs that became slower or are
behind Verilator, and new settle loops, each with the night it began, and the merges since the last good run. A
slowdown counts when the median and the fastest runs both fell, against the last three good nights, by more than the
design's normal variation from night to night explains, and by at least 8% (25% until there are three good nights).
After five slow runs in a row the new speed counts as normal. A design that wasn't run tonight keeps what its last run
showed.

## Learned groups

VeloSim runs settled logic in groups and skips a group when nothing that it reads has changed. By default the size of the
logic decides what shares a group. `velosim_csharp_uhdm --learn-groups` makes a model that notes which logic really runs
together, and writes that at its end to the file in `VELOSIM_GROUPS`. With `--groups FILE` the reader then joins what ran
together. The file only changes the speed. It is a text file, sorted by module, instance and signal, so it stays useful
when other parts of the design change: new instances of a known module take over what the module's first instance
showed, and unknown logic gets small groups of its own. If the file is missing, damaged, of another version or knows less than half
of the logic, the reader says so and makes the usual model. So it does for small models that can also run everything.

`learn_groups.py` does all of this for one design, times the result against the usual model in turns, and keeps the
learned groups only if they are faster. Its `--help` has an example.

## Timed callback grouping experiment

Build from the VeloSim root and run on one idle core. For example, on Linux

```sh
clang++ -O3 -DNDEBUG -std=c++26 -pthread -Inative/compiler tools/SpeedBench/timed_groups.cpp -o /tmp/timed_groups
taskset -c 2 /tmp/timed_groups
```

The program compares the real VTimedCalls with two standalone queues.
The flat control keeps all entries together. The grouped variant stores
entries with the same callback in a contiguous vector and caches a
minimum per vector. Each dispatch chooses the lowest deadline and
insertion turn across all heads. It removes exactly one entry before
calling it. The callback can immediately schedule another event.
No Boost dependency or model runtime change is involved.

Each case starts with N pending processes assigned round-robin to K
callbacks. Delays are either all one tick (ties) or vary from 1 to 31.
The test compares every time, turn, process ID, callback ID and active
touch mask against VTimedCalls for 16,384 calls per case. It also checks
touch counts and an order-sensitive checksum on timed runs. The CSV
reports median ns per dispatch including rescheduling, after one warmup
and nine rotating-order runs of 200,000 events. Initial queue setup
and full trace collection are outside the timing interval.

Linux x86-64, Xeon Platinum 8573C, Clang 19.1.7, one pinned thread.
These are synthetic dispatch costs, not whole-design throughput.

| N | K | Delays | Current ns | Flat ns | Grouped ns |
|---:|---:|:---|---:|---:|---:|
| 1 | 1 | varied | 7.7 | 16.3 | 11.0 |
| 1 | 1 | tied | 7.2 | 15.4 | 16.3 |
| 8 | 4 | varied | 55.8 | 64.0 | 56.6 |
| 8 | 4 | tied | 18.6 | 17.6 | 21.1 |
| 64 | 1 | varied | 97.2 | 238.0 | 268.9 |
| 64 | 1 | tied | 101.6 | 120.6 | 119.4 |
| 64 | 4 | varied | 89.5 | 255.0 | 157.3 |
| 64 | 4 | tied | 95.4 | 126.7 | 52.7 |
| 64 | 16 | varied | 89.9 | 256.1 | 62.5 |
| 64 | 16 | tied | 98.0 | 138.9 | 48.6 |
| 256 | 16 | varied | 423.8 | 424.5 | 208.1 |
| 256 | 16 | tied | 368.8 | 329.3 | 109.3 |

The win depends on callback diversity as well as queue size. Splitting
the scan reduces work for many balanced groups, but a single hot callback
still requires a long scan. Keep this experimental until measured on
real traces including skewed populations, interactions with timed
coroutines and newly added callback kinds.

### Replaying model callbacks

Capture with a scratch copy of the header. From the repository root

```sh
mkdir -p /tmp/capture
python3 tools/SpeedBench/trace_header.py native/compiler/velosim_verilated.hpp /tmp/capture/velosim_verilated.hpp
```

Recompile a self-driven model using that directory **before** native/compiler
in the include path, without a precompiled header or a local runtime copy.
Use a clean working directory per run with the same fixtures as the original.
Check the model transcript against the normal run. A single model and thread
write calls.trace in the working directory, replacing any previous trace.
A model with no timed calls produces no file. Pass one or more trace paths
to the uninstrumented benchmark built above.

```sh
taskset -c 2 /tmp/timed_groups calls.trace
```

Lines give + (insert) or - (dispatch), deadline, turn, callback ordinal
by first appearance and touch mask. The turn uniquely identifies the
scheduled invocation even when two callbacks have the same function.
Capture stops after 200,000 dispatches. Replay supports up to 256 kinds.
It checks every winning deadline, turn, function and touch mask, leaving
any pending calls at the end alone. It also checks aggregate touch counts
and dispatch checksums across variants. To exercise the failure path, try
two entries at the same deadline and deliberately dispatch the newer one
first. The benchmark must exit nonzero.

Replay times include queue construction, insertion, stub callback dispatch
and teardown. File reading and the initial full comparison are untimed.
Each of nine rotating-order samples after warmup replays the whole trace
enough times to reach 200,000 dispatches. The table gives the median of
three such runs on one pinned Linux x86-64 thread with Clang 19. Times
vary on the shared machine. Each grouped result was slower than its paired
current result. Ties count consecutive dispatches at the same deadline.

| Verilog-IP a271797 | Calls | Peak pending | Kinds | Ties | Current ns | Flat ns | Grouped ns |
|---|---:|---:|---:|---:|---:|---:|---:|
| bch_trial | 14176 | 2 | 6 | 0 | 19.3 | 24.5 | 33.3 |
| fabric/tb | 23332 | 3 | 3 | 8234 | 27.6 | 32.1 | 40.6 |
| verification/line_pressure | 1738 | 1 | 1 | 0 | 13.7 | 26.0 | 25.8 |
| verification/pcs_tb | 200000 | 1 | 1 | 0 | 17.8 | 26.4 | 27.9 |
| verification/ports_tb | 7370 | 1 | 1 | 0 | 15.9 | 29.9 | 32.7 |

These are VTimedCalls queue costs only. Coroutine execution and RTL are
absent during replay. Their effects on insertion order remain in the trace.
The FIFO echo bench completed without using this queue. Keep the current
queue for these workloads.

## Flat VPI packed-row reads

Build from the VeloSim root. On Linux choose an available CPU for taskset.

```sh
clang++ -std=c++26 -O3 -pthread -Inative/compiler tools/SpeedBench/packed_rows.cpp -o /tmp/packed_rows
taskset -c 2 /tmp/packed_rows
```

Each line gives the state count, row width in bits, row count, nanoseconds
per vector read, nanoseconds per unchanged callback poll and a checksum.
The test registers packed word storage directly with the flat runtime.
Before timing it checks every row against the original bits, checks zero
padding, and verifies that only a change inside the watched row triggers
a notification. In four-state mode it changes the unknown plane alone.

The timed loops use a cached handle to the final row and 100,000 calls
each. For a comparison, compile this same source against each runtime
with identical flags. Alternate which binary runs first, compare medians
over repeated runs and verify that checksums agree. These measurements
exclude handle lookup, model evaluation, compilation and elaboration.

## Packed VPI writes with a live force

Use the same generated model as the native flatnets tests. Set VFE
to the C# CLI executable and READER to the matching
velosim_csharp_uhdm executable. Run from the VeloSim root with
an available CPU in the taskset command.

```sh
work=$(mktemp -d)
"$VFE" --no-skip-identical --single-unit --top-module t --uhdm "$work/flat.uhdm" tests/native/csharp_flatnets.sv
for mode in binary four; do
    mkdir "$work/$mode"
    flags=
    if [ "$mode" = four ]; then flags=--four-state; fi
    "$READER" "$work/flat.uhdm" "$work/$mode/Vt.h" --public-flat-rw $flags
    clang++ -std=c++26 -O3 -pthread -I"$work/$mode" -Inative/compiler tools/SpeedBench/packed_writes.cpp -o "$work/$mode/bench"
    taskset -c 2 "$work/$mode/bench"
done
```

Each result gives the selected row, deposit mode and ns per write.
The benchmark holds the least significant bit at one while depositing
values with that bit clear. It checks the final value of every selected
bit. Direct deposits use vpiNoDelay. The queued case flushes after
each deposit. The batch32 case flushes once per 32 deposits and reports
the average per deposit. Both reuse one host vector that changes on every
write. All cases include vector conversion and the
generated force hook. Handle lookup, force setup, release and model
evaluation are outside the 100,000 timed calls.

For comparisons use the same benchmark source for both revisions
and regenerate each model with its own compiler and runtime. Alternate
the execution order between runs and compare medians on one CPU.

## Flat VPI variable-force flushes

Build from the VeloSim root and choose an available CPU on Linux.

```sh
clang++ -std=c++26 -O3 -pthread -Inative/compiler tools/SpeedBench/force_flush.cpp -o /tmp/force_flush
taskset -c 2 /tmp/force_flush
```

Each line gives the number of registered 32-bit variables, the number of
active forces, the workload and ns per iteration. The empty case times
`VerilatedVpi::doInertialPuts()` alone. The queued case includes a single
`vpiInertialDelay` deposit into an unforced variable before each flush.
The benchmark registers storage directly with the runtime. It excludes
model evaluation, registration, handle lookup, force setup and release.

Before each sample the host overwrites the three candidate variables.
The benchmark checks their restoration, the final deposit and the effect
of release outside the timed loops. It doubles the iteration count until
a sample takes at least 10 ms or reaches 2²⁵ iterations. Compare the
same source and flags on both revisions, alternate which executable
runs first on one CPU and report the median for each case.
