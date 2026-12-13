# M10 checkpoint

[Fixed results](../verification/m10/fixed-results.json) pairs 232b6fe
with b1fbb4a. Release passed 17 CTests and 106 frontend tests.
A 20,000-run two-model fuzzer detected no mismatch. Two mutants
were detected on a six-byte input. Of 758 sources, 616 generated
and 142 were rejected. The three new rejections had all stopped on
the prior host. The scoped lifetime and class clone probes now
reach their markers. No historical credit is assigned.

[Function containers](../verification/m10/function-containers.json)
pairs 8e7e162 with 576ed0e. [Sequence effects](../verification/m10/sequence-effects.json)
pairs 068a356 with cd61573. Both passed 17 native tests, respectively
103 and 104 C++ frontend tests and retained all 46 directed verdicts.
Generation moved from 618 to 620 then 619 of 758. The newly rejected
queue method had been silently skipped. All 1,112 historical dispositions
remain unknown.

The [automatic map checkpoint](../verification/m10/assoc-auto.json)
pairs 570aca2 with frontend 843c222. The release pair passed 17/17
native CTests and 101/101 C++ frontend tests. The 46 directed
verdicts matched the baseline. A 20,000-run clocked libFuzzer
campaign with ASan and UBSan found no discrepancy. The empty map
lifetime disagrees with Verilator 5.020 in the module-control variant.

The 758-case screen generated 618 and rejected 140. Two outcomes
changed. t_assoc_wildcard_method generated and stopped at line 31
on formatting. t_func_automatic_clear now rejects map-returning
initializers. Its previous model stopped at line 107 on queue size.
No historical qualification credit was awarded. The 1,112 original
test contracts remain unavailable.

The [index reduction checkpoint](../verification/m10/array-index.json)
pairs VeloSim 2823201 with frontend acd100c. It passed 17/17 native
tests and 100/100 C++ frontend tests. All 46 probe verdicts and 758
generation outcomes matched the prior pair. The generation screen
has 618 generated and 140 rejected, with no historical credit.
The independent 1,112-test Milestone 10 gate remains unverified.

Queue, dynamic array and integral map reduction results now agree
with the directed Verilator 5.020 output. Two 20,000-run libFuzzer
campaigns used the same seed. The clocked harness checked each step
against independent sums. See m10-qualification.md to reproduce.

For two million checked cycles, the ratio of median Verilator 5.020
to VeloSim simulation time was 17.46 for feedback and 3.94 for the
RAM pipeline. Running the reference first gave 12.99 and 3.43.
Each order used five pairs on a shared host. These are two small
two-state workloads. Other jobs ran during the measurements and the
build timings are separate. No overall simulator ranking follows.

The [static initializer checkpoint](../verification/m10/assoc-init.json)
pairs 5b0bc29 and acd100c. The optimized pair passed 17/17 CTests
and 100/100 frontend C++ tests. The 46 directed outcomes match
the stored baseline, including nine other failures, one infrastructure
failure and two reference disagreements. All 14 focused models exited
zero. The separate 758-input screen generated 618 and rejected 140.
Both t_assoc and t_assoc_wildcard now finish. Automatic initialization
in t_assoc_wildcard_method is explicitly rejected and the old model
also failed on wildcard formatting. No historical pass count is known.

Previous [ordered key evidence](../verification/m10/assoc-index.json)
retains the 240-second timeout and earlier wildcard rejection.

[Two-state termination evidence](../verification/m10/host-exit.json)
pairs c1a813d with e0d0316. The serial and threaded host checks passed.
CTest passed 15 of 16. compiler_binary timed out twice at 240 seconds.
The unchanged script completed separately in 279 seconds. The 758
generation outcomes were unchanged. Direct exit calls disappeared
from 495 generated model headers. This gives no upstream pass credit.

[Task diagnostics and termination](../verification/m10/diagnostics.json)
pair 88fb06d and e0d0316. Four-state compatibility output now includes
failure text and location. Clocked termination returns to the host.
The seven directed four-state cases passed on this pair. The earlier
[46-case replay](../verification/m10/lazy-replay.json) completed on
2a5dbfa with all input hashes and verdicts unchanged. Neither run
establishes historical suite credit.

[Short-circuit evidence](../verification/m10/lazy-logic.json) pairs
2a5dbfa with e0d0316. The four-state backend now skips unselected calls.
All 256 vector rows and 1,024 seeded nested rows matched Icarus 12.0.
Verilator 5.020 agreed on six known-value steps in both modes.
Four of five upstream two-state probes reached their checks. Nested
associative/dynamic storage failed generation. No M10 credit assigned.

The [four-state display checkpoint](../verification/m10/xz-output.json)
uses 55f1038 and e0d0316. Two 256-row finite sweeps matched Icarus 12.0.
Function side effects were outside those sweeps. The separate short-circuit
probe exposed eager evaluation, with ten calls instead of six.

The [map comparison checkpoint](../verification/m10/map-equality.json)
pairs f7f4937 with e0d0316. Generation stayed at 619 of 758.
t_assoc_compare now executes its checks successfully. Two of seven
associative replays completed and five remain failing.

The [associative traversal checkpoint](../verification/m10/associative.json)
pairs b912799 with 447e032. The 758-input generation screen now has 619
generated and 139 rejected. Of seven focused associative cases, one
completed, five failed during execution and one was rejected. No new
credit for the original 1,112.

The [interface checkpoint](../verification/m10/interfaces.json) pairs
VeloSim e57c536 with frontend 2f757da. All three formerly blocked
interface inputs now execute. The 758-input generation replay yielded
617 generated and 141 rejected. All 14 focused release models exited
zero. The original suite remains unverified.

The [constructor checkpoint](../verification/m10/constructor.json)
restores t_class_new_typed. Of 758 replayed inputs, 614 generated and 144
were rejected. The three remaining blocked crashes involve interfaces.
All counts here are diagnostic and separate from the historical 1,112.

The earlier [generation follow-up](../verification/m10/generation-replay.csv)
covers the 758 attempted inputs. Unresolved methods and unavailable
implicit class conversions now fail during generation. Four known crashes
are blocked before execution. The affected semantics are still missing.

The [paired compiler and frontend checkpoint](../verification/m10/paired-release.json)
supersedes the build references below. Milestone 10 remains open. The
[release screen](m10-upstream.md) accounts for 4,068 driver files in
v5.050. It does not recover the original 1,112-case list.

| Completion phase | Evidence and outstanding gate |
|---|---|
| 1. Acceptance integrity | Wrong artifact, phase and exit controls reject bad records. Audit remaining silent fallbacks. |
| 2. Upstream suite | All driver IDs recorded, 758 diagnostic attempts. Custom adapters and original contracts missing. |
| 3. Resolution | Shared class storage for assignments and copy-out. Unified typed expressions incomplete. |
| 4. Arithmetic | Signed limits and 129-bit counting tested. Width and conversion families remain. |
| 5. Hierarchy | Nested class identities preserved in C++. Interface inheritance and port parity open. |
| 6. Scheduling | Acyclic live forces and startup tests pass. Dynamic timing and two force disagreements open. |
| 7. Four-state | Four-symbol counting verified on 4,096 vectors. Broader operators and processes open. |
| 8. Verification features | Six prior class crashes now reach markers. Four unsupported paths and constrained randomization open. |
| 9. Performance | Checked feedback and RAM pipeline measurements only. Expand design mix and reference versions. |
| 10. Release | No historical qualification credit. Two full clean reproductions still required. |

## Earlier compatibility checkpoint

The [ten compatibility steps](m10-compatibility.md) completed on the
[paired revisions](../verification/m10/compat-checkpoint.json). All 14
CTests passed. The 46 directed outcomes were unchanged, including two
unresolved reference disagreements. The two-state feedback measurement
does not establish performance on larger designs or four-state coverage.

Milestone 10 is open. The historical r56 claims are 593 first-run passes
and 595 after two retries. No exact eligible revision or identities were
recovered. All 1112 original results remain unverified. The current clean
upstream rate, failure distribution and retry stability are unknown.

The [upstream recovery report](m10-upstream.md) identifies two complete
candidate releases, with 84 historical mentions screened separately from
the directed runs. None of these examples receives upstream credit.

The [compatibility manifest](../verification/m10/checkpoint.json) identifies
the builds. [Comparison](../verification/m10/comparison.csv) covers 40
independent contracts per batch, including deliberate controls.

| Checkpoint | Positive matches | Expected negatives | Other mismatches | Timeout |
|---|---:|---:|---:|---:|
| r56 private rebuild with cstring include flag | 12 | 6 | 21 | 1 |
| r1 intermediate build | 16 | 7 | 16 | 1 |
| r2 clean build 6faf777 | 17 | 9 | 13 | 1 |
| r3 paired compiler bf5926b | 18 | 9 | 12 | 1 |
| r4 intermediate startup | 20 | 9 | 10 | 1 |
| r5 source time 6fd6653 | 20 | 9 | 10 | 1 |
| r6 pending bits 3169831 | 20 | 9 | 10 | 1 |
| r7 timed force e27c8ab | 21 | 9 | 9 | 1 |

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

## Timed startup

The table keeps its original 40 cases. In r6 seven unsupported operations
remain and four deliberate controls still detect failure, including one
timeout. The gains are delay_zero and nba. Three additional probes bring
the total to 43. See [attempts](../verification/m10/timing-attempts.jsonl)
and [fingerprints](../verification/m10/timing-inventory.json).

The regions probe matched Icarus in r4. At 10ns/100ps r4 printed 2000 for
both source units and ticks. Versions r5 and r6 correctly printed 2 and 200.
In mixed_nba, r5 committed 12 and 175 instead of 42 and 165. Version r6
matched both observations. The byte sweep checked all 65536 mask and input
pairs. The first mutation attempt targeted an absent field and changed no
code. Mutating the actual pending mask to subtract detected a mismatch at
mask 1, data 2, expected 3, actual 1.

All nine Release CTests and 42 qualification tests passed. Coverlet measured
186/274 lines and 165/264 branches in the qualification assembly. The r6
compiler tests passed ASan and UBSan. LLVM reported 70.76% line and 52.18%
branch coverage of cpp_codegen.cpp, 37.67% and 38.25% of the four-state
include. These runs exclude frontend coverage and generated-model coverage.
No new fuzz or Stryker campaign ran for the timing changes. StrictDoc
exported VSIM-M10-QUAL-005 as draft.

## Live force and reference checks

At r6 the compiler rejected force_dynamic and force_rebind as unsupported
timed force. At r7 both matched Icarus. Across [46 probes](../verification/m10/force-attempts.jsonl)
there were 25 positive matches, nine expected negatives, six unsupported,
four detected controls and two disputed results. The [inventory](../verification/m10/force-inventory.json)
identifies the checked batches. All 43 prior inputs retained their source hashes.

The first runner recorded a primary match for force_replace before running
the reference. The updated runner withheld credit on replay in a fresh
directory. VeloSim printed constant=99 and Icarus printed constant=77.
Verilator 5.020 stopped on INITIALDLY for the longer test. After removing
the NBA and unrelated operations, force_min returned 99, 77 and 0 for
VeloSim, Icarus and Verilator respectively. Direct replacement is unresolved.

The host sweep passed all 65536 source and driver combinations. Disabling
the generated variable binding exposed source 1, driver 0, observed net 1
and held value 0 instead of 1. Release CTests passed 9/9. Compiler unit
tests passed ASan and UBSan. LLVM measured 70.89% lines and 52.50% branches
for cpp_codegen.cpp. The 45 qualification tests passed with Coverlet
213/304 lines and 197/304 branches. No new frontend coverage, generated
model coverage, fuzz campaign or Stryker run. StrictDoc exported the two
new draft requirements. No upstream count is inferred.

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
