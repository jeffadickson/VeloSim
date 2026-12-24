# M10 checkpoint

## Inventory X Clean Archive (`QUAL-397`, December 19, 2026)

Clean 16-shard C# Inventory X (`cs2238x514`, `3,690 s`, `reconcile.exit=0`, `compare.exit=0`, `identicalIdsAndHashes=2238`, `0` forced/timeouts/signals) at `VeloSim` `ffa354a9cc8425e94894fb299902e64931c41115` (`build452`) + C# frontend `e6ba71f30a2dcb32b8bd5296cb6910cdf7d743e2` (`pin514`, `VFE-M10-INTERVAL-234`): **`1,450/2,238` `driver_ok`** (`+66` net vs Inventory W `1,384`, `+281` vs V, `+350` vs T), **`1,381`** accepted simulations (`1,326` other, `51` golden [`+9`], `4` negative; `+68` new, `3` lost), **`69`** `no-simulation` (`65` compile-only, `3` lint, `1` diagnostic), `1` skip (`t_array_pattern_enum`), `787` failures (`534` unsupported, `118` simulate [`-37`], `104` generate [`-1`], `21` driver [`+1`], `8` expectation [`-9`], `1` elaborate [`-14`, `t_randsequence_svtests`], `1` native [`-6`, `t_func_public`]). Only `3` losses vs W — exclusively documented IEEE 1800 / 2-state exclusions (`t_select_plus`, `t_tri_eqcase_input`, `t_tri_root_ref`); `0/68` newly passing positive sims missing `All Finished`; `4/7` of W's early-termination drivers fixed; `rand|constr` `159/165` (`historical117` `111/117`, `0` lost); `velosim_reach.py` `68/68` (`51` `observed` with `51/51` `output_match=true`, `437` positive hits, `11` zero hits, `21` `null`, `0` `unverified`). Archived in `verification/m10/csharp-inventory-x.{json,tsv}` (TSV LF SHA-256 `67707dc82b7a4c1978cd90217bea71b0e1a8a29aadcd8d8e24fbffb3c70289a2`).

## Wave 233 Focused Checkpoint (`QUAL-396`, December 18, 2026)

Paired frontend `e6ba71f30a2dcb32b8bd5296cb6910cdf7d743e2` (`VFE-M10-INTERVAL-234`, `pin514` `.NET SDK 11.0.101`: `364/364` `Vfe.Tests`, `233/233` `Vfe.FuzzTests` at `VFE_FUZZ_ITER=256`, `28 s`, issue #58 comment `7859193430`) with `build452` Clang 19.1.1 Release (`velosim_csharp_uhdm` `5881432748efd9835df6be41c32aa946b754d1923e5b8ebdef2fe3e275f3fee4`, `velosim_cc` `44fc689676e104359c5573678767fdbf4ccc91c4a5c88c1ca4f92e38ce0863e4`, `velosim_verilated.hpp` `8f92556a3b1edb60af874ed86d67c9a2d2f058703888bd2db4936c39dc14c4ea`). Verified `59/59` fast CTests (`363.82 s`, including `compiler_codegen` W233-1..8), `41/41` `velosim_contracts.py` (`1.190 s`), `3/3` `host_contracts.py` (`14.649 s`), and focused Wave 233 Verilator v5.050 batch `cs514w233` (`36/36` `driver_ok`: `15/15` fixes + `2/2` clocking + `19/19` controls, `0` failed, `0` forced, `missing_fin=0`, including `t_bitsel_struct2`, `t_virtual_interface_member_trigger_real`, `t_clocking_inout`, and `t_clocking_react`). See `verification/m10/csharp-wave233.json`. Clean 2,238-driver Inventory X (`cs2238x514`) runs next.

## Wave 232 Focused Checkpoint (`QUAL-395`, December 18, 2026)

Paired frontend `5ce7415fb46b8e3c0b5cdd18cce952178d61e927` (`VFE-M10-INTERVAL-233`, `pin513` `.NET SDK 11.0.101`: `360/360` `Vfe.Tests`, `233/233` `Vfe.FuzzTests` at `VFE_FUZZ_ITER=256`, issue #58 comment `7857389637`) with `build452` Clang 19.1.1 Release (`velosim_csharp_uhdm` `fe9c2f2f72ce5807fcfc4d8fabd909aa431a2a423a31f456dac6bc1a9b346253`, `velosim_cc` `3cb15150d1e1e4da4c0819d56dba8a7ad1ccbfa1fbdb625c9f87bb20c12e1d28`, `velosim_verilated.hpp` `8f92556a3b1edb60af874ed86d67c9a2d2f058703888bd2db4936c39dc14c4ea`). Verified `59/59` fast CTests (`274.64 s`, including `compiler_codegen` B1–B8), `41/41` `velosim_contracts.py` (`1.020 s`), `3/3` `host_contracts.py` (`10.638 s`), and focused Wave 232 Verilator v5.050 batch `cs513w232` (`34/34` `driver_ok`: `6/6` canaries + `28/28` targets, `0` failed, `0` forced, `32/34` `All Finished`, with `t_var_init_static_automatic` and `t_inst_nansi` legitimately omitting it in source). See `verification/m10/csharp-wave232.json`. Full 2,238-driver Inventory X (`cs2238x513`) is staged and runs next.

## Latest C# Inventory W Baseline (`QUAL-393`, December 18, 2026)

Paired frontend `34f78ae0a1c95aa16eccd81fbecab4c7ffdbc823` (`VFE-M10-INTERVAL-231`, `pin511` `.NET SDK 11.0.101`: `342/342` `Vfe.Tests`, `233/233` `Vfe.FuzzTests` at `VFE_FUZZ_ITER=256`, merged Coverlet `[Vfe]` `62.44%` line / `50.5%` branch / `75.52%` method, `4/4` isolated mutants killed) with VeloSim `7fffa9fa7c6551c756897ddf0244f59a2aab7f3f` (`build451` Clang 19.1.1 Release: `59/59` fast CTests, `318/318` `compiler_csharp_packed`, `3/3` `host_contracts.py`, `41/41` `velosim_contracts.py`, `0` ASan/UBSan/LSan errors in `asan451` + `llvm-cov-19`). Clean Inventory W (`cs2238w511`, `3827 s` across 16 shards, zero retries, `reconcile.exit = 0`) reached **`1,384/2,238`** accepted (**+215** vs V, **+284** vs T), **`1,316`** simulated (`1,270` other, `42` golden, `4` negative; **+198 new**, **0 lost**), **`68`** `no-simulation` (`64` compile-only, `3` lint, `1` diagnostic; **+17**, **0 lost**), `1` skip (`t_array_pattern_enum`), and `853` failures (`534` unsupported, `155` simulate, `105` generate, `20` driver, `17` expectation, `15` elaborate, `7` native; `0` signals/timeouts). `velosim_reach.py` verified `100/100` `observed` (`output_match=True`, `0` `unverified`), while audit logged `7` early-termination simulations missing `All Finished` and kept `QUAL-236` open on `t_constraint_operators`. See `verification/m10/csharp-inventory-w.{json,tsv}` and `docs/m10-next-session.md`.

## Inline receiver inputs, December 15 20:21 UTC

Use the commit adding receiver-inputs.json and frontend 9b1936a.
QUAL-148 probes now pass 5/7 with all three writer fixtures green.
QUAL-150 fixed t_randomize_member_select line 41. Lines 40 and 44
remain. The 41 original drivers match guard228run exactly at 20
simulations with no new credit. The full ledger remains BD. BE is
running and BF and BG wait for their predecessors. No overlapping runs.
Check Ubuntu-24.04 /tmp/m10dev1212/build235 for the new pair's Release
build and CTest. Next address GUARDED_FIELD, then ACTIVE_CHILD.
Do not use the old value of a random field as a guard for its next draw.
Check candidate postconditions before publication.

## BD reconciled, December 15 20:07 UTC

VeloSim 4c8cf86c08817ed3fa2ec839df9868250c64eefe and frontend
02f4422efdf5ca68f506f77b20b4692967a1dcbf, Ubuntu 24.04 Clang 19
Release, 56/56 CTests. Verilator v5.050 at
848d926ebd4addacacd294dc84e35d9d4ae8078c. Three workers, single-thread
two-state compatibility models. All 2,238 original IDs and hashes
matched BC. First attempt 1,090 framework successes (1,032 with
simulation, 58 without), 1,147 failures, one skip t_array_pattern_enum.
Duration 54m54s. Six new simulations, none lost. All five QUAL-141
focus gains plus t_randomize_inline_funclocal. No phase status 124
or 137. See verification/m10/gate-bd.json for all phases including
206 unsupported failures and 205 simulation failures. Counts classify
observations. Semantic causes, infrastructure contribution and flakiness
remain unverified across the full inventory. No automatic qualification
or retry credit. The newer four focus gains are separate from BD.
Next use the seven QUAL-148 object probes and preserve all 20 controls.

## Conditional member resolution, December 15 UTC

Use the commit adding guarded-constraints.json with frontend f2cca9f.
guard228run gained t_std_randomize_static_member over joint226run.
20/41 simulated, 21 generation failures. No focused or retry credit.
The shared guarded_scope_draws fixture checks the bound indexed path.
See VFE-M10-SCOPE-005 and VSIM-M10-QUAL-146. Broader parity remains open.
Next trace t_randomize_member_select, including conditional object
equalities, local:: capture and nested active random fields. Preserve
all 20 controls. Check Ubuntu-24.04 /tmp/m10dev1212 python2238bd and
the serialized BE and BF waiters (build225/waiting_checked and
build227/waiting). Check ct.exit and the matching diag162 comparisons
before proceeding. Never overlap full gates. BC is still the last
reconciled full run at this checkpoint.

## Joint signed relations, December 15 UTC

Pair the commit adding joint-constraints.json with frontend a7fbbe7.
joint226run gained t_std_randomize_with over member224run. 19/41
simulated with no losses. No full-gate credit. BC remains the last
reconciled checkpoint (1084 framework successes, 1026 simulated).
In Ubuntu-24.04 /tmp/m10dev1212 verify python2238bd, diag162/bc-bd.json
and build225/ct.exit. The original BE wait command has an unmatched
quote. build225/waiting_checked holds the corrected fallback PID which
waits for the old launcher to exit. Check python2238be and bd-be.json
before any subsequent paired Release run (build227 and python2238bf).
Never overlap gates. Check all 2238 identities and hashes.
Next trace t_std_randomize_static_member from the foreach index through
queue element type and static field to both branches of the constraint.
Keep t_randomize_arraysel_membersel and t_std_randomize_with as controls.
See VFE-M10-SCOPE-004, VSIM-M10-QUAL-145 and frontend issue 55.

## Fixed matrix and subobject checks, December 15 UTC

Use the commit adding member-constraints.json with frontend aa8af25.
Both focused gains held in member224run, 18/41 simulated, 23 generation
failures. Compare against scope220run and path222run. No gate credit.
In Ubuntu-24.04 /tmp/m10dev1212 check python2238bd, diag162/bc-bd.json,
build225/ct.exit and the waiting PID before starting anything. The next
gate is python2238be after BD reconciliation and a clean Release CTest.
Never overlap runs. Compare all hashes and inspect diag162/bd-be.json.
Next target t_std_randomize_with needs joint scalar comparisons, alias
checks and a dynamic array member. Preserve receiver identity and atomic
publication. Frontend issue 55 stays open beyond the shared selection
tests. See VFE-M10-SCOPE-003 and VSIM-M10-QUAL-144.

## Selected membership, December 15 UTC

BD passed 56/56 Release CTests on 4c8cf86 and 02f4422. Check
python2238bd and diag162/bc-bd.json before starting another gate.
The subsequent selected-constraints.json pair uses frontend 52321fd.
path222run improved from 16 to 17 of 41 with no losses. Inspect the
fixed matrix probe path222/matrix.sv and t_randomize_arraysel_membersel
before extending object predicates. Keep the tested ports and model
execution distinct.

## Scope randomization, December 15 UTC

BC remains the latest reconciled gate. With frontend 02f4422, the
focused group advanced from 11 to 16 simulated successes out of 41
with no losses. Twenty-five drivers still fail generation. A four-state
false success now fails explicitly before publication. See
[the focused evidence](../verification/m10/scope-constraints.json).
Release CTest and full BD comparison are pending for this change.
C# and Rust parity is open in frontend issue 55.

## Gate BC, December 15 UTC

[BB to BC](../verification/m10/gate-bc.json) matched all 2,238 pinned
drivers and the preceding ledger. Release 58bf2cc with frontend 8074347
passed 55/55 CTests. In 39m26s BC recorded 1,084 framework successes
(1,026 simulations and 58 without simulation), 1,153 failures and one
skip. The sole change was t_randomize_local_paramed advancing from
generation failure to simulated success. Header and log matched the
capture217run probe byte for byte. Both stop guards were observed 20
times in focused replay. No simulation losses or retry credit. All
prior qualification exclusions remain in effect.

## Gate BB, December 15 UTC

[BA to BB](../verification/m10/gate-bb.json) matched all 2,238 v5.050
IDs and driver hashes and the BA ledger. Release 9d3c8a7 with a5c2365
passed 54/54 CTests. In 41m40s BB recorded 1,083 framework successes,
including 1,025 simulations and 58 without simulation, 1,154 failures
and one skip. The only change was t_randomize_prepost from generation
failure to simulated success. Its header and log matched enum215run
byte for byte. All 18 guards were observed in the focused replay.
No simulation losses, retries or automatic qualification. BC started
at 18:09 UTC after 55/55 CTests passed on 58bf2cc and 8074347.

## Focused caller-input checkpoint, December 15 UTC

Frontend 8074347 with the caller backend increased focused simulations
from 10 to 11 out of 41. No losses or retries. The VeloSim checks in
t_randomize_local_paramed ran 20 times each. The same SV test completed
under Verilator 5.050. All 172 C++ frontend tests and three directed
CTest scripts passed. See caller-constraints.json. No full gate credit
from these runs. BB uses the preceding enum implementation.

## Gate BA, December 15 UTC

[AZ to BA](../verification/m10/gate-ba.json) matched the preceding
ledger and all 2,238 v5.050 driver hashes. Release 0f21493 paired with
2fcafb7 passed 52/52 CTests. In 57m01s BA recorded 1,082 framework
successes (1,024 simulations and 58 without simulation), 1,155 failures
and one skip. The only change was t_randomize_prepost_with_baseref
moving from generation failure to successful simulation. The header and
simulation log matched typed208run byte for byte. All 15 guard sites
were observed there. No retry credit, simulation losses or automatic
semantic qualification. BB started at 17:27 UTC after 54/54 Release
CTests passed on 9d3c8a7 with a5c2365.

## Focused scalar enum checkpoint, December 15 UTC

Frontend a5c2365 and backend 9d3c8a7 passed both directed
constraint tests. The original 41-driver cohort advanced from 9 to 10
simulations without losses. All 31 failures stopped at generation.
Separate object-field controls remained 0/17. See enum-constraints.json.
The last reconciled full gate remains AZ below. BA is running on older
revisions. No new gate, flakiness or qualification claim from this subset.

## Gate AZ, December 15 UTC

[AY to AZ](../verification/m10/gate-az.json) matched the previous ledger
and all 2,238 v5.050 IDs and hashes. Release 440b05b with frontend 07b454c
passed 51/51 CTests. The 45m24s original driver run had 1,081 framework
successes (1,023 simulations, 58 without simulation), 1,156 failures and
one skip. The only two classification changes were generation failures
becoming successful simulations. Both t_dynarray_unpacked and
t_queue_assignment matched the focused headers and transcripts byte for
byte. No simulation losses or retry credit. All historical exclusions
still apply. BA runs on 0f21493 and 2fcafb7 with 52/52 CTests.

## Sized literals, December 15 UTC

The [41-driver focused run](../verification/m10/sized-constraints.json)
on 2fcafb7 preserved eight passing controls and gained one simulation.
AY remains the last reconciled full result. AZ started after 51/51
CTests on the preceding shape checkpoint. BA will include typed
constraints, iterator binding and structural profiling.

## Gate AY and structural grouping, December 15 UTC

[AX to AY](../verification/m10/gate-ay.json) matched all 2,238 v5.050
IDs and hashes. Ubuntu Clang 19 Release 0eba13a with dbfcb01 passed
51/51 CTests. The 47m28s run had 1,079 successes including 1,021
simulations and 58 without simulation, 1,158 failures and one skip.
t_queue_array gained, with matching focused header and transcript.
No lost simulation successes. Keep all earlier exclusions.

The separate [AX profile](../verification/m10/lowering-ax.json)
and [paired iterator run](../verification/m10/iterator-owners.json)
are observations. AZ uses 440b05b with 07b454c. The newer iterator
and profile checkpoint pairs with frontend 3b0e37a.

## Shape integration, December 15 UTC

The focused [70-driver replay](../verification/m10/shape-owners.json)
on frontend 07b454c produced three successes including two new focused
gains. See VSIM-M10-QUAL-134. AX remains the last reconciled full run
at this checkpoint. AY covers the previous pair only.

## Gate AX, December 15 UTC

[AW to AX](../verification/m10/gate-ax.json) matched all 2,238 v5.050
driver hashes on b3259d6 with frontend 0d37e85. Ubuntu Clang 19 Release
passed 51/51 CTests. Three workers took 36m18s. 1,078 framework successes
include 1,020 simulations and 58 without simulation. 1,159 failed and
one skipped. t_queue gained with matching focused header and transcript,
no losses. Guard execution does not certify source completeness.
Preserve previous exclusions, including t_math_cv_bitop delayed checks.

## Gate AW, December 15 UTC

[AV to AW](../verification/m10/gate-aw.json) matched all 2,238
v5.050 driver hashes on 69feb6c with frontend eeea16c. Clang 19
Ubuntu Release passed 51/51 CTests. The three-worker run took
36m12s. 1,077 framework successes include 1,019 simulated and
58 without simulation. 1,160 failures and one skip remain.
t_interface_typedef matched its focused header and output with four
guard sites observed in separate replay. No losses. Keep historical
exclusions and separate semantic qualification.

## Gate AV, December 15 UTC

[AU to AV](../verification/m10/gate-av.json) matched all 2,238
v5.050 driver hashes on 30aa082 with frontend eeea16c. Clang 19
Ubuntu Release passed 51/51 CTests. The three-worker run took
36m16s. 1,076 framework successes include 1,018 simulated and
58 without simulation. 1,161 failures and one skip remain.
t_timing_delay_callstack, t_timing_finish3 and t_timing_fork_taskcall
matched focused headers and outputs with 12 guard sites observed
in separate replays. No losses. Preserve all prior exclusions.

## Gate AU, December 15 UTC

[AT to AU](../verification/m10/gate-au.json) reconciled all 2,238
v5.050 driver hashes on 8e9ce4d with frontend ae3910a. Clang 19
Ubuntu Release passed 51/51 CTests. Three workers took 36m13s.
1,073 framework successes include 1,015 simulated and 58 without
simulation. 1,164 failures and one skip remain. No losses.
t_stream5 matched the focused header and output with six guard sites
observed. The second gain t_clocking_empty_block came from periodic
#1ns conversion. Its separate Clang coverage replay matched output
with 19 toggles, 10 positive edge counts and one completion print.
The unused clocking block does not demonstrate clocking skew behavior.
Keep historical exclusions and independent qualification requirements.

## Gate AT, December 15 UTC

[AS to AT](../verification/m10/gate-at.json) matched all 2,238 upstream
v5.050 driver hashes with VeloSim 2f6133e and frontend ae3910a.
Ubuntu Clang 19 Release passed 51/51 CTests. The three-worker run
took 36m56s. 1,071 framework successes include 1,013 simulated and
58 without simulation. 1,166 failures and one skip remain. Only
t_constraint_dist_foreach_if gained. Its header and transcript matched
the focused run with nine observed guards. No losses. Preserve earlier
exclusions and separate semantic qualification from driver success.

## Gate AS, December 15 UTC

[AR to AS](../verification/m10/gate-as.json) verified all 2,238
v5.050 driver hashes with VeloSim 52b76ce and frontend 3b5aa50.
Ubuntu Clang 19 Release passed 51/51 CTests. The three-worker run
took 44m30s. 1,070 framework successes include 1,012 simulated and
58 without simulation. 1,167 failures and one skip remain.
The only gain t_randomize_dist_conditional matched the focused
header and output with both guards observed in a separate replay.
No losses. Keep previous exclusions and no automatic semantic credit.

## Gate AR, December 15 UTC

[AR](../verification/m10/gate-ar.json) at 1742d62 with frontend
6b1a22e passed 51/51 CTests under Clang 19 Release. The fresh 38m21s
three-worker run matched all 2,238 v5.050 IDs and hashes. 1,069
framework successes include 1,011 simulated and 58 without simulation.
1,168 failures and one skip remain. The sole gain t_randomize_dist_foreach
matched the focused header and transcript with 20 and 80 guard hits
in the separate replay. No losses. Preserve AQ exclusions and keep
semantic qualification independent from framework totals.

## Gate AQ, December 15 UTC

[AP to AQ](../verification/m10/gate-aq.json) matched all 2,238 v5.050
drivers. VeloSim 5b3136d and C++ frontend 6b1a22e passed 51/51 CTests
in Ubuntu Clang 19 Release. The first run took 38m08s with three workers.
1,068 framework successes include 1,010 simulated successes and 58
without simulation. 1,169 failures and one skip remain. Both new
distribution headers matched the focused replays with 35 observed
guards. No losses or other category changes. Retain earlier exclusions
including delayed checks and t_math_cv_bitop. No automatic qualification
credit or repeatability claim.

## Gate AP, December 15 UTC

[AO to AP](../verification/m10/gate-ap.json) reconciled all 2,238
driver IDs and hashes. 1,066 framework successes include 1,008 simulated
successes and 58 without simulation. 1,171 failures and one skip remain.
Both wide random array gains match the focused headers and transcripts.
No lost successes or retry credit. The real array pattern now matches
the corrected nonzero control build. Preserve earlier exclusions.
The scalar dist feature at 11dd965 is newer than this run.

## Gate AO, December 15 UTC

[Same-inventory comparison](../verification/m10/gate-ao.json) covers
all 2,238 original drivers. Framework successes grew from 956 to 1,064.
Successful simulations grew from 898 to 1,006 with zero losses.
Withholding one coincidental result leaves 107 new simulated successes.
1,173 failed, one skipped and 58 successes ran no simulation.
No retries counted. Milestone 10 remains open.

## Conditional wait correction

Gate M accepted t_timing_wait1 without executing the waits. Gate N
predates the correction too. Preserve both historical ledgers.
[Directed evidence](../verification/m10/conditional-wait.json) covers
the paired frontend 5434d8d and instrumented two-state compiler. Tests
include inactive observations, wakeups after NBA, independent inputs,
repeated host evaluation and a 24-step schedule. No qualification
credit has been awarded from these probes.

## Historical coordinate checkpoint

[Literal coordinates](../verification/m10/literal-coordinates.json)
pairs VeloSim 08e918b with frontend cfafed7. Both branches are
codex/m10-completion. Release passed 17 native CTests in 239.06 s
under concurrent load and 109 C++ frontend tests. The 46 directed
verdicts were unchanged. There were 25 confirmed passes, nine expected
negatives, nine other failures, one infrastructure failure and two
reference disagreements. All 14 focused hosts exited zero, 13 printed
markers and t_class_hier_construction printed moo with 42.

[Checked indices](../verification/m10/checked-indices.json) covers
both modes. The ten affected diagnostic models used 412,721 bytes of
generated headers before literal folding and 313,458 after. All ten
reached markers. In particular t_mem_multidim changed from a stop at
line 90 to matching Verilator 5.020 at cycle 99. This comparison
measures generated bytes and observed results only.

[Indexed patterns](../verification/m10/indexed-patterns.json) restores
t_array_pattern_side_effect and exposes t_slice_init. There are 616
generated and 142 rejected in the [758-source screen](../verification/m10/generation-08e918b.csv).
Next address nested array patterns. All 1,112 historical results
remain unverified. No full-suite pass or performance lead is established.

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

## Python simulator gate A — 2,238 of 2,238 accounted for

[Ledger](../verification/m10/python2238a.csv) and [provenance](../verification/m10/python2238a.json).
The first original-framework campaign completed in 102m32s with 739 raw
successes, 1,374 failures and 125 skips. Of 1,042 drivers reaching simulation,
686 succeeded. The other 53 successes ended at native build. The driver
executed 16 successful explicit run golden checks and one successful
expected failure, counting drivers by collector category. Other scripts
may perform additional custom checks. The host and translation limitations
in m10-qualification.md preclude automatic semantic certification.
There are no missing rows or observed test source edits. Reruns are
separate. No claim of a speed advantage or four-state gate coverage.

## Python simulator gate B — unique roots and solver dependencies

[Per-driver ledger](../verification/m10/python2238b.csv) and
[provenance](../verification/m10/python2238b.json). Commit 846c07d
ran the identical 2,238 driver IDs and hashes in 61m36s. The framework
reported 768 raw successes, 1,469 failures and one skip. Of 1,088 drivers
that invoked simulation, 709 passed. The other 59 successes were
compile-only. No automatic semantic credit. Different machine loads,
dependencies and selected roots preclude inferring a speedup.

There were 31 new successes and two losses. t_timescale_udp now rejects
roots t and c_not instead of silently choosing one. t_concat_string
failed in Clang 19 during object renaming in /tmp. The exact cause is
unconfirmed. A subsequent four-driver pilot with private TMPDIR passed
t_concat_string and both null checks while retaining the ambiguity.
Five adapter tests passed on that change. Coverage.py measured 128/155
lines and 46/62 branches across the backend and collector.
The active gate remains all 2,238 regardless of the single Clang skip.

## Python simulator gate C — checked null access

[Latest full ledger](../verification/m10/python2238c.csv),
[manifest](../verification/m10/python2238c.json) and
[separate replays](../verification/m10/python2238c-replays.csv).
The scheduler finished all 2,238 IDs in 85m57s. 770 raw successes,
1,467 failures and one Clang skip. 1,088 invoked simulation and
711 of those succeeded under the original driver. 59 successes
were compile-only. t_class_name reported nine mismatches, and
t_dynarray_concat reported sixteen, despite successful exits.
Subtracting these two leaves 709 provisional simulation successes.
No automatic semantic credit. Gate C gained both null cases and
t_concat_string over B. The only lost pass was a t_assoc native
timeout that passed separately. No retries replace a first result.

## Gate D — nested sequences and lexical scopes

[Ledger](../verification/m10/python2238d.csv) and [manifest](../verification/m10/python2238d.json).
All 2,238 original drivers completed on 4ad4990 with frontend cda67ed.
773 passed their scripts, 1,464 failed and one skipped. Of 1,090
simulation invocations, 714 passed. The other 59 successes were
compile-only. These counts do not certify semantic completeness.

Compared with C, the scope correction satisfied the t_inst_tree_inl0_pub1
clocked hierarchy check. Two previous timeouts passed on this run,
t_assoc and t_reloop_local. No raw success was lost. The two known false
positives t_class_name and t_dynarray_concat now pass without printing
any mismatch under the stricter diagnostic guard. Source comparison was
clean and driver hashes matched C. Four timeouts remain. The 38m25s
elapsed time cannot be compared as a simulator speedup under variable load.

## Gate E — driver timing

[Summary](../verification/m10/python2238e.json) and [ledger](../verification/m10/python2238e.csv)
cover the original 2,238 drivers in 41m26s. All IDs and Python hashes
matched D. Four new provisional successes reproduced the focused replay.
t_reloop_local hit the native build timeout again. No retry credit.
There were 717 provisional simulation successes and 59 without simulation,
1,461 failures including five timeouts or kills, and one skip. No semantic
certification. Adapter failures fell from 306 to 237. Of 802 generation
failures, 134 reported procedural delay, 105 class randomization and 53
fork_stmt. These are first diagnostics and can mask further failures.

## Gate F — hierarchical delays and binary schedule

[Summary](../verification/m10/python2238f.json) and [ledger](../verification/m10/python2238f.csv)
cover 2,238 first attempts in 47m09s. All driver digests and IDs matched E.
Of 804 raw successes, 745 ran a simulation and 59 did not. All remain
unverified. There were 1,433 failures and one skip. The 29 gains include
26 previous simulation failures and three generation failures. The one
lost success, t_concat_string, crashed Clang during native compilation.
Six cases timed out or were killed, including t_stream3. A separate
frontend build overlapped the tail of this campaign, so wall time and
timeout counts should not be used for performance claims. A single
status 5 rejected the t_mod_param_class_typedef7 finish race.
No retry substitutions.

## Gate G — parameterized class member types

[Summary](../verification/m10/python2238g.json) and [ledger](../verification/m10/python2238g.csv)
cover 2,238 first attempts in 62m50s. IDs and script hashes matched F.
Of 818 raw successes, 759 ran simulations and 59 did not. None are
certified. There were 1,419 failures and one skip, including three
timeouts or kills among failures. No earlier success was lost. Twelve
new provisional successes were previous generation or simulation failures.
Two more recovered from a Clang crash and timeout (t_concat_string and
t_reloop_local). No status 5 was observed. t_mod_param_class_typedef7
now fails in elaboration. No retry credit.

## Gate H — nested interface parameters

[Summary](../verification/m10/python2238h.json) and [ledger](../verification/m10/python2238h.csv)
cover all 2,238 first attempts in 33m45s. IDs and script digests matched G.
Of 845 raw successes, 786 ran simulations and 59 did not. None are
certified. There were 1,392 failures including four timeouts or kills,
and one skip. All 27 new provisional simulation successes came from
24 previous simulation failures and three generation failures. No pass
was lost. t_constraint_operators timed out during generation. No status
5 was observed. No retry substitutions or performance claims.

## Gate R and Gate S launch

Gate R reached 868 raw driver successes, 1,369 failures and one skip.
60 successes had no simulation. No qualification promotion. The two
streaming gains matched cycle 99 CRC and sums. Gate S tests scope-qualified
class handles and package-local aliases. See docs/m10-next-session.md
and verification/m10/package-self-type.json for the exact source pair.
[C# and Rust class alias support](https://github.com/jeffadickson/velosim-frontend/issues/19)
remains open.

## Class identity checkpoint

Paired frontend 61720efd721a9cbbd4a8dbd4083cd178295ceb6f and the
generator identified in verification/m10/static-identity.json passed
127 frontend tests and 28 compiler tests. The 127-driver subset gained
six raw successes and lost t_class_extern2. Two of the 80 successes
did not simulate. No qualification credit or full-suite projection.
Gate S remains the latest reconciled baseline at 868/2238 raw.

## Extern and byte class identity

Gate T reconciled at 873 raw successes, 1,364 failures and one skip.
The next release with frontend a8db6be passed 128 frontend tests and
29 compiler tests. The focused group moved from 80 to 84 of 131 raw.
Two new losses remain, detailed in m10-root-causes.md. Gate T is still
the last full result.

## Task and function copy-back

Six focused CTests passed on the paired release. Of 14 selected drivers,
10 succeeded compared with five on Gate T. Two failures remain in
generation and two now reach simulation. See task-copyback.json.
The 14 overlap the earlier 131 and cannot be added to that count.

## Dependent class defaults and clock recognition

U remains the last reconciled full gate with 878 raw successes and
zero automatic qualification credit. Frontend 2fbbdd6 and compiler
28f854a recovered five drivers in the 157-driver group. Free-running
initial clocks passed nine focused compiler tests with no change to
the 54 selected driver classifications. See dependent-types.json and
initial-clocks.json. The two subsets do not predict the next gate.

## Gate V complete and Gate W launched

Gate V gained five framework successes without losses over U. Of 883,
823 ran simulations. No automatic qualification credit. Gate W pairs
a97c68c with frontend 2fbbdd6 on the same 2238 drivers. The 90-driver
group gained six simulator successes with no losses. See class-output.json,
strong-eventually.json, delayed-edges.json and wait-status.json. The
new signal field distinguishes killed processes from normal exit codes.
Gate W totals are pending.

## Gate W complete and Gate X running

W preserved all six gains, 829 simulator successes, no losses versus V.
The 78-driver timing and host comparison against W gained two and
withdrew one simulated success, plus one compile-only success. Gate X
runs the complete set with compiler 45b3e3c, adapter 78eda4e and frontend
faa768e. No automatic qualification credit. The final binary passed
ten focused compiler tests. All three frontend test groups passed.
See inertial.json and host-contract.json for coverage and limits.

## Gate X closed and Y launched 2026-12-14 UTC

X reconciled all 2238 driver IDs and hashes with W. Framework 884,
including 826 simulated, 58 without simulation. Two gains and seven
SystemC withdrawals. 1353 failures and one skip. No automatic qualification.
See verification/m10/python2238x.json for the measured categories.
VeloSim 4470a13 with frontend a6c0e24 passed 36 compiler tests and
24/171 focused drivers (19 previously). Gate Y in progress, no full
result yet. Semantic, infrastructure and flaky counts remain unverified
where the framework alone cannot distinguish them. Next priority is
constraint representation and validation.

## Gate Y closed and Z started 2026-12-14 UTC

Y reconciled all 2238 IDs and hashes with X. 890 framework successes,
831 with simulation, 59 without, 1347 failures and one skip. Five new
simulation successes and one compile-only gain, no losses. The 723
generation failures have a first-diagnostic inventory. Independent
semantic, infrastructure and flaky counts remain unverified.
Zero automatic qualification credit.

Compiler 1305de0 and frontend 0cea6c7 now support independent hard
intervals, weighted cases and dynamic shallow copy in focused tests.
All 36 compiler CTests passed. The final 36-driver subset gained three
successes on Y. This subset is distinct from the native compiler tests.
Gate Z is running. Next investigate base constructor binding.

## Gate Z closed and AA started 2026-12-14 UTC

Gate Z matched all 2238 IDs and hashes against Y. 892 framework
successes, 834 simulated, 58 without simulation, 1345 failures and one
skip. Three gains and one compile-only loss. No automatic qualification.
The frontend and compiler now execute positional base construction
and explicit generic interface bindings. The paired 100-driver replay
gained 16 successes without losses. Ten of those terminate before
delayed checks. Independent reader probes detected all three input
mutations. The final paired compiler CTests passed 36/36, frontend
136/136. The extended reader test passed separately. No performance
conclusion. Gate AA remains in progress. Semantic, infrastructure and
flaky counts remain unverified where phase evidence is insufficient.

## 2026-12-14 08:46 UTC

AA reconciled 908/2238 framework successes, 850 simulated and 58
without simulation. AB started on a81d6e7 / 050844f. Focused 53/100
framework successes, up four. Two new function checks missed, both
task deletions detected. Full results pending. See m10-next-session.md.

## 2026-12-14 09:47 UTC

AB reconciled with 915/2238 framework successes including 857 simulated.
AC started on d79b74f / a604020 after 71/137 focused successes, up one.
The upstream check detected reintroducing the zero override. Full gate
pending. See m10-next-session.md.

## 2026-12-14 10:54 UTC

AC reconciled 916/2238 framework successes including 858 simulated.
Static virtual interface inputs passed directed testing. No net gain
in the 123-driver replay. AD started on 4080bcd / 236df26. The next
task is internally timed edges. See m10-next-session.md.

## 2026-12-14 11:55 UTC

AD reconciled 916/2238 framework successes and 858 simulated.
Finite internally driven edges and decimal fields yielded 28/121
focused successes, up five. Three gains detected removal of seq0.
AE launched on 44f1ffb / 236df26. See m10-next-session.md.

## 2026-12-14 12:50 UTC

AE reconciled 921/2238 framework successes, 863 simulated. AF launched
on b2496a1 / 1f7a253. Focused replay reached 30/148, up three. All
three detected mutations. Unsupported named triggers now fail during
elaboration. See m10-next-session.md.

## Gate AF reconciled on 2026-12-14

VeloSim b2496a1 and frontend 1f7a253 completed the 2238-driver
two-state gate in 2809 s with 923 framework successes (865 simulated,
58 without simulation), 1314 failures and one skip. AE matched every
driver ID and SHA256. Three new scheduling successes, one lost native
compile (t_reloop_local, 90.167 s timeout). Its generated Vt.h was
byte-identical to AE, SHA256
7d61f454b4e0688d7cb25dfb8e8179842836da320fcf12ab8a89512da7cea5ef.
This was a contended run and cannot support a performance comparison.
All 36 named-event rejections were previous failures. Keep 13 missed
checks and t_math_cv_bitop withheld. See verification/m10/python2238af.json
and the matching CSV. No semantic qualification or retry credit.
This run predates 91181f4 and ee83dd1.

## Gate AG reconciled on 2026-12-14

VeloSim efa1216 (compiler and adapter 91181f4) with frontend ee83dd1
ran all 2238 original two-state drivers in 1712 seconds. 934 framework
successes include 876 simulated and 58 without simulation. There were
1303 failures and one skip. All driver hashes match AF. The 11 gains
include three ignored no-inline variants, the marker-only t_func_lib
and recovery of t_reloop_local after a native timeout. No raw losses.
Keep previous withholds. No automatic qualification credit. See
verification/m10/python2238ag.json and the matching CSV.

AH launched at 14:42 UTC using a969ed9 and 0079f4a in python2238ah.
This is the first full gate with inline hard intervals.

## Gate AH reconciled on 2026-12-14

All 2,238 driver IDs and source hashes matched AG. In 1,659 seconds
936 drivers succeeded (878 simulated, 58 without simulation), 1,301
failed and one skipped. Only t_randomize_array_elem_with and
t_randomize_this_with changed category, both generation failures to
simulated successes. Retain all earlier withholds. No automatic credit.
See verification/m10/python2238ah.json and the corresponding CSV.

AI started at 15:44 UTC with VeloSim 27e5c86 and frontend f56f1ee.
This gate includes constant membership constraints.

## Gate AI reconciled on 2026-12-14

All 2,238 IDs and driver hashes matched AH. VeloSim 27e5c86 and
frontend f56f1ee produced 942 framework successes (884 simulations,
58 without simulation), 1,295 failures and one skip in 1,728 seconds.
Five nested membership cases and one mode query improved, with no losses.
Retain all withholds. See verification/m10/python2238ai.json and CSV.
AJ is running on 0ca3df1 with 93ee21c before array constraints.

## Array constraint checkpoint on 2026-12-14

The paired releases are 144b2d3 with frontend cd2dcc6 for sizes and
elements, then the commit containing verification/m10/array-reductions.json
with frontend 57c97d4 for integral folds. Against AI, the same 39 drivers
went from five simulated successes to nine and then eleven. Two gains
came from prior queue work and four from array constraints. Injected
faults triggered the four array drivers. A final correction rejects
impossible fixed-array foreach domains before sampling. All six gains
ran and passed on this final build in 89 seconds.

AJ predates array solving. Keep full-suite totals unchanged pending AK.
The independent checks cover two-state behavior. Iterator expressions,
existing associative keys, statistical quality and port parity remain open.

## Gate AJ reconciled on 2026-12-14

All 2,238 IDs and Python driver hashes matched AI. VeloSim 0ca3df1
and frontend 93ee21c had 943 framework successes (885 simulated,
58 without simulation), 1,294 failures and one skip in 2,915 seconds.
t_queue_compare and t_randomize_complex_queue gained. t_reloop_local
lost its prior success to a 90-second native compiler timeout. Keep
the loss and all prior withholds. t_inside_dyn and t_inside_queue_elem
changed from simulation failure to generation failure. See
verification/m10/python2238aj.json and CSV.

AK started 17:02 UTC with 57f127a and frontend 57c97d4 for the
array constraints. Its compiler hash matches array-reductions.json.

## Sparse associative maps on 2026-12-14

Frontend 05bf92f pairs with the VeloSim commit containing
verification/m10/associative-random.json. The instrumented compiler
advanced two of three original map drivers. Both detected injected
defects. The third remains unsupported. Frontend tests passed 150/150.
Directed tests include 128 seeded draws, 17 cardinalities, failed
transaction checks and sparse signed cursor traversal. The initial
object_random group passed on the map solver. Combined group, release
build and follow-up driver replay are tracked separately in the
handoff. AK remains on the earlier array pair.

## Gate AK reconciled on 2026-12-14

All 2,238 IDs and hashes matched AJ. In 2,481 seconds VeloSim 57f127a
with frontend 57c97d4 produced 947 framework successes (889 simulated,
58 without simulation), 1,290 failures and one skip. All four array
gains reproduced with no losses. Three timeouts remain. See
verification/m10/python2238ak.json and CSV. No automatic credit.

The associative pair 7c0b502 and 05bf92f passed the combined object
randomization group on the instrumented compiler. Release frontend
150/150, nine-driver replay 8/9 in 81 seconds. Only
t_constraint_assoc_arr_basic still failed generation. AL started
17:52 UTC on that release, compiler SHA256
e2c1507c564744b3835416bcc56bcb21fe2d526ca9b76533cd5a07304d9f1931.

## Indexed reductions on 2026-12-14

The VeloSim commit containing verification/m10/indexed-folds.json
pairs with frontend 0990751. The instrumented frontend passed 151
tests. Five focused checks passed, including a signed-byte cast
regression. One of three previously blocked original iterator drivers
simulated. All 13 stored arrays passed external checks. A corrupted
draw failed the independent check. Release build and broader replay
are separate from these observations. AL predates iterator support.

## Coupled reductions on 2026-12-14

The commit containing verification/m10/coupled-folds.json pairs with
frontend e05dd1c. The instrumented frontend passed 152/152 tests.
The original t_constraint_array_index_simple advanced and a separate
observer checked all 24 arrays. One companion driver timed out during
native compilation. One remains unsupported. The previous indexed
release passed 9/12 focused drivers and three CTest groups. AL uses
the earlier associative release. No full-suite change is claimed.

## Occurrence and masked reduction checkpoint on 2026-12-14

Frontend 8edd12f pairs with the commit containing
verification/m10/occurrence-counts.json. 153 frontend tests and four
focused simulator checks passed. The original t_constraint_array_sum_with
driver advanced in the instrumented replay. Independent checks confirmed
100 array draws and all five mutations triggered the original SV tests.
The full AL campaign uses the earlier associative pair. The count109
release build is queued behind iter108 verification.

## Gate AL reconciled on 2026-12-14

All 2,238 IDs and hashes matched AK. VeloSim 7c0b502 with frontend
05bf92f produced 934 framework successes (877 simulations and 57
without), 1,303 failures and one skip in 6,340 seconds. Both map
drivers advanced. Fifteen previous successes were lost to native
compile timeouts or kills. Twenty additional timeout or kill results
in total. Preserve every loss and previous withhold. See
verification/m10/python2238al.json and CSV.

The ba25c48 and 8edd12f release passed 153 frontend tests, three
CTest groups in 710.42 seconds and 11 of 12 focused drivers in 374
seconds. t_constraint_assoc_arr_basic still failed generation. Three
observers verified 24, 13 and 100 arrays respectively. All seven
mutations were detected. Gate AM started 19:55 UTC on this release
with five workers to reduce contention. Timeout limits unchanged.
Compiler SHA256 5a3901a867b05ca4af4e5a7ee87f14716dce0cf8374e14f334593a2a81eccc7f.

## 2026-12-14 symbolic array selection

AL reconciled at 8ff4fc1. AM uses ba25c48 and 8edd12f, five workers.
The next pair with frontend 7e152d3 passed 154 frontend tests, both
original selector drivers in 46 seconds, 256 paired directed draws,
three rejection checks and 4,096 libFuzzer executions. Independent
observers verified 40 published arrays and detected both mutations.
LLVM coverage across four instrumented compiler files was 58.55% lines
and 38.33% branches. See verification/m10/symbolic-select.json for
scope and reproduction. Release results and full gate pending.

## 2026-12-14 three-port qualification

Frontend 2575509 matched both independent references on 18/18 focused
comparisons, previously 12/18. C++ 154/154, C# 95/95 and Rust UHDM
47/47 passed. The two-state model passed the packed-axis sweep. See
verification/m10/packed-axes.json. The separate original-driver gate AM
and the baseline sv-tests inventory are in progress. The earlier
selector release passed 13/14 focused drivers and 3/3 CTests.

## 2026-12-14 — Packed class identity and busy host

Frontend 2d1c848 distinguished explicitly packed class arguments by
state domain, sign and ordered bounds. The previously failing fixture
passed six simulation checks and the C++ suite passed 155/155.
Frontend 4a7bf29 includes that change and expanded frontend deadlines.
See verification/m10/packed-identity.json and busy-host.json.

AM at 21:31 UTC had 591 framework successes, 762 failures, one skip
and 884 outstanding of 2,238. All remain unqualified pending review.
AL is still the last reconciled gate. The 921 chapter rows collected
so far out of 2,493 expected are separate frontend observations.
Neither campaign should be restarted to apply deadlines.

## 2026-12-14 — Chapter 18.17

Frontend b91d890 and the 01d170d native library ran the six newly
accepted original sequence models and two directed simulations in
compatibility mode. All 16 upstream sequence fixtures agreed across
the ports on elaboration exit status. See verification/m10/chapter18.json.
The original 2,238-driver gate remains separate and unchanged.

## 2026-12-14 — AM complete and AN active

AM matched all 2,238 AL IDs and hashes. 874 framework successes include
823 simulated and 51 without simulation. 1,363 failures and one skip.
The three gains from generation failures are t_constraint_array_index,
t_constraint_array_index_simple and t_constraint_array_sum_with.
14 other recoveries and all 77 lost successes involved timeout or kill.
The net drop of 60 does not demonstrate 60 semantic regressions.
Preserve all withholds and no automatic qualification credit.

AN uses the verified selector release and three workers. At 23:36 UTC
the snapshot recorded 787 generation, 531 native and 498 simulation
events with respective budgets of 300, 900 and 120 seconds. None had
exit 124 or 137 at that point. See verification/m10/gate-am.json for
per-driver verdict changes and the separate chapter comparisons.

## AN closed, process outlining focused group

Use verification/m10/gate-an.json as baseline. The 898 simulated
successes plus 58 without simulation are framework results only.
No independent semantic count established. See m10-qualification.md
for the 32 simulated gains in the separate focused run. No full
gate has yet run on the outlining change.

## QUAL-151, December 15

Frontend 9b1936a unchanged. Six of seven path probes now pass. The
same 41 pinned drivers gave 20 simulated successes, 21 generation
failures and zero changes. BD remains the latest reconciled full gate.
See active-child.json for hashes, mutations and reference disagreement.

## QUAL-152, December 15

Both sides of t_randomize_member_select now execute. Seven object probes
and 21/41 original drivers passed with no losses. Frontend 56698d6.
See guarded-members.json for fingerprints and branch observations.
Receiver checkpoint cc8cde4 / 9b1936a passed Release 56/56.
BD remains the last reconciled full gate, 1090 framework successes
including 1032 simulations, 1147 failures and one skip out of 2238.

## BE, December 15 20:57 UTC

caa79eb and aa8af25 gained t_constraint_inside_typedef_array and
t_randomize_arraysel_membersel. All 2,238 original drivers accounted
for, 1,092 framework successes, 1,145 failures, one skip, no losses.
See gate-be-replay.json. Later paired releases 790185b / 9b1936a
and fd8325a / 56698d6 passed 56/56 CTests each. BF started after BE.
Do not attribute these older full results to the current development pair.

## QUAL-154, December 15

Backend-only change paired with 56698d6. Focused cohort now 22/41
with one gain and zero losses. The 8192-run generated-model fuzz
campaign completed with address and undefined behavior sanitizers.
BE remains the latest reconciled full campaign. See caller-fields.json.

## QUAL-155, December 15

Frontend 7ca4e82 and the matching handle-foreach.json commit passed the
new native script. Focused 22/41 simulations unchanged, no new credit.
BE is the latest reconciled full ledger. BH is queued on the earlier
caller-field pair, contingent on successful CTest and BG reconciliation.

## QUAL-156, December 15

The 4d2d034 / 56698d6 BH build passed 56/56 Release. Build243 for
1ef1366 / 7ca4e82 linked and started 57 tests. No additional gate
credit. Six selected-handles probes and three reference controls are
recorded separately from the 2,238 drivers.

## QUAL-157

Frontend 3ef36ab. Matched 41 drivers, 23 simulated and 18 failed generation.
One new success t_constraint_foreach_classref, no losses. All nine guards
executed with matching output. No full gate credit.

## BF and receiver bounds

BF cd4c532 / a7fbbe7, Release, 2985 seconds, 1035 simulated plus 58
other framework successes, 1144 failures and one skip. The later focused
group gained t_randomize_this_inline at 24/41. No retry or full gate
credit from focused tests.

## QUAL-160

The 41-driver group gained t_randomize_within_func without losses, now
25 simulations. Four guards executed with matching output. No full
gate credit. Fifteen of the original 18 frontend rejections remain.

## QUAL-161

Frontend f66b2d9, C++ 183/183. Two more focused successes, now 27/41.
Five gains over handle-foreach.json and no losses. The last completed
full gate is BF on an earlier revision. Release f4e3b84 and 3ef36ab
passed 57/57 in 665.35 seconds.

## QUAL-163

Frontend 32262d1. Focused 28/41 with all 35 checks reached on
t_constraint_inheritance_with. Six gains since handle-foreach.json
without losses. Twelve of the 18 requested failures remain. No full
gate credit from the focused runs.

* QUAL-164 paired with bd2da30. 29/41 simulated in 108 s, 11 generation failures and one unsupported driver. No change to the full gate count.

* QUAL-165 paired with 58cce48. 30 simulated, ten generation failures and one unsupported in 126 s. Eight of the original 18 passed in the focused campaign. Earlier 9a7225c and 32262d1 passed clean Release 57/57 in 700.18 s.

* QUAL-166/167 paired with 58cce48. Focused 31/41 simulated in 209 s, nine generation failures and one unsupported, no losses. Earlier 666eab4 and bd2da30 passed 57/57 Release in 758.46 s.

## QUAL-168 | C# frontend checkpoint

Pushed VeloSim c861280 with frontend 6818a5b. The C# CLI and shared
generator passed the new compiler_csharp_packed integration test.
Nine standalone sources reached 161 generated guard lines with 1,246
visits in the instrumented replay. Seven rejected inputs and two
driver-only variations remain. No change to the Python gate count.
The original 2,238 drivers have not been run through this C# reader.
Release build263 at the preceding native pair passed 57/57 in 617.26 s.
Do not attribute that result to this pair. The current target-only build
was not a full CTest run. See verification/m10/csharp-packed.json.

## QUAL-169 | C# local:: equality

d236eb2 and 39bd23e passed 114 frontend tests, 512 generated cases
and the four-probe C# integration test. The new inherited-scope probe
reached all eight conditional checks. Previous nine standalone headers
were identical. Two diagnostic sites are fixed within still-rejected
sources. No new original Python gate passes. See csharp-caller.json.

### QUAL-170/171

The two global graph drivers and t_constraint_shift_width passed through the C# adapter. C# now elaborates 14/18 entries, 12 distinct sources completed across checks, two variant driver contracts remain separate. Four elaborations remain rejected. No full C# gate or retry credit. See verification/m10/csharp-{graph,alignment}.json.

### QUAL-172

C# b02b55a and VeloSim 3ebbdd1 brought t_std_randomize through its original Python driver. Five focused drivers passed, including four of the seven remaining at QUAL-169. See verification/m10/csharp-tuple.json. No C# full gate credit.

### QUAL-173

The scoped method driver joins the previous five original drivers. Five of seven prior failures pass with C# bba6bec and VeloSim 7e7d98c. See verification/m10/csharp-scoped.json. Two remaining elaboration failures.

### QUAL-174

Seven original drivers passed through C#, including six of the seven previously rejected. C# aedd2c7 and shared VeloSim de12fe7. See verification/m10/csharp-ordered.json. One unique driver remains from the seven.

### QUAL-175 | C# constraint cohort

All seven previous elaboration failures passed their original drivers together, including the two nested object cases. The fresh 18-driver run passed 16 and failed two in 112 s. See verification/m10/csharp-unsigned.json for the seven names, hashes and phase results. No change to the 2,238-driver denominator. No full C# campaign or four-state result.

### QUAL-176 | C# source path correction

The 18 original drivers passed 17/18 in 72 s on the two-state C# route. All seven earlier fixes remain passing. The sole failure requests unsupported identifier protection. See verification/m10/csharp-diagnostics.json. No 2,238-driver gate run or four-state claim.

### QUAL-177 | C# distribution and module scopes

The broader name-selected group improved from 31 to 40 of 165 original drivers, nine gains and zero losses. All 17 previous passes from the narrower 18 remain passing. See verification/m10/csharp-distributions.json. No new full gate count.

### QUAL-178 | C# sequence projection

48/165 focused drivers pass, up from 40 and the original 31. No losses at either checkpoint. All 17 new positive simulations replayed with identical output and 143/143 detected guard sites reached. 117 drivers still fail. The full 2,238 gate remains unrun on this pair. See verification/m10/csharp-sequences.json.

### QUAL-179 | C# typed associative storage

44ceb35 and 5cd67a8 moved the 165-driver diagnostic subset from 48 to 56 first-run passes, eight gains and zero losses in 260 s. Eight separate replays reached 52/52 stop guards. See verification/m10/csharp-associative.json. No 2,238 gate rerun.

### QUAL-180 | C# wide map keys

791a6b0 and ace0940 moved the 165-driver diagnostic subset to 57 first-run passes, no losses. See verification/m10/csharp-widemap.json. All twelve t_constraint_assoc_arr_wide guard sites executed on a separate replay.

### QUAL-181 | C# keyed patterns and arithmetic

c2f9ceb and a492deb moved the 165-driver diagnostic subset to 58 first-run passes, no losses. See verification/m10/csharp-entries.json. The six associative drivers passed separately. See QUAL-181 for two uncalled checks in the basic driver.

### QUAL-182 | Iterator projections and activation lifetime

28a0548 and c197fe7. Fresh cs283full 62/165 in 588 s, 103 failures, 4 gains, zero losses. See verification/m10/csharp-iterator.json. Separate replays reached 69/69 guards.

### QUAL-183 | Class arrays and queue construction

d4b398e and f6c2ab4. Fresh cs284full 64/165 in 481 s, 101 failures, 2 gains, zero losses. See verification/m10/csharp-handles.json. Separate replays reached 8/8 guards.

### QUAL-184 | String state and seeded replay

c384fd9 and 34bb988. Fresh cs285full 67/165 in 353 s, 98 failures, 3 gains, zero losses. See verification/m10/csharp-state.json. Separate replays reached 12/12 guards.

### QUAL-185 | Package container aliases and membership

558e1d1 and d663ff2. Fresh cs286full 69/165 in 438 s, 96 failures, 2 gains, zero losses. See verification/m10/csharp-sets.json. Separate replays reached 21/21 guards.

### QUAL-186 | Weighted choices and production argument capture

b587595 and 3732461. Fresh cs287full 71/165 in 286 s, 94 failures, 2 gains, zero losses. See verification/m10/csharp-choices.json. Separate replays reached 17/17 guards.

### QUAL-187 | Ordered joins and production control

05ceafc and 139d2ba. Fresh cs288full 73/165 in 324 s, 92 failures, 2 gains, zero losses. See verification/m10/csharp-joins.json. Separate replays reached 42/42 guards.

### QUAL-188 | Null object draws

05ceafc and c9f9fc6. Fresh cs289full 74/165 in 276 s, 91 failures, 1 gains, zero losses. See verification/m10/csharp-nulldraw.json. Separate replays reached 3/3 guards.

### QUAL-189 | Typed bounds and randomization hooks

e414740 and afe1bf9. Fresh cs290corrected 76/165 in 304 s, 89 failures, 2 gains, zero losses. See verification/m10/csharp-callbacks.json. Separate replays reached 33/33 guards.

### QUAL-190 | Independent random child chains

e414740 and 4bffe51. Fresh cs291full 78/165 in 340 s, 87 failures, 2 gains, zero losses. See verification/m10/csharp-nested.json. Separate replays reached 36/36 guards.

### QUAL-191 | Finite cyclic domains

8718009 and ef96698. Fresh cs292full 80/165 in 327 s, 85 failures, 2 gains, zero losses. See verification/m10/csharp-cyclic.json. Separate replays reached 20/20 guards.

### QUAL-192 | Per-instance named constraint modes

8718009 and bee56b5. Fresh cs293full 82/165 in 348 s, 83 failures, 2 gains, zero losses. See verification/m10/csharp-modes.json. Separate replays reached 34/34 guards.

### QUAL-193 | Whole-sequence draws and dynamic rows

9bf826b and 43f6845. Fresh cs294full 84/165 in 297 s, 81 failures, 2 gains, zero losses. See verification/m10/csharp-scope-each.json. Separate replays reached 20/20 guards.

### QUAL-194 | Independent soft scalar preferences

746aa50 and 3a13288. Fresh cs295full 86/165 in 297 s, 79 failures, 2 gains, zero losses. See verification/m10/csharp-soft.json. Separate replays reached 14/14 guards.

### QUAL-195 | Graph state and transactional array writes

746aa50 and d6a083b. Fresh cs296full 88/165 in 314 s, 77 failures, 2 gains, zero losses. See verification/m10/csharp-graphstate.json. Separate replays reached 28/28 guards.

### QUAL-196 | Class-qualified static references and implicit draws

f69712b and 7995cd5. Fresh cs297full 91/165 in 307 s, 74 failures, 3 gains, zero losses. See verification/m10/csharp-methods.json. Separate replays reached 5/5 guards.

### QUAL-197 | Bit-counting predicates and failure guard replay

5357aa4 and 361b9ac. Fresh cs298full 93/165 in 317 s, 72 failures, 2 gains, zero losses. See verification/m10/csharp-bits.json. Separate replays reached 25/25 guards.

### QUAL-198 | Process identity, stream ownership and shallow copies

986cb13 and 1867373. Fresh cs299full 96/165 in 366 s, 69 failures, 3 gains, zero losses. See verification/m10/csharp-process.json. Separate replays reached 23/23 guards.

### QUAL-199 | Seed writeback and model-driven binary schedules

986cb13 and a7ba9e2. Fresh cs300full 100/165 in 347 s, 65 failures, 4 gains, zero losses. See verification/m10/csharp-seeds.json. Separate replays reached 15/15 guards.

### QUAL-200 | Scoped literal membership conjunctions

088f894 and cd9f828. Fresh cs301full 101/165 in 342 s, 64 failures, 1 gains, zero losses. See verification/m10/csharp-scopeset.json. Separate replays reached 4/4 guards.

### QUAL-201 | Pure method calls in constraint bounds

0da1a9a and b35dd5f. Fresh cs302full 103/165 in 340 s, 62 failures, 2 gains, zero losses. See verification/m10/csharp-functions.json. Separate replays reached 11/11 guards.

### QUAL-202 | Type specialization and inherited cyclic activation

1c960ff and 528ea5a. Fresh cs303full 106/165 in 358 s, 59 failures, 3 gains, zero losses. See verification/m10/csharp-typebase.json. Separate replays reached 6/6 guards in one driver. Two drivers have no failure guards. Separate generated copies of each exercised 65,536 distinct cyclic values.

### QUAL-203 | Type and width forwarding with explicit caller captures

7d1bfdc and af36f0d. Fresh cs304full 107/165 in 367 s, 58 failures, 1 gains, zero losses. See verification/m10/csharp-forwarded.json. Separate replays reached 2/2 guards.

### QUAL-204 | Positive lint-only contracts and empty scope draws

126d4ec and e7cf753. Fresh cs305full 109/165 in 346 s, 56 failures, 2 gains, zero losses. See verification/m10/csharp-lint.json. Of those passes, 107 ran simulations and 2 were positive lint only. Separate simulations reached 2/2 guards in the lint models.

### QUAL-205 | Validation-only instance randomization

00d9add and 79acf40. Fresh cs306full 110/165 in 359 s, 55 failures, 1 gains, zero losses. See verification/m10/csharp-statecheck.json. Of those, 108 ran simulations and 2 were positive lint only. Separate replays reached 50/50 guards.

### QUAL-206 | Explicit array subsets and struct state reads

c574fce and 3c35995. Fresh cs307full 112/165 in 355 s, 53 failures, 2 gains, zero losses. See verification/m10/csharp-selections.json. Of those, 110 ran simulations and 2 were positive lint only. Separate replays reached 7/7 guards.

### QUAL-207 | Inherited array lengths and iteration predicates

d0614ea and c9091d4. Fresh cs308full 113/165 in 394 s, 52 failures, 1 gains, zero losses. See verification/m10/csharp-quotient.json. Of those, 111 ran simulations and 2 were positive lint only. Separate replays reached 5/5 guards.

### QUAL-208 | Seeded initialization of explicit X fills

c47db2a and a8eb83c. Fresh cs309full 114/165 in 440 s, 51 failures, 1 gains, zero losses. See verification/m10/csharp-resetx.json. Of those, 112 ran simulations and 2 were positive lint only. Five seeded executions reproduced the five original bit strings in a separate run. The Python driver checks variability. This case has no SV failure guards.

### QUAL-209 | Class constraint declarations and external bodies

c569984 and 48d7221. Fresh cs310full 117/165 in 465 s, 48 failures, 4 gains, one loss. t_randomize regressed at 66:9 with RAND_ORDERED mixed constraint contracts. The explicit empty rule must use the surrounding ordered distribution representation. This is an intermediate failed checkpoint. See verification/m10/csharp-prototypes.json. Of those, 114 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 5/5 guards in the two guarded drivers. See the report for the unguarded construction and compile-only checks.

### QUAL-210 | Shared mode ownership and ordered neutral factors

cc0150f and dc816b3. Fresh cs311full 120/165 in 459 s, 45 failures, 3 gains, zero losses. See verification/m10/csharp-sharedmode.json. Of those, 117 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 84/84 guards.

### QUAL-211 | Forked process scopes and deferred weighted branches

340e464 and 54a1a23. Fresh cs312full 122/165 in 511 s, 43 failures, 2 gains, zero losses. See verification/m10/csharp-forkstate.json. Of those, 119 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 4/4 guards.

### QUAL-212 | Guarded pins and live module queue state

7dc0074 and 03104ba. Fresh cs313full 124/165 in 406 s, 41 failures, 2 gains, zero losses. See verification/m10/csharp-guardedpin.json. Of those, 121 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 8/8 guards.

### QUAL-213 | Bounded integer powers and inverse draws

bfb50f0 and 3be4250. Fresh cs314full 125/165 in 412 s, 40 failures, 1 gains, zero losses. See verification/m10/csharp-powers.json. Of those, 122 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 6/6 guards.

### QUAL-214 | Joint sampling for small nested interval graphs

b84a713 and 4ecae90. Fresh cs315full 126/165 in 424 s, 39 failures, 1 gains, zero losses. See verification/m10/csharp-mixedgraph.json. Of those, 123 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 1/1 guards.

### QUAL-215 | Total solve order with conditional membership

c6297fc and 15085a2. Fresh cs316full 127/165 in 438 s, 38 failures, 1 gains, zero losses. See verification/m10/csharp-chain.json. Of those, 124 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 13/13 guards.

### QUAL-216 | Qualified struct members and shared union storage

762d5e4 and b86c1c5. Fresh cs317full 129/165 in 488 s, 36 failures, 2 gains, zero losses. See verification/m10/csharp-members.json. Of those, 126 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 13/13 guards.

### QUAL-217 | Whole-array uniqueness across inherited enum fields

553b679 and a870c12. Fresh cs318full 130/165 in 407 s, 35 failures, 1 gains, zero losses. See verification/m10/csharp-wholeunique.json. Of those, 127 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 1/1 guards.

### QUAL-218 | Fixed handle array ordering and live queue bounds

b4a2be9 and 977de7c. Fresh cs319full 132/165 in 429 s, 33 failures, 2 gains, zero losses. See verification/m10/csharp-objectarray.json. Of those, 129 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 16/16 guards.

### QUAL-219 | Dynamic shift limits and sibling identity

0f0f7a3 and b20d236. Fresh cs320full 134/165 in 425 s, 31 failures, 2 gains, zero losses. See verification/m10/csharp-shiftlimit.json. Of those, 131 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 15/15 guards.

### QUAL-220 | Priorities across nested and inherited handles

ee211a7 and 2337d77. Fresh cs321full 136/165 in 447 s, 29 failures, 2 gains, zero losses. See verification/m10/csharp-objectpins.json. Of those, 133 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 12/12 guards.

### QUAL-221 | Fixed array recurrences and interface class construction

37209d4 and 6a40f4f. Fresh cs322full 138/165 in 431 s, 27 failures, 2 gains, zero losses. See verification/m10/csharp-previous.json. Of those, 135 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 8/8 guards.

### QUAL-222 | Width parameters, wide cyclic draws and packed reductions

6abd662 and d08b6a1. Fresh cs323full 140/165 in 454 s, 25 failures, 2 gains, zero losses. See verification/m10/csharp-reductions.json. Of those, 137 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 55/55 guards.

### QUAL-223 | Virtual child draws and nested enum fields

5c8d43d and 959c485. Fresh cs324full 142/165 in 461 s, 23 failures, 2 gains, zero losses. See verification/m10/csharp-dispatch.json. Of those, 139 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 38/38 guards.

### QUAL-224 | Implication gates and independent weighted tables

f87778f and 550de66. Fresh cs325full 144/165 in 454 s, 21 failures, 2 gains, zero losses. See verification/m10/csharp-weighted-tables.json. Of those, 141 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 36/36 guards.

### QUAL-225 | Production exits and public flat access

4705375 and b8bd7aa. Fresh cs326full 146/165 in 468 s, 19 failures, 2 gains, zero losses. See verification/m10/csharp-sequence-exits.json. Of those, 143 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 8/8 guards.

### QUAL-226 | Inherited modes and signed equality choices

a21b3f4 and 2cd91f2. Fresh cs327full 147/165 in 474 s, 18 failures, 1 gains, zero losses. See verification/m10/csharp-equality-choice.json. Of those, 144 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 21/21 guards.

### QUAL-227 | Joint queue sizing and retained handle arrays

e072979 and fc3d238. Fresh cs328full 148/165 in 483 s, 17 failures, 1 gains, zero losses. See verification/m10/csharp-queue-growth.json. Of those, 145 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 21/21 guards.

### QUAL-228 | Guarded predecessor constraints on fixed arrays

15f050c and ec9ec1c. Fresh cs329full 149/165 in 515 s, 16 failures, 1 gains, zero losses. See verification/m10/csharp-fixed-grids.json. Of those, 146 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 8/8 guards.

### QUAL-229 | Compiled startup fragments and width-aware random draws

15f050c and 0d45a19. Fresh cs330full 150/165 in 535 s, 15 failures, 1 gains, zero losses. See verification/m10/csharp-random-stream.json. Of those, 147 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 6/6 guards.

### QUAL-230 | Fixed-array reduction limit diagnostics

b20261e and 108b80f. Fresh cs331full 151/165 in 514 s, 14 failures, 1 gains, zero losses. See verification/m10/csharp-reduction-limit.json. Of those, 147 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output.

### QUAL-231 | Forward-bound finite sets and wide nonzero random fields

6691468 and 8681c85. Fresh cs332full 152/165 in 495 s, 13 failures, 1 gains, zero losses. See verification/m10/csharp-packed-sets.json. Of those, 148 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Separate instrumented replay reached 5/5 guards.

### QUAL-232 | Mixed row domains and complete iteration

43e3815 and 91de114. Fresh cs333full 153/165 in 496 s, 12 failures, 1 gains, zero losses. See verification/m10/csharp-row-domains.json. Of those, 149 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Separate instrumented replay reached 15/15 guards.

### QUAL-233 | Guarded implications and conditional soft cancellation

189f5f2 and 2fda5c6. Fresh cs334bfull 154/165 in 501 s, 11 failures, 1 gains, zero losses. See verification/m10/csharp-guard-trees.json. Of those, 150 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Separate instrumented replay reached 35/35 guards.

### QUAL-234 | Element and record solve order

b4c3c1f and 76ce3cd. Fresh cs335full 155/165 in 515 s, 10 failures, 1 gains, zero losses. See verification/m10/csharp-element-order.json. Of those, 151 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Separate instrumented replay reached 5/5 guards.

### QUAL-235 | Sparse string tuples and aggregate arrays

031741c and bac7ef7. Fresh cs336full 156/165 in 506 s, 9 failures, 1 gains, zero losses. See verification/m10/csharp-aggregate-arrays.json. Of those, 152 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Separate instrumented replay reached 18/18 guards.

### QUAL-236 | Factored scalar predicates and signed literal provenance

c7ac3f3 and 296f170. Fresh cs337full 156/165 in 502 s, 9 failures, 0 gains, zero losses. See verification/m10/csharp-word-predicates.json. Of those, 152 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The separate 257-run operator experiment reproduced seven line 105 stops. No retry credit.

### QUAL-237 | Transactional retained handle projections

03125a2 and 0c5ab9d. Fresh cs338full 156/165 in 509 s, 9 failures, 0 gains, zero losses. See verification/m10/csharp-retained-handles.json. Of those, 152 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The handle probe reached 384 member checks. The upstream Foo >= int comparison remains a failure. No retry credit.

### QUAL-238 | Arrays of records and nested containers

3bb3955 and 2ea0365. Fresh cs339full 157/165 in 497 s, 8 failures, 1 gains, zero losses. See verification/m10/csharp-record-columns.json. Of those, 153 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The complex struct driver passed. Its original replay covered 38/40 guards. Separate populated copies reached the remaining two and both corruptions stopped as expected. No retry credit.

### QUAL-239 | Keyed scalar class export and protected conflict diagnostics

19701cd and 98faf0c. Fresh cs340full 158/165 in 501 s, 7 failures, 1 gains, zero losses. See verification/m10/csharp-protected-identifiers.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The protected warning driver executed and matched ten diagnostics exactly. See QUAL-239 for the seven remaining cases. No retry credit.

### QUAL-240 | Wildcard state and binary64 checks

5efee45 and 700c165. Fresh cs341cfull 158/165 in 504 s, 7 failures, 0 gains, zero losses. See verification/m10/csharp-wildcard-state.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Corrected two historical false positives in t_math_real_random and t_randomize_real. The original t_randomize_null_unsup source now builds, with six observed check-only calls in supplemental execution. Its incompatible driver contract stays open along with the other six cases. No retry credit.

### QUAL-241 | Ragged dynamic sizes and live signed state

e65609d and a7cc308. Fresh cs342full 158/165 in 501 s, 7 failures, 0 gains, zero losses. See verification/m10/csharp-row-state.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The original t_randomize_method_types_unsup source returned success twice in supplemental execution. Its error golden stays unresolved. The row oracle checked 17,920 combinations and the nested oracle observed all 281 legal tuples in 16,384 draws. No retry credit.

### QUAL-242 | Live recursive receivers and nested state windows

72a2eff and 14d6074. Fresh cs343full 158/165 in 500 s, 7 failures, 0 gains, zero losses. See verification/m10/csharp-live-receivers.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The live graph oracle agreed on 32,768 combinations. Supplemental register checks caught two injected errors that the original startup blocks missed. Seven unresolved contracts as in QUAL-239. No retry credit.

### QUAL-243 | Handle keys, paired logic keys and prefix and postfix updates

17b48f7 and cb67491. Fresh cs344full 158/165 in 594 s, 7 failures, 0 gains, zero losses. See verification/m10/csharp-typed-maps.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Two of eight original associative drivers now pass in a separate group. A stronger test caught an incorrect postincrement missed by the t_assoc2 finish contract. Seven unresolved contracts as in QUAL-239. No retry credit.

### QUAL-244 | Typed aliases and non-mutating defaults

e91f716 and 2465281. Fresh cs345full 158/165 in 622 s, 7 failures, 0 gains, zero losses. See verification/m10/csharp-map-defaults.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Three of eight original associative drivers now pass in a separate group. Verilator differs on missing-key reads. Seven unresolved contracts as in QUAL-239. No retry credit.

### QUAL-245 | Fixed module initializer placement

C# fc97e77 with 2bb037b. The fresh 19-driver diagnostic accepted six simulations and failed thirteen. Two more initialized-array cases now pass beyond the three earlier map fixes. No retry credit. See verification/m10/csharp-fixed-init.json. The fresh full inventory B launch is recorded separately in csharp-snapshot-b.json. Prior inventory A accepted 760 including 715 simulations, with 1,477 failures and one skip.

### QUAL-246 | Direction-sensitive fixed array copies

C# fc97e77 and VeloSim b2faa4e. In cs347arrays, 13 of 43 drivers ran accepted simulations. There were 29 failures and one upstream skip. Six additional accepted simulations compared with inventory A and no losses in this group. Only t_array_rev changed in the 19 cases shared with QUAL-245. See verification/m10/csharp-positional-copy.json. The second full inventory started before this change.

## C# checkpoints QUAL-247 through QUAL-253

Inventory B finished at 768 accepted out of 2,238. Of these, 724 executed simulations and 44 were non-simulation contracts. There were 1,469 failures and one skip. Net change from inventory A is eight acceptances. No full result includes later focused work. The rand|constr slice remains 158/165 including 154 simulations and 110 recovered of the original 117.

* QUAL-247 restored projected sort, search, mapping and reduction behavior in t_array_method and t_dynarray_method.
* QUAL-248 exposed two typed import regressions. QUAL-249 restored both and reached 20/20 generic interface drivers with the prior 55 simulation controls intact.
* QUAL-250 recovered five child-array drivers. QUAL-251 restored the lost t_param_array simulation. The t_param_array9 compile-only loss is open.
* QUAL-252 reached 86/99 on an expanded interface sample. QUAL-253 accepted all 32 original generic and multidimensional interface drivers in a separate run. See the reachability limits below.

All counts are for two-state C# graphs. C++ and Rust frontend parity remains tracked in frontend issue 58. The four-state route and performance leadership are unmeasured in these runs.

Instrumented replays matched all 32 original logs. Only 20 drivers reached their generated failure guards. Twelve terminate at time zero. They are explicitly separated in csharp-range-contract.json. The frozen C campaign began 18:55:45 UTC on Dec 16 with the QUAL-251 pair and is still pending. No later result is substituted.

## QUAL-254 through QUAL-258 | C# associative storage

On v5.050 the eight t_assoc* contracts moved from 3/8 in inventory B to 4, 5, 7 and 8 simulated successes in independent focused rounds. The last round cs360typed passed 17/17 in 92 seconds with three workers. It includes those eight and nine adjacent drivers. t_foreach_delete and t_sys_readmem_assoc had failed directly on QUAL-257. Ten matching diagnostic replays reached 271/271 identified failure guards. No retries, driver changes or full inventory credit.

The earlier cs359full matched all 165 rand|constr IDs, driver hashes, phase status vectors and accepted IDs in cs348full. The 505 second run accepted 158, including 154 simulations. The historical recovery is still 110/117. The seven open contracts in QUAL-239 remain separate from the seven restored array-related drivers. The complete QUAL-257 compiler_csharp_packed CTest passed 1/1 in 1087.02 seconds.

## Frozen inventory C | Reconciled on 2026-12-16

cs2238c353 completed in 4462 driver seconds at two workers. Verilator v5.050 revision 848d926ebd4addacacd294dc84e35d9d4ae8078c, C# ea0883ba8e4321a1210d2f43cbd18f5fcaca6630 and VeloSim 3b4e0abc21dc4f033e29d68aa4c14486fc6bbdbb. This is QUAL-251, predating the focused improvements above. All 2238 driver IDs and hashes matched B. No retries. Framework acceptance rose from 768 to 800. Of these 757 had accepted simulations and 43 had no simulation. There were 1437 failed contracts and one upstream skip, t_array_pattern_enum. Zero semantic qualifications. Flakiness and total confirmed semantic failures are unmeasured.

Thirty-five simulations were gained and two lost. One compile-only acceptance was lost. Separate cs360loss confirmed all three losses at QUAL-258. Check the two selectOut range bindings and the two-argument ShiftIf.update before adding features. The 165 rand|constr driver statuses and verdicts matched QUAL-257 and QUAL-258. The historical tally remains 110/117.

See verification/m10/csharp-inventory-c.json and csharp-inventory-c.tsv for the full matrix, comparison and frozen build hashes. Do not add the later focused recoveries to these totals.

## 2026-12-16 | QUAL-259 through QUAL-263

Latest verified focused pair is 829d9c8098dbf2037ed4afc9759c601da720902e and ccceffcb1bfcf7c216f666db3c86b7dfb5bfbc46, C# two-state. The five selections ran 130 contracts across 105 distinct original driver IDs. Every driver hash matched inventory C. Eighteen previously failing IDs were accepted in the most recent focused observation of each and no prior C acceptance was lost in these selections. The pairs differ and include earlier improvements. These comparisons do not change the full score. See verification/m10/csharp-focused-259-263.json.

QUAL-260 recovered all three inventory C losses including one compile-only case. QUAL-261 recovered t_cast_types. QUAL-262 recovered t_queue_init and t_typename_min. QUAL-263 recovered t_cast_class, t_castdyn and the expected failure t_castdyn_run_bad. The last completed full run remains inventory C at 800 accepted, 1,437 failed and one skipped. No overall qualification credit. Inventory D, the newest packed CTest and the cs365full randomization run were in progress at 21:09 UTC. The earlier cs363full matched all 165 prior verdicts and phase vectors at 158 accepted including 154 simulations. Of 117 historical failures, 110 are restored and seven remain open.

## C# inventory D and QUAL-264 through QUAL-267, 2026-12-16

The frozen two-state gate at c7939acf7c9ec8794a2d7abdbfdd3abfd46af20c / 1084cc627110e25119ccdee8be2e4264e1068438 ran v5.050 revision 848d926ebd4addacacd294dc84e35d9d4ae8078c, three workers on the Windows SDK 11.0.101 and Ubuntu-24.04 clang++-19 Release setup. All 2,238 original IDs and driver hashes matched C. 816 first-run framework acceptances with 772 simulations, 1,421 failures and one upstream skip. D recorded 639 adapter unsupported failures and no timeout or kill event. Flakiness, distinct infrastructure failures beyond observed exits and exact semantic failure counts remain unmeasured. The single lost simulation t_enum_value_assign was restored in a later focused run. See verification/m10/csharp-inventory-d.json and .tsv in ba52ccd. No focused result changes D.

| Qualification | C# producer | VeloSim | Original drivers accepted | Evidence under verification/m10 |
| --- | --- | --- | ---: | --- |
| 264 | d80943be1f801551e149013955fb2ee76e182f19 | cefaf6a47a36098e8fdda81b9967852d8346bc3c | 21/40 | csharp-bounded-queues.json |
| 265 | e6fd1993d27acb2f403b47b6fbcd50c221055481 | f04c163291830083946ed07adf33ba1940912b23 | 30/44 | csharp-dependent-enums.json |
| 266 | 38b3b541582e6844d1ab0b26becce84bd6b88bae | 6ac33f62f32c0516e0bd93037b22c6aabc1c554d | 5/9 | csharp-packed-enums.json |
| 267 | 062f8e4bd77b405c0862d2e58949cdc1f5cb82d8 | d000ee89310fd397efe6dfca04e925e9f6508bd4 | 26/40 | csharp-queue-slices.json |

Each focused run used 3 workers without retries. These are overlapping samples. The full C# packed CTests at QUAL-263, 264 and 266 passed 1/1 in 1066.05, 797.45 and 827.86 seconds respectively. All were checked against their input digests. The QUAL-265 reader was unchanged from 264 and exercised by the targeted six checks.

QUAL-268 used 2ab277db1d202b31e9be114908dfbe855eab7d5c / 4c22a1a24a997763f2cdce711c81a51d08c26b6e and retained the QUAL-267 native executable. 16/25 accepted on cs370rows with 428/428 identified guards observed. On cs369full the unchanged result is 158/165 accepted with 110 of 117 restored. The later original gate cs2238e370 launched at 22:04:32 UTC and cannot be counted until reconciliation. See verification/m10/csharp-live-rows.json and csharp-focused-264-268.json. Across 92 distinct latest focused observations in QUAL-264..268 there were nine gains against D with no observed losses. Only seven of these gains came after QUAL-263. Never add focused results to a frozen campaign.

QUAL-269 used 8653a9125e620495dff75d4fbdd9de86ead6007a / 72b9229a675a4c63f11e741ffa4e4b970c55c5f6, the same native reader, and the same v5.050 source revision. cs371queries passed 16/16 with 258/260 identified guards observed. The only additional gain was t_queue. No focused losses were observed. See verification/m10/csharp-live-queries.json. Do not assume performance or semantic equivalence from a driver pass. Next prioritize typed nested queues and row value copies.

## 2026-12-16 | QUAL-270 to QUAL-275

Frozen inventory E on QUAL-268 increased framework acceptance from 816 to 836 of 2,238 (+20), accepted simulations from 772 to 791 (+19), with no lost acceptance, 1,401 failures and one skip. No forced results or detected timeout/kill events. Unverified semantic count and flakiness remain unknown. QUAL-239's seven exceptions persist, 110 of 117 historical failures recovered. Inventory F on f1055e201b83cb315e7ee4546229c20750f70128 and 5ca1d9504aa71da1c7e35d8c5ca04efca7f4897c is in progress. All eight original t_dynarray drivers passed in cs377fold. All eight t_assoc passed in cs376allocation. The newest class cast probe exercises automatic storage across two entries.

See verification/m10/csharp-focused-270-275.json for paired revisions and scope. Full compiler_csharp_packed passed 1/1 in 1,054.92 seconds on build369, 1,196.30 seconds on build371 and 1,237.66 seconds on build373. Checked frozen manifests. build376 is pending. Concurrency differs, so these times do not establish a performance trend.

## QUAL-279 | C# arrays and records

C# 566ec27 and reader build380 accepted 17/22 focused cases. The preceding 25/26 selection on ba0471a includes all eight associative array drivers. No addition to frozen inventory F. See m10-qualification.md and the reports for QUAL-277 through 279.

## Inventory F | Frozen QUAL-275 (2026-12-17 UTC)

The original v5.050 gate accepted 845 of 2,238 drivers on the first run in 3,152 s, up nine from E with no acceptance losses. 800 accepted drivers ran simulation, including four expected simulation failures. Another 42 compiled only, two linted successfully and one matched an expected compile diagnostic. 1,392 failed and t_array_pattern_enum skipped. Exit 10. Never pool the later focused results. No timeout or kill status and no forced result were observed. Flakiness and the count of independently proven semantic failures remain unmeasured. No automatic qualification credit.

## QUAL-280 | Packed keys and function calls

Two more focused acceptances in cs382packed. No updated full number until inventory G completes. Frozen F remains 845/2238, including 800 with simulation.

## QUAL-281 | Portless array constant functions

cs383static accepted 10/14. t_param_array3 recovered in this selection. The frozen full result remains 845/2238 accepted including 800 simulated. Inventory G and full packed CTest are running on separate revisions.

## QUAL-282 | Instance-specific int array parameters

cs385arrays recovered t_param_array2 and t_param_array8. G excludes both changes. Next handle typed text and packed struct array overrides.

## QUAL-283 | Typed string, wide and packed record parameters

cs386typed recovered t_param_array7. Seven of eight selected t_param_array through t_param_array8 drivers accepted. Investigate the remaining array-valued function in t_param_array5. G predates these changes.

## QUAL-284 | Return fixed arrays by position

cs387return accepted 20/20, including all eight t_param_array drivers. Unchanged build386 with pinned387. These focused results are separate from frozen inventory G.

## QUAL-285 | Bind interface aliases through actual receivers

All 24 original t_lparam_assign_iface drivers accepted in cs389iftypes (34/40 overall). Seven of the 24 have no stop sites. Full inventory G predates these changes.

## QUAL-286 | Check multidimensional override shape

cs390rowbind accepted 13/13. Recovered t_interface_derived_type and separately tested nontrivial matrix values in csharp_rowbind.sv. No updates to frozen G.

## QUAL-287 | Inherit interface port headers and resolve concatenation widths

cs391ifwidth accepted 19/23 including the three new recoveries since cs389iftypes. Separate from the frozen gate. All 17 guards reached across t_interface_hierparam_bits and t_interface_param_dependency.

## QUAL-288 | Context-size integral masks and check delayed interface outcomes

cs392castmask accepted all 17 including four previously failing nested interface drivers. Separate delayed checks passed and rejected a wrong expected value. No four-state run.

## Inventory G | Frozen QUAL-280, 2026-12-17 UTC

853/2238 accepted including 808 simulations. Eight more than F without losses. 1384 failures and one skip. QUAL-281 through 288 are outside this frozen run.

## QUAL-288 | Associative arrays and open contracts, 2026-12-17 UTC

At QUAL-288 all 13 focused associative drivers accepted. Seven historical failures reproduced. Full H remains active. Earlier QUAL-285 packed CTest passed 1/1.

## QUAL-289 | Fixed array fields in constants and nested type aliases

QUAL-289 C# 30/31 original drivers accepted including all 17 t_lparam_dep_iface, with 95/95 observed guards. Full inventory H and packed 392 started earlier on QUAL-288.

## QUAL-290 | Interface header nets, modport paths and generated consumers

12/13 focused original drivers accepted with 10 gains against 394, including t_interface_gen2,3,4,8 and input_port_assign with their no-inline variants. Full packed CTest on QUAL-288 passed in 1725.38 s. H remains separately frozen.

## QUAL-291 | Unpacked record slices and signed storage bounds

Pinned397 passed 243 units and 116 properties. t_array_in_struct recovered with 16 reached guards on build386. The strengthened recordslice probe exposed an independent negative-bound defect, fixed and tested in build398.

## QUAL-292 | Context-sized packed record assignments

Two more original drivers recovered for packed record patterns. 13/15 accepted, including a rerun of the array slice driver with the updated reader. Full CTest build399 uses this checkpoint. Inventory H predates these changes.

## QUAL-292 | Typed associative array recheck and matched driver outcomes

The independent cs398maps run accepted all eight t_assoc drivers and all five selected associative randomization drivers. The seven historical open contracts still fail. All 20 driver hashes, phase status vectors and verdicts match QUAL-288. The earlier full recovery count stays at 110/117, including 106 simulations. No new full-suite result is claimed. Across four successive changes 23 distinct original drivers changed from failure to acceptance in matched groups. See verification/m10/csharp-typed-arrays-292.json.

## Inventory H | Frozen QUAL-288, 2026-12-17 UTC

906/2238 original driver acceptances, including 861 with simulation. Net +53 vs G, with 54 newly accepted simulations and one loss. 1331 failures and one skip. No retry or semantic qualification credit. Frozen C# 8a9ec669602a1bfec83ad4b8be7ec12268f5379d, VeloSim e436b1d3efb933c7fd0ce6b1fdc1bcaef176a60d. See verification/m10/csharp-inventory-h.json and csharp-inventory-h.tsv.

## QUAL-293 | Constant declaration defaults in unpacked records

11/12 focused original drivers accepted. t_struct_unpacked_init and its parameter variant gained, with 86/86 observed guards across all accepted cases. The %p rendering gap remains. Inventory I and CTest build399 are on QUAL-292.

## QUAL-294 | Specialized interface widths through nested receivers

27/29 original interface drivers accepted with simulation, 72/72 recognized guards reached. Frozen QUAL-292 CTest passed in 1608.67 s. Inventory I still uses QUAL-292.

## QUAL-295 | Resolve integral record pattern type keys

16/18 original drivers accepted. Type-key probe passed end to end. No new driver gain claimed. Nested records remain open.

## QUAL-296 | Place constant array keys and spliced ranges

Two array driver gains vs H. 21/24 accepted including 20 simulations on the selected group. Keep these separate from inventory I and the historical randomization cohort.

## QUAL-297 | Resolve class member types in the selected specialization

8 original driver gains from 16 class and module tests. All 22 recognized guards reached. Independent Slang and Verilator disagreement on simultaneous class specializations recorded.

## QUAL-298 | Canonicalize caller class arguments

10/16 class group accepted with 24/24 recognized guards reached. Two gains since QUAL-297. t_param_pattern3 has no stop sites, so the independent classactuals probe checks handle identity.

## QUAL-299 | Keep full packed record values in class specialization identity

23/36 accepted with simulation. All 13 earlier associative successes retained, seven historical randomization contracts open. Class record width fixed, same-time finish still blocks t_mod_param_class_typedef7.

## QUAL-299 | Active runs

Build400 and cs2238i398 remain in progress. See m10-next-session.md for revisions and commands. QUAL-294 source revision metadata restored in the handoff and JSON. Driver results unchanged.

## QUAL-300 | Bind static members to concrete class specializations

9/19 selected static class drivers accepted. Three static function cases gained versus H and all five recognized guards ran. Independent width disagreement with Verilator retained.

## QUAL-301 | Select the declaring class through nested scopes

11/19 class and static drivers accepted, two gains from qualified static access with all 19 new guards observed.

## Inventory I | Frozen QUAL-292, 2026-12-17 UTC

957/2238 original driver acceptances, 912 with simulation. Net +51 versus H and no losses. 1,280 failed and one skipped. Frozen C# d883b7a050780e684127013a41db65b9ff007e1a and VeloSim 4271dc37b7f0ec0aae860f5c740ed2bc635e98c6. See verification/m10/csharp-inventory-i.json and csharp-inventory-i.tsv. No retries or semantic qualification credit.

## QUAL-302 | Distinguish type template declarations from executable defaults

16/23 focused class acceptances with 76/76 recognized guards. Both concrete-only requests gained. Directly used invalid defaults still reject. Full packed CTest on QUAL-299 passed in 1353.64s.

## QUAL-303 | Required type parameters and concrete bases

20/29 accepted including 19 simulations on pin 413. Keep J frozen on 412.

## QUAL-304 | Typed associative keys supplied as class type parameters

Pin 414 accepted 35/52 focused drivers including 34 simulations. Typed associative subgroup 13/13 with two unreached guards. The other seven QUAL-239 contracts remain open.

## QUAL-305 | Enum class identity, static map storage and inherited constants

Pin 416 accepted 38/56 including 37 simulations. The seven historical contracts stayed open. Three new class and enum simulations passed.

## QUAL-306 | Enum order and names across class specializations

Pin 417 accepted and simulated 9/13 focused enum and class drivers. t_class_param_rewrite recovered. The two-state gate remains the original 2,238.

## QUAL-306 checkpoint | C# classes and typed associative keys

Latest tested pair VeloSim 465e858358c3571bd229261f8e75266a2d0f547b with frontend 03c3b23752fba68d13ac5e04dbebb987ec471abe. Original v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c, C# two-state only. Windows .NET 11.0.101 Release, Linux clang++-19 -O3 -fvectorize -fslp-vectorize. Shared reader SHA256 e0159e10db231ce53a8443654c657da74c259c5f5c00958a876f39bd7f21ee53. Deferred frontend ports are tracked in [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7794795615).

957/2238 original driver acceptances, 912 with simulation. Net +51 versus H and no losses. 1,280 failed and one skipped. Frozen C# d883b7a050780e684127013a41db65b9ff007e1a and VeloSim 4271dc37b7f0ec0aae860f5c740ed2bc635e98c6. See verification/m10/csharp-inventory-i.json and csharp-inventory-i.tsv. No retries or semantic qualification credit. Of the 165 rand|constr cases, 158 accepted including 154 simulated. The historical 117 still have 110 recovered including 106 simulated. Four driver contracts require incompatible scenario and diagnostic behavior, two inputs fail independent language checks and one draw exposes a difference between a constrained expression and its check. See QUAL-239 through QUAL-241. Subsequent wildcard and dynamic-array improvements do not change those driver contracts.

Compare the most recent selection per ID across QUAL-300 through QUAL-306 with I. The 61 shared names and driver hashes account for 23 acceptances in I and 41 in the focused observations, including 40 simulations. Eighteen I failures now accepted on focused runs, 17 with simulation and one compile-only. One of the 18, t_class_param_typedef6, already appeared in the QUAL-293 through 299 comparison. No I acceptances lost in these selections. This comparison spans multiple revisions. Full J and the latest packed CTest were in progress at handoff.

## QUAL-307 | Enum navigation inside constant functions

t_enum_const_methods passed its original driver after the line 49 enum_last failure. Next inspect member and runtime chains in t_enum_name3 and t_enum_type_methods.

## Inventory J | Frozen QUAL-302, 2026-12-17 UTC

989/2238 accepted, 944 simulated, 1248 failed and one skipped. The 32 gains from I all ran simulation. No lost acceptances. This counts original driver outcomes only. See verification/m10/csharp-inventory-j.json and matching TSV. Separately pin417 passed compiler_csharp_packed and repeated 158/165 randomization outcomes, 110/117 historical recoveries including 106 simulations. Seven contracts remain open.

## QUAL-308 | Runtime enum method chains and packed fields

t_enum_name3 passed and t_enum_type_methods reached the enum literal formatting check at 69. t_class_enum still formats a handle numerically.

## QUAL-309 | Queue and dynamic input defaults

t_class_static_default_arg and t_queue_empty_pin both passed in a 40-driver sample. Direct seven-source recheck shows all three syntactically valid unsupported diagnostic probes now compile, still zero new driver acceptances for that set.

## QUAL-310 | Nominal literals and aggregate enum presentation

30/31 enum, class and associative drivers passed. Both formatting failures now pass and t_enum_type_pins remains blocked on forever_stmt.

## QUAL-311 | Synchronous forever with a loop-local break

31/31 of the QUAL-310 group accepted on build407. In the combined sample with 28 additional forever users, 35/59 accepted. Inventory K and full CTest build407 started separately.

## QUAL-312 | Group the first packed reader diagnostic

The previous tool grouped 265 of J's 273 generation failures by the reader's class, call and task counts. The corrected tool accounts for all 273 IDs exactly once across 67 groups in csharp-diagnostics-j.json. These are initial diagnostics, not verified causes. The largest groups include 30 hierarchical references, 25 unresolved references, 21 nested fork frames and 15 unresolved functions. Six of the first 30 use modport expressions. Compare simple identity aliases, forwarded interfaces and nested views before attempting general expression ports.

## QUAL-313 | Bind explicit scalar modport views

All six expression modport drivers passed. The 17-driver group has two remaining failures at t_interface_modport_hier.v:127 with and without inlining. Inventory K predates this fix.

## QUAL-313 | Frozen campaigns and current frontend

The two-state C# gate is the 2238 unmodified v5.050 simulator and simulator_st Python drivers at 848d926ebd4addacacd294dc84e35d9d4ae8078c. J remains the last complete result, 989 accepted including 944 simulations, 1248 failures and one skip. No retry credit, no semantic qualification claim. QUAL-309 rechecked the seven remaining historical failures directly. Preserve the exact driver goldens and random seed. 110/117 recovered, 106 simulated, also confirmed by the separate 165-driver run.

Check Ubuntu-24.04 /tmp/m10dev1212 and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222. Verify each directory exists. All times UTC 2026-12-17. Three jobs started.

* build407/ct407 at 05:02:39, PID 1933020, pin421 QUAL-311. build408/ct408 at 05:12:27, PID 1962077, pin423 QUAL-313. Each runs compiler_csharp_packed, 6800s CTest timeout. Inspect .log, .exit, .done and Windows pin directories ct407.err and ct408.err. From the appropriate build directory run sha256sum -c --quiet inputs.sha256 cli.sha256 ct407.sha256 or replace ct407 with ct408.
* Inventory K cs2238k421 started 05:04:26, PID 1935486. Three workers, frozen QUAL-311, .NET 11.0.101 Release and clang++-19 -O3 -fvectorize -fslp-vectorize. Inspect campaign.log, exit, complete.utc, reconcile.log, drivers.jsonl, summary.json, baseline.json and pinned421/gate.stderr. From its test_regress use sha256sum -c --quiet ../inputs.sha256 and python3 -B velosim_compare.py ../../cs2238j412 ../../cs2238k421. Compare identities, phase statuses and accepted sets of the 165 and 117, inspect every loss, publish JSON and TSV like J. Never add focused deltas. K excludes the alias changes.

## QUAL-314 | Arrayed interface connections and fixed-bit clock drivers

Both hierarchy variants recovered. Focused 42/53 with 40 simulations, +8 acceptances vs J including six earlier aliases. Build409 adds fixed-bit internal clock provenance after the focused driver run. K remains frozen at QUAL-311.

## QUAL-315 | Instance arrays and whole unpacked words

Four further instance-array drivers accepted, 22/32 focused simulations. K excludes these changes. No full inventory extrapolation.

## QUAL-316 | Packed slices and concatenated destinations

t_inst_array_partial recovered through distributed selected connections. Focused 11/17 simulated. The frozen K run excludes these changes.

## QUAL-317 | Unpacked parameter slices in local constants and overrides

t_inst_array_slice accepted on pin427. 26/30 focused, 25 simulations, 3 failed, 1 skipped. Reference disagreement on a separate opposite-range probe documented in qualification.

## QUAL-318 | Packed words in fixed unpacked arrays

All six original t_inst_array drivers simulated and reached all 18 identified checks. The broader focused set accepted 21/24. No additions to inventory K.

## QUAL-319 | Rooted and enclosing module references

Recovered the three t_var_dotted1 driver variants with the same C# writer and an updated shared reader. Focused 13/25. No gate extrapolation.

## Inventory K | Frozen QUAL-311, 2026-12-17 UTC

The original 2,238 simulator and simulator_st drivers accepted 1,006 cases including 960 simulated, 43 compile-only, two positive lint and a diagnostic. 1,231 failed and t_array_pattern_enum skipped. All IDs and hashes match J. 17 new simulations, one additional compile-only acceptance and one lost simulation. K predates QUAL-313 onward. No retry or focused additions. This is framework acceptance, with no semantic qualification credit.

The sole lost acceptance, t_randomize_std_static, failed generation on the scope draw at line 37. Its writable enum target was mistaken for an enum method receiver. All 165 randomization/constraint identities matched J and 164 phase vectors and verdicts matched. K accepted 157/165, 153 simulated. Of the 117 historical failures, 109 recovered including 105 simulations and four compile-only cases. The original seven and the new regression remain failures in K.

## QUAL-320 | Resolve array storage through generated hierarchy

Both t_var_dotted2 drivers and t_gen_for recovered in the focused generated-scope run. Pin433 build410 accepted 32/44. These are outside K.

## QUAL-321 | Restore scope randomization with enum targets

The sole K regression t_randomize_std_static passes in the focused check. 13/20 accepted including 11 simulations. Await independent L reconciliation before changing inventory counts.

## QUAL-321 | C# continuation after inventory K

K completed at 06:03:33 UTC with 1006/2238 framework acceptances including 960 simulations, 1231 failures and one skip. Relative to J, 17 new simulations, one compile-only gain and one lost simulation. The sole loss t_randomize_std_static passed in the QUAL-321 focused run. Preserve the historical 117 denominator. K recovered 109/117 with 105 simulated. The seven older contracts are described in QUAL-239 and QUAL-309. Do not add the focused gain to the inventory.

Next split the 438 generic standalone adapter rejections using the actual driver arguments at tools/M10Qualification/velosim_backend.py lines 258–261. Preserve diagnostics, mode, oracles and upstream sources. Keep work on C# graphs and their shared consumer. 37 K failures first report VFE_UNSUPPORTED_CLASS_TEMPLATE. Classify by the rejected shape and compare with accepted siblings. Check any L losses first.

## QUAL-322 | Explain standalone C# driver rejections

Added per-compile rejection provenance and reproduced K's 438 standalone exclusions. This instrumentation is outside frozen L. No frontend or simulation semantics changed.

## QUAL-323 | Scoped integral class specializations and factory returns

Focused three simulation gains. No K losses in this group. L was frozen before this fix. Full packed CTest started with pin436/build414 at 06:34 UTC. Inspect ct414.log, exit, done and manifests.

## QUAL-324 | Resolve dependent class constants through concrete owners

Two further focused simulation gains in the class template family. Full packed CTest 414 covers through QUAL-323. Keep the later constant changes separate.

## QUAL-325 | Forward class layouts and render the dynamic integral object

Five additional focused simulation gains. Frozen M uses pin439/build415, including QUAL-322 instrumentation. Full packed CTest started at 06:54 UTC on pin439/build416. Inspect ct416.log and manifests.

## QUAL-321 | Frozen C# inventory L

All 2,238 original v5.050 driver IDs and hashes matched K. L recorded 1,032 framework acceptances, including 986 simulations, 43 compile-only successes, two lint successes and one diagnostic contract. The remaining 1,205 failed and t_array_pattern_enum skipped. Driver runtime 3,073 s, exit 10. Net gain of 26 simulations, no lost simulation or acceptance. No forced results, timeout or kill signatures. This is one run, with no retry credit or independent semantic certification.

All 117 historical driver hashes matched. Of those, 110 were accepted and 106 ran simulations. The seven remaining contracts are unchanged from QUAL-239. Among 165 rand|constr drivers, 158 accepted and 154 simulated. Only t_randomize_std_static changed its status sequence from K. It recovered in L.

## QUAL-326 | Bind multiple class type ports in declaration order

The 24-driver type group retained the selected prior successes. Seven new simulation acceptances postdate the pin439/build415 M freeze. Continue with t_class_param_type and t_class_param_extends3.

## QUAL-327 | Resolve bases supplied by a formal class type and inherited static slots

Two additional focused class successes outside inventory M. Full packed CTest for pin441/build417 began at 07:08:28 UTC. Verify before claiming a pass.

## QUAL-327 | Class template replay

21/37 accepted in one focused run. The next full inventory after M must include both later frontend revisions. The last completed full run remains L with 986 accepted simulations and 46 contracts without simulation.

## QUAL-328 | Mixed and multiple integral class parameters

25/37 simulations accepted on cs443mixed, up from 21/37. Seven historical cases remain open on inventory L. Inventory M is independent.

## QUAL-329 | Preserve associative aliases through class defaults, unit and package scopes

Pin445, reader build415. 24/27 original simulations accepted in cs445mapalias, including all 14 selected associative drivers. Two directed typed array probes passed. Inventory M remains separate.

## QUAL-330 | Executable reachability through class helper types

26/37 original driver simulations accepted on pin446 with build415. Five gains from QUAL-327 including t_class_param_typedef. Does not change frozen inventory M.

## QUAL-331 | Qualified class specialization with caller arguments

cs447qualifiedports accepted 20/21 original simulations, recovering t_class_param_typedef8. This is a focused group, separate from the 37-template cohort and inventory M.

## QUAL-325 | Full C# inventory M after the class forwarding changes

Pin439, VeloSim a51e686cd28be8c21077596d85dd3ac357e0652c, frontend 9b8c520ca2c5fe59edb747dd4d106cc0a81efcde, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. December 17, 2026 from 07:01:47 to 07:57:16 UTC. Three two-state workers. Windows .NET 11.0.101 Release, Linux clang++-19 -O3 -fvectorize -fslp-vectorize. See verification/m10/csharp-inventory-m.json and .tsv. The framework accepted 1043/2238 including 997 simulations. 46 accepted without simulation, 1194 failed and one skipped. Eleven more simulations than L and no lost acceptances. No retries. All 117 original failure identities matched, 110 recovered, 106 simulated. Keep the seven open. Focused results after QUAL-325 are outside M.

## QUAL-332 | Abstract class methods with specialized signatures

Pin448 and build420. 17/18 original simulation acceptances in cs448pureproto. t_class_vparam and t_class_virtual_pure recovered. No credit added to M.

## QUAL-333 | Qualified bases in nested classes

24/25 accepted simulations in cs449nestedbase. t_class_class, t_class_virtual and t_class_extends_this now simulate with all 36 generated guard sites reached. Independent of frozen N.

## QUAL-334 | Nested classes extending a specialization

Pin450 with build420 accepted 14/15 original simulations in cs450appliedbase. Next isolate the two remaining generation errors for t_class_class_extends. Pin449 rejected transaction_sequence at elaboration. Pin450 now resolves its applied base and reports unresolved uvm_root::m_uvm_get_root and an unsupported nested fork at line 50. Inspect deferred package method body binding and static calls through forward declarations. Keep the fork diagnostic until activation lifetime and join_none scheduling are represented. Cross-check t_timing_at_class and existing passing fork cases. t_mod_param_class_typedef7 is a separate simultaneous #1 finish and ready-process issue, explicitly rejected by the oracle. Keep that rejection until the check is exercised. See docs/m10-compatibility.md for the three active runs and exact pinned inputs. Do not add focused gains to frozen inventory M or N.

## QUAL-335 | Continuous constant unpacked arrays

Pin451 fixed the first compile-only loss observed in N. Sixteen related simulations passed and two additional compile-only contracts passed in separate focused runs. Inventory N remains frozen on pin448. Full CTests 420 and 421 passed on their respective earlier inputs.

## QUAL-336 | Package method declaration order

C# pin452 and build420 passed 20/21 focused simulations. Forward static dispatch now works through a package typedef. The outstanding class guard needs deferred execution. N remains separate.

## QUAL-337 | Detached class input handles

Frontend pin452, reader build422. t_class_class_extends now executes successfully. Independent probes verify retained inputs, deferred guards, virtual dispatch, distinct child identities and release at wait fork or parent exit. Full packed CTest 423 and inventory N are separate runs.

## QUAL-332 | Inventory N results

All 2238 original driver IDs and hashes matched M. N accepted 1063 including 1017 simulated, 46 without simulation, 1174 failed and one skipped. Twenty more accepted simulations, none lost. No retries. Verification of every accepted result remains open.

## QUAL-338 | Inherited nested types and local enums

Pin455 with reader build422 passed the 18-driver class group including t_class2 and t_class_compare. All 162 identified stop sites observed. These results postdate N.

## QUAL-339 | Nested external functions and tasks

Two more original class drivers simulated on pin456 and build422. Fourteen of sixteen focused drivers passed. No focused gains added to N.

## QUAL-340 | External constructor and result specialization

Pin458 and reader build422 recovered t_class_extern_typeref, now 15/16 in the external method group. Inventory O started 09:05:15 UTC on pin456. CTest 424 started 09:10:19 on pin458. For exact manifests and commands see m10-compatibility.md under Inventory O. Investigate t_class_extern2 in the original v5.050 suite with a directed static factory returning both self_t and Class#(T). Pin458 rejects int unsigned defaults at lines 7 and 15 and the external signatures at 12 and 19. Inspect RegisterTypeTemplate, DescribeArgument and MatchingExternalSignature. Preserve the existing negative test for int unsigned as an unsupported base argument until independently validated. Distinguish signed and unsigned default specializations. Recheck t_class_extern_typeref, t_class_extern, t_class_uses_this and the class group. Never count the isolated successes toward O. The seven historical cases are still open in N. See QUAL-239 and QUAL-309. Keep the uncast arithmetic check, the invalid handle comparison, the duplicate production, and four diagnostic contracts visible.

## QUAL-342 | Unsigned class keys and external factories

Pin460 accepted 28/28 original class and associative simulations, including both t_class_extern2 guards. CTest 424 passed on earlier pin458. Next check compilation-unit imports in t_uvm_static_func1 and qualified actuals in t_class_extends_dot.

## QUAL-343 | Compilation-unit package types in modules

Pin461 accepted 18/20 class and import simulations with both t_uvm_static_func1 checks observed. Next fix qualified bases and external package tasks.

## QUAL-344 | Package bases and external methods

Pin462 accepted 20/20 focused simulations including t_class_type_param_upcast_chain and t_class_extends_dot. Next check typed constructors and arguments attached to extends.

## QUAL-345 | Typed allocation and extends inputs

Pin463 accepted 22/22 class simulations, adding t_class_new_typed and t_class_extends_arg to the previous selection. Check t_class_new_noparen for real class arguments and repeated external defaults.

## QUAL-346 | External constructor defaults and real type arguments

Pin464 accepted 23/23 focused simulations including t_class_new_noparen. Freeze this set of changes for the full inventory. CTest 425 started at 09:56:30 UTC on pin464.

## QUAL-341 | Frozen C# inventory O

VeloSim 3f34e0bbbf06bd0aa92c0015dae99749c80d0e28, frontend 0324c68081dad576d1737b5ac0c1e73e19c17273, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. Pin456 and build422 two-state. The first run from 09:05:15 to 09:58:25 UTC on December 17 returned exit 10. All 2238 original IDs and hashes matched N. 1073 framework acceptances including 1026 simulated, 1164 failed and one skipped. Nine new simulations, no lost acceptances. The compile-only t_initarray_nonarray recovered. No retries. See verification/m10/csharp-inventory-o.json and the per-driver TSV. Later focused passes are separate.

## QUAL-348 | Mixed declaration axes in procedural foreach

Pin466 passed mixedforeach with omitted and mixed packed/unpacked axes. 13/18 original simulations accepted. Next inspect member dimensions in t_foreach:118 and t_foreach_nested:13. Verify the separate constant evaluator in t_foreach_const:185.

## QUAL-349 | Packed C# probe registry

272 packed sources registered. Full CTest 426 and inventory P running. See m10-compatibility.md for independent frozen inputs.

## QUAL-350 | Nested packed member foreach

cs467memberaxis simulated 3/6 with 31/31 identified sites observed. t_foreach advances from code generation at 118 to a real stop at 142. Inventory P remains frozen on pin464.

## QUAL-351 | Whole-loop breaks and string bounds

cs468foreachflow 13/18 simulated, 221/223 identified sites observed. t_foreach now prints All Finished but fails its generated-source contract. No additional pass counted.

## QUAL-352 | Constant function fixed foreach

cs469constaxes 5/8 simulated, all 142 identified sites observed. No new credit. Three direct parameters in t_foreach_const are now diagnosed instead of receiving zero.

## QUAL-353 | String bounds and elaboration output

cs470consttext simulated 3/5 with 21/21 identified sites observed. Only PAR11 still fails to evaluate in t_foreach_const.

## QUAL-354 | Constant nested packed record iteration

cs471constrecord simulated 6/8 with 158/158 sites observed. Gained t_foreach_const against cs469constaxes. CTest 427 running from 10:52:28 UTC on pin471, build422 reader and 277 registered probes. Frozen gate P uses pin464.

## QUAL-347 | Reconciled C# inventory P

Original Verilator v5.050 two-state run cs2238p464 finished 2026-12-17 10:52:32 UTC. All 2,238 IDs and driver hashes matched O. First run 1,082 driver acceptances (1,035 simulations, 47 without simulation), 1,155 failures and one skip t_array_pattern_enum. Gained 9 simulations with zero losses. No retries, forced exits or phase timeouts observed. No independent semantic qualification credit assigned. Flakiness unmeasured.

## QUAL-355 | Class record matrix iteration

cs472classmatrix simulated 17/20 with 247/249 identified sites observed. t_foreach_nested and t_foreach_const gained against cs468foreachflow. Two additional class controls passed. The two missed sites remain in t_constraint_assoc_arr_basic.

## QUAL-357 | Unsigned sparse record owners

cs474sparserows simulated all 10 selected drivers with 192/194 identified sites observed. Recovered t_foreach_sideeff_uvm including all three guards. Two sites remain unobserved in t_constraint_assoc_arr_basic. Inventory Q stays on pin472. CTest 428 runs on pin474.

## QUAL-358 | Constant string results and decimal formatting

Pin475 simulated all 14 selected drivers, including two recoveries vs P, outside frozen Q. Full packed runs 427 and 428 passed.

## QUAL-359 | Independent sparse record member traversal

Pin476 simulated 17/17 associative and sparse member drivers. Complete packed build429 running. These results are separate from inventory Q.

## QUAL-356 | Inventory Q reconciled

The 2,238 original two-state C# drivers accepted 1,084 first attempts including 1,037 simulations (+2 vs P, no losses), 44 compile only, 2 positive lint and 1 diagnostic. 1,153 failed and t_array_pattern_enum skipped. No retries. t_foreach_const and t_foreach_nested now simulated successfully. t_foreach advanced to a generated-source check and still failed. No other category transitions.

All IDs and driver hashes matched P. Unchanged rand|constr verdicts and phase vectors across 165 drivers, 158 accepted including 154 simulations. Matched the original 117 by hash with 110 accepted, 106 simulated, and the same seven blocked per QUAL-239. Do not add focused results. No forced or detected timeout or kill results. Flakiness and true semantic failure counts remain unmeasured. Zero independent qualification credits inferred.

## QUAL-360 | Fixed byte literals and integer atom signedness

Build430 pin477 simulated 30 successful drivers of 32 selected, one compile-only acceptance, t_string_byte remains incompatible. t_string recovered outside Q. Packed build429 and 430 running.

## QUAL-361 | Wide string casts in the C# consumer

Build431 on pin477 recovered t_string_to_bit with all 26 guards hit, outside frozen Q. Nine of ten selected original drivers passed.

## QUAL-362 | Separate literal and dynamic text widths

Pin480 passed 11/13 original string drivers with the two failure contracts preserved. Full packed 432 active.

## QUAL-363 | Frozen C# inventory R

Full CTest build429 pin476 281 probes passed 1/1, 1506.41 seconds. Exit 0 December 17 12:09:40 UTC, ct429.log SHA256 0a1ac380901f0948226d51fb604c39e6940be8c8d0841ce746e9c3c70ce60478. Input, CLI and CTest manifests verified, empty stderr.

WSL /tmp/m10dev1212 full compiler_csharp_packed build430 pin477 PID 3231267 started 11:54:34 UTC, 283 probes. Build432 pin480 PID 3239694 started 12:07:49 UTC, 285 probes, using the build431 reader. Check build430/ct430.log ct430.exit ct430.done and pinned477/ct430.err and sha256sum -c --quiet inputs.sha256 cli.sha256 ct430.sha256 from build430. Likewise build432, ct432, pinned480. CTest limit 3200s outer 6800. Both active at 12:09:54 UTC, manifests verified.

Q remains the latest reconciled inventory. R is pending. The 17 selected map simulations passed on build430. Post-Q focused recoveries include t_foreach_sideeff_uvm, t_const_string_func, t_param_implicit_string, t_string and t_string_to_bit. No additions to Q. t_string_size finishes but still fails five %s zero padding fields. Distinguish integral zeros and quoted literals from dynamic empty strings in the formatter. Keep t_string_byte failed. Continue with sparse map warnings and typed associative member methods. No four-state or other frontend campaigns.

## QUAL-364 | Packed fields and dynamic string formatting

Packed %s fields recovered t_string_size with t_string_dyn_num retained. 20/22 focused simulations passed. Frozen R excludes this fix.

## QUAL-365 | Typed associative owner and member queries

Typed sparse size, num and exists now distinguish rows from cells, with 17/17 focused map simulations retained. Inventory R excludes this feature.

## QUAL-366 | Typed sparse navigation and missing-value warnings

C# sparse first, last, next and prev passed with aliasing, holes and both extrema. Missing sparse value reads now issue source-located warnings. All 17 map drivers simulated successfully.

## QUAL-363 | Inventory R reconciled

Frozen two-state C# run cs2238r480 on a2ee92dd778a5fbef63580831876da3c237402f4 with frontend c37c102df285f762351965621aaf277f05545646 (pin480 build431), Verilator 848d926ebd4addacacd294dc84e35d9d4ae8078c. See the frozen launch procedure above. December 17, 12:09:43–13:09:50 UTC, driver 3604 s, exit 10. All 2238 IDs and driver hashes matched Q. Inputs verified, gate.stderr empty, 2238 validated rows. First attempts only. 1091 accepted including 1044 simulations (+7, zero losses), 44 compile-only, two lint and one diagnostic. 1146 failed and t_array_pattern_enum skipped. No forced or timeout/kill statuses. Flakiness and semantic failure totals unmeasured. No automatic qualification credit. All 165 rand|constr vectors matched Q. 110/117 historical failures recovered including 106 simulated, same seven unresolved as QUAL-239. No later focused results included. See verification/m10/csharp-inventory-r.json and csharp-inventory-r.tsv.

## QUAL-367 | Typed map selection, enum values and format arguments

t_bitsel_enum and t_display_enum_format recovered in focused C# simulation alongside t_string_size. All 17 selected drivers simulated. Inventory R excludes these three recoveries. Build435 and build438 CTests pending.

## QUAL-369 | Text locators and pure sort keys

C# pin487 build439 retained 17/17 associative controls and t_array_method. Full packed 435 and 438 passed. Frozen S uses 438. Next repair function-local sequence initializers and predicate binding.

## QUAL-370 | Local query initialization and iterator predicates

Pin488 build440 recovered t_array_query_with. 13/14 simulated, 8/8 packed. Continue with nested fixed reductions, typed projections and class method predicates. S still uses pin486.

## QUAL-371 | Projected scalar casts and fixed-axis folds

Pin489 build441 t_with now passes alongside t_array_query_with. Focused 10/12 simulations. Frozen S uses pin486. Full packed 441 running. Next handle membership, then typed sequence membership.

## QUAL-372 | Single evaluation of class membership subjects

Pin490 build442 t_inside3 now passes with t_with and t_array_query_with. Ordinary function range evaluation remains incorrect in t_inside_impure_unsized. Treat this historical acceptance as suspect until the stronger counter probe passes.

## QUAL-373 | Single evaluation of integral function membership

The stronger counter probe caught a duplicated function call in an accepted driver. Pin491 instrumented two-state passed it and 5/5 focused drivers. S remains frozen at pin486. Next unequal-width integral and string sequence membership.

## QUAL-374 | Text and unequal-width sequence membership

Pin492 instrumented 12/12 simulations including five focused recoveries since the inventory S freeze. S still uses pin486. Next release build443 with 296 packed probes. Preserve the independent sequence-set oracle and the observed Verilator discrepancy.

## QUAL-368 | Inventory S reconciled

Frozen VeloSim 524240bddf94190e81a37cd91e55c936a4bc3a3c and C# frontend 14d00a12dd944388a379635b90f3c42fc79422e1, pin486 build438 as specified above. Completed 14:11:05 UTC on December 17. All 2238 original v5.050 driver IDs and hashes matched R. No retries, forced verdicts, timeouts or kills. The original framework exited 10 in 3466 seconds with 1095 accepted, 1142 failed and one upstream skip (t_array_pattern_enum). Of 1048 accepted simulations, 1025 had no file golden, 19 had golden comparisons and four were negative runs. The 47 accepted without simulation include 44 compile-only, two lint and one diagnostic. No blanket semantic credit. In particular, the archived fragment for t_inside_impure_unsized contains four get_val call expressions for two subjects. QUAL-373 documents the stronger check and later correction.

Four new simulations vs R, zero losses. t_bitsel_enum, t_display_enum_format, t_string_dyn_num and t_string_size. All 165 rand|constr driver hashes and phase status vectors matched R, 158 accepted including 154 simulated. Historical 117 failures unchanged at 110 accepted including 106 simulated. Seven conflicts remain as in QUAL-239 and QUAL-309. Flakiness unmeasured. See verification/m10/csharp-inventory-s.json and csharp-inventory-s.tsv (LF SHA-256 5e01aef1ba81034607cb1ed1880417e7169064d02ebf940c8379ca6728306a0a). The later 12/12 focused run in QUAL-374 is not included.

## QUAL-375 | Frozen C# inventory T

December 17 UTC. VeloSim 2fe9bfec738eb79a3e20960bb0e22d3e0afda56a and C# frontend d26664633152e6efd65f96e8b23f523c651f6016. Windows SDK 11.0.101 Release pin492 Vfe.dll SHA-256 e1074884df45dd60c874a460fc1492207ac31c9e5448e8bcb93d65b0d36daaed, WSL Ubuntu 24.04 build443 reader e3303d7447c8ebc7dcc43908a7a478100641dceb124de5ee99fe7df09530a5fa, clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state. Unchanged original 2238 Verilator v5.050 drivers 848d926ebd4addacacd294dc84e35d9d4ae8078c, three workers, 300/300/900/120 seconds and overall 28800, no retries. Includes QUAL-369 through QUAL-374. No C++ or Rust frontend campaigns. Port work tracked under issue 58 through comment 7808623517.

## QUAL-376 | Full text projection keys and integral iterator selections

C# pin493 exercised 5/6 focused drivers and full-length projections in textfold. Continue class keys and packed records for t_queue_method. Build441 full packed passed. T and build443 remain on pin492.

## QUAL-377 | Class key projection and index identity

Five accepted of six focused simulations, no inventory credit. t_queue_method now reaches the two remaining record predicates.

## QUAL-378 | Nested packed record locators

All six focused simulations accepted. The three projection changes together recover t_queue_method with its original 82 identified checks observed. Inventory T predates these changes.

## QUAL-379 | Typed associative results at automatic declarations

Nine focused simulations accepted. The t_func_automatic_clear map diagnostics are gone. A separate block-entry lifetime error stops the driver at line 101.

## QUAL-380 | Array result shape on loop entry

Five focused simulations accepted. The independent automatic string and fixed-array reproducer now passes. Scalar loop lifetime remains the first stop in t_func_automatic_clear.

## QUAL-381 | Automatic scalar re-entry and static locals

Two more original simulations recovered in the focused group, t_func_automatic_clear and t_mod_automatic. All 33 expected visits to the former’s eleven checks observed.

## QUAL-382 | Explicit static function result identity

All nine focused simulations and the separate fixed-table control accepted. t_func_return_init now passes its original repeated-call contract. Cross-site reference disagreement remains documented.

## QUAL-383 | C# inventory U queued

December 17 UTC. VeloSim 878d4125bc23de8a74343bfb20337f14541b6200 and C# frontend 7c8fa269c13551145aac33fded67935dfad4c6d6, SDK 11.0.101 Release pin499 Vfe.dll SHA-256 688b166999d4628e08c6ccd9f7381dca16c3a419f456227549f4a2d346bc5290. WSL Ubuntu 24.04 build446 Release clang++-19 -O3 -fvectorize -fslp-vectorize -march=native, two-state. Frozen inputs for all 2238 original Verilator v5.050 drivers 848d926ebd4addacacd294dc84e35d9d4ae8078c. Three workers, 300/300/900/120 s and 28800 s overall. No retries. C++ and Rust frontend parity pending under frontend issue 58 through comment 7810432039. No new inventory credit.

## QUAL-375 | Inventory T reconciled

Frozen VeloSim 2fe9bfec738eb79a3e20960bb0e22d3e0afda56a, frontend d26664633152e6efd65f96e8b23f523c651f6016, pin492 build443 as above. Dec 17 15:13:54 UTC. Original Python framework exit 10 in 3706 seconds. All 2238 IDs and hashes matched S. 1100 accepted including 1053 simulated (1030 without a file golden, 19 golden, four negative). 47 without simulation (44 compile-only, two lint and one diagnostic), 1137 failed and one skip t_array_pattern_enum. No forced outcomes, retries, timeouts or kills. Flakiness and total semantic failures unmeasured. See verification/m10/csharp-inventory-t.json and csharp-inventory-t.tsv (LF SHA256 0da9eeab72e526c0ea289355d7c755c4208b76594348c3835db15cca922e66a8).

Five simulation gains, zero losses. t_array_query_with, t_inside3 and t_with formerly failed elaboration, t_inside_dyn and t_inside_queue_elem failed generation. The split t_inside_impure_unsized fragment contains two get_val calls versus four in S. All 165 rand|constr phase status vectors unchanged with 158 accepted including 154 simulated. Historical 117 failures unchanged with 110 accepted including 106 simulated and seven conflicts outstanding.

## QUAL-383 | Inventory U running

878d4125bc23de8a74343bfb20337f14541b6200 with frontend 7c8fa269c13551145aac33fded67935dfad4c6d6. Release build446 reader bcc7652578fb849fc636a5c4a982afd209104f6c14eca05d4ea66d7c945bf50f, pin499 as above. WSL cs2238u499 started 15:13:58 UTC PID 3784915. Initial manifest verified, stderr empty on check. Full compiler_csharp_packed CTest in build446 started 15:13:40 PID 3793593, 303 probes. Also check build444. Verify both completions and compare U against T, including any lost acceptances and the four focused gains after T. No credit from in-flight work.

## QUAL-383 | Inventory U reconciled

Reproduced on Ubuntu 24.04 Linux x86_64: VeloSim 878d4125bc23de8a74343bfb20337f14541b6200, frontend 7c8fa269c13551145aac33fded67935dfad4c6d6, .NET SDK 11.0.101 Release (pin499) and build446 Clang 19.1.1 Release; full 303-probe compiler_csharp_packed CTest passed 1/1 in 1389.03 s. Campaign cs2238u499 completed Dec 17 17:17:52 UTC (2590 s, exit 10, 0 retries, 0 forced, 0 timeouts/kills). All 2238 IDs and hashes matched T. 1106 accepted including 1059 simulated (+6 gains: t_func_automatic_clear, t_func_return_init, t_interface_virtual_func_static_direct, t_mod_automatic, t_queue_method, t_var_static_param; 0 losses), 47 without simulation, 1131 failed (247 generate, 145 simulate, 59 elaborate, 3 native, 25 expectation, 13 driver, 639 unsupported) and 1 skip (t_array_pattern_enum). All 165 rand|constr (158 accepted, 154 simulated) and 117 historical failures (110/117) unchanged. See verification/m10/csharp-inventory-u.json and csharp-inventory-u.tsv.

## QUAL-384 | Force/release soundness, MinTypMax and procedural drop removal

Frontend b0b3e2f6b28dfc8b19fc31625230370e108362f6 (pin500, Vfe.Tests 326/326, ClassConstraintTests 198/198, Coverlet 60.45/48.70%, 4/4 mutant kills) paired with build447 Clang 19.1.1 Release. Full 306-probe compiler_csharp_packed passed 1/1 in 1437.40 s (ct447.log SHA-256 448965149910ed8c4b754269e098b63e7a014d3bf70fb73c8a4b9c309b42d250); 56/56 non-paused CTests passed; ASan/UBSan passed on csharp_forcerelease. Focused campaign cs500force recorded 7 genuine simulation gains (t_clocked_release_combo, t_force_cond, t_force_multi, t_force_release_var, t_force_subnet, t_force_subvar, t_param_mintypmax), closed false positive t_force_struct_partial (unconditional unsupported_live_force_ check in cpp_codegen.cpp), and made ->/->>, assign/deassign, and wait_order fail honestly at elaboration. See verification/m10/csharp-force-release.json.

## QUAL-385 | Named block scopes, synchronous forks/disables and static/automatic block lifetimes

Frontend `a76cb5d35f82712dc83ec76b5ceebdd64288423a` (`pin501`, `Vfe.Tests` 328/328, `ClassConstraintTests` 199/199 at `VFE_FUZZ_ITER=256`, merged Coverlet `60.86/49.56/72.14%`, 3/3 compiled mutant kills) paired with `build448` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `20e61b48c58abe3fe03986461205755311b4b84ab7621256bcbf485e30317bcc`). 56/56 non-paused fast CTests passed (`compiler_codegen` and `compiler_object_random` retain the 2 pre-existing `vfe_cpp` failures observed in `build447`); 9/9 focused packed probes passed (`badfork`, `badmethodfork`, `namedfork_sync`, `baddisable`, `forcerelease`, `badforce`, `badprocstmt`, `functionbounds`, `functioncycle`; full 308-probe suite deferred to `QUAL-386`). ASan/UBSan + LLVM coverage clean on both `velosim_csharp_uhdm` (24.75% line coverage on `cpp_codegen.cpp` across positive/negative probes) and `csharp_namedfork_sync` `Vt.h` (61.15% line coverage, `NAMEDFORK_SYNC_OK`). Focused Verilator v5.050 `cs501fork` (15 drivers): 7/7 target gains simulated (`t_disable_empty`, `t_disable_genfor2`, `t_for_break`, `t_for_disable_dot`, `t_fork_label_timing`, `t_func_recurse_param`, `t_var_init_static_automatic`), 8/8 async controls honestly rejected (`FORK_FRAME` / `DISABLE_TARGET`), 5/5 stop-site targets observed by `velosim_reach.py`. See `verification/m10/csharp-named-fork-sync.json`.

## QUAL-386 | Priority B forward calls, live aliases, supply nets, $unit storage, implication/equivalence and full 311-probe qualification

Frontend `9659191760c5224ca57bb298c00235afdaa513c1` (`pin502`, `Vfe.Tests` 332/332, `ClassConstraintTests` 200/200 at `VFE_FUZZ_ITER=256`, `PCG(1,576001)`, merged Coverlet `[Vfe]*` `61.11/49.82/72.23%`, 3/3 compiled mutant kills) paired with `build449` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `8fd242d37bb876f4342c6719483f89de95f98ff0191913b5a362bfb42860a9cd`). 56/56 non-paused CTests passed, `four_state_truth_table` passed in both `build449` and `asan449` (fixing `lv_x1()` and `lv_iff` unknown check), and FULL **311/311** `compiler_csharp_packed` suite passed in `1455.66 s` (`packed311.log` SHA-256 `8dac363487d34315637aefa719cc9ff2a2119e050ffa96ed08838053c74a17dc`). ASan/UBSan + LLVM coverage clean across 2-state/4-state probes (`alias2` 70.75%, `pri2` 50.61%, `alias4` 66.23%, `imply4` 35.45%, reader 2-state 33.70% / 4-state `.inc` 48.88%, `csharp_badargs.sv` elaboration exit 1, 4-state `priorityb` reader exit 4). Focused Verilator v5.050 `cs502prib` passed 12/15 (10 Priority B targets + 2 regression controls; closing `t_alias_simple` cycle-0 false positive via live alias union-find propagation and fixing `t_func_defaults:34` via IEEE 1800 §11.6.1 `contextWidth` in `ConstEval`), with 11/11 stop-site targets observed by `velosim_reach.py` and 3 non-Priority-B failures (`t_inside_unbounded_both`, `t_iff`, `t_math_arith`). See `verification/m10/csharp-priority-b.json`.

## QUAL-387 | Two-state C++20 coroutine fork/disable/VDynScope runtime and full 313-probe qualification

Frontend `db4a5448113fe28837405b865c40774d0278619b` (`pin503`, `Vfe.dll` SHA-256 `e4edcf0b45db9360fca7dc8c52c63d19545affbddabcbe69a8f465be237ba244`, `vfe-cs.dll` SHA-256 `571ec9d33f45dc8f54159ed035ee63e4edd0a986e395bba52feee3b9af7bdf00`, `Vfe.Tests` 333/333, `ClassConstraintTests` 201/201 at `VFE_FUZZ_ITER=256`, `PCG(1,577001)`, merged Coverlet `[Vfe]*` `61.17/49.91/72.26%`, 2/2 compiled mutant kills) paired with `build450` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `0957896687a88ff0cb503186908f45f674f7186391b9e0c2f70cf7509c5dab7c`, `velosim_verilated.hpp` SHA-256 `fda6ae26e73084168bb535529a9ade104b9579c02ea498e80b13f1095897e008`). 57/57 non-paused CTests passed in `418.09 s` (`coro_runtime_tests` + `four_state_truth_table`), `host_contracts.py` passed `3/3` in `10.500 s`, focused `14/14` packed probes passed, and FULL **313/313** `compiler_csharp_packed` suite passed in `1524.43 s` (`packed313.log` SHA-256 `aa0faabfb4db38043400a43b62f813525c500a80b052b41df192cbe4ef92d886`). ASan/UBSan/LSan clean (`CORO_RUNTIME_TESTS_OK`, `CORO_FORK_DISABLE_OK`, 4-state `coro_4state_reject` reader exit 4) with LLVM coverage (`cpp_codegen.cpp` 30.47% line / 17.14% branch, `velosim_verilated.hpp` 16.09% line / 63.49% branch, total 28.16% line). Focused Verilator v5.050 `cs503coro` passed **14/16** (`14/14` `$finish`-bearing targets: `t_unroll_automatic_task_fork` golden match + 13 `driver-ok-other`, `12/12` stop-site targets observed by `velosim_reach.py`; 2 `NO_FINISH` failures without `$finish` after printing `*-* All Finished *-*`). Full 2,238-driver Inventory V (`cs2238v503`) reconciliation is pending completion. See `verification/m10/csharp-coro-fork-disable.json`.

## QUAL-388 | Inventory V reconciled

Reconciled all 2,238 original Verilator v5.050 drivers in `cs2238v503` (`6678 s`, 2 workers, `reconcile.exit = 0`, 0 timeouts/kills/signals) at `56e8f9172d620d8fc75bd448e683f23a11289d58` + `db4a5448113fe28837405b865c40774d0278619b`: **`1,169`** accepted (**+63 net** vs `1,106` in U; `0` lost acceptances), **`1,118`** simulated (**+59 net**, `0` lost simulations; `1,093` other + `21` golden + `4` negative), `51` no-simulation (`48` compile-only + `2` lint + `1` diagnostic), `1,068` failed (`-63` vs `1,131` in U), `1` skip (`t_array_pattern_enum`). `velosim_reach.py` observed **47/47** stop-site gains (`output_match=True`, `12` `no-stop-sites`, `0` unverified). `rand|constr` (`158/165` accepted, `154` simulated) and historical 117 (`110/117`, `106` simulated) remain intact. See `verification/m10/csharp-inventory-v.json` and `verification/m10/csharp-inventory-v.tsv`.

## QUAL-389 | Wave 227 Priority C semantics, IEEE 1800 streaming, unique/unique0/priority checks, and 4-state operator parity

Paired C# frontend `4b1ac4f1d414b503facebfecc513c0090a28fdc3` (`pin504`, `Vfe.Tests` 335/335, `Vfe.FuzzTests` 205/205 at `VFE_FUZZ_ITER=256`, merged Coverlet `[Vfe]*` `61.27/49.98/72.39%`, `2/2` compiled mutants killed) with native `build451` (`0` codegen warnings; post-run `qkind` diagnostic fix rebuilt to `velosim_csharp_uhdm` SHA-256 `c6afcf72fd3a57c0c1ed645c73b54dd7c2550f45f84ebc6f795165e41b702699`). Verified `57/57` non-paused fast CTests (`scope_constraints.cmake:367` updated from `x ** x` to `replication_four` + `sysfunc_four`), `host_contracts.py` `3/3`, focused `10/10` packed probes, ASan/UBSan/LSan + `llvm-cov-19`, and focused 18-driver `cs504w227` (`13/18` `driver-ok-other`, 1 honest `t_stream_bitqueue` elaboration error, 4 `t_uniqueif_fail1..4` negative adapter mismatches). Full 316-probe `compiler_csharp_packed` and `velosim_reach.py` deferred per user request until Wave 228+ implementation completes. See `verification/m10/csharp-wave227.json`.

## QUAL-390 | Wave 228 gap-closure implementation (build verified, tests deferred)

Paired C# frontend `ca2629cd5e04637d5a7dd60a0b6cec9f89cd7b25` (`VFE-M10-INTERVAL-228`, `pin505`: `Vfe.dll` `24ee8e26874c398a498beeaf5305be42fbaadc50151799a7937611584cdfc10c`, `vfe-cs.dll` `c8b8e51600f3ca43a6354b659141644b3a607a2b8a967337c3d8966262eb889e`, `RailwayForge.dll` `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`, Release build `0 Warning(s), 0 Error(s)`, [issue #58 comment 7829609817](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7829609817)) with native `build451` (`velosim_csharp_uhdm` SHA-256 `d3fc8700ae880ffdb125aa1011ba5c92c30a136bd3450f1e069c151082f4983b`, `velosim_cc` SHA-256 `c9f6e7b0b6f6056b6f11671193e329ce280f7df10c958d7dcc4fa58ffdf31936`, `velosim_verilated.hpp` SHA-256 `c1558c214e169c54cfb5480594847f953a60cc8dea400c9387dc06b9adfd052c`). Implemented Wave 228 native runtime/codegen/driver support for CLI library search (`-y`, `+libext+`, `-I`, `-D`, `-U`), `program` blocks, parser extensions, named events (`->`, `->>`, `@(ev)`, `wait_order`, `.triggered`), builtin `std::process`/`std::semaphore`/`std::mailbox#(T)`, `shortreal`, unpacked/range streaming, `type(expr)`, SVA `until`/`until_with`/`VpiAlwaysOp`/`vfe.assume.1`, `_VlSymsp`/`vlSymsp`, and multi-top traversal. Compilation (`build451` all 60 CTest targets, `velosim_verilated.hpp -fsyntax-only`, `velosim_backend.py` `py_compile`) exited 0 cleanly; test execution, coverage, mutation, and Inventory W are deferred to the next session per user instruction (`docs/m10-next-session.md`).

## QUAL-391 | Wave 229 virtual interfaces, clocking, SVA, wired/tri nets, unpacked slices, force exprs, tracing, and CLI flags (build verified, tests deferred)

Paired C# frontend `c647185b29bf6dd584f7959b04905a714ceb8f17` (`VFE-M10-INTERVAL-229`, `pin506`: `Vfe.dll` SHA-256 `4f27f5f7b21fc196563c009d98d018720b2fcbaf91098f38cd227a6db5b7bda7`, `vfe-cs.dll` SHA-256 `5d85875e02ac1d3949f2c727721fc5115c1dca8c2445e399783e6653d2c3ce54`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`, Release build `0 Warning(s), 0 Error(s)`, [issue #58 comment 7831451095](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7831451095)) with native `build451` (`velosim_csharp_uhdm` SHA-256 `3d70419bd46f916c597ef7c53d5a1127b6604de076ad5f1d1948952742ac4494`, `velosim_cc` SHA-256 `4c36329bd78a237a8ee010426fa1f8fa688cc91279ecc30aeabf3a67e86bfbb5`, `velosim_verilated.hpp` SHA-256 `ec2b90aa453ef52b448eb559c6dca0a0a35cc7ed3368e336bc425007a08be35b`, `velosim_lv.hpp` SHA-256 `d5521615239e7207200ee5a0562cf25c12a3dede8fdb74bb1ec0bce3fd438efb`). Covers Wave 229 virtual interface handles/members/methods/arrays/modports, clocking blocks & `##N` cycle delays, SVA `PropertyInst`/`CaseProperty`/`if`/`if_else`/abort/bounded-`always`/`#-#`/`#=#`/`[->N]`/`[=N]`/`$assertkill`/`$assertcontrol`, `wor`/`triOr`/`wand`/`triAnd`/`tri0`/`tri1` net resolution, unpacked array slices & top ports, `force_exprs_`, `IK::Seq` `$past`/`$rose`/`$fell`/`$stable`/`$changed`, `vfe.typename.1`, detached sync-to-coro task calls, `EventStmt` `rd_raw` fix, `VerilatedVcdC` VCD tracing in `upstream_host.cpp`, `csharp_uhdm.cpp` CLI options, and `velosim_backend.py` `--cc`/`--exe`+`--main`/`--trace*`/`--no-timing`/`--top`/`--timescale`/`--x-assign 0`/`-v` support. Build (`cmake --build /home/antigravity/work/build451`, `[15/15]`), `clang++-19 -std=c++20 -Wall -Wextra -fsyntax-only` on `velosim_verilated.hpp` and `upstream_host.cpp`, and `py_compile velosim_backend.py` exited 0 cleanly; all test runs and Inventory W are deferred to the next session per user instruction (`docs/m10-next-session.md`).


## QUAL-394 | Wave 231 Phase 1–3 stabilization (pin512 + build451, verified, Inventory X next)

Paired C# frontend `fdfc0f79ff99506fba2a2c96af643619bf030c2d` (`VFE-M10-INTERVAL-232`, `pin512`, [issue #58 comment 7852451098](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7852451098)) with `build451` Clang 19.1.1 Release (`velosim_csharp_uhdm` `b5558ae5953166579ba4d99255aad2a7d8e3bb4a4ce339f27f89d5fe4c758d89`, `velosim_cc` `a5b0663afaa99b4da3c3c8dc15f1e71998d58e7d6108af1602bddbeff4e91fca`, `velosim_verilated.hpp` `a23fa3dda216ef926e39f795c08e64f40381bce3e84f2b4a453acad22bace6ea`, `velosim_backend.py` `7919b44a69545d823de206c0da909b23de3359775ed85c87200b33fe0e6faabd`). Covers `-y`/`+libext+.v` forwarding, `assertControl` warnings, timescale-scaled `sv_format_str`, `VSemaphore` FIFO fast-path, `process::self()` for `always` blocks, `_VRec_::operator==`/mixed-record equality, multi-dim unpacked array `%p`, enum record format, `#1step`/intra-assign timing, coroutine NBA pending flag (`B1`), multi-top sibling lookup & `%m` (`B2`), level-sensitive `always @(expr)` (`B3`), clocking input `#0`/`#1step` Preponed/Observed sampling for edge & named-event `@e` (`B4`/`P3-1`), 4-state constant `===`/`!==` in 2-state mode (`P3-2b`), coroutine `--split-initial` guarded by `!coro_init_launches_.empty()` (`P3-3`), constant `BitSelect`/`PartSelect` masked `lower_inertial` commits (`P3-4`), and constructor `sv_post_flush` guarded by `_finished && !_aborted`. Passed: `Vfe.Tests` `352/352`, `Vfe.FuzzTests` `233/233` (`VFE_FUZZ_ITER=256`), `59/59` fast CTests (`340.56 s`), `41/41` `velosim_contracts.py`, `3/3` `host_contracts.py`, and `40/44` focused Verilator v5.050 drivers (`cs512w231a`). See `verification/m10/csharp-wave231.json`.

## QUAL-459 | Waves 278–300 consolidation complete (INTERVAL-273..295 / QUAL-437..459, compile-verified, tests deferred)

Completed 23 consecutive waves (`Waves 278–300`) on `codex/m10-completion` across `velosim-frontend` (`VFE-M10-INTERVAL-273..295`) and `VeloSim` (`VSIM-M10-QUAL-437..459`), consolidating:
- Dynamic/queue/assoc array patterns, negative slices, ternary RHS dispatch, NBA unpacked slice queues, and IEEE §7.10.1 bounded queues (`W278`, `W279`, `W296`).
- Virtual interfaces, `Clsgen#(virtual PBus)`, interface-owned `ClassVar`, interface array port parameter folding, `bind`, and `proto` array variables (`W280`, `W281`, `W287`, `W298`).
- Pure virtual automatic lifetimes, covergroup illegal method rejection & stub `new()`, class/method name collision, class-only graph guard in `csharp_uhdm.cpp`, and null-guarded class member event triggers (`W282`, `W284`, `W291`, `W297`).
- Hierarchical wide array slices, multi-dim packed indexed part-selects, net alias chains, tristates, `inferred_disable`, per-scope `genblk`, gate arrays, `always @* process::self()`, and 4-state packed range mapping / `lv_idx_sub_from` (`W283`, `W285`, `W288`, `W289`, `W290`, `W291`, `W292`).
- `ConstBits.ToDouble()` / typedef casts, `$realtobits` double promotion, ANSI `output wire` initializers, IEEE `%u`/`%z` in `sv_format_str`, `--autoflush`, `$unit`-in-package visibility, mixed-record queue `bar.b.push_back` & `q[0].v++`, 9 IEEE language specs (`LexerFacts.ParseLanguageSpec` + `InitialKeywordVersion`), and `velosim_backend.py` CLI forwarding (`.vg`, safe warnings/passes/limits, `-notrace`/`--no-trace`, `-G`/`--param`, `--language`, `--D`) (`W286`, `W293`, `W294`, `W295`, `W298`, `W299`, `W300`).

Verification status: **compile-only** per user direction (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452` Clang Release: exit `0`, zero warnings; `velosim_backend.py`: `py_compile` exit `0`). No runtime test binaries or regression drivers were executed during Waves 278–300. Honest out-of-scope buckets and IEEE-vs-Verilator divergences are cataloged in `docs/m10-known-limitations.md`.
