# Continue M10

Start with [the automatic map manifest](../verification/m10/assoc-auto.json)
using 570aca2 and frontend 843c222. Rebuild in an independent directory
as in m10-qualification.md. The previous [reduction manifest](../verification/m10/array-index.json)
used 2823201 and acd100c. Keep upstream results separate from the
historical suite. [Frontend issue 9](https://github.com/jeffadickson/velosim-frontend/issues/9)
tracks automatic lifetime metadata in C# and Rust.

Previous [static initializer manifest](../verification/m10/assoc-init.json).
VeloSim 5b0bc29 and frontend acd100c are the tested implementation.
The automatic lifetime rejection in that checkpoint was superseded
by behavioral and escape checks in 570aca2. Preserve local changes. Read
[the index replay](../verification/m10/assoc-index.json) and
[the wildcard replay](../verification/m10/assoc-wildcard.json).
All 17 native CTests and 100 C++ frontend tests passed on this pair.
Older evidence follows.

Start with [two-state host evidence](../verification/m10/host-exit.json)
using c1a813d and e0d0316. Previous [four-state failure evidence](../verification/m10/diagnostics.json)
using 88fb06d and e0d0316. The [completed prior replay](../verification/m10/lazy-replay.json)
has 46 unchanged verdicts. Previous [short-circuit evidence](../verification/m10/lazy-logic.json)
using 2a5dbfa and e0d0316. The previous [numeric display evidence](../verification/m10/xz-output.json)
used 55f1038 and e0d0316. Prior [map evidence](../verification/m10/map-equality.json).
Pair f7f4937 with e0d0316. Previous [associative evidence](../verification/m10/associative.json).
Use b912799 with 447e032 and re-elaborate negative selects.
Prior [interface evidence](../verification/m10/interfaces.json) follows.
The earlier interface pair was e57c536 with 2f757da.
The [constructor checkpoint](../verification/m10/constructor.json) precedes this.
The earlier guard commit follows the
[paired release evidence](../verification/m10/paired-release.json).
The [generation follow-up](../verification/m10/generation-replay.csv)
uses the same frontend with stricter code generation. Its rows measure
generation only. Do not combine them with the earlier runtime counts.
For baseline reproduction use [paired release evidence](../verification/m10/paired-release.json)
and the [diagnostic baseline](m10-upstream.md). Compiler adeb51e and C++
frontend f0b12f7 are the tested sources. The release screen predates the
fixes. Preserve the 4,068 rows as first attempts. For each focused rerun,
use a fresh directory, copy the pinned same-name .v as input.v and invoke
the exact two-state screen steps from Upstream.cs with --verilator-compat.
Retain generated headers and run the sanitizer procedure in m10-qualification.md.

Immediate work in priority order

1. Start with t_assoc_wildcard_method line 31. The line 23 declaration
   now generates. The first printed pattern uses numeric hex keys
   where quoted strings are expected. Preserve cross-width wildcard
   equality when recovering presentation metadata. Test string and
   numeric key aliases, overwrite and delete. Check struct iterators
   separately. Keep the delay and NBA lifetime rejections until
   scheduling supports them.
   t_assoc and t_assoc_wildcard now exit zero on the screen host.
   For t_func_automatic_clear isolate the stale queue at line 107
   and map-returning calls at lines 136 and 141 in separate probes.
   A successful generation alone previously hid the failure.
   Recheck signed key order with another reference before counting
   the differential result.
   Resume t_math_shortcircuit_dynsel with the nested map work. Preserve
   unsupported diagnostics for unimplemented conversions and separate
   two-state data from explicit four-state runs. Retain the map suite.
   [Frontend issue 3](https://github.com/jeffadickson/velosim-frontend/issues/3)
   tracks missing interface class elaboration in C# and Rust.
2. Repeat the 14 paired cases, 46 directed cases and integrated suites
   after corrections. Recheck the full release screen on major changes.
   Use [frontend issue 1](https://github.com/jeffadickson/velosim-frontend/issues/1)
   for deferred C# and Rust nested inheritance parity.
3. Preserve earlier [compatibility](m10-compatibility.md) and
   [force chain](../verification/m10/force-chain.json) evidence. The
   feedback and RAM pipeline benchmarks cover two specific workloads.
   Add wide data and sparse events, and repeat with newer Verilator.
   Keep four-state fidelity separate from two-state throughput.

Resume the two codex/m10-completion branches. Verify remote tips, local
status and the compatibility manifest. Preserve all other checkouts and
the r53 audit. Read the frontend AGENTS.md for three-port parity.

1. Follow m10-qualification.md in a fresh build. Start with 17 native
   CTests and 46 directed probes. Keep both simulation modes explicit.
2. Prioritize independent semantic tests and negative controls. Use
   [upstream examples](m10-upstream.md) for focused comparisons. The two
   math stops were explained by differing default scales. The original
   eligibility list lived on another computer. Recover it if available.
   Capture first and retry records separately. Never assign upstream IDs
   from the aggregate tally. Keep building directed coverage while blocked.
3. Resolve the force_min disagreement with an independent language review
   and additional reference. Keep both disputed tests excluded. Check
   fan-out and longer chains beyond the two-link NBA case.
   Extend the static startup schedule to dynamic process
   frames only with guards for unsupported suspension points. Reuse the
   old scheduler only after a checked adapter experiment. The older local
   branch is available as refs/remotes/local-preserved/procedural-types-arrays
   in the original independent development clone. See m10-architecture.md.
4. Exercise delay_zero, nba and force_dynamic before accepting any timing
   change. Preserve the unsupported guard for remaining paths. Address the
   structural API, class context and non-startup termination gaps. Preserve
   random constraints in all frontend ports before implementing selection.
5. Keep the benchmark path separate from semantic acceptance. Measure
   clustered and sparse clocks, cancellations and real occupancy. Record
   paired source hashes, focused red/green outcomes and full-suite limits.

The first development run used private WSL directories. Baseline and r1
used the audit DLL and r2/r3 used the development DLL. The independent
raw batches were checked before rebuilding each compiler. Compact records
retain fingerprints, terminal output and timing. The r1 binary is identified
by hash only. Rebuild from committed r2 or r3 sources for fresh verification.
