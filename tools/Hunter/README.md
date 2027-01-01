# Hunter

Tests VeloSim with random designs all the time and writes down only new failures. The designs come from
[tools/RandomDesigns](../RandomDesigns/README.md).

```sh
tools/Hunter/hunter.sh            # all the time
tools/Hunter/hunter.sh --count 100   # this many
```

Two of ten designs are working hardware, such as processors, transforms, caches and state machines, with random sizes and a testbench that knows the right answers
(`--with hardware` in the README of tools/RandomDesigns). A wrong answer is a failure even if all simulators agree.

Seeds ending in 60 and 66 run [name collision checks](../RandomDesigns/README.md#name-collisions).
The C# generator supplies a complete expected transcript. Hunter checks
the model against it before comparing builds, then uses name_host.cpp
to check VPI reads and deferred writes against actual C++ port members.
Seed 60 also exercises four-state generation. These designs bypass
Verilator and Icarus comparisons and are kept whole on failure.

Seeds ending in 06 run dedicated [table lookup checks](../RandomDesigns/README.md#table-lookups).
Seeds ending in 50 add null and live class handles and run both state models.
Both sets check nested records with strings, reals and logic in 2-D tables.
Seeds ending in 56 exercise dynamic array and queue aliases with a second
two-state model. The generator supplies literal answers for reads during
the call, input snapshots, index side effects and writes after queue shifts, insertions and deletions. These seeds also
check wide elements and whole-queue replacement.
Mixed designs with tables also check the values unless generated for Icarus.
The C# generator computes the expected answers. Hunter saves a failing lookup
whole so a cut cannot change a table independently of its expected values.

`hunter.sh` needs what tools/RandomDesigns needs, Icarus and GitHub access. It fetches and builds the newest main and runs
`hunter.cpp`, except between 11:40 PM and 7:00 AM. It keeps clones, builds and scratch files in `ROOT` (`~/velosim-random`) and results in
`OUT` (`/mnt/j/dev/hunter`). It takes a newer main at 7:00 AM and, when it
has run for three hours, during the day. A newer `hunter.sh` takes over then too. A stop loses nothing: the next start goes on with the next seed. After a crash it starts again, and
`crash.txt` in `OUT` and `hunter-errors.log` in `ROOT` say why.

`hunter.ps1` is a window for Windows that starts Hunter if it does not run and shows what it does, with keys to pause, resume and stop.
Closing it leaves Hunter running. It closes itself when a newer window opens and when Hunter was stopped. `hunter.sh` copies it to `OUT`, and `powershell -File J:\dev\hunter\hunter.ps1 -Install` makes both start at
sign-in (`-Uninstall` undoes that). Without the window, `touch OUT/stop` stops Hunter, and everything stands still while `OUT/pause` exists.

### The GPU

Hunter can also run hardware that checks itself on this PC's GPU, a thousand copies of a design at once (`generator gpu`, see ../RandomDesigns/README.md). This is **off**
until somebody turns it on: press **G** in the status window, or make the file `OUT/gpu`. G again, or removing the file, turns it off at once. It is off again after the next sign-in.

- On an Intel UHD Graphics 630 it slows everything else down by about a third and does less than the processor could in that time, so it is for trying other things, not for speed.
- It pauses with everything else. The program is a Windows program that can't be suspended, so it ends then, and the design starts again later.
- A failure is in `new/SEED-gpu`, with the design in `gpu.sv` and the command in `command.txt`. At most three of each kind are kept: "fails only on the GPU" (native/gpu or the
  driver) and "fails on the processor too" (VeloSim or the design). With each newer VeloSim they are tried again while the GPU is on, and closed when they are gone.
- It needs wgpu-native in `GPU_HOME` (`OUT/gpu-program`: `include/webgpu`, `lib/wgpu_native.lib`, `bin/wgpu_native.dll`) and LLVM for Windows (`GPU_CLANG`). hunter.sh builds the program there.

## On another PC

[OTHER-PC.md](OTHER-PC.md) has the steps. In short: copy `setup.cmd`, `setup.ps1` and `setup.sh` into one folder on a Windows PC and double-click `setup.cmd`. It shows what Hunter needs and what is
missing, asks once, and then installs it: WSL, Git for Windows (for the GitHub sign-in), and an Ubuntu 24.04 of Hunter's own with the
compilers, .NET, Verilator 5.050 and slang. It says what needs administrator rights. After the installation of WSL Windows must restart; run it again
then. `setup.cmd -Check` only looks. On Linux (Ubuntu 24.04) run `setup.sh`. To remove all of it, stop Hunter, then `hunter.ps1 -Uninstall` and `wsl --unregister Hunter`.

- `ROOT/settings` has the name of the machine, its first seed and its folders. Each machine has seeds of its own, so no two test the same designs. It
  runs at night too, updates itself with VeloSim, and a newer `hunter.sh` takes over without a new start.
- `sync.sh` sends its finds and counts to the branch `hunter-results` every half hour. The machine with `SYNC=home` takes the finds from
  there and puts them with its own, as `NAME-SEED-PARTNER`. From then on they are treated like all others: they are run again on every new VeloSim and closed when gone.
  Those that are judged to be no fault of VeloSim move to `dropped/` on the machine that found them, which also gets `known.txt`.
- Without GitHub: `setup.cmd -ResultsInFile`. `results-NAME.tar.gz` in the folder of results has the same, and `sync.sh --from FILE` takes it.
- The sign-in stays in the Credential Manager of Windows, and nothing writes a token to a file. If it has run out, `hunter.log` says that GitHub refused. Run `setup.cmd` again then.

## How it works

- `findings.md` has the new failures with seed and small example, and is the only file to read. `status.txt` has the counts.
- A failure is tried twice, then shrunk. Up to three are shrunk at once when several wait and nobody uses the PC. Where VeloSim and Verilator differ, Verilator without its optimizer and Icarus decide, if they can.
  Icarus 12 can read hardly any other design (no unpacked structures, no `inside`), so there it mostly helps with the small examples.
- A difference that these two put on Verilator is only counted. So is a repeat: the same message or the same small example, apart from numbers.
  `log/` lists every one with its seed and the reason, so a wrong decision can be found.
- `hunter-log.md` is the lasting log: one line for each finding, with whose fault it was, what became of it and the change that ended it.
  Hunter makes it from `log.tsv`, adds its new findings there and marks those that a newer VeloSim no longer has. Correct `log.tsv` by hand
  when it becomes clear whose fault something is. Faults of Verilator have a list and an example each in `verilator/`.
  `verilator/check.sh VERILATOR` tells which of them a version of Verilator still has.
- Verilator's models need a solver for constraints: z3 in the path, or its command in `VERILATOR_SOLVER`. `hunter.sh` uses the z3.exe of the
  OSS CAD Suite if there is none. Without one, designs with constraints count as refused by Verilator.
- To silence a fault that Verilator is known to have, add a line to `known.txt`: `verilator`, a tab, a regular expression for the small
  example, a tab, the reason. When a failure is dealt with, move its folder from `new/` to `done/`.
- Two of ten designs are plain (`generator --plain`), so that Icarus can run about two thirds of them. It is compared even where VeloSim and Verilator
  agree, because both can be wrong. If only Icarus differs, that is reported too. Before 2026-12-27 it was only logged ("Icarus is alone", 174 designs),
  because Icarus 12 was wrong by itself in 1 of 9. All of these that could be judged were its own faults. `generator icarus FOLDER` now goes around
  the known ones, which README.md of `tools/RandomDesigns` lists. A new find is therefore a new fault of Icarus, or VeloSim and Verilator are both wrong.
- Hardware designs, two of ten, are compared with Arcilator too, CIRCT's simulator, where VeloSim and Verilator agree. It shares no code with the others.
  `generator arcilator FOLDER` replays each module of the testbench with the inputs that VeloSim recorded; the README of `tools/RandomDesigns` says how, and which
  faults of Arcilator it goes around. About 4 of 100 are not accepted, which proves nothing. A difference is a finding like any other, with "arcilator" as the partner:
  so far each was a fault of Arcilator, so check that first. `hunter.sh` installs it by itself into `ROOT/programs` (`setup.sh arcilator`, a download of 146 MB
  that takes 475 MB, no administrator rights) and sets `CIRCT`. If that fails, Hunter runs without it, and `ROOT/arcilator.log` says why.
  `ARCILATOR=no` in `ROOT/settings` turns it off.
- Every fault goes back in. `cases/` and the small examples in `new/` and `done/` run once on every new VeloSim. An open failure that is gone moves
  to `done/` by itself, also while it waits for the shrinker, and one that comes back is reported. Where Verilator gets a case wrong, `cases/NAME.out` has the right
  output, checked by hand against the standard, and Verilator is not asked. One design of ten is a variation of such an example (`generator vary`): another width, sign,
  operator, constant or clock edge. Faults in variations of an open failure count as repeats.
- The testbenches of CDCForge, RISCue, Verilog-IP and the Star Wars port run once on every new VeloSim too, at `-O3`. `generator own` makes one file of
  each, from clones of their newest state. One that passed and fails later is reported as `again-NAME`.
- About one design of five runs on a model built with `-O3 -march=native`, as users build theirs, a few of these with g++ instead of clang. These
  builds took half of all the time when every other design had one. One of
  ten runs on a four-state model, and the others on quick builds.
- When Verilator refuses a design, Icarus is asked, and compared with if it runs it. An Icarus refusal proves nothing. slang only sorts refused
  designs into legal and illegal ones, because VeloSim's front end follows it. `status.txt` has the counts by who refuses, and the
  most common messages with a seed. Without slang (`SLANG` or `SLANG_HOME`) they say "not judged".
- `status.txt` also says how many of a thousand designs VeloSim gets wrong, for each version of it and for each kind of code, and the window has the
  first of these. A failure counts once the shrinker is done with it, repeats included. The first line of a design names its kinds of code. "New" are
  the faults that nobody had seen yet. After 20,000 designs the counts of the kinds are halved, so that a fault that is gone is forgotten.
- The front end is built as a native program too, and Hunter uses that one. For a small design it takes 0.2 s of a processor, and the usual build 3.4 s,
  nearly all of it to start .NET and compile the front end. What it writes is the same byte for byte.
- `first.txt` in a failure's folder, and `findings.md`, name the first signals that go wrong and when, from recordings of the small example on both
  sides. WaveForge's `wavediff --first` compares them. It has to be in `ROOT/wavediff`, with its `libwf_cpp.so`. Without it only the modules are named.
- `since.txt` in a failure's folder, and `findings.md`, say which merge brought it. `generator blame` builds older pairs of VeloSim and the front end for
  that, back to 120 merges, and keeps the builds in `ROOT/versions`.
- It runs at the lowest priority with six designs at once (`--jobs`), and with as many as there are processors (`--most`) when nobody has touched
  the keyboard or mouse for three minutes. Less when memory is short, and nothing below 10 GB of free disk. While a speed run or
  nightly holds its lock, or the test of a pull request the one of `~/velosim-pr/lock`, all that Hunter started is suspended: designs, the shrinker, the search
  for the merge and builds. So are trial copies, which also look at the pause file of the Hunter that always runs (`HUNTER_PAUSE`). "Paused" shows once nothing runs.
- Logs come from LogForge and stay below 8 MB. Designs that agree are only counted. Results are RailwayForge values: what a design printed,
  or the class of failure and its text.

### System function checks

Seeds ending in 16 and 26 use `generator SEED --with system-functions`.
Seeds ending in 20 use the same checks with a literal delay in picoseconds
and compare the four-state partner. Hunter compares the complete line with the C# generator's first-line answer,
then compares plain execution and the selected VeloSim partner. It skips
external simulator comparisons for these seeds. Normal startup still prepares
Verilator headers for other seeds. A mismatch is a `system check failed`
finding. Keep the whole reproducer so the input and answer stay together.

### Driver counts

Seeds ending in 30 generate four-state `$countdrivers` checks. The four-state
model is the primary model because a two-state comparison would lose X.
Endings in 36 check two-state drive enables and a VeloSim partner.
Both compare with counts calculated by the generator, skip external
simulators and keep the whole design on failure. The expected line starts
with DRIVERS4 or DRIVERS. See tools/RandomDesigns/README.md for its fields.

Hunter also replays these designs through flat VPI with the same expected
line. In the second build it defines `HUNTER_DRIVER_VPI`. The design
publishes commands and the host in `driver_host.cpp` forces and releases
the scalar bus. On `pair[1]` the same drivers run with alternating SV
and VPI forces. Hunter checks the bit, flag and counts against the
scalar replay and verifies that `pair[0]` remains one. The host also
forces `observed[2]` on an ordinary ascending wire, checks its consumer
against the source or the forced level, and verifies that `observed[1]`
still follows the source. At each report it compares the predicted
level with the preceding one and checks the count and value of
`cbValueChange` notifications on `observed[2]`. A second poll must be
quiet. The host returns 17 if registration fails, 18 for an incorrect
notification and 19 if removal fails. Hunter files these as `driver-vpi`.
The packed table replay resolves `table_bits[2][2]` by name and by
index tuple (exit 20), applies the same force (21), checks the SV
consumer against the predicted level (22) and checks that the opposite
row’s selected bit (23). It checks chained handles (24), forces and
releases that entire row (25), compares the row and its SV consumer
with the held pattern or inverted source (26), and checks every
unforced bit in the adjacent row (27). No Verilator run is needed.
Saved designs from before the command channel still run the SV check.
