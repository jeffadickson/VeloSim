# M10 checkpoint

Milestone 10 is open. The historical r56 claims are 593 first-run passes
and 595 after two retries. No exact eligible revision or identities were
recovered. All 1112 original results remain unverified. The current clean
upstream rate, failure distribution and retry stability are unknown.

The [compatibility manifest](../verification/m10/checkpoint.json) identifies
the builds. [Comparison](../verification/m10/comparison.csv) covers 40
independent contracts per batch, including deliberate controls.

| Checkpoint | Positive matches | Expected negatives | Other mismatches | Timeout |
|---|---:|---:|---:|---:|
| r56 private rebuild with cstring include flag | 12 | 6 | 21 | 1 |
| r1 intermediate build | 16 | 7 | 16 | 1 |
| r2 clean build 6faf777 | 17 | 9 | 13 | 1 |
| r3 paired compiler bf5926b | 18 | 9 | 12 | 1 |

In r3, nine mismatches are explicit unsupported diagnostics. The other
three and the timeout are deliberate controls. The controls caught bad
arithmetic, an unfinished run, an unsupported forever statement and an
actual loop after PASS. The earlier random replay match was vacuous.
Rejecting it removes one apparent pass. Unknown tasks now fail generation
and remain outside the expected runtime contract.

The team can reproduce the [qualification procedure](m10-qualification.md)
and review [causes](m10-root-causes.md), [design](m10-architecture.md),
[open limits](m10-known-limitations.md) and [handoff](m10-next-session.md).
F07 now passes in r3 after all three frontend ports preserved the declared
member type. The paired C++ driver printed `a=5 b=-2 bits=4`.

## Two-state performance sample

Clang 19.1.1 -O3, loop and SLP vectorization enabled, single worker,
2 million checked cycles per trial, five trials per simulator. Median
simulation times were 9.041 ms for VeloSim and 141.535 ms for packaged
Verilator 5.020-1. Every trial ended at 3ff86aa5. The 5368-byte VeloSim
model header excludes runtime headers. On this run parsing took 0.867 ms,
elaboration 0.160 ms and generation 0.179 ms. Native build wall times were
4.34 and 22.65 seconds respectively. See the feedback files under
verification/m10. The benchmark measures one tiny synchronous recurrence.
It does not demonstrate general performance superiority.
