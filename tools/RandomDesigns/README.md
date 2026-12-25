# Random designs

Writes random SystemVerilog designs, runs each one on two simulators or on two of VeloSim's own models, and reports every
difference. The designs are legal, free of races and never read an unset value, so a difference is a fault in one of the two.

```sh
export VFE=.../vfe-cs READER=.../velosim_csharp_uhdm VERILATOR=.../bin/verilator
python3 -B tools/RandomDesigns/run.py 1 500 --out found                    # against Verilator 5.050
python3 -B tools/RandomDesigns/run.py 1 500 --against trace,save,check,O3  # VeloSim's options against each other
python3 -B tools/RandomDesigns/run.py 1 500 --against four                 # four-state against two-state models
python3 -B tools/RandomDesigns/shrink.py found/s17.sv                      # a shorter design with the same difference
```

| File | Use |
|---|---|
| `gen.py SEED` | Prints one design. The same seed and size always give the same design |
| `run.py` | Compares many designs. It exits with 1 if one differs. `--help` lists the partners |
| `shrink.py` | Removes lines and parts of expressions while the difference stays |
| `sim.py` | Builds and runs the models. Its first lines list the environment variables |

It needs Linux, Python 3.9, clang 19, the .NET runtime of the front end and, except with `--against`, Verilator 5.050. The
shrinker always needs Verilator, to leave out designs with missing drivers. With four processors, 500 designs of the
default size take about 5 minutes against Verilator.

## Reading the results

- Verilator 5.050 refuses about 5% of the designs, and about 1% differ because of its own faults. Known ones: a narrow
  cast of a wide right shift, double shifts that are merged, `%` on a packed array of a signed named type (the array as a whole
  is unsigned, IEEE 1800-2023 7.4.1), and a signed right shift by at least the width. Check the standard for each difference.
- Four-state models refuse many designs with arrays or records. That is a clear error and not a difference.
- Legal differences at time 0 between two-state and four-state models, which `gen.py --four` avoids: a falling clock edge from x to 0,
  and `always @(a)` or `always @*` blocks, which don't run until something changes.
