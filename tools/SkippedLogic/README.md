# Is any needed logic skipped?

A model runs only the logic whose inputs changed. If the generator forgot one input, an output would keep an old value, and only in
the rare case where nothing else woke that logic. Random tests rarely meet such a case, so this is proved in two steps:

1. [formal/dafny/SkippedLogic.dfy](../../formal/dafny/SkippedLogic.dfy) proves for every design and every input that skipping gives
   the same state as running everything, if the model keeps a few rules.
2. `check.py` reads a generated model and checks those rules for each variable and each group of logic in it.

```sh
velosim_csharp_uhdm design.uhdm Vt.h --settle-reads --self-driven
python3 -B tools/SkippedLogic/check.py Vt.h
```

| Finding | The rule it breaks |
|---|---|
| reader not marked | Logic that changes a variable wakes all logic that reads it. A comparison may be missing if the variable changes only together with others that are compared |
| reader before writer | Logic runs after the logic that makes its inputs, unless both are in a loop that repeats |
| several writers | A bit has one writer |
| change from outside not marked | A register, or a variable that a process or a clock changes, wakes its readers too |

It covers the settled logic and the clocked processes that run only after a change. It exits with 1 if there is a finding, and takes
up to 30 seconds for the largest benchmark designs. A small model may run all its logic every time: then there is nothing to check.

"From outside" is every function that isn't settled logic. Such a store is fine if the function, or each one that calls it, marks the
readers or runs everything afterwards. What only the constructor calls is fine too, because everything runs at its end. If several
groups store into one variable, the script works out the bits or elements of each, also in loops with fixed bounds.

After changing the script, check that it still finds gaps: remove single bits from the marks of good models
(`_run[0] |= _new & 0x7ULL`), and compare what the old and the new script say.

A finding isn't always a fault. The script reads the C++ as text, so a new form of generated code can confuse it: look at the lines
first, then write a small design in which only that input changes. It found that `$display`, `assert` and `unique case` in a divided
`always_comb` block reported too late (`csharp_shownblocks.sv`).

It doesn't check the order of processes, the plain version of the settled logic, which goes by causes alone (the proof covers it, given
`SoundCauses`), or whether each group computes the right value ([tools/RewriteProofs](../RewriteProofs/README.md) does that for
expressions). Models built with `-DVELOSIM_CHECK_SETTLE` check the same thing while they run, but only for what the program does.
