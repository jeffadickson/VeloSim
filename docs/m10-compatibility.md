# Verilator compatibility checkpoints

Scope is the native compiler and generated host. Preserve the previous
46 directed contracts, separate upstream evidence, and never credit a
marker alone. Use independent expected values and failing controls.
Frontend 985acc6160fc0a0efcfd9ae5b320605f37f97e5a is fixed for these steps.
The comparison target for CLI behavior is Verilator v5.050, including
docs/guide/exe_verilator.rst and include/verilated.h. Reuse the existing
VeloSim emitter, CMake tests and runtime. No new simulator dependency.

| Step | Acceptance |
|---|---|
| 1 | Capture clean baseline and a failing entry point |
| 2 | Build and run a self-driven timed binary |
| 3 | Expose error state separately from normal finish |
| 4 | Exercise assertion enable and disable independently |
| 5 | Check fixed-width signed arithmetic limits |
| 6 | Exhaustively compare small four-state inputs |
| 7 | Track host-driven force changes without delayed startup |
| 8 | Select compatible clock units explicitly |
| 9 | Detect stale build products |
| 10 | Repeat integrated tests and measure the native path |

All results are bounded. The 1112 original upstream cases remain unverified.

## 1. Freeze the compatibility baseline

Release CTest passed 10/10. The unmodified units probe with --binary
returned zero but wrote only headers. The runtime exposes no gotError
accessor and assertOn(bool) has an empty body. The latter two findings
come from inspection. Retain the native default clock and both modes.

## 2. Build self-driven simulator binaries

compiler_binary passed with Clang 19. It demands the executable, +run,
a two-unit wakeup, exact output and one final call. --main emits source
only. The host stops at quiescence and drives no clocks. A zero exit by
itself provides no qualification credit. CLI testing used WSL Linux.

## 3. Expose model errors to embedded hosts

The baseline host failed to compile on gotError and errorCount. The
instrumented compiler produced a host that survived startup $fatal,
counted two errors and isolated a clean context. Focused LLVM coverage
(main/codegen line and branch) was 49.71/35.15% and 11.44/7.59%.
Runtime headers and the STB CLR bridge were outside that measurement.
Non-startup fatal tasks can still exit the process. Full error-limit and
thread-local facade behavior are open.

## 4. Honor assertion controls and reject dropped properties

Before the change --no-assert still failed assert(0). The enabled and
disabled binaries now match exact output and exit expectations. Native
compiler checks passed including rejection of four-state clocked properties.
LLVM coverage for these checks was main 59.74/38.62% and codegen
71.23/53.02% lines/branches. Only unscoped $assertoff and $asserton
are implemented here. Live temporal history across toggles is unqualified.

## 5. Wrap minimum signed division at the HDL width

The generated two-state model returned zero for INT64_MIN divided by
-1. The fix returns the truncated sign bit without evaluating undefined
native division. The boundary and all 65536 byte pairs passed through
public model ports. ASan and UBSan passed. Generated Vt.h coverage was
44/70 lines and 24/30 branches. Zero-divisor expectations are two-state only.

## 6. Preserve signed array bounds and check four-state indices

The expanded truth table checked bitwise operators, equality, wildcards,
edges and conditional merge. The initial run found five index failures and
four UBSan reports. A generated [-1:1] memory attempted 4294967295 entries
and aborted. After correction the allocation was three entries and signed
65-bit index -1 read back 33. Native compiler tests passed. The corrected
runtime test passed ASan/UBSan with 114/133 lines and 103/132 branches
of instantiated velosim_lv.hpp measured. Extreme indices outside signed
host range are invalid. This does not qualify arbitrary huge allocations.

## 7. Resettle untimed models on force source changes

A host update from 0 to 1 left both forced outputs at zero. Force-only
inputs now participate in pin change detection. All 65536 input pairs
matched the independent host checks, and the prior timed sweep passed all
65536 combinations. Focused compiler line/branch coverage measured
18.45/12.86% in codegen and 51.61/36.19% in main. Multiworker live
bindings, expression RHS and chains remain outside this guarantee.

## 8. Align explicit compatibility time with the host context

The old profile missed a two-tick deadline and returned the wrong
context time fields. --verilator-compat now uses 1ps/1ps for two-state
models lacking a source or CLI scale. Plain --cc keeps 1ns/1ps. The
context reports unit -8 and precision -10 for 10ns/100ps. Both focused
math examples completed under the unchanged host. No upstream credit.
Focused LLVM line/branch coverage was main 59.47/42.07%, codegen
35.43/26.19%. Mixed-scoped timing remains unqualified.

## 9. Require fresh executable output before publishing a build

Before the fix a no-output compiler returned zero for units.sv and the
old executable ran an assertion from another source. Now publication
requires a new nonempty regular file. The failed attempt returned 1,
printed no success path and preserved the old hash. A valid replacement
changed the hash and printed units=2 ticks=200. Focused LLVM main coverage
was 55.75% lines and 37.41% branches. Hosts must still check exit status.
Header publication is separate. Windows file locking is untested.

## 10. Requalify the integrated native compatibility changes

See the [checkpoint](../verification/m10/compat-checkpoint.json) for
revisions and [qualification procedure](m10-qualification.md) for replay.
All 14 CTests passed in 12.19 s. Comparing the 46 directed IDs, source
hashes, classifications and verdicts against force-attempts.jsonl found
no changes. There were 25 matches, nine expected negatives, six unsupported
cases, four deliberate controls including one timeout and two disputed
force replacements. No historical upstream credit follows from these.
Tests detected both the zero quotient and disconnected force mutations.
The instrumented compiler_codegen unit test covered 71.07% of lines and
52.60% of branches in cpp_codegen.cpp. This excludes CLI execution.
StrictDoc export succeeded. No new fuzz campaign or Windows native run
was performed for this checkpoint.

Run tools/M10Qualification/feedback.sh with an absolute compiler path and
fresh absolute output directory under an existing writable parent.
The script measures generation and compilation once and runs five pairs.
For the separate [balanced sample](../verification/m10/compat-throughput.csv)
generate prior with the baseline compiler using the same --cc arguments,
substituting prior for vsim. Compile feedback.cpp with the script flags
and -Iprior -o prior-model. Run all six permutations in CSV order.
Each run checks two million cycles. Median times were 7.484 ms for model,
7.404 ms for prior-model and 110.127 ms for reference. The 14.7x ratio
against packaged Verilator 5.020 applies only to this small single-thread
two-state recurrence. The prior and current timing ranges overlap.
The [cost sample](../verification/m10/compat-costs.csv) includes building
Verilator runtime sources afresh. A 0.00 s reading is below timer resolution.
Broader performance and compatibility with v5.050 remain open.

## Force dependency follow-up

[VSIM-M10-QUAL-010 evidence](../verification/m10/force-chain.json) extends
the two-state single-worker startup path. Kahn ordering over all possible
bindings replaces the blanket chain rejection. The generated model samples
each active link once per settle pass. The existing variable source and
driver restrictions remain. Graph cycles are conservatively rejected.

Run compiler_binary and compiler_codegen using m10-qualification.md.
Wrap the chain fixture in tests/native/binary.cmake in module t and endmodule
to replay with iverilog -g2012 -o iv chain.sv and vvp iv. Icarus 12 and
VeloSim both gave 42, 201, 201, 8. Swap the two adjacent _force_from
conditionals in a private Vt.h from --main and rebuild Vt__main.cpp
with clang++-19 -std=c++20 -O3 -fvectorize -fslp-vectorize -pthread.
This mutation yielded 42 instead of 201 after NBA commit. The native unit
driver also checks rejection of cyclic input. Eight directed reruns matched
their earlier verdicts. No new fuzz, performance or upstream credit.

## Gate AO manifest

Full source revisions and ledger digests are in verification/m10/gate-ao.json.
AN used 01d170d with 7e152d3. AO used a53ae81 with fc53a36.
The separate default build used afd0040 with 3ec77bb. Real element
verification used 8bfb6ce with 3ec77bb. Only the first two pairs have
full 2,238-driver results.

## C# two-state qualification, 2026-12-17 UTC

All pairs below use v5.050 at 848d926ebd4addacacd294dc84e35d9d4ae8078c. Linux build398 reader SHA-256 e0159e10db231ce53a8443654c657da74c259c5f5c00958a876f39bd7f21ee53, Windows .NET 11.0.101 Release CLI, clang++-19 -O3 -fvectorize -fslp-vectorize, three workers. No retries or four-state runs.

| QUAL | VeloSim | C# frontend | Accepted / selected | Evidence under verification/m10 |
| --- | --- | --- | --- | --- |
| 293 | 38ca593 | aa3e0fed60 | 11/12 | csharp-record-defaults.json |
| 294 | bc82b80 | d5828a17b2 | 27/29 | csharp-interface-bits.json |
| 295 | 9afccc7 | cded4f0bdf | 16/18 | csharp-record-keys.json |
| 296 | d652d4e | 7185a6515a | 21/24 | csharp-array-placement.json |
| 297 | bfc1af1 | 471e0436eb | 8/16 | csharp-class-schema.json |
| 298 | c1d3f81 | 3bd904124f | 10/16 | csharp-class-actuals.json |
| 299 | 20f3816 | 4fff2fa190 | 23/36 | csharp-class-config.json |

Latest pair 20f3816e2b8bc5aedcfb7d78f1fe9c4d994735c0 with 4fff2fa190cbc8d03d37a27646b7c651fa5c4761. The final JSON includes a join of the seven groups against H. Overlapping selections and changed revisions preclude adding these counts to any full inventory.

## QUAL-306 checkpoint | C# classes and typed associative keys

Latest tested pair VeloSim 465e858358c3571bd229261f8e75266a2d0f547b with frontend 03c3b23752fba68d13ac5e04dbebb987ec471abe. Original v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c, C# two-state only. Windows .NET 11.0.101 Release, Linux clang++-19 -O3 -fvectorize -fslp-vectorize. Shared reader SHA256 e0159e10db231ce53a8443654c657da74c259c5f5c00958a876f39bd7f21ee53. Deferred frontend ports are tracked in [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7794795615).

| QUAL | VeloSim | C# frontend | Accepted / selected | Simulated and accepted | Evidence in verification/m10 |
| --- | --- | --- | --- | --- | --- |
| 300 | 017466a64 | 9c0adaf6f5 | 9/19 | 9 | csharp-static-owner.json |
| 301 | dc831f3be | 5f411591e3 | 11/19 | 11 | csharp-qualified-static.json |
| 302 | f8f755751 | aa95f20337 | 16/23 | 16 | csharp-concrete-classes.json |
| 303 | 539c08b8c | 57906eb644 | 20/29 | 19 | csharp-required-bases.json |
| 304 | 26e1f638b | 219c57d891 | 35/52 | 34 | csharp-class-key-types.json |
| 305 | 9c6e5b9a9 | 0f1c147c7f | 38/56 | 37 | csharp-enum-actuals.json |
| 306 | 465e85835 | 03c3b23752 | 9/13 | 9 | csharp-enum-order.json |

Full revisions and a per-driver comparison are in verification/m10/csharp-classes-vs-i.json. Inventory J uses QUAL-302, before the last four groups. Compiler flags do not imply measured vectorization or throughput gains.

## Inventory J | Frozen QUAL-302, 2026-12-17 UTC

989/2238 accepted, 944 simulated, 1248 failed and one skipped. The 32 gains from I all ran simulation. No lost acceptances. This counts original driver outcomes only. See verification/m10/csharp-inventory-j.json and matching TSV. Separately pin417 passed compiler_csharp_packed and repeated 158/165 randomization outcomes, 110/117 historical recoveries including 106 simulations. Seven contracts remain open.

Inventory J pairs aa95f2033745ee8cdf439462ad3dc23688f3fa99 with f8f75575190ffa9f1538bae21eb4ddd5cc955707. Separate cs165a417 and build402 checks pair 03c3b23752fba68d13ac5e04dbebb987ec471abe with 465e858358c3571bd229261f8e75266a2d0f547b. Both use build398 reader e0159e10db231ce53a8443654c657da74c259c5f5c00958a876f39bd7f21ee53.

## C# producer and two-state consumer | 2026-12-17 UTC

| QUAL | Frontend | VeloSim | Original drivers | Report |
| --- | --- | --- | --- | --- |
| 307 | b5a032d1c | 094613f09 | 10/13 | csharp-enum-frames.json |
| 308 | 4a14c8e9e | fe15a41b8 | 11/13 | csharp-enum-paths.json |
| 309 | 676eb8081 | d30818d63 | 33/40 | csharp-sequence-formals.json |
| 310 | cda6503fe | 990c5459a | 30/31 | csharp-enum-patterns.json |
| 311 | cda6503fe | 8c93610ce | 35/59 | csharp-forever-exit.json |
| 312 | unchanged | 5e4eab156 | offline diagnostics | csharp-diagnostics-j.json |

These groups overlap. The full campaign K uses QUAL-311 pin421 with build407 reader 63e6e37ea60603dd97efdb72f7401c8a14383f0db733ef3b866349199a99d71b. It predates modport expression aliases. Reuse the verified reader with the updated CLI only in an independent run. C++ and Rust frontend parity remains deferred under frontend issue 58.

QUAL-313 pairs aa4d2f61204af7933cfb125c2a7a447a30492b1d with 6c69472914d4df9b0495c3e40ef8cd9c495480e7. See csharp-modport-aliases.json, 15/17 with 14 simulations. Pinned423 and build408 reuse the build407 reader. Pinned419/build403 completed compiler_csharp_packed 1/1. Builds407 and 408 were in progress at handoff.

## Inventory K | Frozen QUAL-311, 2026-12-17 UTC

Frontend cda6503fe53dbd696a4016801b027abd0d36f774, VeloSim 8c93610ce02262c0f450cbe3c89671098c4f7e2c and Verilator 848d926ebd4addacacd294dc84e35d9d4ae8078c. The following C# groups use the same upstream revision. They overlap and must not be added to K.

| QUAL | Frontend | VeloSim | Focused accepted | Evidence |
| --- | --- | --- | --- | --- |
| 314 | 3097add12 | 247630591 | 42/53 on prior reader | csharp-interface-lanes.json |
| 315 | 0b7ef2bfe | a53401ed9 | 22/32 | csharp-module-lanes.json |
| 316 | 7a68d2dfa | 23ab25660 | 11/17 | csharp-instance-parts.json |
| 317 | c616ba298 | 970f50a5a | 26/30 | csharp-parameter-slices.json |
| 318 | 74eb27a6b | b3f5b34fd | 21/24 | csharp-word-assignment.json |
| 319 | 74eb27a6b | 0587506f1 | 13/25 | csharp-rooted-hierarchy.json |

Verified compiler_csharp_packed CTest 1/1 each on pin421/build407 (1274.50s), pin423/build408 (1443.42s) and pin424/build409 (1566.02s). All had exit 0 and empty launch stderr. Verified inputs.sha256, cli.sha256 and ctNNN.sha256 after completion. These results are specific to their frozen sources.

## QUAL-321 | C# continuation after inventory K

Frontend 970d5bd91c037088312719c69d769a6e90e0aafa and VeloSim 9c421a7c73a484c2fdd7ca3a0a960ae5369bf231 on codex/m10-completion. QUAL-320 pairs this frontend with 61637dee500e932656add9621e2baec6dc3458c5 and build410. QUAL-321 keeps that producer and corrects enum scope draws with build412. Evidence in csharp-generated-banks.json and csharp-enum-scope-draw.json under verification/m10. Parity deferred in issue 58 through comment 7796947153. No C++ or Rust frontend campaign.

Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222 and Ubuntu-24.04 /tmp/m10dev1212. Check directories and active jobs before changes. Times UTC 2026-12-17. Pin433 Windows .NET SDK 11.0.101 Release Vfe.dll SHA256 dfa17ed207ebbaab3a060efbf43987eb2879d68f97bb81c00dacfe5d66ffd294. Frozen build412 reader 46073c7016e55c633575c8d0db14a6f80301e746af63226510961b8b11544a47. Use new pin435, state509, build414 or later. Pin434 was not needed. State508 uses pin433.

* cs2238l433 began 06:09:32 PID 2125463. Three workers, two-state, original v5.050 simulator and simulator_st Python drivers at 848d926ebd4addacacd294dc84e35d9d4ae8078c. clang++-19 -O3 -fvectorize -fslp-vectorize. Check campaign.log, exit, complete.utc, reconcile.log, drivers.jsonl, summary.json, baseline.json and pinned433/gate.stderr. The earlier cs2238l430 directory was prepared but never launched. From L test_regress run sha256sum -c --quiet ../inputs.sha256 and python3 -B velosim_compare.py ../../cs2238k421 ../../cs2238l433 once complete. Compare all 2238 hashes, phase transitions, simulation and acceptance losses, 165 rand|constr and original 117. No retry credit.
* build411/ct411 pin430 QUAL-319 PID 2098387 began 05:56:42. build413/ct413 pin433 QUAL-321 PID 2127895 began 06:10:11. Both run compiler_csharp_packed with 6800s timeout. Inspect ctNNN.log, .exit, .done and pinned430/ct411.err or pinned433/ct413.err. From the respective build directory run sha256sum -c --quiet inputs.sha256 cli.sha256 ctNNN.sha256 substituting its number. Neither had finished by 06:12.

## QUAL-321 | Frozen C# inventory L

VeloSim 9c421a7c73a484c2fdd7ca3a0a960ae5369bf231 and frontend 970d5bd91c037088312719c69d769a6e90e0aafa, pin433/build412. L closed 2026-12-17 07:00:48 UTC at 1,032/2,238 with 986 simulations. See csharp-inventory-l.json and .tsv under verification/m10. No losses. QUAL-322 onward is outside L.

Inventory M (cs2238m439) began 07:01:47 UTC, PID 2302356. VeloSim a51e686cd28be8c21077596d85dd3ac357e0652c and frontend 9b8c520ca2c5fe59edb747dd4d106cc0a81efcde, pin439/build415. CLI Vfe.dll SHA256 28916f77c0c7e1d9f21b5dce9e4d91bc3abe2593c81ff70071d977006aec01a7. Reader SHA256 9810b68b03a05f8450cad1b08dec5001eae3e5eb8394c53b997d9ba2b03c52ba. Same pinned drivers and limits, three workers. Only adapter change is QUAL-322 evidence. Compare all hashes and phase transitions with L, then join against csharp-recovery.json. Check build416/ct416 for the same pair, started 06:54:54 UTC PID 2281266. Earlier 411, 413 and 414 passed. No C++ or Rust frontend campaign.

## QUAL-327 | Replay of all 37 class template failures

Current implementation VeloSim 0b437c67fa675d75c0f4b917967657feb241bd91, frontend 1bc31911fe16250dd188937287885dc59026cfdb. Both on codex/m10-completion. See verification/m10/csharp-class-template-cohort.json. All 37 L driver IDs and hashes matched. The fresh cs441templates37 replay passed 21 simulations and failed 16. Of the remaining failures, 12 stop at elaboration and four at generation. Keep this separate from the 117 historical cases and the 2,238-driver gate. Frontend parity deferred through issue 58 comment 7798208821.

C# only. In Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222 and WSL Ubuntu-24.04 /tmp/m10dev1212 check existing paths before use and keep new outputs isolated. Times UTC on 2026-12-17.

L complete 07:00:48. Original v5.050 SHA 848d926ebd4addacacd294dc84e35d9d4ae8078c, 2238/2238 IDs and driver hashes matched K. 1032 accepted including 986 simulations and 46 without execution, 1205 failures and one skip. 26 new simulations and no losses. All 117 historical IDs matched. 110 recovered with 106 simulated. Seven QUAL-239/309 contracts open. No forced result or timeout, no retry credit. See verification/m10/csharp-inventory-l.json and .tsv. Packed CTests 411, 413 and 414 passed.

* Inventory M cs2238m439 PID 2302356 began 07:01:47. Pin439/build415 VeloSim a51e686cd28be8c21077596d85dd3ac357e0652c, frontend 9b8c520ca2c5fe59edb747dd4d106cc0a81efcde. Vfe.dll 28916f77c0c7e1d9f21b5dce9e4d91bc3abe2593c81ff70071d977006aec01a7. Reader 9810b68b03a05f8450cad1b08dec5001eae3e5eb8394c53b997d9ba2b03c52ba. Windows .NET 11.0.101 Release. Three two-state workers, Linux clang++-19 -O3 -fvectorize -fslp-vectorize. Only qualification adapter change from L is QUAL-322 evidence. Inspect campaign.log, exit, complete.utc, reconcile.log, drivers.jsonl, summary.json, baseline.json, pinned439/gate.stderr. From M test_regress verify sha256sum -c --quiet ../inputs.sha256 and run python3 -B velosim_compare.py ../../cs2238l433 ../../cs2238m439 once complete. Compare all hashes and phase transitions, 165 rand|constr and 117 historical cases. L comparison material in scope264/inventory433. Address any new losses first.
* Full compiler_csharp_packed CTest build416/ct416 pin439 PID 2281266 began 06:54:54. Inspect ct416.log, .exit, .done, pinned439/ct416.err. In build416 verify sha256sum -c --quiet inputs.sha256 cli.sha256 ct416.sha256. Timeout 6800 s.

* Full compiler_csharp_packed CTest build417/ct417 pin441 PID 2323107 started 07:08:28 UTC. Read logs, manifests and .exit as for build416. Same native reader build415. Vfe.dll 0bc80279e5ec5c1822a4235adff6c8b5f93a78bf4d9129de65bdfae8b7e813fd. This is the latest pair. Pin440 and pin441 postdate M. Use fresh pin442, state517, build418 or later. Only the first ten focused recoveries through QUAL-325 were included in M's inputs.

Next implement multiple integral class value ports, then mixed type and value arguments. Use t_class_param_noinit, t_param_order, t_typedef_fwd_nested and t_param_cast_default, plus passing t_class_param_type, t_class_localparam_dotref and the directed classforward and classpair probes. Preserve bounds and conversions in declaration order. Avoid treating every int parameter as a positive extent. Keep the existing zero-width negative and use unrelated zero values as controls. The 417 option rejections and 21 compile goldens are separate from this group. See csharp-standalone-options.json.

## QUAL-325 | Full C# inventory M after the class forwarding changes

Pin439, VeloSim a51e686cd28be8c21077596d85dd3ac357e0652c, frontend 9b8c520ca2c5fe59edb747dd4d106cc0a81efcde, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. December 17, 2026 from 07:01:47 to 07:57:16 UTC. Three two-state workers. Windows .NET 11.0.101 Release, Linux clang++-19 -O3 -fvectorize -fslp-vectorize. See verification/m10/csharp-inventory-m.json and .tsv. The framework accepted 1043/2238 including 997 simulations. 46 accepted without simulation, 1194 failed and one skipped. Eleven more simulations than L and no lost acceptances. No retries. All 117 original failure identities matched, 110 recovered, 106 simulated. Keep the seven open. Focused results after QUAL-325 are outside M.

## QUAL-332 | Inventory N and packed qualification

All times UTC on December 17, 2026. C# two-state only. Separate the frozen inventory from later development. Independent checkouts are VeloSim-Development and velosim-frontend-development on codex/m10-completion. Use Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222 and WSL Ubuntu-24.04 /tmp/m10dev1212. Check every directory before use. No changes to any other frontend port. Deferred under frontend issue 58.

Inventory M finished at 07:57:16. All 2238 IDs and driver hashes matched L. 1043 accepted including 997 simulations, 1194 failures, one skip. Eleven new simulations, no losses. 110 of 117 historical failures recovered, 106 simulated. Seven open, no retries. The M report is verification/m10/csharp-inventory-m.json with a TSV matrix. The last full packed result is CTest 418 passed at 07:56:10 on pin443.

Inventory N cs2238n448 PID 2490879 started 08:02:22. VeloSim cf4912990880c98353085291007d54c42e230e61 and frontend 3e930036a7b2b3a6876a809a32b273a96f7adb8d. Pin448 Vfe.dll e2f3f444e7793692f1fcc550213ae75a1be3e4ad8865ce9648814800b766f00e, build420 reader f5b03a903b1c0fd061dce9e6e7a3ea6aa5e64d603c92f0c311206c0e54f30352. Use the pair together for vfe.pure_method.1. Windows .NET 11.0.101 Release, Linux clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Original v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c, three workers, 300/300/900/120 second phase limits and 28800 second campaign timeout. Inspect campaign.log, start.utc, exit, complete.utc, reconcile.log, baseline.json, summary.json, drivers.jsonl, pinned448/gate.stderr. From cs2238n448/test_regress verify sha256sum -c --quiet ../inputs.sha256. Once complete run python3 -B velosim_compare.py ../../cs2238m439 ../../cs2238n448 and compare phase transitions, all driver hashes, the 165 rand|constr and 117 historical results. M comparison inputs under scope264/inventory439. Resolve any lost acceptances first. No isolated retry credit.

Full compiler_csharp_packed CTest 420 PID 2489677 started 08:00:06 with the same inputs as N. In build420 inspect ct420.log, ct420.exit, ct420.done and pinned448/ct420.err. Verify sha256sum -c --quiet inputs.sha256 cli.sha256 ct420.sha256. Timeout 6800 seconds. The isolated feature tests in QUAL-333 and later postdate N.

Full packed CTest 421 PID 2521294 started at 08:11:58 UTC on pin450 with the same build420 reader and new probes. Vfe.dll 77e249828c16e5ed50f4168a906554270a20e94423c1631459b3c177ee9833ce. Check build421/ct421.log, ct421.exit, ct421.done and pinned450/ct421.err with the corresponding manifests. Use fresh pin451, state525 and build422 or later. All three runs were still active when recorded. No later focused pass should be added to frozen inventory N.

## QUAL-332 | Inventory N results

C# two-state only. VeloSim cf4912990880c98353085291007d54c42e230e61, frontend 3e930036a7b2b3a6876a809a32b273a96f7adb8d, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. Pin448 CLI with build420 reader. Frozen before QUAL-333. All 2238 original driver IDs and hashes matched M. N accepted 1063 including 1017 simulated, 46 without simulation, 1174 failed and one skipped. Twenty more accepted simulations, none lost. No retries. Verification of every accepted result remains open. See verification/m10/csharp-inventory-n.json and its TSV matrix. QUAL-335 addresses the only lost compile-only acceptance separately.

## Inventory O | Frozen inputs and recovery commands

December 17, 2026 UTC. Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned456 and WSL Ubuntu-24.04 /tmp/m10dev1212. Verify each directory exists before use. Independent clones on codex/m10-completion. VeloSim 3f34e0bbbf06bd0aa92c0015dae99749c80d0e28 and frontend 0324c68081dad576d1737b5ac0c1e73e19c17273. Pin456 Vfe.dll 8baea13b8879a79eeb871c48957f87b75ae940d16b7cdb4f7b5a4e85caee0601 and build422 reader e4a9cb3bba03096c9a177aecce43bc7802b2972e1288104fea77bb322b4a1d35. Windows SDK 11.0.101 Release, WSL clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. C# two-state only. Original v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c, 2238 Python simulator and simulator_st drivers. Same adapter hash, three workers, 300/300/900/120 second limits and 28800s campaign limit as N.

cs2238o456 PID 2683861 started 09:05:15. Check campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and pinned456/gate.stderr. From cs2238o456/test_regress verify sha256sum -c --quiet ../inputs.sha256 and run python3 -B velosim_compare.py ../../cs2238n448 ../../cs2238o456 after completion. Cross-check all IDs and driver hashes, the 165 rand|constr cases and the 117 historical results. No focused additions to either run. N inputs for comparison in scope264/inventory448. No retries.

CTest 423 began 08:47:36 PID 2651485. It uses the same reader but earlier pin452 and its own probe snapshot. Check build423/ct423.log, ct423.exit, ct423.done and pinned452/ct423.err. Verify sha256sum -c --quiet inputs.sha256 cli.sha256 ct423.sha256 from build423. Do not credit it to O.

CTest 423 passed 1/1 in 1406.56s at 09:11:05 UTC with exit 0. Three manifests verified, empty Windows stderr. Log SHA256 d6d97cd5cd828c876b45b1d8f5424cf653edd634796978a4f285c33433171754. Full packed CTest 424 PID 2699389 started 09:10:19 on pin458 Vfe.dll c554582e52c50b04cc18953d349bc1935f3526071ac5178da8f2ab05ba80e96e and the same reader with later probes. Check build424/ct424.log, ct424.exit, ct424.done, pinned458/ct424.err and sha256sum -c --quiet inputs.sha256 cli.sha256 ct424.sha256. CTest timeout 6800 seconds. Use fresh pin459, state533 and build425 or later.

## QUAL-341 | Frozen C# inventory O

VeloSim 3f34e0bbbf06bd0aa92c0015dae99749c80d0e28, frontend 0324c68081dad576d1737b5ac0c1e73e19c17273, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. Pin456 and build422 two-state. The first run from 09:05:15 to 09:58:25 UTC on December 17 returned exit 10. All 2238 original IDs and hashes matched N. 1073 framework acceptances including 1026 simulated, 1164 failed and one skipped. Nine new simulations, no lost acceptances. The compile-only t_initarray_nonarray recovered. No retries. See verification/m10/csharp-inventory-o.json and the per-driver TSV. Later focused passes are separate.

## QUAL-347 | Frozen C# inventory P

December 17 UTC. Independent Windows clones on codex/m10-completion. VeloSim 330118bad189aaf55cd307e014d6d7a2baa73a81 and frontend 1182f8bbacb78d22d3eea7de5f210b447cbf517f. Windows .NET SDK 11.0.101 Release, pin464 Vfe.dll 3b943bbc20f43abc3fbea409eb9bb2d299d283f634a2a0899e558262c39c6591. WSL Ubuntu-24.04 build422 reader e4a9cb3bba03096c9a177aecce43bc7802b2972e1288104fea77bb322b4a1d35. clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. The original Verilator v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers use the same adapter and limits as O. Three workers, phase limits 300/300/900/120 seconds and 28800 overall.

WSL /tmp/m10dev1212/cs2238p464 PID 2869363 started 09:59:22 UTC. Verify all directories first. Check campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned464/gate.stderr. From cs2238p464/test_regress verify sha256sum -c --quiet ../inputs.sha256 and run python3 -B velosim_compare.py ../../cs2238o456 ../../cs2238p464 after completion. Compare IDs, driver hashes, the 165 rand|constr statuses and 117 historical cases. Baseline files in scope264/inventory456. No retries or additions from focused runs.

CTest 425 PID 2862187 started 09:56:30 with the same pin464 and a separate frozen copy of the same reader and native sources. Check build425/ct425.log, ct425.exit, ct425.done and pinned464/ct425.err. Verify sha256sum -c --quiet inputs.sha256 cli.sha256 ct425.sha256 from build425. CTest timeout 6800 seconds. Previous CTest 424 passed on pin458 in 1279.13 seconds, see QUAL-342. Keep new work in pin465, state539 and build426 or later.

## QUAL-349 | Packed C# probe registry

Full CTest 426 PID 2912502 started 10:11:58 UTC on pin466 Vfe.dll fb0f08bbcf2fc99d083fd2ecee844c4454379afe5eb33b90ef979d357bda193a, frontend cf668e5f3689bf432d2bf766fc31c69f84258e87, build422 reader and the new registry snapshot. The startup log confirmed 272 probes. Verify build426/ct426.log, ct426.exit, ct426.done and pinned466/ct426.err. Run sha256sum -c --quiet inputs.sha256 cli.sha256 ct426.sha256 inside build426. CTest reports an inner 3200 second timeout. The outer launcher allows 6800 seconds. Earlier CTest 425 remains separate and excludes badtypednew. Both are separate from inventory P. Use fresh pin467, state541 and build427 or later.

## QUAL-347 | Reconciled C# inventory P

December 17 UTC. Independent Windows clones on codex/m10-completion. VeloSim 330118bad189aaf55cd307e014d6d7a2baa73a81 and frontend 1182f8bbacb78d22d3eea7de5f210b447cbf517f. Windows .NET SDK 11.0.101 Release, pin464 Vfe.dll 3b943bbc20f43abc3fbea409eb9bb2d299d283f634a2a0899e558262c39c6591. WSL Ubuntu-24.04 build422 reader e4a9cb3bba03096c9a177aecce43bc7802b2972e1288104fea77bb322b4a1d35. clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. The original Verilator v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers use the same adapter and limits as O. Three workers, phase limits 300/300/900/120 seconds and 28800 overall. Original Verilator v5.050 two-state run cs2238p464 finished 2026-12-17 10:52:32 UTC. All 2,238 IDs and driver hashes matched O. First run 1,082 driver acceptances (1,035 simulations, 47 without simulation), 1,155 failures and one skip t_array_pattern_enum. Gained 9 simulations with zero losses. No retries, forced exits or phase timeouts observed. No independent semantic qualification credit assigned. Flakiness unmeasured.

## December 17 | C# pin474 continuation

VeloSim 849deb04fdd6ca9996f3ef1e7598ae6508141179 with frontend 7acbbbc6c8338c192acd38bdb47c777fec4f0602. Windows .NET 11.0.101 Release pin474 Vfe.dll 77e760961aaa1566e0d2cfee3523b8924fd970cc8beaea96bb15af09e83f8905 and Linux build422 reader as QUAL-356. CTest 427 on pin471 and CTest 428 on pin474 were active at 11:10 UTC. Verify exit, completion timestamps, CLI and input manifests before claiming results. Q is the independent pin472 inventory. Do not mix focused or later test results into it.

## QUAL-356 | Inventory Q reconciled

December 17 UTC. Independent Windows clones on codex/m10-completion. VeloSim cd89157462e6adb755b06c12a5cf0b1301194abe and frontend 24afea19e34a437032628ce365e9fc1b90a04b6b. Windows .NET SDK 11.0.101 Release, pin472 Vfe.dll 57888288fd4927cfc1118a1eaa1b9718c3b84c13a4feed03bdf8915189e82ac8. WSL Ubuntu-24.04 build422 reader e4a9cb3bba03096c9a177aecce43bc7802b2972e1288104fea77bb322b4a1d35. clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. The original Verilator v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers use the same adapter and limits as P. Three workers, phase limits 300/300/900/120 seconds and 28800 overall.

The 2,238 original two-state C# drivers accepted 1,084 first attempts including 1,037 simulations (+2 vs P, no losses), 44 compile only, 2 positive lint and 1 diagnostic. 1,153 failed and t_array_pattern_enum skipped. No retries. t_foreach_const and t_foreach_nested now simulated successfully. t_foreach advanced to a generated-source check and still failed. No other category transitions.

## QUAL-363 | Inventory R reconciled

Frozen two-state C# run cs2238r480 on a2ee92dd778a5fbef63580831876da3c237402f4 with frontend c37c102df285f762351965621aaf277f05545646 (pin480 build431), Verilator 848d926ebd4addacacd294dc84e35d9d4ae8078c. See the frozen launch procedure above. December 17, 12:09:43–13:09:50 UTC, driver 3604 s, exit 10. All 2238 IDs and driver hashes matched Q. Inputs verified, gate.stderr empty, 2238 validated rows. First attempts only. 1091 accepted including 1044 simulations (+7, zero losses), 44 compile-only, two lint and one diagnostic. 1146 failed and t_array_pattern_enum skipped. No forced or timeout/kill statuses. Flakiness and semantic failure totals unmeasured. No automatic qualification credit. All 165 rand|constr vectors matched Q. 110/117 historical failures recovered including 106 simulated, same seven unresolved as QUAL-239. No later focused results included. See verification/m10/csharp-inventory-r.json and csharp-inventory-r.tsv.

## QUAL-368 | Inventory S reconciled

Frozen VeloSim 524240bddf94190e81a37cd91e55c936a4bc3a3c and C# frontend 14d00a12dd944388a379635b90f3c42fc79422e1, pin486 build438 as specified above. Completed 14:11:05 UTC on December 17. All 2238 original v5.050 driver IDs and hashes matched R. No retries, forced verdicts, timeouts or kills. The original framework exited 10 in 3466 seconds with 1095 accepted, 1142 failed and one upstream skip (t_array_pattern_enum). Of 1048 accepted simulations, 1025 had no file golden, 19 had golden comparisons and four were negative runs. The 47 accepted without simulation include 44 compile-only, two lint and one diagnostic. No blanket semantic credit. In particular, the archived fragment for t_inside_impure_unsized contains four get_val call expressions for two subjects. QUAL-373 documents the stronger check and later correction.

Four new simulations vs R, zero losses. t_bitsel_enum, t_display_enum_format, t_string_dyn_num and t_string_size. All 165 rand|constr driver hashes and phase status vectors matched R, 158 accepted including 154 simulated. Historical 117 failures unchanged at 110 accepted including 106 simulated. Seven conflicts remain as in QUAL-239 and QUAL-309. Flakiness unmeasured. See verification/m10/csharp-inventory-s.json and csharp-inventory-s.tsv (LF SHA-256 5e01aef1ba81034607cb1ed1880417e7169064d02ebf940c8379ca6728306a0a). The later 12/12 focused run in QUAL-374 is not included.

## QUAL-375 | Frozen C# inventory T

December 17 UTC. VeloSim 2fe9bfec738eb79a3e20960bb0e22d3e0afda56a and C# frontend d26664633152e6efd65f96e8b23f523c651f6016. Windows SDK 11.0.101 Release pin492 Vfe.dll SHA-256 e1074884df45dd60c874a460fc1492207ac31c9e5448e8bcb93d65b0d36daaed, WSL Ubuntu 24.04 build443 reader e3303d7447c8ebc7dcc43908a7a478100641dceb124de5ee99fe7df09530a5fa, clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state. Unchanged original 2238 Verilator v5.050 drivers 848d926ebd4addacacd294dc84e35d9d4ae8078c, three workers, 300/300/900/120 seconds and overall 28800, no retries. Includes QUAL-369 through QUAL-374. No C++ or Rust frontend campaigns. Port work tracked under issue 58 through comment 7808623517.

## QUAL-383 | C# inventory U queued

December 17 UTC. VeloSim 878d4125bc23de8a74343bfb20337f14541b6200 and C# frontend 7c8fa269c13551145aac33fded67935dfad4c6d6, SDK 11.0.101 Release pin499 Vfe.dll SHA-256 688b166999d4628e08c6ccd9f7381dca16c3a419f456227549f4a2d346bc5290. WSL Ubuntu 24.04 build446 Release clang++-19 -O3 -fvectorize -fslp-vectorize -march=native, two-state. Frozen inputs for all 2238 original Verilator v5.050 drivers 848d926ebd4addacacd294dc84e35d9d4ae8078c. Three workers, 300/300/900/120 s and 28800 s overall. No retries. C++ and Rust frontend parity pending under frontend issue 58 through comment 7810432039. No new inventory credit.

## QUAL-375 | Inventory T reconciled

Frozen VeloSim 2fe9bfec738eb79a3e20960bb0e22d3e0afda56a, frontend d26664633152e6efd65f96e8b23f523c651f6016, pin492 build443 as above. Dec 17 15:13:54 UTC. Original Python framework exit 10 in 3706 seconds. All 2238 IDs and hashes matched S. 1100 accepted including 1053 simulated (1030 without a file golden, 19 golden, four negative). 47 without simulation (44 compile-only, two lint and one diagnostic), 1137 failed and one skip t_array_pattern_enum. No forced outcomes, retries, timeouts or kills. Flakiness and total semantic failures unmeasured. See verification/m10/csharp-inventory-t.json and csharp-inventory-t.tsv (LF SHA256 0da9eeab72e526c0ea289355d7c755c4208b76594348c3835db15cca922e66a8).

Five simulation gains, zero losses. t_array_query_with, t_inside3 and t_with formerly failed elaboration, t_inside_dyn and t_inside_queue_elem failed generation. The split t_inside_impure_unsized fragment contains two get_val calls versus four in S. All 165 rand|constr phase status vectors unchanged with 158 accepted including 154 simulated. Historical 117 failures unchanged with 110 accepted including 106 simulated and seven conflicts outstanding.

## QUAL-383 | Inventory U running

878d4125bc23de8a74343bfb20337f14541b6200 with frontend 7c8fa269c13551145aac33fded67935dfad4c6d6. Release build446 reader bcc7652578fb849fc636a5c4a982afd209104f6c14eca05d4ea66d7c945bf50f, pin499 as above. WSL cs2238u499 started 15:13:58 UTC PID 3784915. Initial manifest verified, stderr empty on check. Full compiler_csharp_packed CTest in build446 started 15:13:40 PID 3793593, 303 probes. Also check build444. Verify both completions and compare U against T, including any lost acceptances and the four focused gains after T. No credit from in-flight work.

## QUAL-383 | Inventory U reconciled

Ubuntu 24.04 Linux x86_64 reproduction of VeloSim 878d4125bc23de8a74343bfb20337f14541b6200 and C# frontend 7c8fa269c13551145aac33fded67935dfad4c6d6 (.NET SDK 11.0.101 Release pin499, build446 Clang 19.1.1 Release). 303-probe compiler_csharp_packed passed 1/1 in 1389.03 s. cs2238u499 reconciled all 2238 original Verilator v5.050 drivers in 2590 s: 1106 accepted including 1059 simulated (+6 vs T, 0 losses), 47 non-simulated, 1131 failed and 1 skip. Rand|constr (158/165 accepted, 154 simulated) and historical 117 (110/117) unchanged. See verification/m10/csharp-inventory-u.json and csharp-inventory-u.tsv.

## QUAL-384 | Force/release soundness, MinTypMax and procedural drop removal

Frontend b0b3e2f6b28dfc8b19fc31625230370e108362f6 (pin500) + build447 Clang 19.1.1 Release: 306-probe compiler_csharp_packed passed 1/1 in 1437.40 s, 56/56 non-paused CTests passed, ASan/UBSan clean on csharp_forcerelease, and 4-state mode confirmed to reject unsupported force statements rather than silently falling back to two-state. Focused cs500force achieved 7 genuine Verilator v5.050 gains (t_clocked_release_combo, t_force_cond, t_force_multi, t_force_release_var, t_force_subnet, t_force_subvar, t_param_mintypmax) and closed the non-delayed dynamic slice force snapshot bug on t_force_struct_partial. See verification/m10/csharp-force-release.json.

## QUAL-385 | Named block scopes, synchronous forks/disables and non-delayed lifetimes

Frontend `a76cb5d35f82712dc83ec76b5ceebdd64288423a` (`pin501` `Vfe.dll` SHA-256 `3fd76446b6126d17367150004f711e6ca121599b3068eaf93383fffc212cd5c4`) + `build448` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `20e61b48c58abe3fe03986461205755311b4b84ab7621256bcbf485e30317bcc`): 9/9 focused `csharp_packed.cmake` probes passed (`namedfork_sync`, `baddisable`, `badfork`, `badmethodfork`, etc.; full 308-probe suite deferred to `QUAL-386`), 56/56 non-paused CTests passed, ASan/UBSan + LLVM coverage clean on both reader and `Vt.h`. Focused `cs501fork` achieved 7 genuine Verilator v5.050 gains (`t_disable_empty`, `t_disable_genfor2`, `t_for_break`, `t_for_disable_dot`, `t_fork_label_timing`, `t_func_recurse_param`, `t_var_init_static_automatic`) with 8 retained async controls. See `verification/m10/csharp-named-fork-sync.json`.

## QUAL-386 | Priority B forward calls, live aliases, supply nets, $unit storage, implication/equivalence and full 311-probe qualification

Frontend `9659191760c5224ca57bb298c00235afdaa513c1` (`pin502` `Vfe.dll` SHA-256 `9f8feb0ceea68e3dd1a460ed566e91cc0419c2821b8ef2d7dd39207f5c41f670`, `vfe-cs.dll` `81405689312cd18b295e0a320b09d390bd0afab977149e01257cc2030f617111`) + `build449` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `8fd242d37bb876f4342c6719483f89de95f98ff0191913b5a362bfb42860a9cd`): FULL **311/311** `compiler_csharp_packed` passed in `1455.66 s` (`packed311.log` SHA-256 `8dac363487d34315637aefa719cc9ff2a2119e050ffa96ed08838053c74a17dc`), 56/56 non-paused CTests passed, `four_state_truth_table` passed in both `build449` and `asan449`, and ASan/UBSan + LLVM coverage clean across 2-state and 4-state probes (`alias2`, `pri2`, `alias4`, `imply4`, plus honest rejections on `csharp_badargs.sv` and 4-state `csharp_priorityb.sv`). Focused Verilator v5.050 `cs502prib` achieved 12/15 passes (closing `t_alias_simple` and `t_func_defaults:34`) with 11/11 stop-site targets observed. See `verification/m10/csharp-priority-b.json`.

## QUAL-387 | Two-state C++20 coroutine fork/disable/VDynScope runtime and full 313-probe qualification

Frontend `db4a5448113fe28837405b865c40774d0278619b` (`pin503` `Vfe.dll` SHA-256 `e4edcf0b45db9360fca7dc8c52c63d19545affbddabcbe69a8f465be237ba244`, `vfe-cs.dll` SHA-256 `571ec9d33f45dc8f54159ed035ee63e4edd0a986e395bba52feee3b9af7bdf00`) + `build450` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `0957896687a88ff0cb503186908f45f674f7186391b9e0c2f70cf7509c5dab7c`, `velosim_verilated.hpp` SHA-256 `fda6ae26e73084168bb535529a9ade104b9579c02ea498e80b13f1095897e008`): FULL **313/313** `compiler_csharp_packed` passed in `1524.43 s` (`packed313.log` SHA-256 `aa0faabfb4db38043400a43b62f813525c500a80b052b41df192cbe4ef92d886`), 57/57 non-paused CTests passed (including `coro_runtime_tests` and `four_state_truth_table`), `host_contracts.py` passed `3/3`, ASan/UBSan/LSan + LLVM coverage clean across `coro_runtime_tests`, `coro_fork_disable`, and 4-state `coro_4state_reject` (reader exit 4). Focused Verilator v5.050 `cs503coro` achieved **14/16** passes (`14/14` `$finish`-bearing targets, including golden `t_unroll_automatic_task_fork`) with `12/12` stop-site targets observed. See `verification/m10/csharp-coro-fork-disable.json`.

## QUAL-388 | Inventory V reconciled

Paired VeloSim `56e8f9172d620d8fc75bd448e683f23a11289d58` (`build450` Clang 19.1.1 Release) with C# frontend `db4a5448113fe28837405b865c40774d0278619b` (`pin503`, `.NET SDK 11.0.101`): `cs2238v503` reconciled all 2,238 original Verilator v5.050 drivers in `6678 s`: **`1,169`** accepted (**+63** vs U, `0` lost acceptances) including **`1,118`** simulated (**+59** vs U, `0` lost simulations) and `51` non-simulated (`48` compile-only, `2` lint, `1` diagnostic), `1,068` failed, and `1` skip (`t_array_pattern_enum`). `rand|constr` (`158/165` accepted, `154` simulated) and historical 117 (`110/117`, `106` simulated) unchanged; `velosim_reach.py` observed `47/47` stop-site gains (`output_match=True`). See `verification/m10/csharp-inventory-v.json` and `csharp-inventory-v.tsv`.

## QUAL-389 | Wave 227 Priority C semantics, IEEE 1800 streaming, unique/unique0/priority checks, and 4-state operator parity

Paired frontend `4b1ac4f1d414b503facebfecc513c0090a28fdc3` (`pin504`) with `build451` Clang 19.1.1 Release: verified `57/57` non-paused fast CTests, `host_contracts.py` `3/3`, focused `10/10` packed probes, ASan/UBSan/LSan + `llvm-cov-19`, and focused 18-driver `cs504w227` (`13/18` `driver-ok-other`, recovering `t_iff`, `t_assert_iff_clk`, `t_scheduling_7`, `t_clocking_iff_class`, `t_timing_at_class`, `t_math_cond_huge`, `t_uniqueif`, `t_uniqueif_else`, `t_stream`, `t_stream2`, `t_stream3`, `t_inside_wild`, `t_inside_impure_unsized`; 1 honest `t_stream_bitqueue` elaboration error; 4 `t_uniqueif_fail1..4` negative adapter mismatches). Post-run `qkind` diagnostic fix compiled cleanly (`velosim_csharp_uhdm` `c6afcf72...`); full 316-probe `compiler_csharp_packed` and `velosim_reach.py` deferred per user request. See `verification/m10/csharp-wave227.json`.

## QUAL-390 | Wave 228 gap-closure implementation (build verified, tests deferred)

Paired C# frontend `ca2629cd5e04637d5a7dd60a0b6cec9f89cd7b25` (`VFE-M10-INTERVAL-228`, `pin505`: `Vfe.dll` SHA-256 `24ee8e26874c398a498beeaf5305be42fbaadc50151799a7937611584cdfc10c`, `vfe-cs.dll` SHA-256 `c8b8e51600f3ca43a6354b659141644b3a607a2b8a967337c3d8966262eb889e`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`) with `build451` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `d3fc8700ae880ffdb125aa1011ba5c92c30a136bd3450f1e069c151082f4983b`, `velosim_cc` SHA-256 `c9f6e7b0b6f6056b6f11671193e329ce280f7df10c958d7dcc4fa58ffdf31936`, `velosim_verilated.hpp` SHA-256 `c1558c214e169c54cfb5480594847f953a60cc8dea400c9387dc06b9adfd052c`, `velosim_lv.hpp` SHA-256 `d5521615239e7207200ee5a0562cf25c12a3dede8fdb74bb1ec0bce3fd438efb`). Covers Wave 228 runtime, 2-state/4-state codegen, multi-top, SVA `until`/`assume`, named events, builtin IPC classes (`process`, `semaphore`, `mailbox`), `shortreal`, unpacked/range streaming, and `velosim_backend.py` search flag forwarding. Build (`cmake --build build451` across all 60 CTest targets), `clang++-19 -std=c++20 -fsyntax-only velosim_verilated.hpp`, and `py_compile velosim_backend.py` exited 0 cleanly; test execution and Inventory W qualification are deferred to the next session per user instruction (`docs/m10-next-session.md`).

## QUAL-391 | Wave 229 virtual interfaces, clocking, SVA, wired/tri nets, unpacked slices, force exprs, tracing, and CLI flags (build verified, tests deferred)

Paired C# frontend `c647185b29bf6dd584f7959b04905a714ceb8f17` (`VFE-M10-INTERVAL-229`, `pin506`: `Vfe.dll` SHA-256 `4f27f5f7b21fc196563c009d98d018720b2fcbaf91098f38cd227a6db5b7bda7`, `vfe-cs.dll` SHA-256 `5d85875e02ac1d3949f2c727721fc5115c1dca8c2445e399783e6653d2c3ce54`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`) with `build451` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `3d70419bd46f916c597ef7c53d5a1127b6604de076ad5f1d1948952742ac4494`, `velosim_cc` SHA-256 `4c36329bd78a237a8ee010426fa1f8fa688cc91279ecc30aeabf3a67e86bfbb5`, `velosim_verilated.hpp` SHA-256 `ec2b90aa453ef52b448eb559c6dca0a0a35cc7ed3368e336bc425007a08be35b`, `velosim_lv.hpp` SHA-256 `d5521615239e7207200ee5a0562cf25c12a3dede8fdb74bb1ec0bce3fd438efb`). Extends compatibility to virtual interface handles/modports/calls, clocking blocks/`##N`, SVA `PropertyInst`/`CaseProperty`/`if`/`if_else`/aborts/bounded-`always`/`#-#`/`#=#`/`[->N]`/`[=N]`/`$assertkill`/`$assertcontrol`, wired/tri nets, unpacked slices & top ports, live `force_exprs_`, `IK::Seq` `$past`/`$rose`/`$fell`/`$stable`/`$changed`, `VerilatedVcdC` VCD trace in `upstream_host.cpp`, `csharp_uhdm.cpp` CLI options, and `velosim_backend.py` `--cc`/`--exe`+`--main`/`--trace*`/`--no-timing`/`--top`/`--timescale`/`--x-assign 0`/`-v` forwarding while rejecting unimplemented flags. Build (`cmake --build /home/antigravity/work/build451` `[15/15]`), `clang++-19 -std=c++20 -Wall -Wextra -fsyntax-only` on `velosim_verilated.hpp` and `upstream_host.cpp`, and `py_compile velosim_backend.py` exited 0 cleanly; all test runs and Inventory W are deferred to the next session per user instruction (`docs/m10-next-session.md`).

## QUAL-393 | Inventory W reconciled (pin511 + build451)

Paired VeloSim `7fffa9fa7c6551c756897ddf0244f59a2aab7f3f` (`build451` Clang 19.1.1 Release: `velosim_csharp_uhdm` SHA-256 `7f47e4ee9f16581cd5f5c35a2f18be6e520655dff90ce3f5804ac0f7ecd16428`, `velosim_cc` SHA-256 `bd17ad05079cbcb74a3893544d5a97f32750c121edd5aa951d12e63599bd49d3`, `velosim_verilated.hpp` SHA-256 `4d798e8769ae4fe459bee3bc64a3ebbff778592351af24715baa0a88f87e9d54`, `velosim_lv.hpp` SHA-256 `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`) with C# frontend `34f78ae0a1c95aa16eccd81fbecab4c7ffdbc823` (`VFE-M10-INTERVAL-231`, `pin511`, `.NET SDK 11.0.101` Release: `Vfe.dll` SHA-256 `12cbb45066c28b6b2d675fc6ace171248e079c0ab0349624483f401c20621827`, `vfe-cs.dll` SHA-256 `f5d3bc54bc42ae5d6663549a34a21159ca0b2662271ea3275eec03b2f230877c`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`). Verified `Vfe.Tests` `342/342`, `Vfe.FuzzTests` `233/233` (`VFE_FUZZ_ITER=256`), merged Coverlet `[Vfe]` `62.44%/50.5%/75.52%`, `4/4` C# mutant kills, `59/59` fast CTests, `318/318` `compiler_csharp_packed` across 6 shards, `3/3` `host_contracts.py`, `41/41` `velosim_contracts.py`, `asan451` ASan/UBSan/LSan (`0` errors) + `llvm-cov-19`, and full Inventory W (`cs2238w511`, `3827 s`): **`1,384/2,238`** accepted (**+215** vs V, `0` lost acceptances), **`1,316`** simulated (**+198**, `0` lost simulations), **`68`** `no-simulation` (**+17**, `0` lost), `1` upstream skip (`t_array_pattern_enum`), `853` failures. `velosim_reach.py` verified `100/100` `observed` targets with `output_match=True` (`0` `unverified`), while independent audit recorded `7` early-termination simulations missing `All Finished` and kept `QUAL-236` (`t_constraint_operators`) open. See `verification/m10/csharp-inventory-w.json` and `csharp-inventory-w.tsv` (LF SHA-256 `066bc7f51e0df0f0c6a000ebbbeff173440f931e37a6e32e2558371ffce8630f`).


## QUAL-394 | Wave 231 Phase 1–3 stabilization (pin512 + build451, 40/44 focused drivers)

Paired C# frontend `fdfc0f79ff99506fba2a2c96af643619bf030c2d` (`VFE-M10-INTERVAL-232`, `pin512`: `Vfe.dll` SHA-256 `745759b5e759978e1ae04304743c315d7d71e9308cee7e3ffc027faa5c498a74`, `vfe-cs.dll` SHA-256 `0a32dc2580435a714d0f9916a51ac641387f0148cc6c85a08c51d670e5eee836`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`) with `build451` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `b5558ae5953166579ba4d99255aad2a7d8e3bb4a4ce339f27f89d5fe4c758d89`, `velosim_cc` SHA-256 `a5b0663afaa99b4da3c3c8dc15f1e71998d58e7d6108af1602bddbeff4e91fca`, `velosim_verilated.hpp` SHA-256 `a23fa3dda216ef926e39f795c08e64f40381bce3e84f2b4a453acad22bace6ea`, `velosim_lv.hpp` SHA-256 `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`, `velosim_backend.py` SHA-256 `7919b44a69545d823de206c0da909b23de3359775ed85c87200b33fe0e6faabd`). Verified `Vfe.Tests` `352/352`, `Vfe.FuzzTests` `233/233` (`VFE_FUZZ_ITER=256`, `45 s`), `59/59` fast CTests (`340.56 s`, including `compiler_monitor`), `41/41` `velosim_contracts.py` (`1.171 s`), `3/3` `host_contracts.py` (`13.063 s`), and focused 44-driver Verilator v5.050 run `cs512w231a` (`40/44` `driver_ok`, `39` simulated, `37/40` on Phase 1 subset vs `26/40`, `0` regressions, `31/32` `All Finished` audit with `t_assigndly_dynamic` empty log noted transparently; 4 remaining failures: `t_clocking_timing1`, `t_event_control_expr`, `t_order`, `t_unpacked_struct_eq`). Full Inventory X (`cs2238x512`) and `compiler_csharp_packed` deferred to next step. See `verification/m10/csharp-wave231.json` and [issue #58 comment 7852451098](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7852451098).

## QUAL-395 | Wave 232 native polish & focused qualification (pin513 + build452, 34/34 focused drivers, 59/59 fast CTests)

Paired C# frontend `5ce7415fb46b8e3c0b5cdd18cce952178d61e927` (`VFE-M10-INTERVAL-233`, `pin513`: `Vfe.dll` SHA-256 `c3d024af44fe8a0c95cff321a3bda8d6186a2d3144bdc6e5317f6957f777b66e`, `vfe-cs.dll` SHA-256 `94e94b68d389838871b92311c2a346562c18cda04168e464be36da6efc1f6a25`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`) with `build452` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `fe9c2f2f72ce5807fcfc4d8fabd909aa431a2a423a31f456dac6bc1a9b346253`, `velosim_cc` SHA-256 `3cb15150d1e1e4da4c0819d56dba8a7ad1ccbfa1fbdb625c9f87bb20c12e1d28`, `velosim_verilated.hpp` SHA-256 `8f92556a3b1edb60af874ed86d67c9a2d2f058703888bd2db4936c39dc14c4ea`, `velosim_lv.hpp` SHA-256 `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`, `velosim_backend.py` SHA-256 `7919b44a69545d823de206c0da909b23de3359775ed85c87200b33fe0e6faabd`). Verified `Vfe.Tests` `360/360`, `Vfe.FuzzTests` `233/233` (`VFE_FUZZ_ITER=256`), `59/59` fast CTests (`274.64 s`, including `compiler_codegen` B1–B8), `41/41` `velosim_contracts.py` (`1.020 s`), `3/3` `host_contracts.py` (`10.638 s`), and focused Wave 232 Verilator v5.050 run `cs513w232` (`34/34` `driver_ok`: `6/6` canaries + `28/28` targets, `0` failed, `0` forced, `32/34` `*-* All Finished *-*` with `t_var_init_static_automatic` and `t_inst_nansi` legitimately omitting it in upstream `.v`). Keeps honest exclusions (`t_math_signed5`, `t_math_signed5_timing`, `t_math_shortreal`, `t_process`, `t_var_types`, `t_interface_virtual_timing`, `t_interface_virtual_sched_nba`, deferred `t_timing_intra_assign_func`). Full Inventory X (`cs2238x513`) queued next. See `verification/m10/csharp-wave232.json` and [issue #58 comment 7857389637](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7857389637).

## QUAL-396 | Wave 233 native fixes & focused qualification (pin514 + build452, 36/36 focused drivers, 59/59 fast CTests)

Paired C# frontend `e6ba71f30a2dcb32b8bd5296cb6910cdf7d743e2` (`VFE-M10-INTERVAL-234`, `pin514`: `Vfe.dll` SHA-256 `7e93094488a9ddecf763729e98891ab2a75f17e0aa8de5037ac6574cba7bd856`, `vfe-cs.dll` SHA-256 `60572744389cf9a8382610f46a04c1ae3a758d950cc4d18e0fb06170a79ab088`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`) with `build452` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `5881432748efd9835df6be41c32aa946b754d1923e5b8ebdef2fe3e275f3fee4`, `velosim_cc` SHA-256 `44fc689676e104359c5573678767fdbf4ccc91c4a5c88c1ca4f92e38ce0863e4`, `velosim_verilated.hpp` SHA-256 `8f92556a3b1edb60af874ed86d67c9a2d2f058703888bd2db4936c39dc14c4ea`, `velosim_lv.hpp` SHA-256 `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`, `velosim_vpi_decls.h` SHA-256 `cc92a4de65a0588098d3fd8b513109e66d03e7a00800d3d3a2af8a1e283cb3f6`, `velosim_backend.py` SHA-256 `7919b44a69545d823de206c0da909b23de3359775ed85c87200b33fe0e6faabd`, `upstream_host.cpp` SHA-256 `cbb4561b9dd02699670d4cc08833335f012a0f84a6612e9d726877127cd341c4`). Verified `Vfe.Tests` `364/364`, `Vfe.FuzzTests` `233/233` (`VFE_FUZZ_ITER=256`, `28 s`), `59/59` fast CTests (`363.82 s`, including `compiler_codegen` W233-1..8), `41/41` `velosim_contracts.py` (`1.190 s`), `3/3` `host_contracts.py` (`14.649 s`), and focused Wave 233 Verilator v5.050 run `cs514w233` (`36/36` `driver_ok`: `15/15` fixes + `2/2` clocking + `19/19` controls, `0` failed, `0` forced; `t_bitsel_struct2`, `t_virtual_interface_member_trigger_real`, `t_clocking_inout`, and `t_clocking_react` all print `*-* All Finished *-*`). Clean Inventory X (`cs2238x514`) runs next; honest IEEE 1800 / 2-state exclusions remain for `t_select_plus`, `t_tri_eqcase_input`, and `t_tri_root_ref` plus prior standing exclusions. See `verification/m10/csharp-wave233.json` and [issue #58 comment 7859193430](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7859193430).

## QUAL-397 | Clean Inventory X archived (`cs2238x514`, `1,450/2,238` `driver_ok`, `+66` net vs W)

Reconciled clean 16-shard C# Inventory X (`cs2238x514`, `3,690 s`, `2026-12-19T02:24:29Z`–`2026-12-19T03:29:43Z`, `reconcile.exit=0`, `compare.exit=0`, `identicalIdsAndHashes=2238`, `0` forced/timeouts/signals) at `VeloSim` `ffa354a9cc8425e94894fb299902e64931c41115` (`build452`) + C# frontend `e6ba71f30a2dcb32b8bd5296cb6910cdf7d743e2` (`pin514`): **`1,450/2,238` `driver_ok`** (`+66` net vs W `1,384`, `+281` vs V, `+350` vs T), **`1,381`** accepted simulations (`1,326` other, `51` golden [`+9`], `4` negative; `+68` new, `3` lost), **`69`** `no-simulation` (`65` compile-only, `3` lint, `1` diagnostic), `1` skip (`t_array_pattern_enum`), `787` failures (`534` unsupported, `118` simulate [`-37`], `104` generate [`-1`], `21` driver [`+1`], `8` expectation [`-9`], `1` elaborate [`-14`, `t_randsequence_svtests`], `1` native [`-6`, `t_func_public`]). All `3` lost drivers vs W are documented honest IEEE 1800 / 2-state exclusions (`t_select_plus`, `t_tri_eqcase_input`, `t_tri_root_ref`; `0` regressions outside them). `0/68` newly passing positive simulations missing `*-* All Finished *-*`; `4/7` of W's early-termination drivers fixed (`t_delay_1step`, `t_fork_join_none_any_nested`, `t_process_propagation`, `t_virtual_interface_member_trigger_real`); `rand|constr` `159/165` (`historical117`: `111/117`, `0` lost). `velosim_reach.py` (`reach514x`): `68/68` checked (`51` `observed` with `51/51` `output_match=true`, `437`/`469` positive hits, `11` zero hits, `21` `null`; `16` `no-stop-sites`; `1` `custom-arguments`; `0` `unverified`). Archived in `verification/m10/csharp-inventory-x.json` and `verification/m10/csharp-inventory-x.tsv` (LF SHA-256 `67707dc82b7a4c1978cd90217bea71b0e1a8a29aadcd8d8e24fbffb3c70289a2`).


## QUAL-400 | Waves 236–241 native & C# frontend batch (compile-verified, tests deferred)

Paired C# frontend `8a304b157560742d34e90b7bcf24b3187014a27f` (`VFE-M10-INTERVAL-236`) with native `VeloSim` Waves 236–241 changes across `native/compiler/{cpp_codegen.cpp,cpp_codegen_4state.inc,velosim_verilated.hpp}` and 37 regression checks in `tests/native/compiler_tests.cpp` (`wave236_regressions()`..`wave241_regressions()`). Compile-only verification passed in `build452` (`velosim_csharp_uhdm`, `velosim_cc`, `velosim_compiler_tests`, exit `0`, `[6/6]`) and `velosim-frontend/csharp` (`dotnet build -c Release --no-restore`, exit `0`, `0 Warning(s), 0 Error(s)`). Runtime test execution (`Vfe.Tests`, `Vfe.FuzzTests`, CTest, Python contracts, and full Inventory Y) is deferred per user direction.

## QUAL-401 | Wave 242 real case comparisons & nested unpacked struct `%p` (compile-verified, tests deferred)

Paired C# frontend `ad52621be75523c3d3e81886fb681049d04c6abc` (`VFE-M10-INTERVAL-237`) with native `VeloSim` Wave 242 fixes in `native/compiler/cpp_codegen.cpp` (`gen_stmt`/`emit_coro_case` real `case`/`case inside` comparisons for `t_math_signed4`, recursive `enum_record_format` for nested unpacked structs with fixed arrays for `t_struct_nest_uarray`) and `W242-1..2` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[6/6]` and `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-402 | Wave 243 native codegen & C# frontend batch (compile-verified, tests deferred)

Paired C# frontend `53d2435e3e6c5b8b2c89a5780642ef206c11d206` (`VFE-M10-INTERVAL-238`) with native `VeloSim` Wave 243 fixes in `native/compiler/cpp_codegen.cpp`: `VpiNullOp` omitted positional args in `gen_fread`/`gen_readmem` (`t_sys_fread`), self-determined untyped `VpiCastOp` signedness preservation (`t_select_mul_extend`), UTF-8 Latin-1 decoding in `parse_const` for `STRING:` literals (`t_display`), `HierPath` class-member event detection and null-safe coroutine wait guards (`t_class_trigger_null`), time-0 initial pass for coroutine `always @*` with timing controls (`t_wait_iface_vif`), and `gen_arr_arg` fixed-size unpacked array input marshaling across call sites (`t_concat_init_array_functions`). Added `W243-1..6` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[6/6]`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-403 | Wave 244 native codegen/runtime & C# frontend batch (compile-verified, tests deferred)

Paired C# frontend `32bd782faf6ffcc92aa84d6dafb9be407cd5d123` (`VFE-M10-INTERVAL-239`) with native `VeloSim` Wave 244 fixes across `native/compiler/{velosim_verilated.hpp,cpp_codegen_4state.inc,cpp_codegen.cpp}`: `%`-left padding, real-to-int rounding (with forward-declared `sv_real_to_u64`), and `%v`/`%V` in `sv_print_s` (`t_display`); `vfe.md_index` per-axis bounds checking in 2-state and 4-state (`t_mem_multidim`, `t_mem_multidim_trace`); `eval_const_4state`/`ext4_const`/`const_has_xz` wired into `emit_case_xz_const_eq`, `$isunknown`, `$countbits`, `emit_wild_const_eq`, and `VpiWildEqOp`/`VpiWildNeqOp` (`t_math_countbits`, `t_math_svl`, `t_math_svl2`, `t_eq_wild`); fixed unpacked array RHS packing into packed/`VpiConcatOp` LHS (`t_hier_block_struct_nohier`); SVA 1-arm `VpiIfOp` vacuous pass branches and deferred `CaseProperty` `default` arms (`t_property_if_else`, `t_property_case`); `nmos`/`pmos`/`rnmos`/`rpmos` switches and multi-driver tristate gate merging via `sv_tri_resolve_u64` (`t_gate_fdup`, `t_tri_array_bufif`); 2-state sequential UDPs with `old_e<k>_<i>` edge history and `Initial` emission (`t_udp_sequential`); multi-bit self-inverting periodic oscillators (`t_trace_wide_initial_wait`); non-`$finish` startup peer ordering (`t_interface_array2`, `t_interface_array2_noinl`, `t_mod_param_class_typedef7`); split-`always` read-before-write sensitivity feedback (`t_order_multialways`); and IEEE 1800-2023 §4.4 Active-before-NBA nested `eval_p<k>()` loops (`t_scheduling_1`). Added `W244-1..10` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[6/6]`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-404 | Wave 245 native codegen & C# frontend batch (compile-verified, tests deferred)

Paired C# frontend `0f527d5a1fbaa69f53add7ce7a6ed35ef53abf26` (`VFE-M10-INTERVAL-240`) with native `VeloSim` Wave 245 fixes in `native/compiler/cpp_codegen.cpp`: `VpiSigned` support on `PartSelect`/`IndexedPartSelect` (`t_array_packed_sign`), expanded `eval_const_4state` X/Z folding (unary, cast, logical, bitwise, arithmetic with `INT64_MIN` guard, relational/case-eq, non-range `inside`), `VProc::KILLED` guards on coroutine and sync compat `always` wrappers, `resume_deferred()` in `_coro_settle()` plus post-`eval_p0()` `_coro_settle()` in `eval()`, and persistent `_sf_*` formal storage for non-automatic non-recursive tasks (excluding `VpiRef`) initialized before `detect_coro_mode()` with `input`/`inout` copy-in and `output`/`inout` copy-out across `gen_fn`/`ReturnStmt`/`gen_coro_fn`. Added `W245-1..5` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[6/6]`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-405 | Wave 246 native SVA & assoc-array slice RMW batch (compile-verified, tests deferred)

Paired C# frontend `894aecc9fafb20daedafce911f8d460a15d51a6f` (`VFE-M10-INTERVAL-241`) with native `VeloSim` Wave 246 fixes in `native/compiler/{cpp_codegen.cpp,cpp_codegen_4state.inc}`: `OT::Restrict` ignored across `walk_scope`/`gen_stmt`/`gen_sva`; Verilator-format `sva_default_fail_code` gated on `fail_code.empty() && pass_code.empty()` across all 3 default-fail sites; `LV::idx_node` + direct `akind == 3` associative-array slice RMW branch in `emit_store`; `SvaItem` / `proc_sva_items_` / `proc_sva_conds_` / `stmt_has_concurrent_sva` for procedural `if`/`else`/`case`-gated concurrent assertions; nested `#-#`/`#=#` in `sva_seq`, nested `OT::PropertySpec` multi-`disable iff` OR-merging, and `while` `VpiNotOp` peel; named-event `@e` clocking via `sva_tick_ev_` and `VEvent::gen()`; and post-`ModelExit` `_finished && !_aborted` SVA flush in sync, coro, and MT `eval()`. Added `W246-1..7` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[5/5]`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-406 | Wave 247 native tristate/pull/inout nets, initial NBA prefix, class enum_vals & C# package struct param folding (compile-verified, tests deferred)

Paired C# frontend `3aee70fb48abf365fa4b63eebc88d078f35ae834` (`VFE-M10-INTERVAL-242`) with native `VeloSim` Wave 247 fixes in `native/compiler/cpp_codegen.cpp`: `alias_sig`/`resolve_whole_net` merging two-state `VpiInout` and tristate/wired `VpiOutput` net ports while propagating stronger `net_type` (`t_tri_pull01`); `pure_z_sigs_`, `tri_driven_sigs_`, `is_all_z_const`, `expr_has_tristate`, and Sub-passes A/B/C absorbing `pullup`/`pulldown` gates into `VpiTri1`/`VpiTri0`, detecting pure-`'z` and tristate-driven scalar nets, merging `tri_driven_sigs_` `ContAssign` drivers into `sv_tri_resolve_u64`, resolving pure-`'z` `IK::Bind` to pull polarity, and pulling `pure_z_sigs_` `VpiTri1` nets high in `gen_init_values()` (`t_tri_unconn`, `t_tri_pull01`); removing the `wait_prefix_ && !blocking` rejection in `OT::Assignment` (`t_initial_dlyass2`); and populating `s->enum_vals` for class `OT::EnumVar` properties in `register_class()` (`t_fork_join_none_class_cap`). Confirmed `gen_self` and `resolve_mixed_record_hier` support `MethodFuncCall` returning `mixed_record` (`t_struct_unpacked`). Added `W247-1..6` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[6/6]`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-407 | Wave 248 native SVA ordered aborts, nonconsec ante_isolate, unbounded AND & $future_gclk (compile-verified, tests deferred)

Paired C# frontend `8ffbaa811261f8c575f1da639650938a75afbfce` (`VFE-M10-INTERVAL-243`) with native `VeloSim` Wave 248 fixes in `native/compiler/{velosim_verilated.hpp,cpp_codegen.cpp}`: ordered `sva::Abort` (`P.aborts`) evaluated outermost-first with `n_act` multiplicity (`t_property_accept_reject_on`), `Prop::ante_isolate` for `[=N]`/`[->N]` antecedents (`t_assert_nonconsec_rep`), `has_and_rhs`/`cons2` and unbounded `VpiLogOrOp` splitting (`t_sequence_bool_ops`), and `$future_gclk` with previous-tick `RefObj` shifting and `_svf_valid` tick-0 gating (`t_assert_future`). Left `gen_until` unchanged after verifying IEEE 1800-2023 per-attempt multiplicity (`8`/`24` vs Verilator's collapsed `7`/`22` on `t_property_until_implication`). Added `W248-1..5` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[7/7]`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-408 | Wave 249 native SVA local vars, match items, immediate assert/stop/error diagnostics, NamedBegin %m & $printtimescale (compile-verified, tests deferred)

Paired C# frontend `9d016bb7ba3f705afd501a8816655665b558b8a5` (`VFE-M10-INTERVAL-244`) with native `VeloSim` Wave 249 fixes in `native/compiler/{velosim_verilated.hpp,cpp_codegen.cpp}`: SVA local variables and `vfe.sva.match_item` propagation (`t_sequence_local_var`, `t_property_local_var_delay`), `sva_default_fail_code` for two-state `ImmediateAssert`/`ImmediateAssume` (`t_final_assert`), two-state `$stop` `\nAborting...` and `$error` Verilator prefix (`t_stop_bad`; `--4state` `cpp_codegen_4state.inc`, `context.cmake`, and `binary.cmake` unchanged), `named_block_stack_` in `format_scope()` for `NamedBegin`/`NamedFork` (`t_var_nonamebegin`, `t_assert_synth_parallel`), and `$printtimescale` `ClassDefn`/ModuleInst `def_name` (`t_timescale_nobackwards`). Added `W249-1..5` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-409 | Wave 250 native force/release completeness for live forces, wide slices, fixed arrays & mixed_record fields (compile-verified, tests deferred)

Paired C# frontend `bdca2f5a6b27b8f9024b8f5db940601cdd566660` (`VFE-M10-INTERVAL-245`) with native `VeloSim` Wave 250 fixes in `native/compiler/cpp_codegen.cpp`: non-startup live force + settle-loop re-application (`t_force_forceable_rhs_ref`), `force_slice_exprs_` / `_sfact_<eid>` live slice forces (`t_force_struct_partial`), wide `>64`-bit per-word `fz`/`fv` masks (`t_force`), `Arr::forced` / `_afm_`/`_afv_` for fixed unpacked arrays (`<=64b`, `>64b`, `elem_is_real`) with IEEE 1800-2023 §10.6.2 retention (`t_force_unpacked`, `t_force_unpacked_bitsel`), and `_mrfz_`/`_mrfv_` for `mixed_lval` struct/union member force/release (`t_force_unpacked_struct`). Added `W250-1..4` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-410 | Wave 251 native coroutine/process fixes for function fork...join_none, initial local delays, static formal NBA deferral, eval drain loop, VPI timing coexistence & vif copy-out (compile-verified, tests deferred)

Paired C# frontend `ca3f7d81d28cae4bebf47f40f0dacde14205b163` (`VFE-M10-INTERVAL-246`) with native `VeloSim` Wave 251 fixes in `native/compiler/cpp_codegen.cpp`: detached `VCoro` spawning for non-task function `fork...join_none` (`t_timing_func_join`), `is_initial`/`init_has_locals` `DelayControl` coroutine trigger (`t_stream_queue`), `CoroDynScope` capture + `is_static_formal` guard relaxation + `nba_events` NBA-region deferral (`t_fork_write_after_timing`), bounded post-`eval_p0()` drain loop in `eval()` (`t_process_task`; `VProc::kill_tree()` preserved), `opts_.emit_vpi` coexistence across `split_initial_waits`/coroutines/timing (`t_struct_initial_assign_public`), and `EventControl` `HierPath` detection + `emit_vif_output_write` across all 5 call copy-out paths (`t_interface_virtual_if`). Added `W251-1..5` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[5/5]`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-411 | Wave 252 native inertial delay extensions & mixed edge/level sensitivity (compile-verified, tests deferred)

Paired C# frontend `bd3e01361f2faa2d4712ef2298b9e7a221624065` (`VFE-M10-INTERVAL-247`) with native `VeloSim` Wave 252 fixes in `native/compiler/cpp_codegen.cpp`: `--no-timing` bypass in `lower_inertial()` (`t_order`), `ticks == 0ULL` + `schedule_rf()` in both `_Inertial` structs (`t_risefall_delay`), `literal_ticks_text`/`parse_delay_pair`/`dyn_delay_expr_ticks` + fixed unpacked `Arr*` `BitSelect` and dynamic `realtime` delay support in `lower_inertial()` (`t_timing_osc`, `t_timing_intra_assign`), `Gate` primitive inertial delays in `gen_prim_item()` (`t_risefall_delay`), and mixed edge/level sensitivity lowering into `IK::Seq` with both `edges` and non-edge `chg_nodes` (`t_clk_latch_edgestyle`, `t_interface_virtual_sched_act`). Added `W252-1..5` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[5/5]`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-412 | Wave 253 native drive strength resolution across ContAssign, Gate, pullup/pulldown & partial-Z constants (compile-verified, tests deferred)

Paired C# frontend `7a86e8aea563295dacbb65dc7f4e8e384c9b86ac` (`VFE-M10-INTERVAL-248`) with native `VeloSim` Wave 253 fixes in `native/compiler/{velosim_verilated.hpp,cpp_codegen.cpp}`: `StrengthDriver` / `sv_strength_rank` / `sv_strength_resolve_u64` (IEEE 1800-2023 §28.11), `const_valid_mask` for partial-Z constants (`3'b01z`), `Item::StrengthItem` / `strength_drivers`, Sub-passes A/B/C merging of mixed `ContAssign` + `Gate` + competed `pullup`/`pulldown` drivers on whole nets and constant `BitSelect`s, and `sv_strength_resolve_u64` emission in `gen_item()` (`t_strength_buf_not`, `t_strength_equal_strength`, `t_strength_strongest_constant`). Added `W253-1..4` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[7/7]`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-413 | Wave 254 native tristate interface HierPath drivers, two-state inout struct aliasing & always_comb task-call atomicity (compile-verified, tests deferred)

Paired C# frontend `d223552379b0fed5cdcd591aa7b239a2c101fb4b` (`VFE-M10-INTERVAL-249`) with native `VeloSim` Wave 254 fixes in `native/compiler/cpp_codegen.cpp`: whole-signal `OT::HierPath` LHS acceptance in Sub-passes B/C and `gen_item()` `case IK::Cont` (`t_interface_tristate_hier`), two-state `VpiInout` aliasing for non-net packed scalars/structs, matching `mixed_record` structs, and whole interface nets via `HierPath` (`t_tri_struct`, `t_tri_struct_packed`, `t_interface_inout_tristate`), and skipping `always_comb` `Begin` splitting when calls are present (`t_multidriven_simple`). Honest IEEE 1800-2023 divergences preserved: `t_interface_inout_tristate` cannot hold `8'hzz` in two-state mode, and `t_multidriven_simple` zero-delay `sel = 1; checkd(v0, 1);` is an Active-region race per §4.4. Added `W254-1..4` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[6/6]`, zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-414 | Wave 255 native indexed GenScope registration, hierarchical struct Parameter slicing & fixed-array port binding verification (compile-verified, tests deferred)

Paired C# frontend `224e5d2c2fb290541f84f675470cbb7412cee4d4` (`VFE-M10-INTERVAL-250`) with native `VeloSim` Wave 255 fixes in `native/compiler/cpp_codegen.cpp`: indexed `GenScope` name registration in `walk_scope` (`t_gen_intdot2`), `hierarchy_root` `param` prefix relaxation for `struct_slice` on packed struct `Parameter` fields (`t_iface_nested_width2`), and verification of `cur_rw_->writes` on fixed-array `VpiAssignmentPatternOp` port bindings (`t_param_passed_to_port`). Honest IEEE 1800-2023 divergences preserved: `t_string_byte.v` vs `VFE-M10-INTERVAL-200`, `t_param_avec.v:49` vs IEEE §7.6 left-to-right range mapping, and `t_display_p_elab.v:39,48` `ifndef VERILATOR` `"x"` placeholders. Added `W255-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-415 | Wave 256 native fixed arrays of class queues, 2D mixed-record struct patterns & dynamic mixed-record args (compile-verified, tests deferred)

Paired C# frontend `f8ca4d0b068d4d35b6e476f8d0343bf9dbbd06ea` (`VFE-M10-INTERVAL-251`) with native `VeloSim` Wave 256 fixes in `native/compiler/cpp_codegen.cpp`: fixed arrays of class-handle queues/dynamic arrays (`t_queue_unknown_sel`), `mixed_record` fixed-array pattern assignment via `emit_mixed_record_assign` (`t_struct_pat`), positional assignment-pattern arguments to dynamic/queue `mixed_record` formals in `gen_arr_arg` (`t_cast_string`), plus verification of `emit_array_call`, `VpiConditionOp`, and `VpiRef` array passing (`t_mem_cond`, `t_slice_cond_side_effect`, `t_slice_cond_2d_side_effect`, `t_array_mda`, `t_func_complex`). Added `W256-1..4` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.

## QUAL-416 | Wave 257 native tracing_off suppression, unique case multi-match diagnostics & POSIX sv_system exit status (compile-verified, tests deferred)

Paired C# frontend `93d3cc650b379091cc0c25bcc088cfc2464cb0b6` (`VFE-M10-INTERVAL-252`) with native `VeloSim` Wave 257 fixes in `native/compiler/{velosim_verilated.hpp,cpp_codegen.cpp,cpp_codegen_4state.inc}`: POSIX `WIFEXITED`/`WEXITSTATUS` decoding in `sv_system`, `VerilatedContext::qualifierCaseMultiViolation` and `qm > 1` vs `qm == 0` splits across regular two-state, coroutine two-state, and four-state `CaseStmt` emitters (`t_assert_unique_case_bad`), and `vfe.tracing_off.1` -> `Sig::trace_off` -> `SigDesc::traceable = false` filtering in `VerilatedVcdC::dump()`/`scope()` (`t_trace_empty`). Honest IEEE 1800-2023 divergence preserved: `t_param_type5.v:37` reports `"logic"` for `$typename(struct1.b.a)` rather than Verilator's `"MEMBERDTYPE 'a'"`. Added `W257-1..5` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred per user direction.


## QUAL-417 | Wave 258 native concat-inout forwarding, PartSelect inout aliasing, undriven output pull & equal-strength OR parity (compile-verified, tests deferred)

Paired C# frontend `8e24ac564231acaa967edd93b41d7ede09fde71b` (`VFE-M10-INTERVAL-253`) with native `VeloSim` Wave 258 fixes in `native/compiler/{cpp_codegen.cpp,velosim_verilated.hpp}`: Sub-pass 0 forwarding of child `VpiInout` `ContAssign` drivers through `VpiConcatOp` port connections with `rhs_bit`/`rhs_w`/`rhs_src_w` bit-slice evaluation in `str_pair` (`t_tri_various` `Test6`), full-width constant `OT::PartSelect` aliasing in `add_bindings` (`Z10[3:0]`), `driven_any_sigs_` undriven-output `'z` detection for `VpiTri1`/`VpiTri0` parent nets (`Test4`), and two-state OR alignment in `sv_strength_resolve_u64` matching `sv_tri_resolve_u64` (`Test3`). Added `W258-1..5` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-418 | Wave 259 native clocking modport scopes, packed-struct-array hierarchic slicing & 3D class arrays (compile-verified, tests deferred)

Paired C# frontend `b15bf66d4a85c178f9779a718722b3c6ae1ece26` (`VFE-M10-INTERVAL-254`) with native `VeloSim` Wave 259 fixes in `native/compiler/cpp_codegen.cpp`: `VpiRef` interface-scope port registration in `alias_iface_port_members` (`t_mod_interface_clocking`), `OT::BitSelect` packed-struct-array roots and constant-index slicing in `hierarchy_root`/`resolve_hier` (`t_iface_param_type_derived_range`), and `sequence_chain_arr`/`axis_offset_at`/`seq_chain_read_expr` for N-dim class-handle array resize (`__new_array__`), construction (`new`), and member access (`t_func_ref_arg`). Added `W259-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-419 | Wave 260 native verification for $setuphold passthrough ContAssigns & VEvent::triggered timing_off semantics (compile-verified, tests deferred)

Paired C# frontend `71afe1fd33d77091d4a5404a78f05be1119d0849` (`VFE-M10-INTERVAL-255`) with native `VeloSim` Wave 260 regression coverage (`W260-1..3` in `tests/native/compiler_tests.cpp`) verifying `PartSelect`/`BitSelect` `$setuphold` passthrough `ContAssign` lowering (`t_setuphold`), time-scoped `VEvent::triggered(now)` expiration (`velosim_verilated.hpp:3426`, `t_timing_off`), and sequential `Begin` lowering from `timing_off` `fork`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-420 | Wave 261 native synthesis case pragmas, unique0/none-matched diagnostics & --no-assert/--assert-case/--no-stop-fail (compile-verified, tests deferred)

Paired C# frontend `52e2e9b7d7b9b606bdff2673beec302f798bfd22` (`VFE-M10-INTERVAL-256`) with native `VeloSim` Wave 261 fixes in `native/compiler/{cpp_codegen.hpp,velosim_verilated.hpp,cpp_codegen.cpp,cpp_codegen_4state.inc}`, `tests/native/csharp_uhdm.cpp`, and `tools/M10Qualification/velosim_backend.py`: `EmitOptions::stop_fail`, `qualifierCaseNoneViolation`, `bool stop` on `qualifierViolation`/`qualifierCaseMultiViolation`, `vfe.synth_full_case.1`/`vfe.synth_parallel_case.1`/`vfe.unique0.1` handling across regular 2-state, coroutine 2-state, and 4-state `CaseStmt` emitters (`t_assert_synth_full`, `t_assert_synth_parallel`, `t_assert_unique_case`), `opts_.assertions` guard on procedural concurrent `AssertStmt`/`Assume`/`Cover` (`t_assert_disabled`), and CLI/backend forwarding for `--no-assert`, `--assert-case`, and `--no-stop-fail`. Added `W261-1..4` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `py_compile` clean; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-421 | Wave 262 native $readmem 4-state resetBits, --x-initial-edge & class array/stream regressions (compile-verified, tests deferred)

Paired C# frontend `78ac91b13730adfabc303b6c09ad06b1ec518bff` (`VFE-M10-INTERVAL-257`) with native `VeloSim` Wave 262 fixes in `native/compiler/{velosim_verilated.hpp,cpp_codegen.hpp,cpp_codegen.cpp}`, `tests/native/csharp_uhdm.cpp`, and `tools/M10Qualification/velosim_backend.py`: optional `VerilatedContext* ctx` on `sv_readmem` calling `ctx->resetBits(bpd)` for `x`/`X`/`z`/`Z`/`?` digits (`t_sys_readmem_4state`), `EmitOptions::x_initial_edge` with CLI/backend forwarding and inverted startup `prev_e` seeding (`t_initial_edge`, `t_timing_initial_edge`), and regression checks `W262-1..4` covering static class dynamic-array returns (`t_static_function_in_class`) and nested streaming queue casts (`t_stream_crc_example`). Compile-only verification passed (`build452` zero warnings; `py_compile` clean; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-422 | Wave 263 native %l/%L library-qualified formatting & --work/-libmap backend forwarding (compile-verified, tests deferred)

Paired C# frontend `4ffdaffeed2acbe69c17f4a8519a3c9123f8cd5a` (`VFE-M10-INTERVAL-258`) with native `VeloSim` Wave 263 fixes in `native/compiler/{velosim_verilated.hpp,cpp_codegen.cpp}` and `tools/M10Qualification/velosim_backend.py`: `FmtArg::lib_scope`/`with_lib`, `%l`/`%L` formatting across both print/sformat loops, `format_lib_scope()` reading `VpiLibrary` or `lib@def` `VpiDefName` (`t_config_work`, `t_config_default`), and backend forwarding for `--work`/`-libmap`/positional HDL sources in `verilator_flags2` (restoring `--work work` before `top_filename`). Added `W263-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `py_compile` clean; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-423 | Wave 264 native interface/generate concurrent assertions, Active-before-NBA loop & genblk %m regressions (compile-verified, tests deferred)

Paired C# frontend `690e12eed4e5e6e2c7910c5ffdfd8a26d861e613` (`VFE-M10-INTERVAL-259`) with native `VeloSim` Wave 264 regressions `W264-1..3` in `tests/native/compiler_tests.cpp` verifying `walk_scope` concurrent `AssertStmt` collection inside `InterfaceInst`/`GenScope`, the nested Active-before-NBA loop (`t_clk_gen`), and indexed `genblk` `%m` formatting (`t_gen_genblk`). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-424 | Wave 265 native DPI-C Part 1 (svdpi.h, DpiRuntime, chandle void*, import/export wrappers) (compile-verified, tests deferred)

Paired C# frontend `14c30462f8076ad89945530e0457bf054f453ba6` (`VFE-M10-INTERVAL-260`) with native `VeloSim` Wave 265 changes across `native/compiler/{velosim_vpi_decls.h,svdpi.h,velosim_verilated.hpp,cpp_codegen.hpp,cpp_codegen.cpp}`: header guards in `velosim_vpi_decls.h`, Annex I `svdpi.h`, `DpiScope`/`DpiRuntime`/`SvScopeGuard` and context/bit-select/part-select `extern "C"` APIs, `dpi_header_filename`/`dpi_header_source`, `chandle` `vkind=7` (`void*`/`nullptr`), DPI import wrappers with `SvScopeGuard`, global export trampolines, and early `_register_dpi_scopes()`. Added `W265-1..4` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-425 | Wave 266 native DPI-C Part 2 (SvOpenArray, VecVal, --dpi-hdr, C/C++ sidecars) (compile-verified, tests deferred)

Paired C# frontend `7e2c5582f8c9ac2ff1fbeaced1f752211e3bd438` (`VFE-M10-INTERVAL-261`) with native `VeloSim` Wave 266 changes across `native/compiler/{velosim_verilated.hpp,cpp_codegen.cpp}`, `tests/native/csharp_uhdm.cpp`, and `tools/M10Qualification/velosim_backend.py`: `SvOpenArray` + Annex I open-array `extern "C"` APIs, packed `svBitVecVal*`/`svLogicVecVal*` and open-array marshaling, `--dpi-hdr` output, and `.c`/`.cpp`/`.cc`/`.cxx` sidecar compilation/linking with `-DVERILATOR`. Added `W266-1..4` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `py_compile` clean; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-426 | Wave 267 per-scope VPI/DPI timescales, svGetTime*, --replication-limit & VM_PARALLEL_BUILDS (compile-verified, tests deferred)

Paired C# frontend `aa3b53ab0bd49d721324e932e762c6923e44730f` (`VFE-M10-INTERVAL-262`, supporting `--replication-limit 0` = unlimited) with native `VeloSim` Wave 267 changes across `native/compiler/{velosim_vpi_decls.h,velosim_verilated.hpp,cpp_codegen.cpp,cpp_codegen_4state.inc}` and `tools/M10Qualification/velosim_backend.py`: `vpiTimeUnit 11`, per-scope `timeunit`/`timeprec` in `ScopeDesc`/`Runtime::add_scope`/`ScopeMeta` (both 2-state and 4-state `_register_vpi()` and `_register_dpi_scopes()` with `top.<top>...` aliases), `vpi_get`/`vpi_get_time` scope scaling, Annex I `svGetTime`/`svGetTimeUnit`/`svGetTimePrecision`, `feq_val` -> `fval` fix, nonnegative `--replication-limit` forwarding, and safe `VM_PARALLEL_BUILDS=0/1` `make_flags` support (`t_time_vpi_*`, `t_concat_large_flag*`, `t_class_extends*`). Added `W267-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `py_compile` clean; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-427 | Wave 268 safe Verilator lint-suppression and pass CLI flags (compile-verified, tests deferred)

Paired C# frontend `bad1cf47e7c692980308442017eec27e8171b286` (`VFE-M10-INTERVAL-263`) with `VeloSim` Wave 268 changes in `tools/M10Qualification/velosim_backend.py` and `tests/native/compiler_tests.cpp`: `is_safe_wno()` accepting `-Wall`/`-Wno-<CODE>` (excluding `-Wno-fatal` and `-Wno-CONSTRAINTIGN`), `safe_pass_flags` (`-O0`..`-O3`, `-fno-dfg`, `-fno-expand`, `--fno-expand`, `-fno-case-table`, `-fno-case-decoder`, `-fgate`, `--no-sched-zero-delay`), and nonnegative integer `safe_limit_flags` (`--unroll-stmts`, `-unroll-count`, `--unroll-count`) skipped without forwarding to `vfe-cs`, preserving strict rejection of `--stats`, `--coverage*`, `--no-json-edit-nums`, `--hierarchical`, `--compiler`, `--dump-tree`, `--debug`, `--output-split*`, `+access+rwc`, and `-Wno-fatal`. Added `W268-1` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `py_compile` clean; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-428 | Wave 269 positional_comparison string/real/>64b/replicated patterns (compile-verified, tests deferred)

Paired C# frontend `0758ff9004bff5ed20364e12f6095cd9a7742bd9` (`VFE-M10-INTERVAL-264`) with `VeloSim` Wave 269 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: extended `positional_comparison` in two-state mode for `ew > 64`, `elem_is_str`, `elem_is_real` (IEEE numeric equality), and bounded `VpiMultiConcatOp` pattern expansion with empty-safe `std::vector` storage (`t_assign_pattern_cmp`), keeping unsupported four-state domains rejected; confirmed conditional whole-fixed-array assignment (`t_mem_slice`) and derived-class fixed-array coercion (`t_queue_inherit_call`). Added `W269-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.






## QUAL-429 | Wave 270 virtual interface bound sub-interfaces, param indices, and proto children (compile-verified, tests deferred)

Paired C# frontend `9d086920842fa5a2727de7166567f964b76dfde2` (`VFE-M10-INTERVAL-265`, worklist-based `vfe.vif_proto.1` prototype emission with nested sub-interfaces and normalized `bind` target matching) with `VeloSim` Wave 270 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: resolved bound vif roots in `resolve_vif_root` via `cur_fn_->bindings` into `_vifs_<def>[idx]` with `finish_sub_ifcs`, accepted constant `RefObj` indices in `scope_elem_name` via `parse_const`, and registered prototype `Modules` sub-interfaces in `child_scopes_` during `AllInterfaces`. Added `W270-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-430 | Wave 271 four-state plusargs and type_name_expr array/RefObj fallback (compile-verified, tests deferred)

Paired C# frontend `df8205d21db0330040dd009ab326242a408ed01b` (`VFE-M10-INTERVAL-266`, bounded queue `Ranges` and `$unit::`/`pkg::` enum `hierPrefix` in `ResolveTypenameString`) with `VeloSim` Wave 271 changes in `native/compiler/cpp_codegen_4state.inc`, `native/compiler/cpp_codegen.cpp`, and `tests/native/compiler_tests.cpp`: added `str_arg4`/`gen_plusarg4` for four-state `$test$plusargs` and `$value$plusargs` in both `SysFuncCall` and `SysTaskCall` contexts under `compat4()` (rejecting unsupported real/string targets), and extended `type_name_expr` for `RefObj` resolution and static/dynamic/bounded-queue/associative `ArrayTypespec` chains (`t_sys_plusargs`, `t_typename`). Added `W271-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-431 | Wave 272 unpacked union real/shortreal, mixed_record canonicalization, and implicit return hier access (compile-verified, tests deferred)

Paired C# frontend `42415e3b733978874e45a3207e70449c0bb01b6d` (`VFE-M10-INTERVAL-267`, outer `VpiAssignmentPatternOp` wrapper on single-member unpacked structs with `ArrayTypespec`/`StructTypespec` field) with `VeloSim` Wave 272 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: canonicalized structurally identical `mixed_record` structs via `mixed_rec_by_sig_` + `same_mixed_record` (used in `alias_sig`, `emit_mixed_record_assign`, and `VpiEqOp`/`VpiNeqOp`), handled enclosing function implicit `mixed_record` return vars in `resolve_mixed_record_hier`, checked `rp.sl.leaf_ts` for `RealTypespec`/`ShortRealTypespec` in `is_shortreal_expr`/`is_real_expr`, and matched `HierPath` real union members in `emit_assign` (`t_union_unpacked`, `t_queue_struct`, `t_unpacked_str_pair`, `t_class_null_struct`). Added `W272-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-432 | Wave 273 static_prop init ordering and class-only compilation units (compile-verified, tests deferred)

Paired C# frontend `a3d6e2878448145d19dd07c0f74f39bde229f658` (`VFE-M10-INTERVAL-268`, `interface class extends` typedef inheritance and `MemberAlias` worklist traversal over `Class_typespecs`) with `VeloSim` Wave 273 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: ordered `static_prop` scalar initializers before non-`static_prop` package/module initializers in `gen_init_values()` (`t_package_using_dollar_unit`), and synthesized a minimal `$unit_top` `ModuleInst` via `synth_db_` when `TopModules` is empty and `AllClasses` is non-empty (`t_class_reference_name_colision`). Added `W273-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-433 | Wave 274 streaming {<<{...}} unpack width alignment and mixed_record unpack (compile-verified, tests deferred)

Paired C# frontend `fa119cf22eaec04049383f2b7fc60774e57bcc71` (`VFE-M10-INTERVAL-269`, `MemberAccessExpressionSyntax` unpacked struct member tagging in `IsStreamableUnpackedExpr`) with `VeloSim` Wave 274 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: aligned `_bs.bits` to fixed LHS width before `reverse_slices` in unpacked `{<<{...}}` assignments (IEEE 1800-2023 §11.4.14.3, `t_stream_unpack_wider`), and supported `RefObj`/`HierPath` `mixed_record` targets in `emit_stream_unpack`. Added `W274-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-434 | Wave 275 non-timing block cur_scope_ and named_block_stack_ preservation (compile-verified, tests deferred)

Paired C# frontend `9aecf75315131de539ef62a61da4a83474799879` (`VFE-M10-INTERVAL-270`, permanent regression lock `wave275_block_arrayvar_ref_and_multidim_return` covering `t_var_ref`, `t_bitsel_concat`, `t_param_func2`, and `t_interface_parameter_access`) with `VeloSim` Wave 275 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: held `cur_scope_ = s` and pushed/popped `named_block_stack_` (excluding `$vfe$randsequence`) across `Stmts` in `gen_stmt` for `Begin`/`NamedBegin`/`ForkStmt`/`NamedFork`, matching `gen_coro_stmt`. Added `W275-1..3` in `tests/native/compiler_tests.cpp`. Compile-only verification passed (`build452` `[6/6]` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-435 | Wave 276 SVA input-port clock aliasing, general clocking events, and throughout divergence (compile-verified, tests deferred)

Paired C# frontend `8002e74e570557e48a6134c672968bb398c45bf1` (`VFE-M10-INTERVAL-271`, checker port elaboration/wiring and `$inferred_disable` `1'b0` fallback) with `VeloSim` Wave 276 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: added `resolve_sva_clk_bind` for single-signal `VpiInput` `IK::Bind` chains (`t_checker`), replaced single-op SVA clocking extraction with `collect_sva_clk_terms` supporting `posedge`, `negedge`, collapsed `@(edge sig)` (including `gen_eventually`/`gen_until`), bare `@(sig)` value changes, `VEvent`, `VpiIffOp`, and multi-term `VpiEventOrOp` with unconditional `_svaprev`/`_svaev` updates, and confirmed existing `_init_done` pre-initial `unique case` suppression (`t_assert_inside_cond`). **Honest IEEE 1800-2023 §16.9.9 divergence**: `t_sequence_sexpr_throughout.v:95` counts `36` (matching Questa) while Verilator v5.050 expects `25` due to its documented `SAnd` NFA undercount. Added `W276-1..4`. Compile-only verification passed (`build452` `[5/5]` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-436 | Wave 277 four-state reversed inside range guard and honest IEEE divergences (compile-verified, tests deferred)

Paired C# frontend `f393792fa43b7162b244d720fc4cd87c26c3136c` (`VFE-M10-INTERVAL-272`, const-eval `'0`/`'1` context width and unpacked+packed array query dims) with `VeloSim` Wave 277 changes in `native/compiler/cpp_codegen_4state.inc` and `tests/native/compiler_tests.cpp`: guarded bounded four-state `VpiInsideOp` ranges `[lo:hi]` with `_valid = vsim_rt::lv_rel(_lo, _hi, <=)` so reversed ranges evaluate empty (`lv_false()`) even for X/Z subjects (IEEE 1800-2023 §11.4.13). **Honest IEEE 1800-2023 divergences**: `t_queue_slice.v:131` (`int qi[$:5]` holds 6 elements `0..5` per §7.10.1 vs Verilator v5.050 expecting `5`); `t_inside.v:52,73` (`` `ifndef VERILATOR `` four-state `1'bx` checks require four-state mode; two-state never fabricates X or defines `VERILATOR`). Added `W277-1..4` (`t_gen_self_return`, `t_math_insert_bound`, `t_scheduling_initial_event`, 4-state reversed `inside`, `t_class_format`). Compile-only verification passed (`build452` `[6/6]` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-437 | Wave 278 replicated dynamic/queue patterns and wide unpacked streaming alignment (compile-verified, tests deferred)

Paired C# frontend `e157c2a4805d33aab7172f3c07d240e321827f2d` (`VFE-M10-INTERVAL-273`, replicated pattern and negative-bound range audit) with `VeloSim` Wave 278 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: generalized `vfe.pattern.repeat_one` in `emit_sequence_pattern` (counts `0..2147483647`, single-eval non-const, string/real/class, wide `>64`-bit without redundant `static_cast`), tightened inline `VpiMultiConcatOp` repeat bounds, and aligned wide `gen_unpacked_stream_expr` `pop_words` width to `std::min<size_t>(_bs.size(), W)` when `!exact_target_w`. Added `W278-1..3` (`t_stream_dynamic`, `t_stream_integer_type`, `t_stream_unpack`, `t_unpacked_slice_range`). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-438 | Wave 279 wreal continuous declaration initializers and real unpacked slice compatibility (compile-verified, tests deferred)

Paired C# frontend `c6952b9a253521b691038a7a5e944f64462682f9` (`VFE-M10-INTERVAL-274`, `wreal` declaration initializers emitted as continuous `ContAssign` with `VpiNetDeclAssign = true`) with `VeloSim` Wave 279 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: skipped `ew`/`esgn` mismatch checks for real unpacked array/queue slice assignments while preserving `elem_is_shortreal` checks. Added `W279-1..2` (`t_vams_wreal`). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-439 | Wave 280 virtual interface array indexed destinations and parameter read fallback (compile-verified, tests deferred)

Paired C# frontend `b0d2761e6eaaaed7154b6b01f712a9e2a312d9b1` (`VFE-M10-INTERVAL-275`, vif array formal and parameterized interface `specName` parity audit) with `VeloSim` Wave 280 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: extended `copy_object_output` (`vkind == 6`) for `BitSelect` and class-field `HierPath` ending in `BitSelect` over virtual interface arrays, and added `VifAccess::param_node` fallback for consistent interface parameter reads (`vintf1.X`). Added `W280-1..3` (`t_interface_dearray`, `t_interface_array_class_new`, `t_interface_virtual_param`). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-440 | Wave 281 interface-owned ClassVar hier-path storage and honest modport direction check (compile-verified, tests deferred)

Paired C# frontend `a5cb702e8d405c2b2d8fa044c3af17b77e2b7b7b` (`VFE-M10-INTERVAL-276`, `Clsgen#(virtual PBus)` and interface-owned `ClassVar` lock) with `VeloSim` Wave 281 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: added `OT::HierPath` handling via `class_root(elems)` in `class_store` (`t.i.m = new;`) and `gen_cls_expr` (with `class_assignable` check and `dynamic_pointer_cast`). Preserved IEEE 1800-2023 §25.5 / `QUAL-313` rejection of `input` modport writes (`t_interface_virtual.v:12,94-95` `pa.addr = 8'ha0;`). Added `W281-1..3`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-441 | Wave 282 generate-scoped classes, packed struct outer dim, and class typedefs lock (compile-verified, tests deferred)

Paired C# frontend `3c67d0bff166145682919d56fad27654fab283d2` (`VFE-M10-INTERVAL-277`, `pure virtual automatic` lifetime and gen-class/packed/typedef lock) with `VeloSim` Wave 282 audit and `W282-1..3` in `tests/native/compiler_tests.cpp` (`t_gen_class`, `t_class_packed`, `t_class_typedef`). Confirmed HEAD handles unique generate-scoped `ClassDefn` names, `ts_width` multiplication over `ArrayTypespec`, and `ensure_mixed_record_type` static array members. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-442 | Wave 283 hierarchical wide array slicing, static task formals, and noinline ref locks (compile-verified, tests deferred)

Paired C# frontend `924d4314f52c2748ba39bba847456ebbc903a6e5` (`VFE-M10-INTERVAL-278`, `HierarchicalArraySelect` trailing packed slices and `basePdims` fallback) with `VeloSim` Wave 283 audit and `W283-1..3` in `tests/native/compiler_tests.cpp` (`t_param_mem_attr`, `t_static_task_args`, `t_func_complex_noinl`, `t_var_ref_noinline`). Confirmed HEAD handles wide `ArrayVar` `BitSelect`+`PartSelect` reads/writes, `uses_static_task_formals` with intra-assign delay, and `vfe.static_local.1` fork locals. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-443 | Wave 284 Verilator-internal $c guard, covergroup method rejection, and honest IEEE/ABI divergences (compile-verified, tests deferred)

Paired C# frontend `66f2b23799afd689b0badf4be11100a507d0636d` (`VFE-M10-INTERVAL-279`, `ValidateCovergroupMembers` rejecting methods inside `covergroup` bodies) with `VeloSim` Wave 284 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: added `is_verilator_internal_c` guarding `$c`/`$cpure`/`$c<N>` in `gen_stmt` and `gen_io_func` (passing call node) while keeping portable `$c32` working (`W284-1..2`). Documented honest IEEE/ABI divergences for `t_covergroup_coverpoint_method_unsup`, `t_gen_upscope`, `t_genfor_signed`, `t_opt_expand_keep_widths`, and `t_func_public`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-444 | Wave 285 net alias storage sharing, VPI/VCD ident aliasing, and duplicate-timestamp suppression (compile-verified, tests deferred)

Paired C# frontend `a1ecac85c3785f7c61adfa9d4167365719c88381` (`VFE-M10-INTERVAL-280`, `LowerNetAlias` chain/generate-scope lock) with `VeloSim` Wave 285 changes in `native/compiler/cpp_codegen.cpp`, `native/compiler/velosim_verilated.hpp`, and `tests/native/compiler_tests.cpp`: added `Sig::alias_of`, net-type propagation on alias merges, canonical VPI/VCD pointer registration in `_register_vpi()`, and `VerilatedVcdC` `canon_idx_` identifier sharing + `last_time_` duplicate-timestamp suppression (`t_force_release_net_trace`, `t_trace_timing1`). Added `W285-1..2`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-445 | Wave 286 $realtobits IEEE-754 double promotion, packed-vs-untyped real param lock, and honest shortreal note (compile-verified, tests deferred)

Paired C# frontend `8eff05bca987ceaa3f7fab9b7a006f0d6dc45ad5` (`VFE-M10-INTERVAL-281`, `t_math_yosys` integral-vs-real localparam lock) with `VeloSim` Wave 286 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: split `$realtobits` from `$bitstoreal` so `$realtobits(x)` converts `shortreal` and integral operands to IEEE-754 `double` bits via `gen_real()` (`W286-1..3`). Preserved honest IEEE 1800-2023 §6.12/§11.4.5 32-bit `shortreal` precision on `t_math_shortreal.v:85` (`double(1.414f) != 1.414`, diverging from Verilator's `double` alias). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-446 | Wave 287 class virtual-interface array member paths, proto Array_vars registration, and bind/iface-array locks (compile-verified, tests deferred)

Paired C# frontend `0dd71446e26c2cbfa97173effd5679bb29ed179f` (`VFE-M10-INTERVAL-282`) with `VeloSim` Wave 287 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: added `resolve_cls_vif_arr_select` hooked into `resolve_vif_root`, `infer_vif`, and `gen_vif_expr` for `gen.x[0].addr` (`t_interface_virtual`, `t_interface_virtual_inl`), registered `Array_vars` on uninstantiated `AllInterfaces` prototypes (`t_interface_virtual_unused2`), and added `W287-1..4`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-447 | Wave 288 unpacked slice VpiMultiConcatOp replication and cross-hierarchy tristate locks (compile-verified, tests deferred)

Paired C# frontend `8b4e8c80170f1b208cf98dadd046681530f6a058` (`VFE-M10-INTERVAL-283`) with `VeloSim` Wave 288 changes in `native/compiler/cpp_codegen.cpp` and `tests/native/compiler_tests.cpp`: added `VpiMultiConcatOp` handling in unpacked-slice `fill_sv` (single-level iteration preserving inner packed concats for `t_concat_unpack`), audited `Sub-pass B/C` and `add_bindings`/`alias_sig` (`t_interface_tristate_plain_xhier`, `t_tri_pull01`), and added `W288-1..4`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-448 | Wave 289 packed array queries, signed multi-dim select arithmetic, type-param overrides, and honest t_select_plus note (compile-verified, tests deferred)

Paired C# frontend `3075f735a620998358e6cece07a0f153e3deada3` (`VFE-M10-INTERVAL-284`, signed 32-bit offset/stride constants on multi-dim packed `IndexedPartSelect`) with `VeloSim` Wave 289 regressions `W289-1..4` (`t_array_packed_sysfunct`, `t_select_mul_extend`, `t_type_param`, `t_select_plus`). Preserved honest IEEE 1800-2023 §11.5.1 partial-OOB write behavior on `t_select_plus.v:65` (`to[4-:4] = 4'b0011` on `reg [83:4]` updates `to[4] = 0` yielding `to^from == 80'h0f`, diverging from Verilator's `80'h0e`). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-449 | Wave 290 $inferred_disable, per-scope genblk numbering, gate instance arrays, and signed5 regressions (compile-verified, tests deferred)

Paired C# frontend `81ea135df7b8d34b6b9ae7f99cc1392886cb9b79` (`VFE-M10-INTERVAL-285`, `$inferred_disable`, per-scope `parent.GenBlockCounter`, `LowerPrimTermBit` gate arrays) with `VeloSim` Wave 290 regressions `W290-1..4` (`t_assert_disable_count`, `t_gen_genblk`, `t_gate_array`, `t_math_signed5` `bug768`/`773`/`774`/`776`/`828`). Documented honest 2-state vs 4-state divergence on `t_math_signed5.v:150-152` (`0 / 0` yields `0` -> `4'he` in 2-state vs `4'bxxxx` in 4-state). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-450 | Wave 291 covergroup ClassDefn stub preservation, always @* process::self(), and vif event regressions (compile-verified, tests deferred)

Paired C# frontend `7c34b9ef585afe6fd82cc5e8cd216229e89f8f5b` (`VFE-M10-INTERVAL-286`, preserving Wave 257's covergroup `ClassDefn`/`ClassVar` stubs) with `VeloSim` Wave 291 regressions `W291-1..3` (`t_assert_cover_off`, `t_wait_iface_vif`, `t_interface_virtual_sched_nba`/`t_interface_virtual_timing`). Documented honest IEEE divergences: `t_interface_virtual_sched_nba`/`t_interface_virtual_timing` time-0 firing vs IEEE 1800-2023 §9.4.2, and `t_process` `'{m_process:process}` vs `'{}`. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-451 | Wave 292 four-state packed range mapping, X-propagating lv_idx_sub_from, and indexed part-select fixes (compile-verified, tests deferred)

Paired C# frontend `198c2c1657a16bc20afc135b7af505fc4f1ac776` (`VFE-M10-INTERVAL-287`, 4-state packed range/select/cast UHDM locks) with `VeloSim` Wave 292 changes in `native/compiler/velosim_lv.hpp`, `native/compiler/cpp_codegen_4state.inc`, and `tests/native/compiler_tests.cpp`: added overflow-safe `lv_idx_sub_from`, `map_idx4`, and `map_ips_lo4`, applied range mapping (and signed `const_s64` bounds on `PartSelect`) in `Gen4::gen_self4` and `Gen4::parse_lv4`, and added `W292-1..3` verifying strict 2-state/4-state separation. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-452 | Wave 293 real/shortreal/string/named-typedef cast const-fold fix and wide to_double regressions (compile-verified, tests deferred)

Paired C# frontend `f35f729e99626bff1dbf1589d1a1fb3bd33cbacc` (`VFE-M10-INTERVAL-288`, `ConstBits.ToDouble()` and `TryEvalConstBits` `CastExpressionSyntax` guards) with `VeloSim` Wave 293 regressions `W293-1..3` (`t_math_real`, `t_stream_bitqueue`, runtime `Wide::to_double(sgn)`). Audited `Wide<W>::to_double` (`cpp_codegen.cpp:25690-25695`) as exact. Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-453 | Wave 294 ANSI output net port initializers and unconnected_drive regressions (compile-verified, tests deferred)

Paired C# frontend `8b7fcfca6160b0c1bea3dd306b638b8db50b193b` (`VFE-M10-INTERVAL-289`, `ContAssign` for ANSI `output wire` initializers and `unconnectedDriveByInst` audit) with `VeloSim` Wave 294 regressions `W294-1..2` (`t_var_tieout`, `t_unconnected`). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-454 | Wave 295 IEEE %u/%z in sv_format_str and --autoflush runtime support (compile-verified, tests deferred)

Paired C# frontend `6e51b17e6780ccdab600a5180164a226d301e21d` (`VFE-M10-INTERVAL-290`, `%u`/`%z` UHDM locks) with `VeloSim` Wave 295 changes: shared `fmt_append_uz` for `sv_print_s` and `sv_format_str`, `sv_autoflush_flag()` / `EmitOptions::autoflush` wired into 2-state and 4-state ctors, `sv_print`, `sv_fwrite`, `csharp_uhdm.cpp`, and `main.cpp`, plus `W295-1..3` (`t_sys_file_null`, `t_sys_file_basic_uz`, `t_sys_file_autoflush`). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-455 | Wave 296 dynamic/queue/assoc ternary dispatch, NBA fixed slice assignment, and bounded queue lock (compile-verified, tests deferred)

Paired C# frontend `9ae2fdd5579e8d4056e2ad1fbff5b92581d7d989` (`VFE-M10-INTERVAL-291`) with `VeloSim` Wave 296 changes in `native/compiler/cpp_codegen.cpp` (`VpiConditionOp` dispatch under `la->akind != 0`, nonblocking `unpacked_arr_slice` queue pushes when `nba_ok`) and `W296-1..3` in `tests/native/compiler_tests.cpp`. Preserved `VsimBoundedQueue<..., 6>` for `int qi[$:5]` per IEEE 1800-2023 §7.10.1 (max index `5` = 6 elements, honestly diverging from `t_queue_slice.v:131`). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-456 | Wave 297 class-only graph guard and null-guarded class member event triggers (compile-verified, tests deferred)

Paired C# frontend `efde25be5f0bbe60f6cb5a9c963487230ad4b815` (`VFE-M10-INTERVAL-292`) with `VeloSim` Wave 297 changes: allowed class-only designs in `tests/native/csharp_uhdm.cpp` (matching Wave 273 `$unit_top`), null-guarded class-member `HierPath` event `.gen()` reads in `add_coro_trig` and `emit_coro_dyn_poll` (`native/compiler/cpp_codegen.cpp`), and added `W297-1..3` (`t_class_reference_name_colision`, `t_class_trigger_null`). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-457 | Wave 298 $unit-in-package, interface array port params, and mixed-record queue regressions (compile-verified, tests deferred)

Paired C# frontend `30bb1d53322c248f81d2d3092e37a141b8d1a160` (`VFE-M10-INTERVAL-293`) with `VeloSim` Wave 298 regressions `W298-1..4` (`t_package_using_dollar_unit`, `t_interface_parameter_access`, `t_queue_struct`). Compile-only verification passed (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-458 | Wave 299 backend CLI forwarding, safe warning/pass flags, .vg support, and --autoflush (compile-verified, tests deferred)

Paired C# frontend `375801806857b4adba9947700ff53e1035253275` (`VFE-M10-INTERVAL-294`) with `VeloSim` Wave 299 updates in `tools/M10Qualification/velosim_backend.py` (`.vg`, expanded safe warning/pass/limit flags, `--autoflush` forwarded to reader, `-notrace`/`--no-trace`, `-G`/`--param`, `--language`/`-language`, `--D`/`--D<def>`) and `W299-1..2` in `tests/native/compiler_tests.cpp`. Semantic/out-of-scope flags (`--coverage*`, `--stats`, `--hierarchical`, `--sc`, `--trace-fst`, `--structs-packed`, `--pins-inout-enables`, `--public`/`-public`, `--protect-lib`, `--debug*`/`--dump*`, `-Werror-*`, `-Wno-fatal`, `-Wno-CONSTRAINTIGN`, `--no-json-edit-nums`, `--output-split*`, `.vlt`, custom host/PLI, compile-golden) remain honestly rejected. Compile-only verification passed (`py_compile` exit `0`; `build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`); runtime tests and Inventory Y are deferred.

## QUAL-459 | Wave 300 Milestone 10 consolidation across Waves 278-300 (QUAL-437..459, compile-verified, tests deferred)

Paired C# frontend `71696aa3d9859c81eb049ee77243777712e318a8` (`VFE-M10-INTERVAL-295`) with `VeloSim` Wave 300 consolidation `W300-1..2` (strict 2-state vs 4-state separation across Wave 295–299 features) and updated `docs/m10-known-limitations.md`, `docs/m10-development-status.md`, and `docs/m10-next-session.md`. Compile-only verification passed across all 23 waves (`build452` zero warnings; `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`; `py_compile` exit `0`); runtime tests and Inventory Y remain deferred.
