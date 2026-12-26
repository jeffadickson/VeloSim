# Proofs of the generated code

The generator rewrites expressions: it joins shifts, keeps small values in machine words, drops masks that aren't needed. These
scripts prove with [Z3](https://github.com/Z3Prover/z3) that the result is right for **every** value of the inputs, not only for
the values that a test happens to try.

```sh
pip install z3-solver bitwuzla    # Bitwuzla is needed only with --patience
export VFE=.../vfe-cs.dll READER=.../velosim_csharp_uhdm
python3 -B tools/RewriteProofs/prove.py --table                          # every operator at chosen pairs of widths and signs
python3 -B tools/RewriteProofs/prove.py --constants --designs 100        # constant expressions, which the front end works out
python3 -B tools/RewriteProofs/prove.py --first 1 --designs 40 --out bad # random expressions, wires, if, case and stores to parts
```

It writes one design per seed, takes the C++ that VeloSim makes of it, compiles that to LLVM's intermediate code, runs that code
on symbols instead of numbers, and asks Z3 for inputs that make an output differ from the standard's value. `expressions.py`
works out the standard's value (IEEE 1800-2023, clause 11) by itself and shares no code with VeloSim. Stores with a moving index
also have to stay inside their variable.

| Result | Meaning |
|---|---|
| proved | Right for all inputs |
| wrong | The report shows inputs, VeloSim's value and the standard's. The design is kept in the `--out` folder |
| undecided | Z3 needed more than `--seconds`. Mostly products and quotients of wide values. This isn't a fault. `--patience 40` gives each of them 40 more seconds: it proves one bit after the other, then asks Bitwuzla |
| refused, not read | VeloSim refused the design, or the scripts can't follow its code |

It exits with 1 if anything is wrong. The same seed and options always give the same design, so `--first SEED --designs 1` repeats
one. Before calling a result a fault, run the design with the reported inputs in a model: the scripts can be wrong too.

It covers two-state values of up to a few hundred bits in combinational logic. It doesn't cover four-state models, clocks, order of
events, functions of the runtime that print or allocate, or what clang does after its intermediate code. It needs Linux, clang 19
and the .NET runtime of the front end.

| File | Use |
|---|---|
| `prove.py` | Makes designs and proves them. `--help` lists the options |
| `expressions.py` | The rules of the standard as Z3 terms, and the writer of random expressions |
| `llvm_ir.py` | Runs LLVM's intermediate code on Z3 terms |

A cast such as `9'(a + b)` works out `a + b` in 9 bits if that is wider than its own width. VeloSim, Verilator and Icarus agree on this.
