# M10 repair order from original driver failures

Use [the 2,238-row queue](../verification/m10/repair-h.csv) with the
[H ledger](../verification/m10/python2238h.csv) and
[build and suite identity](../verification/m10/python2238h.json).
This is the last complete baseline at the start of Gate I. Preserve H.
Reconcile I first when available. Trace to VSIM-M10-QUAL-044 and
VSIM-M10-QUAL-052 through 054 for host and model timing.

**First implementation pair** — fix the two assume aborts and the
double evaluation of indexed updates. Both have direct evidence.
Then repair assertion action storage and establish the checker controls
below before broadening scheduling. Do not spend the next round adding
more clock syntax in isolation.

## What the results actually measure

| H outcome | Drivers | Partition |
|---|---:|---|
| Generation failed | 768 | 201 timing/process, 192 resolution, 121 randomization, 254 remaining |
| Adapter refused | 237 | 107 host options, 33 no-inline, 10 expected compile errors, 87 other |
| Native build failed | 15 | 1 missing NBA shadow signature, 14 other |
| Simulation failed | 245 | 84 got/expected, 147 remaining stop reports, 8 missing finish, 6 other |
| Expectation or driver failed | 47 | 45 line comparisons, 2 other checks |
| Driver failed | 76 | 40 file/glob/VCD diagnostics, 18 Exec, 18 other |
| Timed out | 4 | 2 generation, 1 native, 1 simulation |
| Skipped | 1 | t_array_pattern_enum, upstream clang condition |
| Driver accepted, no simulation | 59 | Audit compile-only intent or bypass |
| Driver accepted after simulation | 786 | 16 golden, 3 negative, 767 other |

**1,392 failed, 845 accepted, one skipped, zero certified.** Zero is
the number with completed qualification evidence. It says nothing about
how many computations were correct. No failed driver is counted twice.
The 45 queues record first observed obstacles, not proven causes or
projected gains. For example, the [94-driver clock replay](../verification/m10/oscillators.json)
advanced 14 past generation. Five then failed simulation, four lacked
driver artifacts, one failed native compilation and four gained raw
acceptance. Count each transition separately.

Reconstruct the queues from H drivers.jsonl in the run root and event
logs relative to test_regress. Join by id and kind. For generation use
the first nonblank diagnostic, checking aborts first. Timing includes
delay 88, fork including named 61, forever 21, event 20 and process::self
11. Resolution includes hierarchy 49, member 43, reference 40, target
22, select 25 and port 13. Randomization includes class methods 105,
free or std calls 12 and rand_mode 4. Remaining generation rows are
assume-abort 2, assertion 16, constructor 23, other-call 17, operator
19, elaboration 24, frontend 53 and other-generation 100. For simulation
search the final log for case-insensitive got.*exp on one line before
$stop and NO_FINISH. For driver and adapter queues use the error prefix
and rejected option. These are triage labels. A stop can be a valid
checker catching a wrong value. Never disable it.

## Ten reviewable work packages

Each package may need several pushes. Start with a failing minimal
case and the named original driver. Keep a passing neighbor and a
deliberately broken variant. Run all IDs in the affected queues before
promoting a group. Reclassify any newly visible blocker, retaining the
previous reason. An explicit unsupported result resolves a crash only.

1. **Stop compiler aborts and bound execution.** Both t_property_fail_1
   and t_property_sexpr terminate with invalid_argument because UHDM
   assume has no Else_stmt. The C++ elaborator lowerer at 458f7b4
   excludes only Cover before writing that field. Check the schema and
   preserve pass and fail actions across C++, Rust and C#.
   Test assert, assume, cover and restrict with legal and illegal action
   forms. Require no abort, correct action counts or a located rejection.
   Separately profile t_constraint_global_randmode_subobj and
   t_constraint_operators before solver changes, inspect t_gate_chained
   native expansion and distinguish t_flag_runtime_timeout_bad's expected
   runtime timeout from a harness kill. Keep all four original deadlines.
2. **Make indexed updates evaluate once.** H t_array_index_side.v line
   42 generates m_get_index() at both Vt.h lines 183 and 185. It writes
   61 instead of 51. Bind the receiver and index once in a resolved
   lvalue shared by read and write. Preserve pre/post return value,
   bounds and packed width. Test ++, -- and compound updates with call
   counters, out-of-range indices and nested selects. Require exactly
   one call and the upstream 51, 61, 71, 81 sequence. Inspect the 84
   value mismatches and 147 stops by first divergent operand, starting
   with array, arithmetic, class and net-resolution checks.
3. **Repair assertion actions and prove the oracle.** H t_assert_bang_in_seq
   uses undeclared n_s3_count_fail1. The clock replay also exposes
   t_property_disable_iff_held. In cpp_codegen.cpp collect assertion
   write sets before finalize_parts and emit gen_sva against finalized
   storage. Verify sampled values, disable, exactly one failure action,
   NBA visibility and intentional failure. For t_assert_comp compare
   timestamps, severity, source and scope against the golden file. H
   printed payloads and a finish marker while omitting diagnostic context.
   Replay all 15 native and 47 expectation failures. Track the other 14
   native cases by first clang diagnostic, including container conversions.
4. **Establish qualification credit independently.** Review the 19
   golden/negative successes first. Mutate an expected value, suppress
   an assertion and insert a premature finish in isolated fixtures.
   Require rejection for the intended reason. For the other 767 inspect
   executed driver branches, self-check reachability, final state and
   post-checks. Check all 59 no-run contracts and the clang skip.
   Record required flags, input.vc rescan and timing-check semantics,
   expected artifacts and diagnostics per contract. Audit silent
   generated constants and omitted UHDM nodes on exercised paths.
   Keep unproven contracts open even when the driver returns success.
5. **Implement suspension and resumption for 201 timing candidates.**
   Extend the existing precision calendar with per-process continuation
   state. Start with a delayed initial waiting on a periodic edge, then
   multiple waits, #0 inactive, NBA commit and combinational settling.
   Check t_array_event and t_assert_preponed_nba plus the 94 clock
   controls. Next add fork/join lifetimes, cancellation, forever and
   process handles. Compare ordered tick, region, signal and wake count
   traces against independent fixtures. Detect zero-time livelock.
   Keep genuine races inconclusive and test four-state edges separately.
6. **Unify resolution for 192 candidates.** Start with the clock replay
   of t_interface_nested_port, cycle 4 got 06 expected f8. Compare
   elaborated parameter W, expression width, instance path and aliased
   storage at every level before changing scheduling. Carry the same
   resolved type, dimensions, signedness and storage into reads, writes,
   $bits and method lookup. Test sibling instances with different W,
   indexed generate, modports and nested array members. Require agreement
   at elaboration, emitted C++ and runtime. Revisit all 27 interface
   and parameter gains listed in H if applicable to the change.
7. **Build randomization in layers for 121 candidates.** Separate rand
   from randc, seed/state replay, mode switches and callbacks. Implement
   free and method calls through one typed constraint representation.
   Start with t_constraint and t_randomize_rand_mode. Verify small domains
   exhaustively, including unsatisfiable inputs and unchanged state on
   failure. Then add ranges, distribution, solve order and array constraints
   with optional Z3 for satisfaction only. Independently check each model
   before committing values. Unsupported constraints must never return true.
8. **Recover real driver contracts.** Split the 107 host refusals by
   make_main, make_pli, make_top_shell, make_flags and save_time before
   choosing a host ABI. Inspect custom C++ and linked sources. Preserve
   requested orchestration and outputs. Exercise the 33 no-inline and 87
   other option cases with paired on/off controls. Verify the 10 compile
   negatives against diagnostic class and location. Route the 76 driver
   failures to actual coverage, VCD, generated-file or tool producers.
   Never synthesize an empty artifact or skip a Verilator-specific check.
9. **Close remaining frontend, expression and runtime families.** Split
   the 100 residual generation diagnostics by node and source span, then
   rank with the other remaining generation queues by distinct failing
   designs. Cover parser and elaboration parity, constructors, calls,
   operators and SVA. For simulation divergences compare the first wrong
   intermediate with an independent small-width reference and separate
   four-state truth tables. Exercise overflow, X/Z, signed shifts, wide
   operands, tri-state drivers and formatting. Require minimized evidence
   for every residual row. No generic fallback to zero.
10. **Reproduce and measure.** Require two fresh complete passes with
    all 2,238 contracts verified, no unresolved skips, crashes, timeouts
    or weakened checks, plus repository tests and negative controls.
    Compare two-state against pinned Verilator using identical designs,
    stimuli and checked outputs. Report compile and run time separately,
    peak memory, generated bytes and repeated throughput. Keep four-state
    correctness and performance separate. No speed claim from gate counts.

## Execution and stop rules

At each push record both SHAs, suite and adapter hashes, mode, command,
seed, red/green output, line and branch coverage scope, surviving mutants,
queue transitions and any lost controls. Apply frontend changes to all
three ports or track missing parity in an explicit issue. Reuse the
existing driver runner. H spent about 12,775 summed event seconds in
native compilation versus 219 in generation and 481 in simulation.
These overlap across workers. Use generation-only screens for feedback,
then run the actual drivers in fresh output directories for evidence.

Before the next full run, reconcile Gate I by identical ID and driver
hash against H. Investigate every loss before promotion. Reuse the H
queue for longitudinal comparisons and add the new first diagnostic
separately. If a slice advances generation without improving end-to-end
results, fix the newly exposed common blocker before expanding syntax.
Run a full gate after meaningful groups, never concurrently. Preserve
first attempts and report isolated retries separately.

## Gate K and independent clock deadlines

Use [K](../verification/m10/python2238k.csv) for current driver status.
At K, 29 compile logs mention oscillator restrictions or timed startup.
The [38-driver replay](../verification/m10/clock-calendar.json) includes
nine controls. Two newly accepted clock cases detect injected wrong NBAs.
The monitor case now reaches output comparison but still fails. Isolate
postponed output changes separately from process scheduling. Investigate
the remaining event controls and forever loops before generalizing static
startup slots. Mixed waits within one process need resumable state and
explicit region ordering. The current direct clock path shares one snapshot
and one commit for simultaneous startup and edge work. It does not establish
general delta-cycle ordering for cascaded events or race resolution.

## Gate L and postponed output

L is the current complete ledger. The focused monitor replay recovered
four output contracts, verified by byte comparison, including open.log.
See verification/m10/postponed-monitor.json. The display test still
disagrees on lexical block paths, module identity and real conversions.
Do not infer general formatting support from these four cases.

L compile logs containing an unsupported statement diagnostic include
85 drivers for fork_stmt, 49 for event_control and 31 for forever_stmt.
These sets overlap. Split fork children by suspension, join kind and
captured storage. Start with bounded independent children and a barrier
before resuming their parent. Require negatives for disabled children,
nested waits and join_any before expanding support. Preserve static
scheduling for designs without suspended processes.

## Gate M and child process controls

Gate M is complete. In the 85 fork failures plus five controls, plain
join alone gained zero drivers. The detached child replay gained three
simulations and one compile-only acceptance. See verification/m10/detached.json.
The remaining 81 still fail generation. Validate non-suspending compound
statements (including do loops), fork-local storage and clocked NBA-only
branches before adding a general cancellation scheduler. Use
t_fork_join_none_stmt, t_fork_initial and t_timing_fork_nba to distinguish
these cases. Check whether unsupported wait expressions are lowered as
NullStmt before broadening the subset. No general task lifetime support.
The consumer needs the frontend CMake target and freshly elaborated
trees. Old serialized graphs can silently omit child controls.

## Gate O native compiler profiles

The native compiler timed out on the same three cases as N. See
verification/m10/native-timeouts-o.json. Clang 19 completed a separate
t_stream3 profile under the same 90-second limit. GVN on eval_comb0
alone took 31.7 seconds. No complete profiles for the other two.
Do a bounded comparison using the existing parts_[k].comb list in
cpp_codegen.cpp. Keep whole items in topological order. Preserve the
force prelude and cyclic convergence loop in the caller. Compare generated
size, compiler wall time, outputs and runtime throughput on large and
small cases. Keep the original deadline and do not infer a speedup
from compilation alone.
