# Random designs

[Hunter](../Hunter/README.md) uses these scripts to test all the time.

Writes random SystemVerilog designs, runs each one on two simulators or on two of VeloSim's own models, and reports every
difference. The designs are legal, free of races and never read an unset value, so a difference is a fault in one of the two.

```sh
export VFE=.../vfe-cs READER=.../velosim_csharp_uhdm VERILATOR=.../bin/verilator
python3 -B tools/RandomDesigns/nightly.py --minutes 6 --out nightly         # new seeds each day, sorted by whose fault it is
python3 -B tools/RandomDesigns/run.py 1 500 --out found                    # against Verilator 5.050
python3 -B tools/RandomDesigns/run.py 1 500 --against trace,save,check,share,O3  # VeloSim's options against each other
python3 -B tools/RandomDesigns/run.py 1 500 --against four                 # four-state against two-state models
python3 -B tools/RandomDesigns/shrink.py found/s17.sv                      # a shorter design with the same difference
```

| File | Use |
|---|---|
| `gen.py SEED` | Prints one design (`--plain`: one that Icarus 12 can probably read). The same seed and size always give the same design |
| `run.py` | Compares many designs. It exits with 1 if one differs. `--help` lists the partners |
| `nightly.py` | Runs for a limited time, about 80 designs a minute on four processors. It prints each finding with its seed as VELOSIM (certain), VERILATOR (certain) or CHECK, counts refused designs, and writes `summary.txt`. It exits with 1 for VELOSIM or CHECK. To repeat one: `--first SEED --count 1` |
| `shrink.py` | Removes lines and parts of expressions while the difference stays |
| `c_functions.cpp` | The C functions that designs import |
| `sim.py` | Builds and runs the models. Its first lines list the environment variables |

It needs Linux, Python 3.9, clang 19, the .NET runtime of the front end and, except with `--against`, Verilator 5.050. The
shrinker always needs Verilator, to leave out designs with missing drivers. With four processors, 500 designs of the
default size take about 5 minutes against Verilator.

## Reading the results

- Verilator 5.050 refuses about 5% of the designs, and about 1% differ because of its own faults. Known ones: a narrow
  cast of a wide right shift, double shifts that are merged, and a signed right shift by at least the width. Check the standard for each difference.
- More known faults of Verilator 5.050: actions of assertions run before other processes read what they write at the same edge
  (the designs copy their counters at the other edge), `cover property` never runs its action, `get` of a mailbox misses
  logic that reads the variable, arguments of `push_back` are calculated with too few bits, and `'{default: ...}` is refused
  for some arrays of enumerations.
- A `force` on a signal of one instance sometimes reaches another instance of the module in Verilator 5.050. The generator forces
  only signals of the module that has one instance.
- An element of an unpacked array pattern, `'{signed >>> n, ...}`, is shifted as unsigned by Verilator 5.050 if the elements of the
  array are unsigned. A forced signal that is the index of a nonblocking store still has its old value there.
- Initial blocks may write one signal together, but at time 0 each writes other parts of it.
- Some registers have no start value. Both simulators start them with 0 here, so they are not a difference in two-state models.
- An inverted clock behind a gated or another inverted clock may count an edge at time 0. The standard leaves that open, and
  the generator avoids it.
- Verilator takes a packed array of a signed named type for signed, although the array as a whole is unsigned (IEEE 1800-2023
  7.4.1). `{p.a, p.b} = {p.b, p.a}` on interface variables gives both the same value there. The generator leaves both out, unless
  `gen.py` gets `--known-faults`.
- Four-state models refuse many designs with arrays or records. That is a clear error and not a difference.
- Legal differences at time 0 between two-state and four-state models, which `gen.py --four` avoids: a falling clock edge from x to 0,
  and `always @(a)` or `always @*` blocks, which don't run until something changes.
