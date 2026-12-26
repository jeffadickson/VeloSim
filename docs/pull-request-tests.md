# Tests before a merge

These have to pass before a pull request of VeloSim or velosim-frontend is merged:

| Test | What it covers |
|---|---|
| Release build | The C# front end, `velosim_cc`, the reader and the native compiler tests, with clang 19 |
| `Vfe.Tests` | The C# front end |
| `Vfe.FuzzTests`, `VFE_FUZZ_ITER=256` | The front end's properties, with the short count |
| `velosim_compiler_tests` | The native compiler |
| `velosim_contracts.py`, `host_contracts.py` | The Python adapter and host of the Verilator campaign |
| `compiler_csharp_packed` | Every probe of the C# path, from source to running model |

The Verilator campaign, UVM, native Windows and the longer fuzz run belong to the nightly.

## Asking for them

Jeff's PC runs them when a comment on the pull request has this as its first line:

```
/test
```

It tests what the merge would give: the branch merged into its base. If the other repository has an open pull request from a
branch with the same name, the two are tested together. Otherwise the other repository's main is used. More can follow on the
same line:

| Line | Effect |
|---|---|
| `/test with velosim-frontend#34` | Together with that pull request, whatever its branch is called (`VeloSim#12` from the other side) |
| `/test alone` | With the other repository's main, even if a branch there has the same name |
| `/test windows` | Also build and run ctest on native Windows |
| `/test drivers t_a t_b` | Also run these drivers of the Verilator campaign. They come last on the line. Drivers that only Verilator itself runs are left to the nightly |

## The result

The answer is a comment on the same pull request that starts with `PC tests:` and then says `passed`, what crashed or failed,
`not complete` or `not run`. It names the commits it tested, so a push after that needs a new `/test`. A test that also fails in
the newest nightly of main is only counted; a crash is always listed.

- One request runs at a time, within a few minutes of the comment. A newer request for the same pull request replaces one that
  still waits.
- A test takes from about half an hour to an hour and a half, depending on what else the PC is doing.
- From 10:45 PM to 7:05 AM (Los Angeles) nothing starts, because the PC is timing the speed run and running the nightly. Requests
  wait until then. They also wait while Hunter is paused.
- With conflicts there is nothing to test, and the answer says so.
- Branches of forks aren't tested. Nothing is ever merged or pushed.
