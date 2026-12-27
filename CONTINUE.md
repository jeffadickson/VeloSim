# How to carry on

For whoever goes on with this work without having seen it. Each commit brings its part up to date. Keep the parts of others that still hold.

## Hunter

Hunter (`tools/Hunter`, C++) tests VeloSim with random designs all the time on Jeff's PC. The designs, comparison and shrinker are the C# program in
`tools/RandomDesigns/generator`. Both have a README. Jeff wants it to go on by itself and to cost no tokens while designs agree.

**Where it runs.** Windows PC Optiplex7090, WSL Ubuntu-24.04, folder `~/velosim-random`: own clones in `src/`, builds in `build/`, slang in `prof/slang`,
`wavediff/`, the solver wrapper `z3`. Results are in `J:\dev\hunter`. `Hunter.lnk` in Jeff's Startup folder opens its window and starts
`tools/Hunter/hunter.sh`, which fetches both mains, builds and runs. It takes a newer main at 7:00 AM and after three hours of running (`RENEW`), except for changes
to `hunter.sh`. To take those, or main at once: `touch J:\dev\hunter\stop`, wait until `phase.txt` says stopped, check out origin/main in `src/VeloSim` and `src/velosim-frontend`,
and open `Hunter.lnk`. It stands still from 11:40 PM to 7:00 AM and while the speed run, the nightly or the pull request tester holds its lock.

**Reading results.** `status.txt` for the counts, `findings.md` for failures to judge, `new/NAME/` for each one (`small.sv`, `about.txt`, `first.txt`),
`pending/` for those that wait for the shrinker, `hunter-log.md` for the lasting log. To judge a failure, work out the right value from the standard, and
ask slang and Icarus. A difference is often Verilator's fault. Correct the line in `log.tsv`, never in `hunter-log.md`, which is made from it.
Hunter closes a failure itself when a newer VeloSim no longer has it. Tell whoever works on VeloSim about its faults, with the small example.
A new fault of Verilator gets a program and a line in `tools/Hunter/verilator`, and the generator should avoid it.

**Trying a change.** Use a clone and copies of the reader and the front end that nothing else changes, and `HOME`, `--out` and `--work` of its own, with
`--count 150 --first SEED`. Changing the source folder during a trial makes every design fail, because the precompiled header no longer fits. Set `VFE`,
`READER`, `VERILATOR`, `VERILATOR_SOLVER`, `SLANG` and `WAVEDIFF` as `hunter.sh` does. Without `SLANG` the shrinker ends in illegal designs.
Without a solver every constraint seems broken.

**State on 2026-12-26.**
- Jeff asked for a break in the evening of 2026-12-26 ("push and take a break"). Hunter goes on alone at its usual hours and writes to `log.tsv`,
  `hunter-log.md` and `findings.md`. Nothing wakes Claude for new finds: no scheduled task, timer or watcher does. To resume, read `findings.md` and the open
  lines of the log, then judge them as above.
- Shrinker, repaired: the comparison dropped lines that begin with nine blanks from Verilator's output only, so `$display(0)` looked like a difference, and
  slang judged only designs that Verilator refuses. Now slang also has to take each result, if it takes the first design. Copy all of
  `tools/RandomDesigns` to run the generator elsewhere, not only its program, because it looks for `c_functions.cpp` beside it.
- 1000003594 was Verilator's fault number 46 in `tools/Hunter/verilator`. The generator still writes such a store in about one design of 600.
- Judged so far today, all faults of Verilator and in `log.tsv`: 1000003594, 1000003645, 1000003851, 1000003954, 1000004008, 1000004232, and 1000004276
  (number 26, there with -O0 too when the method reads an input). 1000005618 is Verilator's too: a shift in a constraint, number 36.
- Not judged yet: 1000003881 and 1000003922 (144 and 134 lines after 25 minutes of shrinking), 2200040131, 1000005890 (another result in the four-state
  model; the shrinker finds nothing to shrink there), 1000004872 (`process::self()` refused; try it with a newer VeloSim first), and those that Hunter
  adds to `new/` and `pending/`. What Hunter shrank before the repair below may be illegal or no fault at all: try it with
  `generator shrink FILE --against verilator --class` first.
- Hunter took a newer main only at the start of a run until now. The new check in `hunter.sh` (`newer`, `RENEW`) was tried with stand-ins for the build and
  for Hunter. It counts only after a stop and a new start with this `hunter.sh`, and has not been seen live yet.
- No small example yet: Verilator gives a random enumeration a value it doesn't have (seed 2200090005, `--with only,constraints`).
- Not seen live yet: the pause at 11:40 PM.
- Smart fuzzer: tried in three forms and stopped, because none reached more of VeloSim's generator on average than plain random designs do. Branches were counted
  with `-fsanitize-coverage=inline-8bit-counters`. The code and how to run it are in commit ef8eef6c, which the next commit takes out again.
  - Varying the choices or text of designs that reached something new, 3 threads, one run each: 71,957 branches against 74,028 in 12 minutes from
    nothing, and 1,315 new ones against 1,699 in 20 minutes from a full collection.
  - Three rounds of 15 minutes with 2 threads each, from the 77,707 branches that 8,729 random designs reach. New branches for plain random designs: 370, 288
    and 501. With more of the kinds and sizes that lately gave most: 305, 266 and 285. Varying small designs first: 403, 413 and 267.
  - Probably why (not measured): the generator already draws the weight of every kind anew for each design, so no kind stays rare, and what gives most changes from round to
    round. About 97% of the new random designs add nothing by then (measured), and most of the 416,662 branches may need language that the generator can't write, or
    other options of VeloSim. New kinds of code should help more. Faults per hour were not measured, because no form was ahead.

## Wrong results and legal code that is refused (cloud thread "Find wrong results with random designs")

Goal: VeloSim gives the result that IEEE 1800-2023 demands, and runs all legal code. Wrong results come first. The front end part is in
velosim-frontend's CONTINUE.md. Most fixes need both repositories: merge the front end first, then VeloSim right after, never half a pair when the
midnight or the 4 AM run (Los Angeles) starts.

**Where things are.** The generator of C++ models is `native/compiler/cpp_codegen.cpp` with its `.inc` parts, the runtime is `velosim_verilated.hpp`. Text
formats: `gen_fmt_list` and `cpp_codegen_patterns.inc`. Processes and coroutines: `detect_coro_mode`, `VProc`, `VAlwaysGuard`. The kinds of code that random
designs contain are in `tools/RandomDesigns/generator`, one file per kind, listed in its README together with Verilator's known faults.

**Set up.** clang-19, ninja, cmake, z3 and Verilator 5.050 (built from source), .NET as in `global.json` of the front end.
Configure with `-DVELOSIM_BUILD_COMPILER=ON -DVFE_ENABLE_NATIVE_SIMD=OFF -DCMAKE_CXX_FLAGS=-march=x86-64-v3`; -O0 builds the reader in seconds.
Publish the front end with `dotnet publish csharp/src/Vfe.Cli -c Release -o DIR`. One design by hand:
`vfe-cs --single-unit --uhdm s.uhdm t.sv`, then `velosim_csharp_uhdm s.uhdm Vt.h --settle-reads`, then compile with `tests/native/csharp_host.cpp`.

**Method.**
1. Write a small design for one feature, or run `generator compare FROM TO --with only,KIND --size 0.3`. Compare with Verilator, also at -O0, and work out
   the right value from the standard. Verilator is often wrong.
2. Fix the cause for every case of its kind, not only for the example.
3. Add a probe: `tests/native/csharp_NAME.sv` and `.txt`, NAME in `csharp_registry.cmake` and in the long list of text probes in `csharp_packed.cmake`.
   It has to end with `$finish`. Run it with `-DVELOSIM_CSHARP_PROBES=NAME`.
4. Generate models with the old and the new version for all of Verilator's `test_regress/t` and all probes, compare the `Vt.h` files, and run those that
   differ. `docs` and the comments in `csharp_packed.cmake` say what a changed probe expects.
5. Before a merge: `ctest -E compiler_csharp_packed`, the front end's suites, and 60 designs of all kinds.

**State on 2026-12-26, evening.** Constant arrays, queues and maps run, also as `localparam` and static fields of classes; so do start values and keyed patterns for
arrays of queues and maps of arrays, `sort` and `reverse` of a row, functions that return fixed arrays of reals or text, and `q.max()[0].name()`.
Wrong results fixed on the way: `$size` and the like of a field of an object gave 0, a stream into a row (`{>>{b[1]}} = v`) wrote to other elements, and a
nonblocking stream into an array stored at once. 0 of the last 91 random designs differ because of VeloSim. Random designs reach 52% of the generator's lines, the
probes 76%.

**How a few things work.** A row of a fixed array that a method or a stream takes is an array of its own (`read_by_method`, `row_shape`), and `ordered_row_` names the
copy that takes the place of the row afterwards. `call_item` reads one element of what a call or a search returns. `emit_later_unpack` keeps the values of a
nonblocking stream. An array query that can't be answered is an error (`refuse_unknown_queries`), never 0.

**Legal code still refused in two-state models, next in this order.**
- array parameters of a class, `class c #(parameter int K[2] = '{4, 5})` (VFE_UNSUPPORTED_CLASS_TEMPLATE)
- queue arguments with fixed-array elements (VFE_SEQUENCE_FORMAL), a start value of a `rand` queue of arrays
- `q.find_first(x) with (...)[0].field`, streams with a range (`with [0 +: 2]`) as the target of a nonblocking assignment
- `d[4] = c` for maps of two-dimensional rows, maps of arrays in structures
- methods with a clause on an array inside a structure or queue row of an object, products over 128 bits in clauses
- `$urandom` inside constraints of `std::randomize`, defaults that need an earlier argument whose value calls a function
- `alias` with different ranges or signs, `localparam m = e.size()`

Four-state models refuse classes, queues, maps, dynamic arrays, delays, waits and forks. Jeff put that on hold on 2026-12-26: don't start it.
