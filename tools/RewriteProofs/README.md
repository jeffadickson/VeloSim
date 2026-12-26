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
python3 -B tools/RewriteProofs/prove.py --four-state --table             # the same for values with x and z; also with random expressions
```

It writes one design per seed, takes the C++ that VeloSim makes of it, compiles that to LLVM's intermediate code, runs that code
on symbols instead of numbers, and asks Z3 for inputs that make an output differ from the standard's value. `expressions.py`
works out the standard's value (IEEE 1800-2023, clause 11) by itself and shares no code with VeloSim. Stores with a moving index
also have to stay inside their variable.

| Result | Meaning |
|---|---|
| proved | Right for all inputs |
| wrong | The report shows inputs, VeloSim's value and the standard's. The design is kept in the `--out` folder |
| prover differs | Z3 found inputs, but the model gives the right value with them. The scripts have a gap, not VeloSim |
| undecided | Z3 needed more than `--seconds`. Mostly products and quotients of wide values. This isn't a fault. `--patience 40` gives each of them 40 more seconds: it proves one bit after the other, then asks Bitwuzla |
| refused, not read | VeloSim refused the design, or the scripts can't follow its code |

It exits with 1 if anything is wrong. The same seed and options always give the same design, so `--first SEED --designs 1` repeats
one. Each wrong result is run again in the compiled model with the inputs that Z3 found. The standard's value can still be wrong in
`expressions.py` or `four_state.py`, so check that before calling a result a fault.

With `--four-state` each value is a pair of terms, as in the models: one for the bits, one that marks x and z. The proof covers one
round of the model's loop. Two rules follow VeloSim and Icarus, because the standard's text wasn't at hand: `c ? z : z` with an
unknown `c` stays z, and unary `+` leaves x and z bits alone.

`--constants` also writes functions with an `if`, a `case` and stores to parts, which the front end runs to get the value of a
parameter. Every bit of a variable is stored there before it is read: the front end starts variables of functions at 0, not at x.

It covers values of up to a few hundred bits in combinational logic. It doesn't cover clocks, order of events, functions of the
runtime that print or allocate, or what clang does after its intermediate code. It needs Linux, clang 19 and the .NET runtime of
the front end.

| File | Use |
|---|---|
| `prove.py` | Makes designs and proves them. `--help` lists the options |
| `expressions.py` | The rules of the standard as Z3 terms, and the writer of random expressions |
| `four_state.py` | The same rules for values with x and z |
| `llvm_ir.py` | Runs LLVM's intermediate code on Z3 terms |

A cast such as `9'(a + b)` works out `a + b` in 9 bits if that is wider than its own width. VeloSim, Verilator and Icarus agree on this.
