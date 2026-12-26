# Hunter

Tests VeloSim with random designs all the time and writes down only new failures. The designs come from
[tools/RandomDesigns](../RandomDesigns/README.md).

```sh
tools/Hunter/hunter.sh            # all the time
tools/Hunter/hunter.sh --count 100   # this many
```

`hunter.sh` needs what tools/RandomDesigns needs, Icarus and GitHub access. It fetches and builds the newest main and runs
`hunter.cpp`, except between 11:40 PM and 7:00 AM. It keeps clones, builds and scratch files in `ROOT` (`~/velosim-random`) and results in
`OUT` (`/mnt/j/dev/hunter`). A stop loses nothing: the next start goes on with the next seed.

`hunter.ps1` is a window for Windows that starts Hunter if it does not run and shows what it does, with keys to pause, resume and stop.
Closing it leaves Hunter running. `hunter.sh` copies it to `OUT`, and `powershell -File J:\dev\hunter\hunter.ps1 -Install` makes both start at
sign-in (`-Uninstall` undoes that). Without the window, `touch OUT/stop` stops Hunter, and it starts nothing new while `OUT/pause` exists.

- `findings.md` has the new failures with seed and small example, and is the only file to read. `status.txt` has the counts.
- A failure is tried twice, then shrunk. Where VeloSim and Verilator differ, Verilator without its optimizer and Icarus decide, if they can.
  Icarus 12 can read hardly any other design (no unpacked structures, no `inside`), so there it mostly helps with the small examples.
- A difference that these two put on Verilator is only counted. So is a repeat: the same message or the same small example, apart from numbers.
  `log/` lists every one with its seed and the reason, so a wrong decision can be found.
- To silence a fault that Verilator is known to have, add a line to `known.txt`: `verilator`, a tab, a regular expression for the small
  example, a tab, the reason. When a failure is dealt with, move its folder from `new/` to `done/`.
- Two of ten designs are plain (`generator --plain`), so that Icarus can run about two thirds of them. It is compared even where VeloSim and Verilator
  agree, because both can be wrong. Icarus 12 is wrong by itself in about 1 of 20, so for now these are only counted and logged ("Icarus is alone").
- Every fault goes back in. `cases/` and the small examples in `new/` and `done/` run once on every new VeloSim. An open failure that is gone moves
  to `done/` by itself, and one that comes back is reported. Where Verilator gets a case wrong, `cases/NAME.out` has the right
  output, checked by hand against the standard, and Verilator is not asked. One design of ten is a variation of such an example (`generator vary`): another width, sign,
  operator, constant or clock edge. Faults in variations of an open failure count as repeats.
- The testbenches of CDCForge, RISCue, Verilog-IP and the Star Wars port run once on every new VeloSim too, at `-O3`. `generator own` makes one file of
  each, from clones of their newest state. One that passed and fails later is reported as `again-NAME`.
- About half of the designs run on a model built with `-O3 -march=native`, as users build theirs, a few of these with g++ instead of clang. One of
  ten runs on a four-state model, and the others on quick builds.
- When Verilator refuses a design, Icarus is asked, and compared with if it runs it. An Icarus refusal proves nothing. slang only sorts refused
  designs into legal and illegal ones, because VeloSim's front end follows it. `status.txt` has the counts by who refuses, and the
  most common messages with a seed. Without slang (`SLANG` or `SLANG_HOME`) they say "not judged".
- `since.txt` in a failure's folder, and `findings.md`, say which merge brought it. `generator blame` builds older pairs of VeloSim and the front end for
  that, back to 120 merges, and keeps the builds in `ROOT/versions`.
- It runs at the lowest priority with six designs at once (`--jobs`), and with as many as there are processors (`--most`) when nobody has touched
  the keyboard or mouse for three minutes. Less when memory is short, and nothing below 10 GB of free disk. It waits while a speed run or nightly
  holds its lock, and goes down to two while something holds an `flock` on `~/velosim-pr/lock`, which is for tests of pull requests.
- Logs come from LogForge and stay below 8 MB. Designs that agree are only counted. Results are RailwayForge values: what a design printed,
  or the class of failure and its text.
