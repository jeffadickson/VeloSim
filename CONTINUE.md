# How to carry on

For whoever goes on with this work without having seen it. Each commit brings its part up to date. Keep the parts of others that still hold.

## Hunter

Hunter (`tools/Hunter`, C++) tests VeloSim with random designs all the time on Jeff's PC. The designs, comparison and shrinker are the C# program in
`tools/RandomDesigns/generator`. Both have a README. Jeff wants it to go on by itself and to cost no tokens while designs agree.

**Where it runs.** Windows PC Optiplex7090, WSL Ubuntu-24.04, folder `~/velosim-random`: own clones in `src/`, builds in `build/`, slang in `prof/slang`,
`wavediff/`, the solver wrapper `z3`. Results are in `J:\dev\hunter`. `Hunter.lnk` in Jeff's Startup folder opens its window and starts
`tools/Hunter/hunter.sh`, which fetches both mains, builds and runs. It takes a newer main by itself, except for changes to `hunter.sh` and `hunter.cpp`.
To take those: `touch J:\dev\hunter\stop`, wait until `phase.txt` says stopped, check out origin/main in `src/VeloSim` and `src/velosim-frontend`,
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
- Not judged yet: 1000003645, 1000003851, 1000003881 and 2200040131, about 30 failures in `pending/`, and 1000003594, which VeloSim no longer refuses but
  where it differs from Verilator.
- No small example yet: Verilator gives a random enumeration a value it doesn't have (seed 2200090005, `--with only,constraints`).
- Not seen live yet: the pause at 11:40 PM.
- Smart fuzzer. A first form kept designs that reached new branches of VeloSim's generator, counted with `-fsanitize-coverage=inline-8bit-counters`, and
  varied their choices or text. With 3 threads each and one run per case, plain random designs did better: 74,028 against 71,957 branches in 12 minutes from
  nothing, and 1,699 against 1,315 new ones in 20 minutes from a full collection. The guided designs take longer; per design both were about equal in the
  second case. It is not in Hunter. Its code is in `~/velosim-random/fuzzer` until it is on a branch.
- Next: two cheaper forms, at least three runs each, judged by new branches an hour and by faults an hour. One gives more weight to the kinds and sizes of designs that
  lately reached new branches. The other prefers small designs. If neither wins, write down why and stop.
