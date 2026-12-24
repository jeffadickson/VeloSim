# Continue M10

## QUAL-409 | Wave 250 complete (compile-verified, tests deferred)

Paired C# frontend `bdca2f5a6b27b8f9024b8f5db940601cdd566660` (`VFE-M10-INTERVAL-245`, `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`) with `VeloSim` Wave 250 (`build452` Clang 19.1.1 Release, zero warnings; runtime tests deferred per user direction): non-startup live forces + settle-loop reapply (`t_force_forceable_rhs_ref`), `force_slice_exprs_`/`_sfact_` live slice forces (`t_force_struct_partial`), wide `>64`-bit per-word `fz`/`fv` masks (`t_force`), `Arr::forced`/`_afm_`/`_afv_` for fixed unpacked arrays (`<=64b`, `>64b`, `elem_is_real`) with IEEE §10.6.2 retention (`t_force_unpacked`, `t_force_unpacked_bitsel`), and `_mrfz_`/`_mrfv_` for `mixed_lval` fields (`t_force_unpacked_struct`). Added `W250-1..4` in `tests/native/compiler_tests.cpp`.

## QUAL-408 | Wave 249 complete (compile-verified, tests deferred)

Paired C# frontend `9d016bb7ba3f705afd501a8816655665b558b8a5` (`VFE-M10-INTERVAL-244`, `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`) with `VeloSim` Wave 249 (`build452` Clang 19.1.1 Release, zero warnings; runtime tests deferred per user direction): SVA local vars and `vfe.sva.match_item` propagation (`t_sequence_local_var`, `t_property_local_var_delay`), `sva_default_fail_code` on two-state `ImmediateAssert`/`ImmediateAssume` (`t_final_assert`), two-state `$stop` `\nAborting...` and `$error` prefix (`t_stop_bad`; `--4state` untouched), `named_block_stack_` in `format_scope()` (`t_var_nonamebegin`, `t_assert_synth_parallel`), and `$printtimescale` `ClassDefn`/`def_name` (`t_timescale_nobackwards`). Added `W249-1..5` in `tests/native/compiler_tests.cpp`.

## QUAL-407 | Wave 248 complete (compile-verified, tests deferred)

Paired C# frontend `8ffbaa811261f8c575f1da639650938a75afbfce` (`VFE-M10-INTERVAL-243`, `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`) with `VeloSim` Wave 248 (`build452` Clang 19.1.1 Release `[7/7]`, zero warnings; runtime tests deferred per user direction): ordered `sva::Abort` (`P.aborts`) with `n_act` multiplicity (`t_property_accept_reject_on`), `ante_isolate` for `[=N]`/`[->N]` (`t_assert_nonconsec_rep`), unbounded `VpiLogAndOp` `has_and_rhs`/`cons2` & `VpiLogOrOp` splitting (`t_sequence_bool_ops`), `$future_gclk` with previous-tick `RefObj` shifting and `_svf_valid` tick-0 gating (`t_assert_future`). Left `gen_until` unchanged (exact IEEE 1800-2023 `8`/`24` vs Verilator's collapsed `7`/`22` on `t_property_until_implication`). Added `W248-1..5` in `tests/native/compiler_tests.cpp`.

## QUAL-406 | Wave 247 complete (compile-verified, tests deferred)

Paired C# frontend `3aee70fb48abf365fa4b63eebc88d078f35ae834` (`VFE-M10-INTERVAL-242`, `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`) with `VeloSim` Wave 247 (`build452` Clang 19.1.1 Release `[6/6]`, zero warnings; runtime tests deferred per user direction): `alias_sig`/`resolve_whole_net` merging two-state `VpiInout` and tristate/wired `VpiOutput` net ports (`t_tri_pull01`), `pullup`/`pulldown` absorption + `pure_z_sigs_`/`tri_driven_sigs_` + `sv_tri_resolve_u64` merge + pure-`'z` `IK::Bind`/init pull polarity (`t_tri_unconn`), `initial` NBA before first edge wait (`t_initial_dlyass2`), class `EnumVar` `enum_vals` (`t_fork_join_none_class_cap`), and confirmed `MethodFuncCall` `mixed_record` member access (`t_struct_unpacked`). Added `W247-1..6` in `tests/native/compiler_tests.cpp`.

## QUAL-405 | Wave 246 complete (compile-verified, tests deferred)

Paired C# frontend `894aecc9fafb20daedafce911f8d460a15d51a6f` (`VFE-M10-INTERVAL-241`, `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`) with `VeloSim` Wave 246 (`build452` Clang 19.1.1 Release `[5/5]`, zero warnings; runtime tests deferred per user direction): `OT::Restrict` ignored, Verilator-format default SVA fail gated on `fail_code.empty() && pass_code.empty()`, `akind == 3` assoc-array slice RMW (`LV::idx_node`), procedural `if`/`else`/`case`-gated concurrent SVA (`proc_sva_items_`), nested `#-#`/`#=#` + nested `PropertySpec` multi-`disable iff` + `while` `VpiNotOp` peel, named-event `@e` SVA clocking (`_sva_tick_ev()` via `VEvent::gen()`), and post-`ModelExit` `_finished && !_aborted` SVA flush. Added `W246-1..7` in `tests/native/compiler_tests.cpp`.

## QUAL-404 | Wave 245 complete (compile-verified, tests deferred)

Paired C# frontend `0f527d5a1fbaa69f53add7ce7a6ed35ef53abf26` (`VFE-M10-INTERVAL-240`, `dotnet build -c Release --no-restore` `0 Warning(s), 0 Error(s)`) with `VeloSim` Wave 245 (`build452` Clang 19.1.1 Release `[6/6]`, zero warnings; runtime tests deferred per user direction): `VpiSigned` packed part-selects (`t_array_packed_sign`), real/shortreal cast guards (`t_math_real`), expanded `eval_const_4state` X/Z folding, coroutine `always` `KILLED` guards + deferred settle after `eval_p0()`, and persistent `_sf_*` static non-recursive task formals (excluding `VpiRef`) initialized before `detect_coro_mode()`. Added `W245-1..5` in `tests/native/compiler_tests.cpp`.

## QUAL-397 | Clean Inventory X archived (`cs2238x514`, `1,450/2,238` `driver_ok`, `+66` net vs W)

Paired C# frontend `e6ba71f30a2dcb32b8bd5296cb6910cdf7d743e2` (`VFE-M10-INTERVAL-234`, `pin514`, issue #58 comment `7859193430`) with `VeloSim` `ffa354a9cc8425e94894fb299902e64931c41115` (`build452` Clang 19.1.1 Release). Clean 16-shard Inventory X (`cs2238x514`, `3,690 s`, `reconcile.exit=0`, `compare.exit=0`, `identicalIdsAndHashes=2238`, `0` forced/timeouts/signals) reached:

- **`1,450/2,238` `driver_ok`** (`+66` net vs W `1,384`, `+281` vs V, `+350` vs T); **`1,381`** accepted simulations (`1,326` other, `51` golden [`+9`], `4` negative; `+68` new, `3` lost); **`69`** `no-simulation` (`65` compile-only, `3` lint, `1` diagnostic); `1` skip (`t_array_pattern_enum`).
- **Failures (`787`)**: `534` `unsupported-failure`, `118` `simulate-failure` (`-37`), `104` `generate-failure` (`-1`), `21` `driver-failure` (`+1`), `8` `expectation-or-driver-failure` (`-9`), `1` `elaborate-failure` (`-14`, `t_randsequence_svtests`), `1` `native-failure` (`-6`, `t_func_public`).
- **Losses vs W (`3`, all honest IEEE 1800 / 2-state exclusions; `0` regressions outside them)**: `t_select_plus`, `t_tri_eqcase_input`, `t_tri_root_ref`.
- **Reachability (`reach514x`)**: `68/68` verified (`51` `observed`, `51/51` `output_match=true`, `437` positive / `11` zero / `21` `null` across `469` guards; `16` `no-stop-sites`; `1` `custom-arguments` [`t_struct_init_trace`]; `0` `unverified`). `0/68` newly passing positive sims missing `All Finished`.
- **Archived**: `verification/m10/csharp-inventory-x.json` and `csharp-inventory-x.tsv` (LF SHA-256 `67707dc82b7a4c1978cd90217bea71b0e1a8a29aadcd8d8e24fbffb3c70289a2`).

**Prioritized next steps for Inventory Y**:
1. Fix the remaining **3** early-termination drivers from W (`t_assigndly_dynamic`, `t_event_array_fire`, `t_interface_array_parameter_aggregate`) and investigate `t_func_public` (sole `native-failure`).
2. Target the `118` `simulate-failure`, `104` `generate-failure`, `8` `expectation-or-driver-failure`, and `21` `driver-failure` buckets plus actionable `unsupported-failure` buckets (`534`).
3. Re-run Coverlet/mutation checks on C# frontend (last baseline `pin511`) and `compiler_csharp_packed` (`318+` probes) before closing Milestone 10.
4. Preserve honest exclusions (`t_select_plus`, `t_tri_eqcase_input`, `t_tri_root_ref`, `t_math_signed5`, `t_math_signed5_timing`, `t_math_shortreal`, `t_process`, `t_var_types`, `t_interface_virtual_timing`, `t_interface_virtual_sched_nba`, and the 6 `rand|constr` exceptions including `t_randsequence_svtests`).

## QUAL-396 | Wave 233 verified (`pin514` + `build452`), clean Inventory X (`cs2238x514`) next

Paired C# frontend `e6ba71f30a2dcb32b8bd5296cb6910cdf7d743e2` (`VFE-M10-INTERVAL-234`, `pin514`: `Vfe.dll` `7e93094488a9ddecf763729e98891ab2a75f17e0aa8de5037ac6574cba7bd856`, `vfe-cs.dll` `60572744389cf9a8382610f46a04c1ae3a758d950cc4d18e0fb06170a79ab088`, `RailwayForge.dll` `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`, issue #58 comment `7859193430`) with `build452` Clang 19.1.1 Release (`velosim_csharp_uhdm` `5881432748efd9835df6be41c32aa946b754d1923e5b8ebdef2fe3e275f3fee4`, `velosim_cc` `44fc689676e104359c5573678767fdbf4ccc91c4a5c88c1ca4f92e38ce0863e4`, `velosim_verilated.hpp` `8f92556a3b1edb60af874ed86d67c9a2d2f058703888bd2db4936c39dc14c4ea`, `velosim_lv.hpp` `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`).

- **Verified**: `Vfe.Tests` `364/364`, `Vfe.FuzzTests` `233/233` (`VFE_FUZZ_ITER=256`, `28 s`), `59/59` fast CTests (`363.82 s`, `compiler_codegen` W233-1..8 `1/1`), `41/41` `velosim_contracts.py` (`1.190 s`), `3/3` `host_contracts.py` (`14.649 s`), and focused `cs514w233` `36/36` (`15/15` fixes + `2/2` clocking + `19/19` controls, `0` failed, `0` forced, `missing_fin=0`). See `verification/m10/csharp-wave233.json`.
- **Honest exclusions**: `t_select_plus`, `t_tri_eqcase_input`, `t_tri_root_ref` (IEEE 1800 / 2-state semantics), plus `t_math_signed5` / `t_math_signed5_timing`, `t_math_shortreal`, `t_process`, `t_var_types`, `t_interface_virtual_timing`, `t_interface_virtual_sched_nba`, deferred `t_timing_intra_assign_func`.
- **Immediate next action**: Run clean 2,238-driver Inventory X (`/home/antigravity/work/cs2238x514`, 16 shards `--hashset 1/16..16/16 -j 3`), reconcile via `velosim_results.py`, compare against `cs2238w511` via `velosim_compare.py`, run `velosim_reach.py` on newly passing simulations, and archive `VSIM-M10-QUAL-397`.

## QUAL-395 | Wave 232 verified (`pin513` + `build452`), Inventory X (`cs2238x513`) next

Paired C# frontend `5ce7415fb46b8e3c0b5cdd18cce952178d61e927` (`VFE-M10-INTERVAL-233`, `pin513`: `Vfe.dll` `c3d024af44fe8a0c95cff321a3bda8d6186a2d3144bdc6e5317f6957f777b66e`, `vfe-cs.dll` `94e94b68d389838871b92311c2a346562c18cda04168e464be36da6efc1f6a25`, `RailwayForge.dll` `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`, issue #58 comment `7857389637`) with `build452` Clang 19.1.1 Release (`velosim_csharp_uhdm` `fe9c2f2f72ce5807fcfc4d8fabd909aa431a2a423a31f456dac6bc1a9b346253`, `velosim_cc` `3cb15150d1e1e4da4c0819d56dba8a7ad1ccbfa1fbdb625c9f87bb20c12e1d28`, `velosim_verilated.hpp` `8f92556a3b1edb60af874ed86d67c9a2d2f058703888bd2db4936c39dc14c4ea`, `velosim_lv.hpp` `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`).

- **Verified**: `Vfe.Tests` `360/360`, `Vfe.FuzzTests` `233/233` (`VFE_FUZZ_ITER=256`), `59/59` fast CTests (`274.64 s`, `compiler_codegen` B1–B8 `1/1`), `41/41` `velosim_contracts.py` (`1.020 s`), `3/3` `host_contracts.py` (`10.638 s`), and focused `cs513w232` `34/34` (`6/6` canaries + `28/28` targets, `0` failed, `0` forced, `32/34` `All Finished`). See `verification/m10/csharp-wave232.json`.
- **Honest exclusions**: `t_math_signed5` / `t_math_signed5_timing` (2-state `` `ifndef VERILATOR `` X-checks), `t_math_shortreal`, `t_process`, `t_var_types`, `t_interface_virtual_timing`, `t_interface_virtual_sched_nba`, deferred `t_timing_intra_assign_func`.
- **Immediate next action**: Run full 2,238-driver Inventory X (`/home/antigravity/work/cs2238x513`, 16 shards `--hashset 1/16..16/16 -j 3`), reconcile via `velosim_results.py`, compare against `cs2238w511` via `velosim_compare.py`, run `velosim_reach.py` on newly passing simulations, and archive `VSIM-M10-QUAL-396`.

## QUAL-393 | Inventory W reconciled, F1–F9 & full verification gates complete

Paired C# frontend `34f78ae0a1c95aa16eccd81fbecab4c7ffdbc823` (`VFE-M10-INTERVAL-231`, `pin511` at `/home/antigravity/work/pins/pin511`: `Vfe.dll` SHA-256 `12cbb45066c28b6b2d675fc6ace171248e079c0ab0349624483f401c20621827`, `vfe-cs.dll` SHA-256 `f5d3bc54bc42ae5d6663549a34a21159ca0b2662271ea3275eec03b2f230877c`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`, tracked in [velosim-frontend issue #58](https://github.com/jeffadickson/velosim-frontend/issues/58)) with VeloSim implementation `7fffa9fa7c6551c756897ddf0244f59a2aab7f3f` (`build451` Clang 19.1.1 Release: `velosim_csharp_uhdm` SHA-256 `7f47e4ee9f16581cd5f5c35a2f18be6e520655dff90ce3f5804ac0f7ecd16428`, `velosim_cc` SHA-256 `bd17ad05079cbcb74a3893544d5a97f32750c121edd5aa951d12e63599bd49d3`; `asan451` `velosim_csharp_uhdm` SHA-256 `0feb0e9187de25f7ba2812c14a762dac2ee06ea299722ddb85ea564e29b287ad`; headers `velosim_verilated.hpp` `4d798e8769ae4fe459bee3bc64a3ebbff778592351af24715baa0a88f87e9d54`, `velosim_lv.hpp` `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`).

**Verified Gates & Inventory W (`cs2238w511`)**:
- Frontend `pin511`: `Vfe.Tests.dll` `342/342`, `Vfe.FuzzTests.dll` `233/233` (`VFE_FUZZ_ITER=256`), merged Coverlet `[Vfe]` `62.44%` line / `50.5%` branch / `75.52%` method (standalone `60.93%` / `48.74%` / `74.23%`), `4/4` isolated C# mutants killed.
- Native `build451` / `asan451`: `59/59` fast CTests (`281.65 s`), `318/318` `compiler_csharp_packed` (6 shards), `3/3` `host_contracts.py`, `41/41` `velosim_contracts.py`, `0` ASan/UBSan/LSan errors across all 8 sections, `llvm-cov-19` (`29.91%` line / `18.13%` branch / `38.27%` func overall; `cpp_codegen.cpp` `40.16%`/`23.88%`/`60.83%`; `cpp_codegen_4state.inc` `60.90%`/`49.04%`/`72.34%`).
- Inventory W (`cs2238w511`, `3827 s` across 16 shards, zero retries, `reconcile.exit = 0`): **`1,384/2,238`** `driver_ok` (**+215** vs V, **+284** vs T), **`1,316`** simulated (`1,270` other, `42` golden, `4` negative; **+198 new**, **0 lost**), **`68`** `no-simulation` (**+17**, **0 lost**), `1` skip (`t_array_pattern_enum`), `853` failures (`534` unsupported, `155` simulate, `105` generate, `20` driver, `17` expectation, `15` elaborate, `7` native; `0` signals/timeouts/kills).
- `velosim_reach.py` (`reach511w`): `198/198` verified (`100` `observed` with `100/100` `output_match=True`, `71` `no-stop-sites`, `23` `custom-arguments`, `4` `split-classes`, `0` `unverified`).
- Archived in `verification/m10/csharp-inventory-w.json` and `csharp-inventory-w.tsv` (LF SHA-256 `066bc7f51e0df0f0c6a000ebbbeff173440f931e37a6e32e2558371ffce8630f`).

**Prioritized Next Steps**:
1. Fix the **7 early-termination coroutine/event/timing false positives** missing `*-* All Finished *-*` (`t_assigndly_dynamic`, `t_delay_1step`, `t_event_array_fire`, `t_fork_join_none_any_nested`, `t_interface_array_parameter_aggregate`, `t_process_propagation`, `t_virtual_interface_member_trigger_real`).
2. Triage remaining failure buckets (`155` `simulate-failure`, `105` `generate-failure`, `15` `elaborate-failure`, `7` `native-failure`, `17` `expectation-or-driver-failure`, `20` `driver-failure`, and actionable `unsupported-failure` buckets such as `--output-split`, `--no-json-edit-nums`, `-Wno-*`, `--timing`).
3. Keep `QUAL-236` (`t_constraint_operators` uncast signedness discrepancy) and `QUAL-239` (remaining 6 `rand|constr` exceptions) documented honestly.

## QUAL-392 | Wave 230 full implementation (build/syntax verified, ALL tests deferred)

Paired C# frontend `1a0404eb432b8ea7d79c395762cdd1a67471431a` (`VFE-M10-INTERVAL-230`, `pin507` at `/home/antigravity/work/pins/pin507`: `Vfe.dll` SHA-256 `54dc91120b77c819fdeaea34e79ce075af9c633467b165ba084363aef3a40aad`, `vfe-cs.dll` SHA-256 `ac8ceaf8a6cdc17983e3379f23bb571af7b838ede530954c05bc243c96759ea0`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`, Release publish + `Vfe.Tests` + `Vfe.FuzzTests` builds `0 Warning(s), 0 Error(s)`, tracked in [velosim-frontend issue #58](https://github.com/jeffadickson/velosim-frontend/issues/58)) with native Release `/home/antigravity/work/build451` (`velosim_csharp_uhdm` SHA-256 `ab7da7bfdffca901bda2fc284a3976639bf9646e48ebd2d3e09e8a93d4c60d39`, `velosim_cc` SHA-256 `4ce2dab9b01981fc5d5a29107eb4e19acd7391be206668d4f81075d50f10f748`), ASan/UBSan+coverage `/home/antigravity/work/asan451` (`velosim_csharp_uhdm` SHA-256 `7cdcf36fc507705c798dd8b7c61893475a5d9e2eadce04c76f7731059dc85b5`, `velosim_cc` SHA-256 `744985da4f49cc9979969d00d8c8d4ea19ce077b0b4c305d1447fdc2a23b2309`, `velosim_coro_runtime_tests` SHA-256 `d21ec2c219ffaa5a34e8460409c6c0b05e8c31bb27a99543247b9566a71bb232`, `velosim_four_state_tests` SHA-256 `feed3588aa921e0db611609d16a36a96ba09e1cdc9323fa24bc82822a0657ad9`), and headers (`velosim_verilated.hpp` SHA-256 `ec213e20bf0ca96183b21c62c380503db53f2f49e8037de47cbf1ae1656233f0`, `velosim_lv.hpp` SHA-256 `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`).

**Verification Run This Session (Build & Syntax ONLY — NO TESTS RUN per user instruction)**:
- `/home/antigravity/.dotnet/dotnet publish` -> `/home/antigravity/work/pins/pin507` (`0 Warning(s), 0 Error(s)`), plus `dotnet build -c Release --no-restore` of `Vfe.Tests` and `Vfe.FuzzTests` (`0 Warning(s), 0 Error(s)`).
- `python3 -m py_compile tools/M10Qualification/velosim_backend.py` (exit `0`).
- `clang++-19 -std=c++20 -Wall -Wextra -fsyntax-only` on `native/compiler/velosim_verilated.hpp`, `native/compiler/velosim_lv.hpp`, and `tools/M10Qualification/upstream_host.cpp` (default & `-DVS_TIMING_LOOP=1 -DVS_SIM_TIME=1100ULL -DVS_MULT=1ULL -DVS_SELF_DRIVEN=1 -DVS_TRACE=1 -DVS_TRACE_FILE='"test.vcd"'` with temporary `Vt.h`, exit `0`).
- `cmake -P tests/native/csharp_registry.cmake` (`-- Full C# selection 318 probes`, exit `0`).
- `cmake --build /home/antigravity/work/build451 -j$(nproc)` and `cmake --build /home/antigravity/work/asan451 -j$(nproc)` (exit `0`, zero warnings/errors on all VeloSim targets).
- `strictdoc export` on both `velosim-frontend/M10-requirements.sdoc` and `VeloSim/docs/m10-requirements.sdoc` (exit `0`).

### Implemented Wave 230 Changes

- **Frontend (`velosim-frontend`, `1a0404eb432b8ea7d79c395762cdd1a67471431a`)**:
  - `Vfe.Cli/Program.cs`, `Syntax/{SyntaxPrinter.cs,SyntaxTree.cs}`, `Parsing/Preprocessor.cs`, `Uhdm/UhdmBuildCache.cs`: Verilator/Verilog `+...ext+` per-file `LanguageVersion`/`KeywordVersion` mapping (`ForFile`, `InitialKeywordVersion`, cache key `ExtensionLanguages`); macro recursion guard (`_activeMacros`), pre-paste defined macro expansion (`ExpandMacroTokensPass`), and `` `"..."` ``/`` `"""..."""` `` stringify evaluation.
  - `UhdmElaborator.cs` & `UhdmElaborator.{ConstEval,Expressions,Modules,Statements,Types}.cs`: file `timescale`/`resetall` scanning (`SyntaxPrinter.VisitTokens`) and CU/local `timeunit`/`timeprecision` emission (`VpiTimeUnit`, `VpiTimePrecision`, `vfe.timescale.1`, IEEE 1800 precision error `VFE_TIMESCALE`, `EvalTimeLiteral`); package variable/net elaboration and `$unit::` variable/selector/typedef/routine resolution (`pkgDecls`, `pkgDeclTypes`, `pkgArrayDims`); unpacked mixed string+integral struct `HierPath` preservation (`StructHasStringMember`, `FindStructMemberTypespec`, `UnwrapRefTypespec`) + `TryInferExprType` string assignment detection; built-in gates and UDPs (`LowerPrimitiveInstantiation`, `LowerUdpInstances`, `ForwardTypedefDeclarationSyntax`); and constant `%p` packed struct formatting.
  - Updated `Vfe.Tests/Program.cs` and `Vfe.FuzzTests/UhdmInteropTests.cs` (`Wave230ParityTests`).
- **Native Runtime, Compiler & Driver (`VeloSim`)**:
  - `native/compiler/velosim_verilated.hpp` & `native/compiler/velosim_lv.hpp`: `WData`/`EData`, `vsim_rt::sv_udp_match_2state`; 4-state `lv_resolve_{wire_bit,wire,wor,wand,tri0,tri1}`, `lv_buf1`, `lv_bufif{0,1}`, `lv_notif{0,1}`, and `lv_udp_match_sym`.
  - `native/compiler/cpp_codegen.{hpp,cpp}`: `timescale_override`, `assert_case`, `x_assign_mode`, and `x_initial_mode` in `EmitOptions`; `collect_udps`, `register_packages_prewalk`, `finalize_package_scopes`, and `pkg::item` / `$unit::item` resolution; per-scope `read_node_timescale` (`$printtimescale`, `set_time_scale`, `vfe.timescale.1`); mixed string+integral unpacked structs (`Sig::mixed_record`, `_VRec_<id>`, `unpacked_ts_has_string`, `MixedRecDef`, `MixedRecAccess`, formatting/copy/init); `Item::prim` + `ordered_prim_terms` + `gen_prim_item` for `OT::Gate` and combinational `OT::Udp`; runtime `unique`/`unique0`/`priority` `CaseStmt` checks (`get_stmt_qual`, `assert_case`) across synchronous and coroutine codegen; and `--x-assign`/`--x-initial` support.
  - `native/compiler/cpp_codegen_4state.inc`: `Gen4::run4` package prewalk/finalization, `collect_udps`, multi-driver `ContAssign` + primitive net resolution (`wor`/`wand`/`tri0`/`tri1`/`wire`), undriven `tri0`/`tri1` initialization, `gen_prim_rhs4`/`emit_prim_item4`, `CaseStmt` qualifiers, `$printtimescale`, `$info`, and `$warning`.
  - `tests/native/`: `--timescale-override`, `--no-assert-case`, `--x-assign`, `--x-initial` in `csharp_uhdm.cpp`; updated `csharp_badprocstmt.sv`; registered new `csharp_wave230_2state.sv` and `csharp_wave230_4state.sv` in `csharp_registry.cmake` (`318` probes) and `csharp_packed.cmake`.
  - `tools/M10Qualification/velosim_backend.py`: forwarded `--timescale-override`, `--no-assert-case`, `--x-assign`, `--x-initial`, `-I`/`-D`/`-U`, and `+...ext+` language switches cleanly while preserving honest rejection of unimplemented flags.

### Next-Session Verification Plan (Run ALL Tests + Inventory W)

1. **C# Frontend Unit, Fuzz, Coverlet Coverage & Mutation Checks (`velosim-frontend`, `pin507`)**:
   ```bash
   export PATH="/home/antigravity/.dotnet:$PATH"
   dotnet test /home/antigravity/jeffadickson/velosim-frontend/csharp/tests/Vfe.Tests/Vfe.Tests.csproj -c Release --no-build
   VFE_FUZZ_ITER=256 dotnet test /home/antigravity/jeffadickson/velosim-frontend/csharp/tests/Vfe.FuzzTests/Vfe.FuzzTests.csproj -c Release --no-build
   # Collect Coverlet line/branch/method metrics ([Vfe]*) and targeted mutant kills across Wave 228-230 paths.
   ```
2. **Native `build451` Fast CTests, Host Contracts, Full 318-Probe `compiler_csharp_packed`, & `asan451`**:
   ```bash
   ctest --test-dir /home/antigravity/work/build451 -E '^compiler_csharp_packed$' --output-on-failure -j4
   python3 -B /home/antigravity/jeffadickson/VeloSim/tools/M10Qualification/host_contracts.py
   ctest --test-dir /home/antigravity/work/build451 -R '^compiler_csharp_packed$' --output-on-failure -V
   ctest --test-dir /home/antigravity/work/asan451 -R '^(coro_runtime_tests|four_state_tests|compiler_tests)$' --output-on-failure -V
   # Plus ASan/UBSan/LSan + llvm-cov-19 direct execution of wave227/228/229/230 2-state and 4-state probes.
   ```
3. **Focused Verilator v5.050 Driver Waves (`pin507` + `build451`) & Full 2,238-Driver Inventory W (`cs2238w507`)**:
   ```bash
   # Point VELOSIM_CSHARP_CLI=/home/antigravity/work/pins/pin507/vfe-cs.dll
   # Point VELOSIM_CSHARP_READER=/home/antigravity/work/build451/bin/velosim_csharp_uhdm
   # Re-run focused Wave 227-230 Verilator drivers, then run full 2,238-driver velosim_driver.py --velosim
   # (300/300/900/120 s per-stage, 28800 s campaign, zero retries), summarize with velosim_results.py,
   # compare against Inventory V (1,169 accepted / 1,118 simulated) via velosim_compare.py, verify reachability
   # with velosim_reach.py, and archive verification/m10/csharp-inventory-w.{json,tsv}.
   ```
4. **Deferred C++ and Rust Frontend Parity**:
   - Execute [`CPP-RUST-PARITY-PLAN.md`](https://github.com/jeffadickson/velosim-frontend/blob/codex/m10-completion/CPP-RUST-PARITY-PLAN.md) (tracked in `velosim-frontend#58`) once C# M10 closure completes.

## QUAL-391 | Wave 229 full implementation (build/syntax verified, ALL tests deferred)

Paired C# frontend `c647185b29bf6dd584f7959b04905a714ceb8f17` (`VFE-M10-INTERVAL-229`, `pin506` at `/home/antigravity/work/pins/pin506`: `Vfe.dll` SHA-256 `4f27f5f7b21fc196563c009d98d018720b2fcbaf91098f38cd227a6db5b7bda7`, `vfe-cs.dll` SHA-256 `5d85875e02ac1d3949f2c727721fc5115c1dca8c2445e399783e6653d2c3ce54`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`, Release build `0 Warning(s), 0 Error(s)`, [issue #58 comment 7831451095](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7831451095)) with native `/home/antigravity/work/build451` (`velosim_csharp_uhdm` SHA-256 `3d70419bd46f916c597ef7c53d5a1127b6604de076ad5f1d1948952742ac4494`, `velosim_cc` SHA-256 `4c36329bd78a237a8ee010426fa1f8fa688cc91279ecc30aeabf3a67e86bfbb5`, `velosim_verilated.hpp` SHA-256 `ec2b90aa453ef52b448eb559c6dca0a0a35cc7ed3368e336bc425007a08be35b`, `velosim_lv.hpp` SHA-256 `d5521615239e7207200ee5a0562cf25c12a3dede8fdb74bb1ec0bce3fd438efb`).

**Verification Run This Session (Build & Syntax ONLY — NO TESTS RUN per user instruction)**:
- `/home/antigravity/.dotnet/dotnet publish` -> `pin506` (`0 Warning(s), 0 Error(s)`), plus `dotnet build -c Release --no-restore` of `Vfe.Tests` and `Vfe.FuzzTests` (`0 Warning(s), 0 Error(s)`).
- `python3 -m py_compile tools/M10Qualification/velosim_backend.py` (exit `0`).
- `clang++-19 -std=c++20 -Wall -Wextra -fsyntax-only` on `native/compiler/velosim_verilated.hpp` and `tools/M10Qualification/upstream_host.cpp` (both default and `-DVS_TIMING_LOOP=1 -DVS_SIM_TIME=1100ULL -DVS_MULT=1ULL -DVS_SELF_DRIVEN=1 -DVS_TRACE=1 -DVS_TRACE_FILE='"test.vcd"'` with temporary `Vt.h`, exit `0`).
- `cmake --build /home/antigravity/work/build451 -j$(nproc)` (`[15/15]`, exit `0`, zero warnings/errors).
- `strictdoc export` on both `velosim-frontend/M10-requirements.sdoc` and `VeloSim/docs/m10-requirements.sdoc` (exit `0`).

### Implemented Wave 229 Changes

- **Frontend (`velosim-frontend`, `c647185b29bf6dd584f7959b04905a714ceb8f17`)**:
  - `Vfe.Cli/Program.cs` & `UhdmElaborator.cs`: `-v <file>`/`-v<file>` library source files (`ElaborationOptions.LibraryFiles`, `LoadLibraryFiles`, auto-tagged in `cellDefineModules`), `--top`/`--top-module`/`--top-module=`, and hierarchical lookup through `ModuleInst` and `InterfaceInst`.
  - `Parsing/LexerFacts.cs` & `UhdmElaborator.Expressions.cs`: `"VAMS-2.3"` -> `KeywordVersion.V1800_2017` and VAMS real math function mapping (`sin`/`cos`/`tan`/`asin`/`acos`/`atan`/`atan2`/`sinh`/`cosh`/`tanh`/`asinh`/`acosh`/`atanh`/`exp`/`ln`/`log`/`pow`/`sqrt`/`ceil`/`floor`/`hypot`).
  - `UhdmElaborator.Modules.cs`: multi-pass `PendingDefParam`/`RegisterDefParams`/`DefParam` resolution (including generate scopes), `ClockingBlock`/`ClockingIoDecl` lowering, non-ANSI net/var port merging, and unrestricted `InterfaceBinding` retention.
  - `UhdmElaborator.{InterfaceCalls,Classes,Types,ConstEval,Expressions}.cs`: modport `import`/`export` subroutine lists (`ModportSubroutinePortSyntax`), `rootIf.mp.method()` calls, general class property/prototype/typedef/covergroup handling, explicit `Expr` defaults on builtin formals, `vfe.vif_modport.1` on 64-bit `InterfaceTypespec`, `wreal` -> `RealTypespec`/`RealVar`, `ResolveTypenameString` (`vfe.typename.1`), `UnsizedVectorLiteralWidth`, clocking I/O & class field `HierPath` typespecs, and `AllowNonLocalScalars` in `ConstEval`.
  - `UhdmElaborator.{Statements,Sva}.cs`: `vfe.cycle_delay.1` on `##N`, `currentProcClock`/default clocking inheritance onto unclocked SVA assertions, and `CaseProperty`/`CasePropertyItem` lowering.
- **Native Runtime & Compiler (`VeloSim`)**:
  - `native/compiler/velosim_verilated.hpp`: `assertKill`, `assertKillSeq`, `assertControl`; `vsim_rt::{sv_wired_resolve_u64,sv_tri_pull_u64,sv_tri_resolve_u64}`; and `vsim_rt::sva::{Step::rep_kind, Prop::followed_by/sync_abort/accept_cond/reject_cond/enabled/last_kill_seq/kill()/advance()/tick()}`.
  - `native/compiler/cpp_codegen.cpp`: virtual interfaces (`vkind == 6` fields/locals/ports/returns/out-inout params/equality/copy, `_VIfc_<def>` + `_init_vifs()`, `resolve_vif_member`/`resolve_vif_method(..., emit)`/`gen_vif_method_call`, `bind_interface_inputs` runtime fallback), clocking blocks (`ClockingInfo`/`resolve_clocking_event`/`vfe.cycle_delay.1`/`@*`), SVA extensions (`PropertyInst`/`CaseProperty`/`if`/`if_else`/abort/bounded-`always`/`#-#`/`#=#`/`[->N]`/`[=N]`/`$assertkill`/`$assertcontrol`), `wor`/`triOr`/`wand`/`triAnd`/`tri0`/`tri1` net resolution (`driven_cont_sigs_`), unpacked array slices (`unpacked_arr_slice`, `emit_unpacked_slice_bounds`) and top-level unpacked/flattened ports, `force_exprs_`, `IK::Seq` `$past`/`$rose`/`$fell`/`$stable`/`$changed` (`seq_hists`), `vfe.typename.1`, detached sync->coro task spawn, `EventStmt` `rd_raw` fix, and `vsim_pow` narrow bitmask fix.
  - `native/compiler/cpp_codegen_4state.inc`: unpacked array and flattened aggregate/interface member top-level ports in `Gen4::run4()` with collision-free C++ names.
  - `tests/native/csharp_uhdm.cpp`: flexible CLI options (`--no-inline`, `--split-initial`, `--public-flat-rw`, `--four-state`, `--trace`, `--no-timing`, `--timescale <spec>`).
  - `tools/M10Qualification/{upstream_host.cpp,velosim_backend.py}`: `VerilatedVcdC` VCD trace (`VS_TRACE`/`VS_TRACE_FILE`), self-driven quiescence finish exemption, and CLI support/forwarding for `--cc`, paired `--exe`+`--main`, `--trace*`, `--no-timing`, `--top-module`/`--top`, `--timescale`, `--x-assign 0`, and `-v` while preserving honest rejections of unimplemented flags.

### Next-Session Verification Plan (Run ALL Tests + Inventory W)

1. **C# Frontend Unit, Fuzz, Coverlet Coverage & Mutation Checks (`velosim-frontend`, `pin506`)**:
   ```bash
   export PATH="/home/antigravity/.dotnet:$PATH"
   dotnet test /home/antigravity/jeffadickson/velosim-frontend/csharp/tests/Vfe.Tests/Vfe.Tests.csproj -c Release --no-build
   VFE_FUZZ_ITER=256 dotnet test /home/antigravity/jeffadickson/velosim-frontend/csharp/tests/Vfe.FuzzTests/Vfe.FuzzTests.csproj -c Release --no-build
   # Plus Coverlet line/branch/method collection ([Vfe]*) and isolated mutant kills covering Wave 228 & Wave 229 paths.
   ```
2. **Native `build451` Fast CTests, Host Contracts, Full `compiler_csharp_packed`, & ASan/UBSan/LSan**:
   ```bash
   ctest --test-dir /home/antigravity/work/build451 -E '^compiler_csharp_packed$' --output-on-failure -j4
   python3 -B /home/antigravity/jeffadickson/VeloSim/tools/M10Qualification/host_contracts.py
   ctest --test-dir /home/antigravity/work/build451 -R '^compiler_csharp_packed$' --output-on-failure -V
   # Rebuild /home/antigravity/work/asan451 and run ASan/UBSan/LSan + llvm-cov-19 probes (including Wave 228 & Wave 229 probes and negative 4-state/flag checks):
   cmake --build /home/antigravity/work/asan451 --target velosim_csharp_uhdm velosim_coro_runtime_tests velosim_four_state_tests -j4
   ```
3. **Focused Verilator v5.050 Driver Waves (`pin506` + `build451`) & `velosim_reach.py`**:
   ```bash
   # Point VELOSIM_CSHARP_CLI=/home/antigravity/work/pins/pin506/vfe-cs.dll
   # Point VELOSIM_CSHARP_READER=/home/antigravity/work/build451/bin/velosim_csharp_uhdm
   # Re-check Wave 227 (t_uniqueif_fail1..4 + qkind), Wave 228 (events, IPC, shortreal, program, SVA until/assume, streaming, type(), vlSymsp, multi-top, -y/+libext+/-I/-D), and Wave 229 (virtual interfaces/modports, clocking/##N, SVA case_property/abort/followed_by/goto/$assertkill, wor/wand/tri0/tri1, defparam, -v/--top/--trace/--timescale/--x-assign 0, $typename, force exprs, IK::Seq $past).
   ```
4. **Full 2,238-Driver Verilator v5.050 Inventory W (`cs2238w506`)**:
   ```bash
   # Fresh test_regress workdir from /home/antigravity/refs/verilator (848d926ebd4addacacd294dc84e35d9d4ae8078c)
   # Run full 2,238-driver velosim_driver.py --velosim (300/300/900/120 s per-stage, 28800 s campaign, zero retries)
   # Summarize with tools/M10Qualification/velosim_results.py, reconcile vs Inventory V (cs2238v503: 1,169 accepted, 1,118 simulated) with velosim_compare.py,
   # Verify stop-site reachability of every newly recovered simulation via velosim_reach.py, and archive verification/m10/csharp-inventory-w.{json,tsv}.
   ```
5. **Remaining Semantic Closure**:
   - Inspect any regressions or remaining failure clusters from Inventory W, add permanent failing-first regression tests before fixing, update StrictDoc (`VFE-M10-INTERVAL-230+` / `VSIM-M10-QUAL-392+`) and GitHub issue `#58`, and reproduce a clean second pass.
6. **Deferred C++ and Rust Frontend Parity**:
   - When C++ and Rust frontend parity work reopens after C# M10 closure, execute the phased roadmap in `velosim-frontend/CPP-RUST-PARITY-PLAN.md` (tracked in `jeffadickson/velosim-frontend#58` and issues `#1`–`#57`) to align `vfe_cpp` (`velosim_cc` direct compiler integration via `VELOSIM_BUILD_COMPILER` / `VELOSIM_VFE_CPP_DIR`), `vfe-cpp`, and `vfe-rs` with `vfe-cs`.

## QUAL-390 | Wave 228 full gap-closure implementation (build verified, tests deferred)

Paired C# frontend `ca2629cd5e04637d5a7dd60a0b6cec9f89cd7b25` (`VFE-M10-INTERVAL-228`, `pin505`: `Vfe.dll` SHA-256 `24ee8e26874c398a498beeaf5305be42fbaadc50151799a7937611584cdfc10c`, `vfe-cs.dll` SHA-256 `c8b8e51600f3ca43a6354b659141644b3a607a2b8a967337c3d8966262eb889e`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`, Release build `0 Warning(s), 0 Error(s)`, [issue #58 comment 7829609817](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7829609817)) with native `/home/antigravity/work/build451` (`velosim_csharp_uhdm` SHA-256 `d3fc8700ae880ffdb125aa1011ba5c92c30a136bd3450f1e069c151082f4983b`, `velosim_cc` SHA-256 `c9f6e7b0b6f6056b6f11671193e329ce280f7df10c958d7dcc4fa58ffdf31936`, `velosim_verilated.hpp` SHA-256 `c1558c214e169c54cfb5480594847f953a60cc8dea400c9387dc06b9adfd052c`, `velosim_lv.hpp` SHA-256 `d5521615239e7207200ee5a0562cf25c12a3dede8fdb74bb1ec0bce3fd438efb`). Verified compilation and syntax only (`python3 -m py_compile tools/M10Qualification/velosim_backend.py`, `clang++-19 -std=c++20 -fsyntax-only native/compiler/velosim_verilated.hpp`, and full `cmake --build /home/antigravity/work/build451` compiling all 60 CTest targets with 0 warnings/errors). GitHub Actions CI is disabled (`enabled:false`, workflows `disabled_manually`) on `jeffadickson/VeloSim` and absent on `jeffadickson/velosim-frontend`. All runtime tests were explicitly deferred per user instruction.

### Implemented Wave 228 Changes

- **Frontend (`velosim-frontend`, `ca2629cd5e04637d5a7dd60a0b6cec9f89cd7b25`)**:
  - `Vfe.Cli/Program.cs` & `UhdmElaborator.Modules.cs`: `-y`, `+libext+`, `-I`, `-D`, `-U`, `ResolveInputPath`, and `TryLoadLibraryDefinition`.
  - Parser & preprocessor (`AllSyntax.g.cs`, `Preprocessor.cs`, `Parser.cs`, `ParserBase.cs`, `ParserMetadata.cs`, `Parser.Expressions.cs`, `Parser.Members.cs`, `Parser.Statements.cs`): seven parser fixes, `` `celldefine `` tracking (`inCellDefine` / `Meta.CellDefineModules`), and primitive/delay instantiations.
  - Elaboration & UHDM (`Associative.cs`, `Classes.cs`, `ConstEval.cs`, `Expressions.cs`, `Modules.cs`, `PackedFields.cs`, `Statements.cs`, `Sva.cs`, `Types.cs`, `UhdmElaborator.cs`, `UhdmGraph.cs`): `program` blocks (`vfe.program.1`), net delays (`vfe.net_delay.1`), unpacked/range streaming (`vfe.stream_unpacked.1` / `vfe.stream.with_range`), `Assume` with `else` (`vfe.assume.1`), `type(expr)`, `shortreal` (`ShortRealTypespec`/`ShortRealVar`), named events (`EventTypespec`/`NamedEvent`, `EventStmt`, `vfe.event.init.1`, `vfe.event.init_null.1`, `vfe.event.{trigger,nbtrigger,nbtrigger_ev,wait_order}`, `VpiTriggeredOp`), and builtin `std::process` (`vfe.process.self`), `std::semaphore`, `std::mailbox#(T)` (`vfe_elem`) with `builtinFormalDefaults`.
  - Updated frontend tests in `Vfe.Tests/Program.cs`, `UhdmInteropTests.cs`, and `ClassConstraintTests.cs`.
- **Native Runtime & Compiler (`VeloSim`)**:
  - `native/compiler/velosim_verilated.hpp`: `sv_shortreal_to_bits`, `sv_bits_to_shortreal`, `VBitStream`, `VAnyVal`, `g_active_vproc` + `VProcActiveGuard`, `VProc` (`suspend`/`resume`/`await_self_suspend`/`await_done`/`sv_process_handle`), `VDelaySched::resume_nba_events()`, `VEvent`, `vsim_wait_order`, `VSemaphore`, `VMailbox<T>`.
  - `native/compiler/cpp_codegen.cpp`: `shortreal`, unpacked/range streaming, named events (`->`, `->>`, `@(ev)`, `wait_order`, `.triggered`), `std::process`/`std::semaphore`/`std::mailbox#(T)` codegen and coroutine scheduling (`VProcActiveGuard`, `resume_nba_events()`, direct `@(ev)` `await_trigger`, `emit_coro_dyn_poll`, self-`suspend`/`kill`), SVA `until`/`s_until`/`until_with`/`s_until_with` + `VpiAlwaysOp` + `vfe.assume.1`, `_VlSymsp`/`vlSymsp`, and multi-top traversal (`top_by_name_`).
  - `native/compiler/cpp_codegen_4state.inc`: `_VlSymsp`/`vlSymsp` in `compat_members4`, `_vlSymsp_obj._ctx = _ctx` in `Vt4`, and multi-top walk in `Gen4::run4`.
  - `tests/native/csharp_uhdm.cpp`: changed `TopModules.size() != 1` to `TopModules.empty()`.
  - `tools/M10Qualification/velosim_backend.py`: forwarded `-y`, `+libext+`, `+incdir+`, `-I`, `+define+`, `-D`, `-U`, and extra `.v`/`.sv`/`.vh`/``.svh`` sources to `vfe-cs` while preserving honest `unsupported` rejections.

### Next-Session Verification Plan

1. **C# Frontend Unit, Fuzz, Coverage & Mutation Verification (`velosim-frontend`)**:
   - Run `Vfe.Tests` (`Release`) and `Vfe.FuzzTests` (`VFE_FUZZ_ITER=256`):
     ```bash
     export PATH="/home/antigravity/.dotnet:$PATH"
     dotnet test /home/antigravity/jeffadickson/velosim-frontend/csharp/tests/Vfe.Tests/Vfe.Tests.csproj -c Release
     VFE_FUZZ_ITER=256 dotnet test /home/antigravity/jeffadickson/velosim-frontend/csharp/tests/Vfe.FuzzTests/Vfe.FuzzTests.csproj -c Release
     ```
   - Collect merged Coverlet `[Vfe]*` line/branch/method coverage and run isolated mutant kills covering the Wave 228 paths; add permanent failing-first regression tests for any newly discovered edge cases before fixing.
2. **Native `build451` CTest, Host Contracts, Full Packed Suite & ASan/UBSan/LLVM-cov**:
   - Run the non-paused fast CTest suite (`coro_runtime_tests`, `four_state_truth_table`, `vfe_cpp_tests`, etc.) and `host_contracts.py`:
     ```bash
     ctest --test-dir /home/antigravity/work/build451 -E '^compiler_csharp_packed$' --output-on-failure -j4
     python3 -B /home/antigravity/jeffadickson/VeloSim/tools/M10Qualification/host_contracts.py
     ```
   - Run the full `compiler_csharp_packed` CTest suite (and update `/home/antigravity/work/asan451` + `/home/antigravity/work/run_asan451_cov.sh` from `pin504` to `pin505`, adding ASan/UBSan/LSan + `llvm-cov-19` probes for Wave 228 events, IPC classes, `shortreal`, `program`, SVA `until`/`assume`, unpacked streaming, `type()`, and multi-top):
     ```bash
     ctest --test-dir /home/antigravity/work/build451 -R '^compiler_csharp_packed$' --output-on-failure -V
     cmake --build /home/antigravity/work/asan451 --target velosim_csharp_uhdm velosim_coro_runtime_tests velosim_four_state_tests -j4
     ```
3. **Focused Verilator v5.050 Driver Wave (`pin505` + `build451`) & `velosim_reach.py`**:
   - Prepare a fresh `test_regress` workdir from `/home/antigravity/refs/verilator` (pinned `848d926ebd4addacacd294dc84e35d9d4ae8078c`) pointing `VELOSIM_CSHARP_CLI` at `/home/antigravity/work/pins/pin505/vfe-cs.dll` and `VELOSIM_CSHARP_READER` at `/home/antigravity/work/build451/bin/velosim_csharp_uhdm`.
   - Run focused Wave 228 Verilator v5.050 drivers via `velosim_driver.py --velosim` covering: CLI `-y`/`+libext+`/`-I`/`-D`, `program`, the 7 parser fixes, named events/`wait_order`, `std::process`/`semaphore`/`mailbox`, `shortreal`, `type()`, SVA `until`/`assume`, unpacked streaming, `vlSymsp`, multi-top, plus re-checking Wave 227 `t_uniqueif_fail1..4` and the deferred `qkind` diagnostic fix. Verify stop-site reachability with `velosim_reach.py`.
4. **Full 2,238-Driver Verilator v5.050 Inventory W (`cs2238w505`)**:
   - Launch a full, clean 2,238-driver `velosim_driver.py --velosim` campaign (`300/300/900/120` s stage timeouts, `28800` s campaign timeout, zero retries) in a fresh directory (`cs2238w505`), summarize with `velosim_results.py`, reconcile against Inventory V (`cs2238v503`: `1,169` accepted, `1,118` simulated) using `velosim_compare.py`, verify every stop-site gain via `velosim_reach.py`, and archive `verification/m10/csharp-inventory-w.{json,tsv}` + `QUAL-391`.
5. **Investigate Remaining Gaps, Commit & Push**:
   - Classify remaining honest failures by semantic family, address any regressions or newly exposed bugs with permanent regression tests, re-verify clean reproduction, update StrictDoc (`VSIM-M10-QUAL-391+` / `VFE-M10-INTERVAL-229+`), and commit/push `codex/m10-completion`.

## QUAL-389 | Wave 227 checkpoint and Wave 228 full gap-closure queue

Paired C# frontend `4b1ac4f1d414b503facebfecc513c0090a28fdc3` (`pin504`, `Vfe.Tests` 335/335, `Vfe.FuzzTests` 205/205 at `VFE_FUZZ_ITER=256`, merged Coverlet `61.27/49.98/72.39%`, 2/2 mutants killed) with native `build451` (`velosim_csharp_uhdm` `c6afcf72fd3a57c0c1ed645c73b54dd7c2550f45f84ebc6f795165e41b702699`, `velosim_verilated.hpp` `6cf423d530fc647aac90e361f8ae278523a04dd0d215815d50336e8a42cafba8`, `velosim_lv.hpp` `d5521615239e7207200ee5a0562cf25c12a3dede8fdb74bb1ec0bce3fd438efb`). Verified prior to the final `qkind` diagnostic adjustment in `cpp_codegen.cpp:8358`: `57/57` non-paused fast CTests (updating `tests/native/scope_constraints.cmake:367` from obsolete `x ** x` to `replication_four` + `sysfunc_four`), `host_contracts.py` `3/3` (`9.515 s`), focused `10/10` packed probes (`wave227_2state`, `wave227_4state`, `uniqueif_fail`, etc.), ASan/UBSan/LSan + `llvm-cov-19` (`cpp_codegen.cpp` 33.83%/18.31%, `cpp_codegen_4state.inc` 51.25%/43.20%, `velosim_lv.hpp` 95.82%/81.97%, `velosim_verilated.hpp` 14.00%/68.52%), and focused 18-driver `cs504w227` (`13/18` `driver-ok-other`: `t_assert_iff_clk`, `t_clocking_iff_class`, `t_iff`, `t_inside_impure_unsized`, `t_inside_wild`, `t_math_cond_huge`, `t_scheduling_7`, `t_stream`, `t_stream2`, `t_stream3`, `t_timing_at_class`, `t_uniqueif`, `t_uniqueif_else`; 1 honest `t_stream_bitqueue` elaboration error; 4 `t_uniqueif_fail1..4` mismatches where binaries aborted at `[10]` with `$stop` violation but `fails=test.vlt_all` is False under `--velosim`). Deferred per user instruction (`velosim_reach.py`, full 316-probe `compiler_csharp_packed`, and post-wave regression re-runs) until Wave 228 implements remaining frontend/native gaps (`program`, CLI `-I` source lookup, 7 parser fixes, named events/`->`/`->>`/`wait_order`, `std::process`/`semaphore`/`mailbox`, `shortreal`, `type()`, SVA extensions, virtual interfaces/ref ports, and 4-state/native codegen fixes). See `verification/m10/csharp-wave227.json`.

## QUAL-388 | Inventory V reconciled

Ubuntu 24.04 Linux x86_64 reconciliation (`cs2238v503`, `6678 s`, 2 workers, exit `10`, `reconcile.exit = 0`, 0 timeouts/kills/signals) of VeloSim `56e8f9172d620d8fc75bd448e683f23a11289d58` (`build450`) + C# frontend `db4a5448113fe28837405b865c40774d0278619b` (`pin503`): **`1,169`** accepted (**+63** vs U, `0` lost) including **`1,118`** simulated (**+59** vs U, `0` lost; `1,093` other, `21` golden, `4` negative) and `51` non-simulated (`48` compile-only, `2` lint, `1` diagnostic), `1,068` failed (`-63`), `1` skip. `velosim_reach.py` observed `47/47` stop-site gains (`output_match=True`, `12` `no-stop-sites`, `0` unverified). `rand|constr` (`158/165` accepted, `154` simulated) and historical 117 (`110/117`, `106` simulated) unchanged. See `verification/m10/csharp-inventory-v.{json,tsv}`. Proceed directly into Wave 227 (`VFE-M10-INTERVAL-227` / `VSIM-M10-QUAL-389`: Priority C families, silent drops, 4-state parity, and exposed coroutine class `native-failure`s).

## QUAL-387 | Two-state C++20 coroutine fork/disable/VDynScope runtime and full 313-probe qualification

Frontend `db4a5448113fe28837405b865c40774d0278619b` (`pin503`, `Vfe.dll` SHA-256 `e4edcf0b45db9360fca7dc8c52c63d19545affbddabcbe69a8f465be237ba244`, `vfe-cs.dll` SHA-256 `571ec9d33f45dc8f54159ed035ee63e4edd0a986e395bba52feee3b9af7bdf00`) and native `build450` (`velosim_csharp_uhdm` SHA-256 `0957896687a88ff0cb503186908f45f674f7186391b9e0c2f70cf7509c5dab7c`, `velosim_verilated.hpp` SHA-256 `fda6ae26e73084168bb535529a9ade104b9579c02ea498e80b13f1095897e008`, Clang 19.1.1 Release). `Vfe.Tests` 333/333, `ClassConstraintTests` 201/201 (`VFE_FUZZ_ITER=256`, `PCG(1,577001)`), merged Coverlet `[Vfe]*` 61.17/49.91/72.26%, 2/2 compiled mutant kills. Native `build450` passed 57/57 non-paused CTests in `418.09 s` (`coro_runtime_tests` + `four_state_truth_table`), `host_contracts.py` `3/3` (`10.500 s`), focused `14/14` packed probes, and the FULL **313/313** `compiler_csharp_packed` suite in `1524.43 s` (`packed313.log` SHA-256 `aa0faabfb4db38043400a43b62f813525c500a80b052b41df192cbe4ef92d886`). ASan/UBSan/LSan (`asan450`) clean across `CORO_RUNTIME_TESTS_OK`, `CORO_FORK_DISABLE_OK` (0 `-Wreturn-type`, 0 leaks/errors), and 4-state `coro_4state_reject` (reader exit 4), with `llvm-cov-19` measuring `cpp_codegen.cpp` 30.47% line / 17.14% branch and `velosim_verilated.hpp` 16.09% line / 63.49% branch. Focused Verilator v5.050 `cs503coro` passed **14/16** (`14/14` `$finish`-bearing targets: golden `t_unroll_automatic_task_fork` + 13 `driver-ok-other`; `12/12` stop-site targets observed by `velosim_reach.py`; 2 `NO_FINISH` failures without `$finish`). See `verification/m10/csharp-coro-fork-disable.json`. Next: finish reconciling Inventory V (`cs2238v503`) vs Inventory U (`cs2238u499`), then proceed into Wave 227 (`Interval 227` / `QUAL-388`: Priority C families, silent drops, and four-state parity).

## QUAL-386 | Priority B calls, live aliases, supply nets, $unit storage, implication/equivalence and full 311-probe qualification

Frontend `9659191760c5224ca57bb298c00235afdaa513c1` (`pin502`, `Vfe.dll` SHA-256 `9f8feb0ceea68e3dd1a460ed566e91cc0419c2821b8ef2d7dd39207f5c41f670`, `vfe-cs.dll` `81405689312cd18b295e0a320b09d390bd0afab977149e01257cc2030f617111`) and native `build449` (`velosim_csharp_uhdm` SHA-256 `8fd242d37bb876f4342c6719483f89de95f98ff0191913b5a362bfb42860a9cd`, Clang 19.1.1 Release). `Vfe.Tests` 332/332, `ClassConstraintTests` 200/200 (`VFE_FUZZ_ITER=256`, `PCG(1,576001)`), merged Coverlet `[Vfe]*` 61.11/49.82/72.23%, 3/3 compiled mutant kills. Native `build449` passed 56/56 non-paused CTests, `four_state_truth_table` (both `build449` and `asan449`), and the FULL **311/311** `compiler_csharp_packed` suite in `1455.66 s` (`packed311.log` SHA-256 `8dac363487d34315637aefa719cc9ff2a2119e050ffa96ed08838053c74a17dc`), with clean ASan/UBSan + LLVM coverage (`asan225_run`: `alias2` 70.75%, `pri2` 50.61%, `alias4` 66.23%, `imply4` 35.45%, reader 2-state 33.70% / 4-state `.inc` 48.88%; `csharp_badargs.sv` elaboration exit 1; 4-state `priorityb` reader exit 4). Focused Verilator v5.050 `cs502prib` achieved **12/15** passes (`t_alias_simple` closing its cycle-0 false positive with live alias propagation, `t_class_name`, `t_class_nested_link`, `t_for_comma`, `t_func_defaults` including line 34 IEEE 1800 §11.6.1 `contextWidth`, `t_func_named`, `t_func_return_init`, `t_inside_unbounded`, `t_inst_sv`, `t_unbounded`, `t_array_query_with`, `t_queue_method`), with 11/11 stop-site targets observed by `velosim_reach.py` (`t_class_name` has 0 stop sites) and 3 non-Priority-B failures (`t_inside_unbounded_both` `-Wno-INSIDETRUE`, `t_iff` event-control `iff`, `t_math_arith` 4-state `1'bx`). See `verification/m10/csharp-priority-b.json`. Proceed directly into Phase D (`QUAL-387`, Interval 226: C++20 coroutine/cancellation/`VDynScope` dynamic fork/disable runtime + Inventory V).

## QUAL-385 | Named block scopes, synchronous forks/disables and non-delayed lifetimes

Frontend `a76cb5d35f82712dc83ec76b5ceebdd64288423a` (`pin501`, `Vfe.dll` SHA-256 `3fd76446b6126d17367150004f711e6ca121599b3068eaf93383fffc212cd5c4`) and native `build448` (`velosim_csharp_uhdm` SHA-256 `20e61b48c58abe3fe03986461205755311b4b84ab7621256bcbf485e30317bcc`, Clang 19.1.1 Release). `Vfe.Tests` 328/328, `ClassConstraintTests` 199/199 (`VFE_FUZZ_ITER=256`, `PCG(1,575001)`), merged Coverlet 60.86/49.56/72.14%, 3/3 compiled mutant kills, 56/56 non-paused CTests passed, 9/9 focused packed probes passed (full 308-probe suite runs in `QUAL-386`), ASan/UBSan + LLVM coverage clean (`Vt.h` 61.15% line, `cpp_codegen.cpp` 24.75% line across positive/negative probes). Focused Verilator v5.050 `cs501fork` achieved 7 genuine gains (`t_disable_empty`, `t_disable_genfor2`, `t_for_break`, `t_for_disable_dot`, `t_fork_label_timing`, `t_func_recurse_param`, `t_var_init_static_automatic`), 5/5 stop-site targets observed by `velosim_reach.py`, and 8/8 retained async controls honestly rejected. See `verification/m10/csharp-named-fork-sync.json`. Proceed directly into Priority B (`QUAL-386`, Interval 225) and AST Exhaustiveness Audit.

## QUAL-384 | Force/release soundness, MinTypMax and procedural drop removal

Frontend `b0b3e2f6b28dfc8b19fc31625230370e108362f6` (`pin500`, `Vfe.dll` SHA-256 `22a5b6bb652cc7c17e9d8df02485ef224bceb1d90c1b1a3e80731c74516b5824`) and native `build447` (`velosim_csharp_uhdm` SHA-256 `f97a844b677a425824454264ab8601a59956e2cd3f871df0d215c71d18eb90b7`, Clang 19.1.1 Release). Full 306-probe `compiler_csharp_packed` CTest passed 1/1 in 1437.40 s (`ct447.log` SHA-256 `448965149910ed8c4b754269e098b63e7a014d3bf70fb73c8a4b9c309b42d250`), plus 56/56 fast CTests, ASan/UBSan (`FORCERELEASE_OK`), and 76.02% generated `Vt.h` line coverage. Focused Verilator v5.050 campaign `cs500force` achieved 7 genuine simulation gains (`t_clocked_release_combo`, `t_force_cond`, `t_force_multi`, `t_force_release_var`, `t_force_subnet`, `t_force_subvar`, `t_param_mintypmax`, 54/56 reachability guards hit), closed false positive `t_force_struct_partial` (`live force requires`), and made `t_event_control_{assign,double_excessive,double_lost}` fail honestly (`VFE_UNSUPPORTED_EVENT_TRIGGER`). See `verification/m10/csharp-force-release.json`. Proceed directly into Priority A (`QUAL-385`, Interval 224) named scopes, fork lifetimes and synchronous `disable`.

## QUAL-383 | Inventory U reconciled

Reproduced and reconciled on Ubuntu 24.04 Linux x86_64: VeloSim 878d4125bc23de8a74343bfb20337f14541b6200, frontend 7c8fa269c13551145aac33fded67935dfad4c6d6, .NET SDK 11.0.101 Release (pin499 Vfe.dll SHA-256 84983920ffbfae9616d054d88cb073e81c6518798135b42c5da980d70bf4cee3), build446 reader (d0286561d7863bedd503062faaec302e5115fac3f96d355425f225869784346f) with Clang 19.1.1 `-O3 -fvectorize -fslp-vectorize -march=native`. Full 303-probe `compiler_csharp_packed` CTest passed 1/1 in 1389.03 s (exit 0, ct446.log SHA-256 33933e0b74a77d489cc070cbbf33f4a4ac05f50935e74fba53153c606ef3dc9e).

Campaign `cs2238u499` completed 2026-12-17T17:17:52Z (exit 10 in 2590 s, 3 workers, 0 retries, 0 forced, 0 timeouts/kills). All 2238 IDs and hashes matched T. 1106 accepted including 1059 simulated (1036 without golden, 19 golden, 4 negative), 47 without simulation (44 compile-only, 2 lint, 1 diagnostic), 1131 failed (247 generate, 145 simulate, 59 elaborate, 3 native, 25 expectation, 13 driver, 639 unsupported) and 1 skip (`t_array_pattern_enum`). Six simulation gains, zero losses: `t_func_automatic_clear`, `t_func_return_init`, `t_interface_virtual_func_static_direct`, `t_mod_automatic`, `t_queue_method`, `t_var_static_param`. `t_unpacked_str_pair` moved generate->simulate; `t_math_cond_huge` moved elaborate->native (Clang bracket nesting limit 256). `t_inside_impure_unsized` split initial fragment retains 2 `get_val` calls. All 165 `rand|constr` vectors unchanged (158 accepted, 154 simulated, 7 conflicts); historical 117 unchanged (110/117). See `verification/m10/csharp-inventory-u.json` and `csharp-inventory-u.tsv` (LF SHA-256 `7d474146281b22d66dbb62e3b89e2ebd99f314110d32096ecc887ca9ba0b859c`).

Confirmed false-positive audit findings in U: `t_alias_simple` accepts at cycle 0 (`cyc == 0`) while `NetAliasSyntax` is silently dropped in C#; `t_disable_empty` accepts while `DisableStatementSyntax` is silently dropped to `NullStmt`. Silent drops (`force`/`release`, `assign`/`deassign`, `->` event trigger, `wait_order`, `MinTypMaxExpressionSyntax` returning 0) and Priority A/B families proceed next.

## QUAL-375 | Inventory T reconciled

Frozen VeloSim 2fe9bfec738eb79a3e20960bb0e22d3e0afda56a, frontend d26664633152e6efd65f96e8b23f523c651f6016, pin492 build443 as above. Dec 17 15:13:54 UTC. Original Python framework exit 10 in 3706 seconds. All 2238 IDs and hashes matched S. 1100 accepted including 1053 simulated (1030 without a file golden, 19 golden, four negative). 47 without simulation (44 compile-only, two lint and one diagnostic), 1137 failed and one skip t_array_pattern_enum. No forced outcomes, retries, timeouts or kills. Flakiness and total semantic failures unmeasured. See verification/m10/csharp-inventory-t.json and csharp-inventory-t.tsv (LF SHA256 0da9eeab72e526c0ea289355d7c755c4208b76594348c3835db15cca922e66a8).

Five simulation gains, zero losses. t_array_query_with, t_inside3 and t_with formerly failed elaboration, t_inside_dyn and t_inside_queue_elem failed generation. The split t_inside_impure_unsized fragment contains two get_val calls versus four in S. All 165 rand|constr phase status vectors unchanged with 158 accepted including 154 simulated. Historical 117 failures unchanged with 110 accepted including 106 simulated and seven conflicts outstanding.

## QUAL-383 | Inventory U running

878d4125bc23de8a74343bfb20337f14541b6200 with frontend 7c8fa269c13551145aac33fded67935dfad4c6d6. Release build446 reader bcc7652578fb849fc636a5c4a982afd209104f6c14eca05d4ea66d7c945bf50f, pin499 as above. WSL cs2238u499 started 15:13:58 UTC PID 3784915. Initial manifest verified, stderr empty on check. Full compiler_csharp_packed CTest in build446 started 15:13:40 PID 3793593, 303 probes. Also check build444. Verify both completions and compare U against T, including any lost acceptances and the four focused gains after T. No credit from in-flight work.

Continue C# only. Investigate the ten named_fork errors seen in S. Check t_disable variants and t_fork_label_timing alongside t_var_init_static_automatic. Preserve join semantics and lifetime. Verify the actual first failure per driver.

## QUAL-383 | C# inventory U queued

December 17 UTC. VeloSim 878d4125bc23de8a74343bfb20337f14541b6200 and C# frontend 7c8fa269c13551145aac33fded67935dfad4c6d6, SDK 11.0.101 Release pin499 Vfe.dll SHA-256 688b166999d4628e08c6ccd9f7381dca16c3a419f456227549f4a2d346bc5290. WSL Ubuntu 24.04 build446 Release clang++-19 -O3 -fvectorize -fslp-vectorize -march=native, two-state. Frozen inputs for all 2238 original Verilator v5.050 drivers 848d926ebd4addacacd294dc84e35d9d4ae8078c. Three workers, 300/300/900/120 s and 28800 s overall. No retries. C++ and Rust frontend parity pending under frontend issue 58 through comment 7810432039. No new inventory credit.

At 15:11 UTC inventory T, build446 and full packed CTest build444 are active. S remains the latest reconciled inventory. T predates QUAL-376 through QUAL-382. U is queued to start only after T validates all 2238 rows and build446 succeeds. In WSL /tmp/m10dev1212 check scope264/state573/release.{start,pid,exit,done}, build446/build.log, scope264/state573/queue.{start,pid}, cs2238t492 and cs2238u499. Queue PID 3784915, release PID 3775887. Check CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned499 gate.stderr and release.err. Require matching input hashes and empty error logs. Verify build444/ct444.{log,exit,done} against its manifests. After each complete.utc rerun the QUAL-375 comparisons, S to T then T to U. Inspect the t_inside_impure_unsized split fragment in T, two get_val call expressions observed on interim check. Inspect all lost acceptances first. Focused recoveries after T are t_queue_method, t_func_automatic_clear, t_mod_automatic and t_func_return_init. Review the distinct-site conflict in QUAL-382. Next work includes named fork declarations in t_var_init_static_automatic, verifying static constant contexts and declaration calls when the callee is defined later. Keep the 7 historical conflicts separate as in QUAL-309.

## QUAL-382 | Explicit static function result identity

Frontend 7c8fa269c13551145aac33fded67935dfad4c6d6 and VeloSim commit introducing verification/m10/csharp-return-storage.json. All nine focused simulations and the separate fixed-table control accepted. t_func_return_init now passes its original repeated-call contract. Cross-site reference disagreement remains documented. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-381 | Automatic scalar re-entry and static locals

Frontend b546f904900c7523dfc6cc4215968f7fe0ecd866 and VeloSim commit introducing verification/m10/csharp-loop-lifetime.json. Two more original simulations recovered in the focused group, t_func_automatic_clear and t_mod_automatic. All 33 expected visits to the former’s eleven checks observed. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-380 | Array result shape on loop entry

Frontend 7b98a34cc523f4867adfd7fd535b0939fae9e639 and VeloSim commit introducing verification/m10/csharp-array-init-call.json. Five focused simulations accepted. The independent automatic string and fixed-array reproducer now passes. Scalar loop lifetime remains the first stop in t_func_automatic_clear. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-379 | Typed associative results at automatic declarations

Frontend 4b5bdec1ae0658b24912cb8d0549e5a7484ba2f4 and VeloSim commit introducing verification/m10/csharp-map-init-call.json. Nine focused simulations accepted. The t_func_automatic_clear map diagnostics are gone. A separate block-entry lifetime error stops the driver at line 101. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-378 | Nested packed record locators

Frontend 55b180d0157f22b164465c78ebb19607c1c2e0da and VeloSim commit introducing verification/m10/csharp-record-find.json. All six focused simulations accepted. The three projection changes together recover t_queue_method with its original 82 identified checks observed. Inventory T predates these changes. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-377 | Class key projection and index identity

Frontend e466837925603530b3f2fa8ef7d6276561ea4b0d and VeloSim commit introducing verification/m10/csharp-object-key.json. Five accepted of six focused simulations, no inventory credit. t_queue_method now reaches the two remaining record predicates. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-376 | Full text projection keys and integral iterator selections

Frontend b1ae118bf5357a5fe565175126d038a927370c5e and VeloSim commit introducing verification/m10/csharp-text-fold.json. C# pin493 exercised 5/6 focused drivers and full-length projections in textfold. Continue class keys and packed records for t_queue_method. Build441 full packed passed. T and build443 remain on pin492. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-375 | Frozen C# inventory T

December 17 UTC. VeloSim 2fe9bfec738eb79a3e20960bb0e22d3e0afda56a and C# frontend d26664633152e6efd65f96e8b23f523c651f6016. Windows SDK 11.0.101 Release pin492 Vfe.dll SHA-256 e1074884df45dd60c874a460fc1492207ac31c9e5448e8bcb93d65b0d36daaed, WSL Ubuntu 24.04 build443 reader e3303d7447c8ebc7dcc43908a7a478100641dceb124de5ee99fe7df09530a5fa, clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state. Unchanged original 2238 Verilator v5.050 drivers 848d926ebd4addacacd294dc84e35d9d4ae8078c, three workers, 300/300/900/120 seconds and overall 28800, no retries. Includes QUAL-369 through QUAL-374. No C++ or Rust frontend campaigns. Port work tracked under issue 58 through comment 7808623517.

Started 14:12:06 UTC WSL /tmp/m10dev1212/cs2238t492 PID 3607643. Verify campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned492/gate.stderr. Verify directories exist. From cs2238t492/test_regress use sha256sum -c --quiet ../inputs.sha256 then after complete.utc run python3 -B velosim_compare.py ../../cs2238s486 ../../cs2238t492. Check all 2238 IDs, 165 rand|constr and the 117 historical failures against scope264/inventory486. S remains latest reconciled with 1095 accepted including 1048 simulations, 1142 failures and one skip. S contains a confirmed duplicated call in an accepted driver, see QUAL-373. The five subsequent focused recoveries have no inventory credit until reconciled.

Full compiler_csharp_packed CTests active. WSL build441 pin489 started 13:53:35 PID 3558068 with 293 probes. Build443 pin492 started 14:12:07 PID 3607739 with 296 probes. Verify ct441.log, ct441.exit, ct441.done, pinned489/ct441.err and corresponding ct443 files with pinned492/ct443.err. In each build directory verify sha256sum -c --quiet inputs.sha256 cli.sha256 ct441.sha256 substituting the correct build number.

Continue C# only. Inspect remaining array methods t_queue_method, typed map returns t_func_automatic_clear and side effects in membership operands. Compare against local Verilator ref5050/src/V3Width.cpp, Surelog 09a23194 and Slang 1130e4d42 sources in scope264/guides566. See QUAL-373 for source links and QUAL-374 for the independent Slang disagreement test. Retain all upstream contracts.

## QUAL-368 | Inventory S reconciled

Frozen VeloSim 524240bddf94190e81a37cd91e55c936a4bc3a3c and C# frontend 14d00a12dd944388a379635b90f3c42fc79422e1, pin486 build438 as specified above. Completed 14:11:05 UTC on December 17. All 2238 original v5.050 driver IDs and hashes matched R. No retries, forced verdicts, timeouts or kills. The original framework exited 10 in 3466 seconds with 1095 accepted, 1142 failed and one upstream skip (t_array_pattern_enum). Of 1048 accepted simulations, 1025 had no file golden, 19 had golden comparisons and four were negative runs. The 47 accepted without simulation include 44 compile-only, two lint and one diagnostic. No blanket semantic credit. In particular, the archived fragment for t_inside_impure_unsized contains four get_val call expressions for two subjects. QUAL-373 documents the stronger check and later correction.

Four new simulations vs R, zero losses. t_bitsel_enum, t_display_enum_format, t_string_dyn_num and t_string_size. All 165 rand|constr driver hashes and phase status vectors matched R, 158 accepted including 154 simulated. Historical 117 failures unchanged at 110 accepted including 106 simulated. Seven conflicts remain as in QUAL-239 and QUAL-309. Flakiness unmeasured. See verification/m10/csharp-inventory-s.json and csharp-inventory-s.tsv (LF SHA-256 5e01aef1ba81034607cb1ed1880417e7169064d02ebf940c8379ca6728306a0a). The later 12/12 focused run in QUAL-374 is not included.

## QUAL-374 | Text and unequal-width sequence membership

Frontend d26664633152e6efd65f96e8b23f523c651f6016 and VeloSim commit introducing verification/m10/csharp-sequence-set.json. Pin492 instrumented 12/12 simulations including five focused recoveries since the inventory S freeze. S still uses pin486. Next release build443 with 296 packed probes. Preserve the independent sequence-set oracle and the observed Verilator discrepancy. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-373 | Single evaluation of integral function membership

Frontend b1daf0e1f5af47748b0fe93da2f4b455b89fdffc and VeloSim commit introducing verification/m10/csharp-call-set.json. The stronger counter probe caught a duplicated function call in an accepted driver. Pin491 instrumented two-state passed it and 5/5 focused drivers. S remains frozen at pin486. Next unequal-width integral and string sequence membership. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-372 | Single evaluation of class membership subjects

Frontend 924b2a2f42cca21895597e4777758816f3d46fa1 and VeloSim commit introducing verification/m10/csharp-handle-find.json. Pin490 build442 t_inside3 now passes with t_with and t_array_query_with. Ordinary function range evaluation remains incorrect in t_inside_impure_unsized. Treat this historical acceptance as suspect until the stronger counter probe passes. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-371 | Projected scalar casts and fixed-axis folds

Frontend 5b221f5393f00288ca74c57202e5192f2db22d5b and VeloSim commit introducing verification/m10/csharp-project-fold.json. Pin489 build441 t_with now passes alongside t_array_query_with. Focused 10/12 simulations. Frozen S uses pin486. Full packed 441 running. Next handle membership, then typed sequence membership. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-370 | Local query initialization and iterator predicates

Frontend 0a12d483f5fc53848c944c513b47e83f618d7a24 and VeloSim commit introducing verification/m10/csharp-query-init.json. Pin488 build440 recovered t_array_query_with. 13/14 simulated, 8/8 packed. Continue with nested fixed reductions, typed projections and class method predicates. S still uses pin486. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-369 | Text locators and pure sort keys

Frontend 1bee9c7a8cb623627909087dcfe237a38fdad3f6 and VeloSim commit introducing verification/m10/csharp-text-locator.json. C# pin487 build439 retained 17/17 associative controls and t_array_method. Full packed 435 and 438 passed. Frozen S uses 438. Next repair function-local sequence initializers and predicate binding. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-368 | Frozen C# inventory S

December 17 UTC. Frozen VeloSim 524240bddf94190e81a37cd91e55c936a4bc3a3c, frontend 14d00a12dd944388a379635b90f3c42fc79422e1. Windows .NET 11.0.101 Release pin486 Vfe.dll 6fc09ae5062fa02ee031e8938a906105e72f4b4f5af966090c4fd77d3d4d8372, WSL Ubuntu-24.04 build438 reader 22d2a752e6d990549c1ebf0629cdba23e5ff76e55786d2af5438959e17097c4a from build437, clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. All 2238 original Verilator v5.050 drivers 848d926ebd4addacacd294dc84e35d9d4ae8078c with identical adapter and limits to R, three workers, 300/300/900/120 second phases and 28800 overall. No retries. Includes QUAL-367.

WSL /tmp/m10dev1212/cs2238s486 started 13:13:16 UTC PID 3426640. Verify directories and campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned486/gate.stderr. From cs2238s486/test_regress check sha256sum -c --quiet ../inputs.sha256 and only after complete.utc run python3 -B velosim_compare.py ../../cs2238r480 ../../cs2238s486. Reconcile all IDs, hashes, 165 rand|constr outcomes and historical 117 failures. Baseline scope264/inventory480. R remains latest reconciled at 1091 accepted (1044 simulations), 1146 failed, one skipped. Historical 110/117 including 106 simulated. Keep the seven QUAL-239 conflicts open. Do not count focused results in the inventory.

Full compiler_csharp_packed CTests pending on build435 pin483 (287 probes PID 3363663 from 12:48:15 UTC) and build438 pin486 (290 probes PID 3424853 from 13:10:27 UTC). Inspect respective ct435.log, ct435.exit, ct435.done, pinned483/ct435.err and equivalent ct438 files in build438 and pinned486. Verify sha256sum -c --quiet inputs.sha256 cli.sha256 ct435.sha256 and corresponding ct438 files in their build directories. Full packed 434 pin481 passed 286 probes in 1961.87 seconds.

Next inspect lost elaboration in t_display_p_elab and t_unroll_nested_param, generic map default signaling and typed selection. Keep tests and acceptance intact. C# only, issue 58 updated through INTERVAL-207.

## QUAL-367 | Typed map selection, enum values and format arguments

Frontend 14d00a12dd944388a379635b90f3c42fc79422e1 and VeloSim commit introducing verification/m10/csharp-enum-selection.json. t_bitsel_enum and t_display_enum_format recovered in focused C# simulation alongside t_string_size. All 17 selected drivers simulated. Inventory R excludes these three recoveries. Build435 and build438 CTests pending. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-363 | Inventory R reconciled

Frozen two-state C# run cs2238r480 on a2ee92dd778a5fbef63580831876da3c237402f4 with frontend c37c102df285f762351965621aaf277f05545646 (pin480 build431), Verilator 848d926ebd4addacacd294dc84e35d9d4ae8078c. See the frozen launch procedure above. December 17, 12:09:43–13:09:50 UTC, driver 3604 s, exit 10. All 2238 IDs and driver hashes matched Q. Inputs verified, gate.stderr empty, 2238 validated rows. First attempts only. 1091 accepted including 1044 simulations (+7, zero losses), 44 compile-only, two lint and one diagnostic. 1146 failed and t_array_pattern_enum skipped. No forced or timeout/kill statuses. Flakiness and semantic failure totals unmeasured. No automatic qualification credit. All 165 rand|constr vectors matched Q. 110/117 historical failures recovered including 106 simulated, same seven unresolved as QUAL-239. No later focused results included. See verification/m10/csharp-inventory-r.json and csharp-inventory-r.tsv.

Later QUAL-364 through 366 are outside R. Packed CTest build434 pin481 passed 286 probes in 1961.87 seconds at 13:08:51 UTC, exit 0, hashes verified, empty stderr, ct434.log SHA256 3e10c94cfd66368cd2416f76aaa172e66099057686b0bda9fc80cef17a9f52f0.

## QUAL-366 | Typed sparse navigation and missing-value warnings

Frontend 4acde71540b00e098029728ce459d39980d53469 and VeloSim commit introducing verification/m10/csharp-sparse-cursor.json. C# sparse first, last, next and prev passed with aliasing, holes and both extrema. Missing sparse value reads now issue source-located warnings. All 17 map drivers simulated successfully. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-365 | Typed associative owner and member queries

Frontend 98cd0d9ba79ebdc1b92ebabb61ea3945cf44a268 and VeloSim commit introducing verification/m10/csharp-sparse-query.json. Typed sparse size, num and exists now distinguish rows from cells, with 17/17 focused map simulations retained. Inventory R excludes this feature. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-364 | Packed fields and dynamic string formatting

Frontend 402cfd6b965c050ac13985274debcb69a27ea735 and VeloSim commit introducing verification/m10/csharp-format-fields.json. Packed %s fields recovered t_string_size with t_string_dyn_num retained. 20/22 focused simulations passed. Frozen R excludes this fix. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-363 | Frozen C# inventory R

December 17 UTC. Independent Windows clones on codex/m10-completion. VeloSim a2ee92dd778a5fbef63580831876da3c237402f4 and frontend c37c102df285f762351965621aaf277f05545646. Windows .NET SDK 11.0.101 Release, pin480 Vfe.dll 7b79e0646f5d62184c98bedc1d527a5c5ef9a53f97f57dc8d01beb1caf0d69dd. WSL Ubuntu-24.04 build431 reader b04b47b0b33d092991c58bcce2e4fa555ab901591e6bd5d645c11aff95d2345a. clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. The original Verilator v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers use the same adapter and limits as Q. Three workers, phase limits 300/300/900/120 seconds and 28800 overall.

WSL /tmp/m10dev1212/cs2238r480 PID 3240949 started 12:09:43 UTC. Verify all directories first. Check campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned480/gate.stderr. From cs2238r480/test_regress verify sha256sum -c --quiet ../inputs.sha256 and run python3 -B velosim_compare.py ../../cs2238q472 ../../cs2238r480 after completion. Compare all IDs, driver hashes, 165 rand|constr status vectors and 117 historical failures. Baseline in scope264/inventory472. R includes QUAL-362 and excludes later work.

Full CTest build429 pin476 281 probes passed 1/1, 1506.41 seconds. Exit 0 December 17 12:09:40 UTC, ct429.log SHA256 0a1ac380901f0948226d51fb604c39e6940be8c8d0841ce746e9c3c70ce60478. Input, CLI and CTest manifests verified, empty stderr.

WSL /tmp/m10dev1212 full compiler_csharp_packed build430 pin477 PID 3231267 started 11:54:34 UTC, 283 probes. Build432 pin480 PID 3239694 started 12:07:49 UTC, 285 probes, using the build431 reader. Check build430/ct430.log ct430.exit ct430.done and pinned477/ct430.err and sha256sum -c --quiet inputs.sha256 cli.sha256 ct430.sha256 from build430. Likewise build432, ct432, pinned480. CTest limit 3200s outer 6800. Both active at 12:09:54 UTC, manifests verified.

Q remains the latest reconciled inventory. R is pending. The 17 selected map simulations passed on build430. Post-Q focused recoveries include t_foreach_sideeff_uvm, t_const_string_func, t_param_implicit_string, t_string and t_string_to_bit. No additions to Q. t_string_size finishes but still fails five %s zero padding fields. Distinguish integral zeros and quoted literals from dynamic empty strings in the formatter. Keep t_string_byte failed. Continue with sparse map warnings and typed associative member methods. No four-state or other frontend campaigns.

## QUAL-362 | Separate literal and dynamic text widths

Frontend c37c102df285f762351965621aaf277f05545646 and VeloSim commit introducing verification/m10/csharp-text-width.json. Pin480 passed 11/13 original string drivers with the two failure contracts preserved. Full packed 432 active. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-361 | Wide string casts in the C# consumer

Frontend 798e0fb02b5a34b87d057efc1952c134b3df5235 and VeloSim commit introducing verification/m10/csharp-wide-string-cast.json. Build431 on pin477 recovered t_string_to_bit with all 26 guards hit, outside frozen Q. Nine of ten selected original drivers passed. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-360 | Fixed byte literals and integer atom signedness

Frontend 798e0fb02b5a34b87d057efc1952c134b3df5235 and VeloSim commit introducing verification/m10/csharp-byte-literal.json. Build430 pin477 simulated 30 successful drivers of 32 selected, one compile-only acceptance, t_string_byte remains incompatible. t_string recovered outside Q. Packed build429 and 430 running. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-356 | Inventory Q reconciled

The 2,238 original two-state C# drivers accepted 1,084 first attempts including 1,037 simulations (+2 vs P, no losses), 44 compile only, 2 positive lint and 1 diagnostic. 1,153 failed and t_array_pattern_enum skipped. No retries. t_foreach_const and t_foreach_nested now simulated successfully. t_foreach advanced to a generated-source check and still failed. No other category transitions. All IDs and driver hashes matched P. Unchanged rand|constr verdicts and phase vectors across 165 drivers, 158 accepted including 154 simulations. Matched the original 117 by hash with 110 accepted, 106 simulated, and the same seven blocked per QUAL-239. Do not add focused results. No forced or detected timeout or kill results. Flakiness and true semantic failure counts remain unmeasured. Zero independent qualification credits inferred. Q froze at QUAL-355. Later pins are separate. Check build429 per QUAL-359.

## QUAL-359 | Independent sparse record member traversal

Frontend 8fc9006d7dd6cf03c9560e21ea407422efa16e2b and VeloSim commit introducing verification/m10/csharp-sparse-seek.json. Pin476 simulated 17/17 associative and sparse member drivers. Complete packed build429 running. These results are separate from inventory Q. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-358 | Constant string results and decimal formatting

Frontend ba47babe6cd2a338f1763b0b3861300f319dfb66 and VeloSim commit introducing verification/m10/csharp-const-format.json. Pin475 simulated all 14 selected drivers, including two recoveries vs P, outside frozen Q. Full packed runs 427 and 428 passed. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## December 17 | C# pin474 continuation

VeloSim 849deb04fdd6ca9996f3ef1e7598ae6508141179 with frontend 7acbbbc6c8338c192acd38bdb47c777fec4f0602. Windows .NET 11.0.101 Release pin474 Vfe.dll 77e760961aaa1566e0d2cfee3523b8924fd970cc8beaea96bb15af09e83f8905 and Linux build422 reader as QUAL-356. CTest 427 on pin471 and CTest 428 on pin474 were active at 11:10 UTC. Verify exit, completion timestamps, CLI and input manifests before claiming results. Q is the independent pin472 inventory. Do not mix focused or later test results into it.

Next investigate t_const_string_func on pin474. The original source passed Slang 12.2.0 and completed in Verilator 5.050 with --binary -Wno-fatal --top-module t. The QUAL-270 sanitized C# path stopped at line 18. Its generated startup comparison has 80-bit zero on the left and FOOBAR0123 on the right. Check TryFoldStringResult, named function result assignments, $sformatf and the module parameter fallback together. Preserve validation of unsupported formats and partial execution. Inventory P has 40 driver names matching string|sformat|format. Ten simulated successfully, nine failed simulation, one each failed generation and elaboration, two failed driver expectations and 17 reported unsupported contracts. This is a search group, not a shared diagnosis.

## QUAL-357 | Unsigned sparse record owners

Frontend 7acbbbc6c8338c192acd38bdb47c777fec4f0602 and VeloSim commit introducing verification/m10/csharp-sparse-rows.json. cs474sparserows simulated all 10 selected drivers with 192/194 identified sites observed. Recovered t_foreach_sideeff_uvm including all three guards. Two sites remain unobserved in t_constraint_assoc_arr_basic. Inventory Q stays on pin472. CTest 428 runs on pin474. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-356 | Frozen C# inventory Q

December 17 UTC. Independent Windows clones on codex/m10-completion. VeloSim cd89157462e6adb755b06c12a5cf0b1301194abe and frontend 24afea19e34a437032628ce365e9fc1b90a04b6b. Windows .NET SDK 11.0.101 Release, pin472 Vfe.dll 57888288fd4927cfc1118a1eaa1b9718c3b84c13a4feed03bdf8915189e82ac8. WSL Ubuntu-24.04 build422 reader e4a9cb3bba03096c9a177aecce43bc7802b2972e1288104fea77bb322b4a1d35. clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. The original Verilator v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers use the same adapter and limits as P. Three workers, phase limits 300/300/900/120 seconds and 28800 overall.

WSL /tmp/m10dev1212/cs2238q472 PID 3051942 started 11:00:57 UTC. Verify all directories first. Check campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned472/gate.stderr. From cs2238q472/test_regress verify sha256sum -c --quiet ../inputs.sha256 and run python3 -B velosim_compare.py ../../cs2238p464 ../../cs2238q472 after completion. Compare all IDs, driver hashes, 165 rand|constr status vectors and 117 historical failures. Baseline in scope264/inventory464. Q includes QUAL-355 and excludes later work.

CTest 427 on pin471 excludes classmatrix and later changes. Verify its archived manifests and stderr separately. No retries or additions from focused runs.

## QUAL-355 | Class record matrix iteration

Frontend 24afea19e34a437032628ce365e9fc1b90a04b6b and VeloSim commit introducing verification/m10/csharp-class-matrix.json. cs472classmatrix simulated 17/20 with 247/249 identified sites observed. t_foreach_nested and t_foreach_const gained against cs468foreachflow. Two additional class controls passed. The two missed sites remain in t_constraint_assoc_arr_basic. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-347 | Reconciled C# inventory P

Original Verilator v5.050 two-state run cs2238p464 finished 2026-12-17 10:52:32 UTC. All 2,238 IDs and driver hashes matched O. First run 1,082 driver acceptances (1,035 simulations, 47 without simulation), 1,155 failures and one skip t_array_pattern_enum. Gained 9 simulations with zero losses. No retries, forced exits or phase timeouts observed. No independent semantic qualification credit assigned. Flakiness unmeasured. Pin464 predates the focused foreach changes. Continue from QUAL-354 with pin471 and CTest 427, preserving P. Next investigate explicit class receivers and sparse record owners.

## QUAL-354 | Constant nested packed record iteration

Frontend 3a13bc48e774089f8b2ac6d195bfa334b2a60fdc and VeloSim commit introducing verification/m10/csharp-const-record.json. cs471constrecord simulated 6/8 with 158/158 sites observed. Gained t_foreach_const against cs469constaxes. CTest 427 running from 10:52:28 UTC on pin471, build422 reader and 277 registered probes. Frozen gate P uses pin464. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-353 | String bounds and elaboration output

Frontend 3bab6fb5e5b7ac674a7dadf4a559b014ea2d1d9d and VeloSim commit introducing verification/m10/csharp-const-text.json. cs470consttext simulated 3/5 with 21/21 identified sites observed. Only PAR11 still fails to evaluate in t_foreach_const. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-352 | Constant function fixed foreach

Frontend f8a5c83027521a2d75bf9adecefd701c7ac3fc1b and VeloSim commit introducing verification/m10/csharp-const-axes.json. cs469constaxes 5/8 simulated, all 142 identified sites observed. No new credit. Three direct parameters in t_foreach_const are now diagnosed instead of receiving zero. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-351 | Whole-loop breaks and string bounds

Frontend ee4b93f6b5f6bb654a9cfafeee69e67648717e76 and VeloSim commit introducing verification/m10/csharp-foreach-flow.json. cs468foreachflow 13/18 simulated, 221/223 identified sites observed. t_foreach now prints All Finished but fails its generated-source contract. No additional pass counted. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-350 | Nested packed member foreach

Frontend 69c0103c86a13fcbb62295cf9913556f988d3e5c and VeloSim commit introducing verification/m10/csharp-member-axis.json. cs467memberaxis simulated 3/6 with 31/31 identified sites observed. t_foreach advances from code generation at 118 to a real stop at 142. Inventory P remains frozen on pin464. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-349 | Packed C# probe registry

Full CTest 426 PID 2912502 started 10:11:58 UTC on pin466 Vfe.dll fb0f08bbcf2fc99d083fd2ecee844c4454379afe5eb33b90ef979d357bda193a, frontend cf668e5f3689bf432d2bf766fc31c69f84258e87, build422 reader and the new registry snapshot. The startup log confirmed 272 probes. Verify build426/ct426.log, ct426.exit, ct426.done and pinned466/ct426.err. Run sha256sum -c --quiet inputs.sha256 cli.sha256 ct426.sha256 inside build426. CTest reports an inner 3200 second timeout. The outer launcher allows 6800 seconds. Earlier CTest 425 remains separate and excludes badtypednew. Both are separate from inventory P. Use fresh pin467, state541 and build427 or later. For focused runs pass VELOSIM_CSHARP_PROBES as a semicolon-separated CMake variable. Keep the default CTest selection complete. Next investigate t_foreach member ranges and the separate constant evaluator.

## QUAL-348 | Mixed declaration axes in procedural foreach

Frontend cf668e5f3689bf432d2bf766fc31c69f84258e87 and VeloSim commit introducing verification/m10/csharp-mixed-foreach.json. Pin466 passed mixedforeach with omitted and mixed packed/unpacked axes. 13/18 original simulations accepted. Next inspect member dimensions in t_foreach:118 and t_foreach_nested:13. Verify the separate constant evaluator in t_foreach_const:185. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-341 | Frozen C# inventory O

VeloSim 3f34e0bbbf06bd0aa92c0015dae99749c80d0e28, frontend 0324c68081dad576d1737b5ac0c1e73e19c17273, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. Pin456 and build422 two-state. The first run from 09:05:15 to 09:58:25 UTC on December 17 returned exit 10. All 2238 original IDs and hashes matched N. 1073 framework acceptances including 1026 simulated, 1164 failed and one skipped. Nine new simulations, no lost acceptances. The compile-only t_initarray_nonarray recovered. No retries. See verification/m10/csharp-inventory-o.json and the per-driver TSV. Later focused passes are separate.

## QUAL-347 | Frozen C# inventory P

December 17 UTC. Independent Windows clones on codex/m10-completion. VeloSim 330118bad189aaf55cd307e014d6d7a2baa73a81 and frontend 1182f8bbacb78d22d3eea7de5f210b447cbf517f. Windows .NET SDK 11.0.101 Release, pin464 Vfe.dll 3b943bbc20f43abc3fbea409eb9bb2d299d283f634a2a0899e558262c39c6591. WSL Ubuntu-24.04 build422 reader e4a9cb3bba03096c9a177aecce43bc7802b2972e1288104fea77bb322b4a1d35. clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. The original Verilator v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers use the same adapter and limits as O. Three workers, phase limits 300/300/900/120 seconds and 28800 overall.

WSL /tmp/m10dev1212/cs2238p464 PID 2869363 started 09:59:22 UTC. Verify all directories first. Check campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned464/gate.stderr. From cs2238p464/test_regress verify sha256sum -c --quiet ../inputs.sha256 and run python3 -B velosim_compare.py ../../cs2238o456 ../../cs2238p464 after completion. Compare IDs, driver hashes, the 165 rand|constr statuses and 117 historical cases. Baseline files in scope264/inventory456. No retries or additions from focused runs.

CTest 425 PID 2862187 started 09:56:30 with the same pin464 and a separate frozen copy of the same reader and native sources. Check build425/ct425.log, ct425.exit, ct425.done and pinned464/ct425.err. Verify sha256sum -c --quiet inputs.sha256 cli.sha256 ct425.sha256 from build425. CTest timeout 6800 seconds. Previous CTest 424 passed on pin458 in 1279.13 seconds, see QUAL-342. Keep new work in pin465, state539 and build426 or later.

## QUAL-346 | External constructor defaults and real type arguments

Frontend 1182f8bbacb78d22d3eea7de5f210b447cbf517f and VeloSim commit introducing verification/m10/csharp-external-defaults.json. Pin464 accepted 23/23 focused simulations including t_class_new_noparen. Freeze this set of changes for the full inventory. CTest 425 started at 09:56:30 UTC on pin464. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-345 | Typed allocation and extends inputs

Frontend 7b9c635edf86c4cb1ae56fb9a707ce9128fa7b6a and VeloSim commit introducing verification/m10/csharp-typed-new.json. Pin463 accepted 22/22 class simulations, adding t_class_new_typed and t_class_extends_arg to the previous selection. Check t_class_new_noparen for real class arguments and repeated external defaults. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-344 | Package bases and external methods

Frontend d2eb3b0b48fe06f9cdb57314a05497e35ac01972 and VeloSim commit introducing verification/m10/csharp-package-extern.json. Pin462 accepted 20/20 focused simulations including t_class_type_param_upcast_chain and t_class_extends_dot. Next check typed constructors and arguments attached to extends. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-343 | Compilation-unit package types in modules

Frontend 3062fb8e28953e797df044e97386c2dd5ef3905e and VeloSim commit introducing verification/m10/csharp-unit-imports.json. Pin461 accepted 18/20 class and import simulations with both t_uvm_static_func1 checks observed. Next fix qualified bases and external package tasks. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-342 | Unsigned class keys and external factories

Frontend 2cabe558601e8df357a63c641e073a3cf58b7187 and VeloSim commit introducing verification/m10/csharp-word-key-factory.json. Pin460 accepted 28/28 original class and associative simulations, including both t_class_extern2 guards. CTest 424 passed on earlier pin458. Next check compilation-unit imports in t_uvm_static_func1 and qualified actuals in t_class_extends_dot. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-340 | External constructor and result specialization

Frontend fa2b65bae7297b4d9ffe83615fbd4edb94e4628c and VeloSim commit introducing verification/m10/csharp-external-type-specialization.json. Pin458 and reader build422 recovered t_class_extern_typeref, now 15/16 in the external method group. Inventory O started 09:05:15 UTC on pin456. CTest 424 started 09:10:19 on pin458. For exact manifests and commands see m10-compatibility.md under Inventory O. Investigate t_class_extern2 in the original v5.050 suite with a directed static factory returning both self_t and Class#(T). Pin458 rejects int unsigned defaults at lines 7 and 15 and the external signatures at 12 and 19. Inspect RegisterTypeTemplate, DescribeArgument and MatchingExternalSignature. Preserve the existing negative test for int unsigned as an unsupported base argument until independently validated. Distinguish signed and unsigned default specializations. Recheck t_class_extern_typeref, t_class_extern, t_class_uses_this and the class group. Never count the isolated successes toward O. The seven historical cases are still open in N. See QUAL-239 and QUAL-309. Keep the uncast arithmetic check, the invalid handle comparison, the duplicate production, and four diagnostic contracts visible. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-339 | Nested external functions and tasks

Frontend 0324c68081dad576d1737b5ac0c1e73e19c17273 and VeloSim commit introducing verification/m10/csharp-external-methods.json. Two more original class drivers simulated on pin456 and build422. Fourteen of sixteen focused drivers passed. No focused gains added to N. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-338 | Inherited nested types and local enums

Frontend ebe2033b7b5d82b1693a93cf016a42042ee8c14b and VeloSim commit introducing verification/m10/csharp-inherited-types.json. Pin455 with reader build422 passed the 18-driver class group including t_class2 and t_class_compare. All 162 identified stop sites observed. These results postdate N. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-332 | Inventory N results

C# two-state only. VeloSim cf4912990880c98353085291007d54c42e230e61, frontend 3e930036a7b2b3a6876a809a32b273a96f7adb8d, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. Pin448 CLI with build420 reader. Frozen before QUAL-333. All 2238 original driver IDs and hashes matched M. N accepted 1063 including 1017 simulated, 46 without simulation, 1174 failed and one skipped. Twenty more accepted simulations, none lost. No retries. Verification of every accepted result remains open. See verification/m10/csharp-inventory-n.json and its TSV matrix. QUAL-335 addresses the only lost compile-only acceptance separately.

## QUAL-337 | Detached class input handles

Frontend b151d4d9eb55f051c90fa4416a1fd1f489bc09f6 and VeloSim commit introducing verification/m10/csharp-method-fork.json. Frontend pin452, reader build422. t_class_class_extends now executes successfully. Independent probes verify retained inputs, deferred guards, virtual dispatch, distinct child identities and release at wait fork or parent exit. Full packed CTest 423 and inventory N are separate runs. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-336 | Package method declaration order

Frontend b151d4d9eb55f051c90fa4416a1fd1f489bc09f6 and VeloSim commit introducing verification/m10/csharp-forward-static.json. C# pin452 and build420 passed 20/21 focused simulations. Forward static dispatch now works through a package typedef. The outstanding class guard needs deferred execution. N remains separate. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-335 | Continuous constant unpacked arrays

Frontend f3add0155df70e8f2831097f1c494cea8d5adfce and VeloSim commit introducing verification/m10/csharp-constant-array-drives.json. Pin451 fixed the first compile-only loss observed in N. Sixteen related simulations passed and two additional compile-only contracts passed in separate focused runs. Inventory N remains frozen on pin448. Full CTests 420 and 421 passed on their respective earlier inputs. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-334 | Nested classes extending a specialization

Frontend 0dd8401073ba2bb58c0d62753c60140cffea20d2 and VeloSim commit introducing verification/m10/csharp-nested-applied-base.json. Pin450 with build420 accepted 14/15 original simulations in cs450appliedbase. Next isolate the two remaining generation errors for t_class_class_extends. Pin449 rejected transaction_sequence at elaboration. Pin450 now resolves its applied base and reports unresolved uvm_root::m_uvm_get_root and an unsupported nested fork at line 50. Inspect deferred package method body binding and static calls through forward declarations. Keep the fork diagnostic until activation lifetime and join_none scheduling are represented. Cross-check t_timing_at_class and existing passing fork cases. t_mod_param_class_typedef7 is a separate simultaneous #1 finish and ready-process issue, explicitly rejected by the oracle. Keep that rejection until the check is exercised. See docs/m10-compatibility.md for the three active runs and exact pinned inputs. Do not add focused gains to frozen inventory M or N. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-333 | Qualified bases in nested classes

Frontend 38c6d6bf32b6646d763e3115a07dfbc91b0e62c6 and VeloSim commit introducing verification/m10/csharp-nested-class-bases.json. 24/25 accepted simulations in cs449nestedbase. t_class_class, t_class_virtual and t_class_extends_this now simulate with all 36 generated guard sites reached. Independent of frozen N. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-332 | Abstract class methods with specialized signatures

Frontend 3e930036a7b2b3a6876a809a32b273a96f7adb8d and VeloSim commit introducing verification/m10/csharp-pure-class-methods.json. Pin448 and build420. 17/18 original simulation acceptances in cs448pureproto. t_class_vparam and t_class_virtual_pure recovered. No credit added to M. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-325 | Full C# inventory M after the class forwarding changes

Pin439, VeloSim a51e686cd28be8c21077596d85dd3ac357e0652c, frontend 9b8c520ca2c5fe59edb747dd4d106cc0a81efcde, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. December 17, 2026 from 07:01:47 to 07:57:16 UTC. Three two-state workers. Windows .NET 11.0.101 Release, Linux clang++-19 -O3 -fvectorize -fslp-vectorize. See verification/m10/csharp-inventory-m.json and .tsv. The framework accepted 1043/2238 including 997 simulations. 46 accepted without simulation, 1194 failed and one skipped. Eleven more simulations than L and no lost acceptances. No retries. All 117 original failure identities matched, 110 recovered, 106 simulated. Keep the seven open. Focused results after QUAL-325 are outside M.

## QUAL-331 | Qualified class specialization with caller arguments

Frontend a3845a62e8114a4b8ce5abd10d703e36bd7c3c8d and VeloSim commit introducing verification/m10/csharp-package-class-applications.json. cs447qualifiedports accepted 20/21 original simulations, recovering t_class_param_typedef8. This is a focused group, separate from the 37-template cohort and inventory M. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-330 | Executable reachability through class helper types

Frontend 42804335b2a4582a6b3996eef8c9ecfaa8238331 and VeloSim commit introducing verification/m10/csharp-class-application-reach.json. 26/37 original driver simulations accepted on pin446 with build415. Five gains from QUAL-327 including t_class_param_typedef. Does not change frozen inventory M. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-329 | Preserve associative aliases through class defaults, unit and package scopes

Frontend 20b82234a8c8d12f7536bed06e7d7d252dec36f5 and VeloSim commit introducing verification/m10/csharp-key-alias-scope.json. Pin445, reader build415. 24/27 original simulations accepted in cs445mapalias, including all 14 selected associative drivers. Two directed typed array probes passed. Inventory M remains separate. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-328 | Mixed and multiple integral class parameters

Frontend 2c252692540e6bdd17b570111d73da5a7affd70b and VeloSim commit introducing verification/m10/csharp-mixed-class-ports.json. 25/37 simulations accepted on cs443mixed, up from 21/37. Seven historical cases remain open on inventory L. Inventory M is independent. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-327 | Replay of all 37 class template failures

Current implementation VeloSim 0b437c67fa675d75c0f4b917967657feb241bd91, frontend 1bc31911fe16250dd188937287885dc59026cfdb. Both on codex/m10-completion. See verification/m10/csharp-class-template-cohort.json. All 37 L driver IDs and hashes matched. The fresh cs441templates37 replay passed 21 simulations and failed 16. Of the remaining failures, 12 stop at elaboration and four at generation. Keep this separate from the 117 historical cases and the 2,238-driver gate. Frontend parity deferred through issue 58 comment 7798208821.

C# only. In Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222 and WSL Ubuntu-24.04 /tmp/m10dev1212 check existing paths before use and keep new outputs isolated. Times UTC on 2026-12-17.

L complete 07:00:48. Original v5.050 SHA 848d926ebd4addacacd294dc84e35d9d4ae8078c, 2238/2238 IDs and driver hashes matched K. 1032 accepted including 986 simulations and 46 without execution, 1205 failures and one skip. 26 new simulations and no losses. All 117 historical IDs matched. 110 recovered with 106 simulated. Seven QUAL-239/309 contracts open. No forced result or timeout, no retry credit. See verification/m10/csharp-inventory-l.json and .tsv. Packed CTests 411, 413 and 414 passed.

* Inventory M cs2238m439 PID 2302356 began 07:01:47. Pin439/build415 VeloSim a51e686cd28be8c21077596d85dd3ac357e0652c, frontend 9b8c520ca2c5fe59edb747dd4d106cc0a81efcde. Vfe.dll 28916f77c0c7e1d9f21b5dce9e4d91bc3abe2593c81ff70071d977006aec01a7. Reader 9810b68b03a05f8450cad1b08dec5001eae3e5eb8394c53b997d9ba2b03c52ba. Windows .NET 11.0.101 Release. Three two-state workers, Linux clang++-19 -O3 -fvectorize -fslp-vectorize. Only qualification adapter change from L is QUAL-322 evidence. Inspect campaign.log, exit, complete.utc, reconcile.log, drivers.jsonl, summary.json, baseline.json, pinned439/gate.stderr. From M test_regress verify sha256sum -c --quiet ../inputs.sha256 and run python3 -B velosim_compare.py ../../cs2238l433 ../../cs2238m439 once complete. Compare all hashes and phase transitions, 165 rand|constr and 117 historical cases. L comparison material in scope264/inventory433. Address any new losses first.
* Full compiler_csharp_packed CTest build416/ct416 pin439 PID 2281266 began 06:54:54. Inspect ct416.log, .exit, .done, pinned439/ct416.err. In build416 verify sha256sum -c --quiet inputs.sha256 cli.sha256 ct416.sha256. Timeout 6800 s.

* Full compiler_csharp_packed CTest build417/ct417 pin441 PID 2323107 started 07:08:28 UTC. Read logs, manifests and .exit as for build416. Same native reader build415. Vfe.dll 0bc80279e5ec5c1822a4235adff6c8b5f93a78bf4d9129de65bdfae8b7e813fd. This is the latest pair. Pin440 and pin441 postdate M. Use fresh pin442, state517, build418 or later. Only the first ten focused recoveries through QUAL-325 were included in M's inputs.

Next implement multiple integral class value ports, then mixed type and value arguments. Use t_class_param_noinit, t_param_order, t_typedef_fwd_nested and t_param_cast_default, plus passing t_class_param_type, t_class_localparam_dotref and the directed classforward and classpair probes. Preserve bounds and conversions in declaration order. Avoid treating every int parameter as a positive extent. Keep the existing zero-width negative and use unrelated zero values as controls. The 417 option rejections and 21 compile goldens are separate from this group. See csharp-standalone-options.json.

## QUAL-327 | Resolve bases supplied by a formal class type and inherited static slots

Frontend 1bc31911fe16250dd188937287885dc59026cfdb and VeloSim commit introducing verification/m10/csharp-formal-base.json. Two additional focused class successes outside inventory M. Full packed CTest for pin441/build417 began at 07:08:28 UTC. Verify before claiming a pass. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-326 | Bind multiple class type ports in declaration order

Frontend 2e40b20b5d1e921676c525bb93e63ba908d6317f and VeloSim commit introducing verification/m10/csharp-type-pairs.json. The 24-driver type group retained the selected prior successes. Seven new simulation acceptances postdate the pin439/build415 M freeze. Continue with t_class_param_type and t_class_param_extends3. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-321 | Frozen C# inventory L

VeloSim 9c421a7c73a484c2fdd7ca3a0a960ae5369bf231 and frontend 970d5bd91c037088312719c69d769a6e90e0aafa, pin433/build412. L closed 2026-12-17 07:00:48 UTC at 1,032/2,238 with 986 simulations. See csharp-inventory-l.json and .tsv under verification/m10. No losses. QUAL-322 onward is outside L.

Inventory M (cs2238m439) began 07:01:47 UTC, PID 2302356. VeloSim a51e686cd28be8c21077596d85dd3ac357e0652c and frontend 9b8c520ca2c5fe59edb747dd4d106cc0a81efcde, pin439/build415. CLI Vfe.dll SHA256 28916f77c0c7e1d9f21b5dce9e4d91bc3abe2593c81ff70071d977006aec01a7. Reader SHA256 9810b68b03a05f8450cad1b08dec5001eae3e5eb8394c53b997d9ba2b03c52ba. Same pinned drivers and limits, three workers. Only adapter change is QUAL-322 evidence. Compare all hashes and phase transitions with L, then join against csharp-recovery.json. Check build416/ct416 for the same pair, started 06:54:54 UTC PID 2281266. Earlier 411, 413 and 414 passed. No C++ or Rust frontend campaign.

## QUAL-325 | Forward class layouts and render the dynamic integral object

Frontend 9b8c520ca2c5fe59edb747dd4d106cc0a81efcde and VeloSim commit introducing verification/m10/csharp-class-forwarding.json. Five additional focused simulation gains. Frozen M uses pin439/build415, including QUAL-322 instrumentation. Full packed CTest started at 06:54 UTC on pin439/build416. Inspect ct416.log and manifests. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-324 | Resolve dependent class constants through concrete owners

Frontend f5b78089914303168cfbb51734b53db497ca8129 and VeloSim commit introducing verification/m10/csharp-class-constants.json. Two further focused simulation gains in the class template family. Full packed CTest 414 covers through QUAL-323. Keep the later constant changes separate. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-323 | Scoped integral class specializations and factory returns

Frontend 10cc9b051541828541d9a0ea86fbea3670171b47 and VeloSim commit introducing verification/m10/csharp-scoped-factory.json. Focused three simulation gains. No K losses in this group. L was frozen before this fix. Full packed CTest started with pin436/build414 at 06:34 UTC. Inspect ct414.log, exit, done and manifests. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-322 | Explain standalone C# driver rejections

Inventory L remains pinned to QUAL-321. See verification/m10/csharp-standalone-options.json for the 438 adapter exclusions reproduced separately with exact options. Preserve the original driver contracts. Continue with scoped parameterized classes and review L losses.

## QUAL-321 | C# continuation after inventory K

Frontend 970d5bd91c037088312719c69d769a6e90e0aafa and VeloSim 9c421a7c73a484c2fdd7ca3a0a960ae5369bf231 on codex/m10-completion. QUAL-320 pairs this frontend with 61637dee500e932656add9621e2baec6dc3458c5 and build410. QUAL-321 keeps that producer and corrects enum scope draws with build412. Evidence in csharp-generated-banks.json and csharp-enum-scope-draw.json under verification/m10. Parity deferred in issue 58 through comment 7796947153. No C++ or Rust frontend campaign.

K completed at 06:03:33 UTC with 1006/2238 framework acceptances including 960 simulations, 1231 failures and one skip. Relative to J, 17 new simulations, one compile-only gain and one lost simulation. The sole loss t_randomize_std_static passed in the QUAL-321 focused run. Preserve the historical 117 denominator. K recovered 109/117 with 105 simulated. The seven older contracts are described in QUAL-239 and QUAL-309. Do not add the focused gain to the inventory.

Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222 and Ubuntu-24.04 /tmp/m10dev1212. Check directories and active jobs before changes. Times UTC 2026-12-17. Pin433 Windows .NET SDK 11.0.101 Release Vfe.dll SHA256 dfa17ed207ebbaab3a060efbf43987eb2879d68f97bb81c00dacfe5d66ffd294. Frozen build412 reader 46073c7016e55c633575c8d0db14a6f80301e746af63226510961b8b11544a47. Use new pin435, state509, build414 or later. Pin434 was not needed. State508 uses pin433.

* cs2238l433 began 06:09:32 PID 2125463. Three workers, two-state, original v5.050 simulator and simulator_st Python drivers at 848d926ebd4addacacd294dc84e35d9d4ae8078c. clang++-19 -O3 -fvectorize -fslp-vectorize. Check campaign.log, exit, complete.utc, reconcile.log, drivers.jsonl, summary.json, baseline.json and pinned433/gate.stderr. The earlier cs2238l430 directory was prepared but never launched. From L test_regress run sha256sum -c --quiet ../inputs.sha256 and python3 -B velosim_compare.py ../../cs2238k421 ../../cs2238l433 once complete. Compare all 2238 hashes, phase transitions, simulation and acceptance losses, 165 rand|constr and original 117. No retry credit.
* build411/ct411 pin430 QUAL-319 PID 2098387 began 05:56:42. build413/ct413 pin433 QUAL-321 PID 2127895 began 06:10:11. Both run compiler_csharp_packed with 6800s timeout. Inspect ctNNN.log, .exit, .done and pinned430/ct411.err or pinned433/ct413.err. From the respective build directory run sha256sum -c --quiet inputs.sha256 cli.sha256 ctNNN.sha256 substituting its number. Neither had finished by 06:12.

Prioritize the 417 option rejections at tools/M10Qualification/velosim_backend.py lines 226–230. A separate 21 reach lines 258–261. Record exact arguments in the next isolated replay. Preserve diagnostics, mode, oracles and upstream sources. Keep work on C# graphs and their shared consumer. 37 K failures first report VFE_UNSUPPORTED_CLASS_TEMPLATE. Classify by the rejected shape and compare with accepted siblings. Check any L losses first.

## QUAL-321 | Restore scope randomization with enum targets

Frontend 970d5bd91c037088312719c69d769a6e90e0aafa and VeloSim commit introducing verification/m10/csharp-enum-scope-draw.json. The sole K regression t_randomize_std_static passes in the focused check. 13/20 accepted including 11 simulations. Await independent L reconciliation before changing inventory counts. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-320 | Resolve array storage through generated hierarchy

Frontend 970d5bd91c037088312719c69d769a6e90e0aafa and VeloSim commit introducing verification/m10/csharp-generated-banks.json. Both t_var_dotted2 drivers and t_gen_for recovered in the focused generated-scope run. Pin433 build410 accepted 32/44. These are outside K. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## Inventory K | Frozen QUAL-311, 2026-12-17 UTC

The original 2,238 simulator and simulator_st drivers accepted 1,006 cases including 960 simulated, 43 compile-only, two positive lint and a diagnostic. 1,231 failed and t_array_pattern_enum skipped. All IDs and hashes match J. 17 new simulations, one additional compile-only acceptance and one lost simulation. K predates QUAL-313 onward. No retry or focused additions. This is framework acceptance, with no semantic qualification credit.

The sole lost acceptance, t_randomize_std_static, failed generation on the scope draw at line 37. Its writable enum target was mistaken for an enum method receiver. All 165 randomization/constraint identities matched J and 164 phase vectors and verdicts matched. K accepted 157/165, 153 simulated. Of the 117 historical failures, 109 recovered including 105 simulations and four compile-only cases. The original seven and the new regression remain failures in K.

## QUAL-319 | Rooted and enclosing module references

Frontend 74eb27a6b89ee53023674a3766c6abd3beecad61 and VeloSim commit introducing verification/m10/csharp-rooted-hierarchy.json. Recovered the three t_var_dotted1 driver variants with the same C# writer and an updated shared reader. Focused 13/25. No gate extrapolation. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-318 | Packed words in fixed unpacked arrays

Frontend 74eb27a6b89ee53023674a3766c6abd3beecad61 and VeloSim commit introducing verification/m10/csharp-word-assignment.json. All six original t_inst_array drivers simulated and reached all 18 identified checks. The broader focused set accepted 21/24. No additions to inventory K. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-317 | Unpacked parameter slices in local constants and overrides

Frontend c616ba298011489701267e2de9dcd3e67d1e46c5 and VeloSim commit introducing verification/m10/csharp-parameter-slices.json. t_inst_array_slice accepted on pin427. 26/30 focused, 25 simulations, 3 failed, 1 skipped. Reference disagreement on a separate opposite-range probe documented in qualification. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-316 | Packed slices and concatenated destinations

Frontend 7a68d2dfa3407cef70627d941cbe56db1e8880d0 and VeloSim commit introducing verification/m10/csharp-instance-parts.json. t_inst_array_partial recovered through distributed selected connections. Focused 11/17 simulated. The frozen K run excludes these changes. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-315 | Instance arrays and whole unpacked words

Frontend 0b7ef2bfea6fd0cf14d36c781ab5bc884cb3b496 and VeloSim commit introducing verification/m10/csharp-module-lanes.json. Four further instance-array drivers accepted, 22/32 focused simulations. K excludes these changes. No full inventory extrapolation. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-314 | Arrayed interface connections and fixed-bit clock drivers

Frontend 3097add123fdc4f553b0264fe31e6452e210ec77 and VeloSim commit introducing verification/m10/csharp-interface-lanes.json. Both hierarchy variants recovered. Focused 42/53 with 40 simulations, +8 acceptances vs J including six earlier aliases. Build409 adds fixed-bit internal clock provenance after the focused driver run. K remains frozen at QUAL-311. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-313 | C# only, after J

Frontend aa4d2f61204af7933cfb125c2a7a447a30492b1d and VeloSim 6c69472914d4df9b0495c3e40ef8cd9c495480e7 on codex/m10-completion. Issue 58 defers C++ and Rust parity through comment 7795944066. Use fresh pin424, scope264/state498, build409 or later after checking actual jobs, directories and branches. Keep mode, seed, diagnostics and upstream sources unchanged.

The two-state C# gate is the 2238 unmodified v5.050 simulator and simulator_st Python drivers at 848d926ebd4addacacd294dc84e35d9d4ae8078c. J remains the last complete result, 989 accepted including 944 simulations, 1248 failures and one skip. No retry credit, no semantic qualification claim. QUAL-309 rechecked the seven remaining historical failures directly. Preserve the exact driver goldens and random seed. 110/117 recovered, 106 simulated, also confirmed by the separate 165-driver run.

Check Ubuntu-24.04 /tmp/m10dev1212 and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222. Verify each directory exists. All times UTC 2026-12-17. Three jobs started.

* build407/ct407 at 05:02:39, PID 1933020, pin421 QUAL-311. build408/ct408 at 05:12:27, PID 1962077, pin423 QUAL-313. Each runs compiler_csharp_packed, 6800s CTest timeout. Inspect .log, .exit, .done and Windows pin directories ct407.err and ct408.err. From the appropriate build directory run sha256sum -c --quiet inputs.sha256 cli.sha256 ct407.sha256 or replace ct407 with ct408.
* Inventory K cs2238k421 started 05:04:26, PID 1935486. Three workers, frozen QUAL-311, .NET 11.0.101 Release and clang++-19 -O3 -fvectorize -fslp-vectorize. Inspect campaign.log, exit, complete.utc, reconcile.log, drivers.jsonl, summary.json, baseline.json and pinned421/gate.stderr. From its test_regress use sha256sum -c --quiet ../inputs.sha256 and python3 -B velosim_compare.py ../../cs2238j412 ../../cs2238k421. Compare identities, phase statuses and accepted sets of the 165 and 117, inspect every loss, publish JSON and TSV like J. Never add focused deltas. K excludes the alias changes.

Next investigate arrayed interface header ports in t_interface_modport_hier and its noinl variant. In cs423mpview both fail at line 127. In the ordinary generated Vt.h, seq2 assigns A0 and A1 to the correct data slots, but s8_clk is initialized to zero and sampled for the edge detector without any emitted update. Trace bus_if bus_arr[2](clk) from C# instance array expansion and High_conn through native port binding. Compare with the working scalar instance, then test separate clocks and a broadcast clock. Do not force a clock in the host. QUAL-312 groups 273 first reader failures with ID lists for the next work.

## QUAL-313 | Bind explicit scalar modport views

Frontend aa4d2f61204af7933cfb125c2a7a447a30492b1d and VeloSim commit introducing verification/m10/csharp-modport-aliases.json. All six expression modport drivers passed. The 17-driver group has two remaining failures at t_interface_modport_hier.v:127 with and without inlining. Inventory K predates this fix. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-312 | Group the first packed reader diagnostic

The previous tool grouped 265 of J's 273 generation failures by the reader's class, call and task counts. The corrected tool accounts for all 273 IDs exactly once across 67 groups in csharp-diagnostics-j.json. These are initial diagnostics, not verified causes. The largest groups include 30 hierarchical references, 25 unresolved references, 21 nested fork frames and 15 unresolved functions. Six of the first 30 use modport expressions. Compare simple identity aliases, forwarded interfaces and nested views before attempting general expression ports.

## QUAL-311 | Synchronous forever with a loop-local break

Frontend cda6503fe53dbd696a4016801b027abd0d36f774 and VeloSim commit introducing verification/m10/csharp-forever-exit.json. 31/31 of the QUAL-310 group accepted on build407. In the combined sample with 28 additional forever users, 35/59 accepted. Inventory K and full CTest build407 started separately. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-310 | Nominal literals and aggregate enum presentation

Frontend cda6503fe53dbd696a4016801b027abd0d36f774 and VeloSim commit introducing verification/m10/csharp-enum-patterns.json. 30/31 enum, class and associative drivers passed. Both formatting failures now pass and t_enum_type_pins remains blocked on forever_stmt. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-309 | Queue and dynamic input defaults

Frontend 676eb8081c6c40762de0e967e563121698ce86d2 and VeloSim commit introducing verification/m10/csharp-sequence-formals.json. t_class_static_default_arg and t_queue_empty_pin both passed in a 40-driver sample. Direct seven-source recheck shows all three syntactically valid unsupported diagnostic probes now compile, still zero new driver acceptances for that set. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-308 | Runtime enum method chains and packed fields

Frontend 4a14c8e9ef6f633525e1b34d837fd2e8b12c5fbc and VeloSim commit introducing verification/m10/csharp-enum-paths.json. t_enum_name3 passed and t_enum_type_methods reached the enum literal formatting check at 69. t_class_enum still formats a handle numerically. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## Inventory J | Frozen QUAL-302, 2026-12-17 UTC

989/2238 accepted, 944 simulated, 1248 failed and one skipped. The 32 gains from I all ran simulation. No lost acceptances. This counts original driver outcomes only. See verification/m10/csharp-inventory-j.json and matching TSV. Separately pin417 passed compiler_csharp_packed and repeated 158/165 randomization outcomes, 110/117 historical recoveries including 106 simulations. Seven contracts remain open.

## QUAL-307 | Enum navigation inside constant functions

Frontend b5a032d1c01fb365219a21bc2f399933e01b1288 and VeloSim commit introducing verification/m10/csharp-enum-frames.json. t_enum_const_methods passed its original driver after the line 49 enum_last failure. Next inspect member and runtime chains in t_enum_name3 and t_enum_type_methods. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-306 checkpoint | C# classes and typed associative keys

Latest tested pair VeloSim 465e858358c3571bd229261f8e75266a2d0f547b with frontend 03c3b23752fba68d13ac5e04dbebb987ec471abe. Original v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c, C# two-state only. Windows .NET 11.0.101 Release, Linux clang++-19 -O3 -fvectorize -fslp-vectorize. Shared reader SHA256 e0159e10db231ce53a8443654c657da74c259c5f5c00958a876f39bd7f21ee53. Deferred frontend ports are tracked in [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7794795615).

Work only on codex/m10-completion in the independent clones. Preserve running work. Read the final compatibility section, QUAL-303 through 306 in m10-qualification.md and verification/m10/csharp-classes-vs-i.json. Keep the original 2,238 driver contracts unchanged. No C++ or Rust frontend work. No change to the four-state claims.

Full two-state inventory I passed 957/2238 original v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers including 912 simulations, +51 vs H zero losses, QUAL-292. No retry or semantic qualification credit. See verification/m10/csharp-inventory-i.json and TSV. 158/165 rand|constr accepted including 154 simulated. Historical 117 from csharp-recovery.json still 110/117 recovered, 106 simulated. QUAL-239 seven unresolved exact contracts, two invalid inputs, four diagnostic/driver mode conflicts and a signed division mismatch in t_constraint_operators:105. Preserve original tests, diagnostics, seed and 2238 IDs. Build400 pin409 and build401 pin412 full compiler_csharp_packed CTests passed separately 1/1 (1353.64s and 1377.10s). Three SHA256 manifests per build checked clean.
Inventory J running cs2238j412 at /tmp/m10dev1212 Ubuntu-24.04 started 03:35:08 UTC PID1742533. Frozen QUAL-302 C# aa95f2033745ee8cdf439462ad3dc23688f3fa99 VeloSim f8f75575190ffa9f1538bae21eb4ddd5cc955707 pinned412/net with build398 reader e0159e10db231ce53a8443654c657da74c259c5f5c00958a876f39bd7f21ee53. Inspect campaign.log, exit, drivers.jsonl, reconcile.log, baseline.json, summary.json, complete.utc, Windows pinned412/gate.stderr. After completion from checked cs2238j412/test_regress verify sha256sum -c --quiet ../inputs.sha256 && python3 -B velosim_compare.py ../../cs2238i398 ../../cs2238j412 and reconcile. Publish J JSON and TSV as for I, compare all 165 and historical 117 and changed IDs; investigate losses before launching K. Do not add focused gains.

Windows artifacts are under CODEX_ARTIFACT_ROOT/VeloSim/m10-port222. WSL native scratch is /tmp/m10dev1212 in Ubuntu-24.04. From that verified directory use the following checks.

```bash
test -d build402 && (cd build402 && tail -5 ct402.log && cat ct402.exit ct402.done && sha256sum -c --quiet inputs.sha256 cli.sha256 ct402.sha256)
test -d cs2238j412/test_regress && (cd cs2238j412/test_regress && test -s ../complete.utc && sha256sum -c --quiet ../inputs.sha256 && python3 -B velosim_compare.py ../../cs2238i398 ../../cs2238j412)
```

Build402 started 04:11:04 UTC on 2026-12-17, PID 1852219, pin 417, QUAL-306. Check pinned417/ct402.err on Windows. These jobs have no final result in this handoff.

A third independent run, cs165a417, started 04:14:29 UTC on pin 417 (PID 1864352, two workers). It selects all 165 rand|constr IDs from column one of the verified inventory I matrix. From its verified test_regress directory run sha256sum -c --quiet ../inputs.sha256 and inspect ../campaign.log, ../exit, ../phases.jsonl, ../complete.utc and Windows pinned417/rand.stderr after completion. Compare the original 117 failures and all 165 hashes, phase vectors and driver outcomes against I. Preserve compile-only counts separately. Do not add these results to J.

Use fresh pinned418, scope264/state491 and build403 or higher. Continue with typed constant-function frames and sequence formal binding. Preserve the seven unresolved contracts and do not tune seeds, fabricate zero values or weaken diagnostics.

## QUAL-306 | Enum order and names across class specializations

Frontend 03c3b23752fba68d13ac5e04dbebb987ec471abe and VeloSim commit introducing verification/m10/csharp-enum-order.json. Pin 417 accepted and simulated 9/13 focused enum and class drivers. t_class_param_rewrite recovered. The two-state gate remains the original 2,238. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-305 | Enum class identity, static map storage and inherited constants

Frontend 0f1c147c7ff5370f69492cb0290b4205378d82ad and VeloSim commit introducing verification/m10/csharp-enum-actuals.json. Pin 416 accepted 38/56 including 37 simulations. The seven historical contracts stayed open. Three new class and enum simulations passed. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-304 | Typed associative keys supplied as class type parameters

Frontend 219c57d8919ccee4a240e8a146e2461059fa232f and VeloSim commit introducing verification/m10/csharp-class-key-types.json. Pin 414 accepted 35/52 focused drivers including 34 simulations. Typed associative subgroup 13/13 with two unreached guards. The other seven QUAL-239 contracts remain open. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-303 | Required type parameters and concrete bases

Frontend 57906eb64427ca8975d680b8cc2e3c56cb2fa202 and VeloSim commit introducing verification/m10/csharp-required-bases.json. 20/29 accepted including 19 simulations on pin 413. Keep J frozen on 412. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-302 | Distinguish type template declarations from executable defaults

Frontend aa95f2033745ee8cdf439462ad3dc23688f3fa99 and VeloSim commit introducing verification/m10/csharp-concrete-classes.json. 16/23 focused class acceptances with 76/76 recognized guards. Both concrete-only requests gained. Directly used invalid defaults still reject. Full packed CTest on QUAL-299 passed in 1353.64s. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## Inventory I | Frozen QUAL-292, 2026-12-17 UTC

957/2238 original driver acceptances, 912 with simulation. Net +51 versus H and no losses. 1,280 failed and one skipped. Frozen C# d883b7a050780e684127013a41db65b9ff007e1a and VeloSim 4271dc37b7f0ec0aae860f5c740ed2bc635e98c6. See verification/m10/csharp-inventory-i.json and csharp-inventory-i.tsv. No retries or semantic qualification credit.

## QUAL-301 | Select the declaring class through nested scopes

Frontend 5f411591e32c96016bdbfc60f21eb51484e0d3ae and VeloSim commit introducing verification/m10/csharp-qualified-static.json. 11/19 class and static drivers accepted, two gains from qualified static access with all 19 new guards observed. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-300 | Bind static members to concrete class specializations

Frontend 9c0adaf6f51b2567fdaa353597046e1107f44c43 and VeloSim commit introducing verification/m10/csharp-static-owner.json. 9/19 selected static class drivers accepted. Three static function cases gained versus H and all five recognized guards ran. Independent width disagreement with Verilator retained. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-299 | C# only, 2026-12-17 UTC

Frontend 4fff2fa190cbc8d03d37a27646b7c651fa5c4761 and the VeloSim commit introducing verification/m10/csharp-class-config.json. C++ and Rust parity tracked on frontend issue 58, including INTERVAL-133 through 139. No changes to either of those frontends. Keep two-state evidence separate from four-state.

Inventory I started 02:19:34 UTC PID 1567922, Ubuntu-24.04 /tmp/m10dev1212/cs2238i398, frozen QUAL-292 C# d883b7a050780e684127013a41db65b9ff007e1a and VeloSim 4271dc37b7f0ec0aae860f5c740ed2bc635e98c6 (build398 reader e0159e10). Inspect campaign.log, exit, summary.json, drivers.jsonl, baseline.json, complete.utc and reconcile.log plus Windows pinned398/gate.stderr. From its checked test_regress path verify `sha256sum -c --quiet ../inputs.sha256 && python3 -B velosim_compare.py ../../cs2238h392 ../../cs2238i398` after completion. Reconcile as for H. The QUAL-292 build399 full packed CTest passed 1/1 in 1608.67s with three clean manifests. H is the last completed two-state inventory, 906/2238 accepted including 861 simulated. 110/117 recovered on the original randomization cohort, 106 simulated. Do not sum focused gains into inventory results.

Independent compiler_csharp_packed CTest build400 started 03:09:50 UTC, PID 1677455, frozen pin409 CLI and build398 reader. Check ct400.log, ct400.exit, ct400.done and pinned409/ct400.err. In that build directory verify ct400.sha256, cli.sha256, inputs.sha256. Use fresh pinned410, scope264/state483 and build401 onward. On the verified I result, resolve losses before launching inventory J. Keep the original 2,238 IDs and verify all input hashes. Read the QUAL-293 to 299 JSONs and compare corresponding I results first.

Investigate scoped static calls next. t_class_param_typedef5 reaches generation after the width parameter fix but the call loses its class receiver and becomes ::func. Trace ClassNameSyntax, actual substitution and method binding in Classes.cs and Expressions.cs. Also inspect the new narrower type argument path for unsupported shapes. t_mod_param_class_typedef7 now emits a seven-bit comparison but the parent finish and child guard are ready at time 1. Strict host exit 5 is correct for a preempted check. Preserve tools/M10Qualification/upstream_host.cpp and test both process orders independently. Do not retune the seed or suppress negatives in the seven open QUAL-239 contracts.

## QUAL-299 | Keep full packed record values in class specialization identity

Frontend 4fff2fa190cbc8d03d37a27646b7c651fa5c4761 and VeloSim commit introducing verification/m10/csharp-class-config.json. 23/36 accepted with simulation. All 13 earlier associative successes retained, seven historical randomization contracts open. Class record width fixed, same-time finish still blocks t_mod_param_class_typedef7. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-298 | Canonicalize caller class arguments

Frontend 3bd904124fa24c082974f87b73182a432e063e58 and VeloSim commit introducing verification/m10/csharp-class-actuals.json. 10/16 class group accepted with 24/24 recognized guards reached. Two gains since QUAL-297. t_param_pattern3 has no stop sites, so the independent classactuals probe checks handle identity. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-297 | Resolve class member types in the selected specialization

Frontend 471e0436ebaeae56668c046e70bee380b6f8394a and VeloSim commit introducing verification/m10/csharp-class-schema.json. 8 original driver gains from 16 class and module tests. All 22 recognized guards reached. Independent Slang and Verilator disagreement on simultaneous class specializations recorded. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-296 | Place constant array keys and spliced ranges

Frontend 7185a6515ad7f8f6de9ecca0909db648a6f7c73a and VeloSim commit introducing verification/m10/csharp-array-placement.json. Two array driver gains vs H. 21/24 accepted including 20 simulations on the selected group. Keep these separate from inventory I and the historical randomization cohort. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-295 | Resolve integral record pattern type keys

Frontend cded4f0bdfe2543903125583905a318399e1e66c and VeloSim commit introducing verification/m10/csharp-record-keys.json. 16/18 original drivers accepted. Type-key probe passed end to end. No new driver gain claimed. Nested records remain open. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-294 | Specialized interface widths through nested receivers

Frontend d5828a17b2d48f0f737cea889775631b1ccd6fc8 and VeloSim commit introducing verification/m10/csharp-interface-bits.json. 27/29 original interface drivers accepted with simulation, 72/72 recognized guards reached. Frozen QUAL-292 CTest passed in 1608.67 s. Inventory I still uses QUAL-292. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-293 | Constant declaration defaults in unpacked records

Frontend aa3e0fed60bc3f628657a71b6163e9949da9d930 and VeloSim commit introducing verification/m10/csharp-record-defaults.json. 11/12 focused original drivers accepted. t_struct_unpacked_init and its parameter variant gained, with 86/86 observed guards across all accepted cases. The %p rendering gap remains. Inventory I and CTest build399 are on QUAL-292. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## Inventory H | Frozen QUAL-288, 2026-12-17 UTC

906/2238 original driver acceptances, including 861 with simulation. Net +53 vs G, with 54 newly accepted simulations and one loss. 1331 failures and one skip. No retry or semantic qualification credit. Frozen C# 8a9ec669602a1bfec83ad4b8be7ec12268f5379d, VeloSim e436b1d3efb933c7fd0ce6b1fdc1bcaef176a60d. See verification/m10/csharp-inventory-h.json and csharp-inventory-h.tsv.

Inventory I started 02:19:34 UTC PID 1567922, Ubuntu-24.04 /tmp/m10dev1212/cs2238i398, frozen QUAL-292 C# d883b7a050780e684127013a41db65b9ff007e1a and VeloSim 4271dc37b7f0ec0aae860f5c740ed2bc635e98c6 (build398 reader e0159e10). Inspect campaign.log, exit, summary.json, drivers.jsonl, baseline.json, complete.utc and reconcile.log plus Windows pinned398/gate.stderr. From its checked test_regress path verify `sha256sum -c --quiet ../inputs.sha256 && python3 -B velosim_compare.py ../../cs2238h392 ../../cs2238i398` after completion. Reconcile as for H. Keep the independent packed CTest on build399 and pinned398 separate.

## QUAL-292 | Reference disagreement on omitted fields

Slang 12.2.0 accepted t_struct_unpacked_init and t_struct_pat but rejected t_struct_unpacked_init_param.v:22:22 for two missing member keys (m_lo and m_mid). The original driver expects the declaration defaults on this partial pattern. VeloSim stopped at line 31 with zero instead of five. Separate the normal variable initializer case from the compatibility behavior for a partial named pattern. Do not silently substitute zero. Reproduce with `slang --std 1800-2023 --top t --ast-json <fresh.json> <source.v>` per source. Logs and ASTs in scope264/state471/defaults. All three inputs compared byte-for-byte with inventory H.

## QUAL-292 | Typed arrays, interface views and record assignment, 2026-12-17 UTC

C# only. Verified pushes d883b7a050780e684127013a41db65b9ff007e1a frontend and 4271dc37b7f0ec0aae860f5c740ed2bc635e98c6 VeloSim. Keep C++ and Rust ports deferred on [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58). Use the packed reader and C# two-state driver only for this inventory. Reports in verification/m10/csharp-{record-constants,interface-views,record-slices,packed-record,typed-arrays-292}.json. The 23 distinct matched focused recoveries are across successive builds. No full campaign includes them yet.

Two independent jobs were active at handoff. Preserve both. Use Ubuntu-24.04 and verify /tmp/m10dev1212 and each subdirectory before entering it. On Windows check CODEX_ARTIFACT_ROOT/VeloSim/m10-port222 and the individual pinned directories before reading logs.

1. Inventory H in cs2238h392 started 01:10:49 UTC, shell.pid 1399863, frozen QUAL-288 pinned392 and build386. Check campaign.log, exit, complete.utc, reconcile.log, drivers.jsonl, summary.json, baseline.json and Windows pinned392/gate.stderr. From its verified test_regress path run `sha256sum -c --quiet ../inputs.sha256 && python3 -B velosim_compare.py ../../cs2238g382 ../../cs2238h392` once complete. Publish JSON and TSV as for G. Confirm ID and hash vectors, compare the 165 rand|constr verdicts and phases, join the original 117 from csharp-recovery.json, investigate losses. G remains 853/2238 accepted, 808 with simulation. Never add focused recoveries.
2. Full compiler_csharp_packed on build399, PID 1544278 started 02:09:24 UTC, pinned398 with build398 reader. Check ct399.log, ct399.exit and ct399.done plus pinned398/ct399.err. In that build directory verify ct399.sha256, cli.sha256 and inputs.sha256. Prior build392 passed in 1725.38 s. Use fresh state472 and pinned399 or higher for new work. Do not reuse build399 for mutable development. After H reconciliation prepare one new full two-state inventory I on pinned398 and frozen build398 reader or later verified fixes.

Continue with declaration initializers and type-key precedence. t_struct_unpacked_init_param expects the omitted m_lo to retain P. t_struct_unpacked_init needs the 94-bit all-ones default. t_struct_pat uses int and byte type keys, then nested array replication. Inspect the actual packed graph and emitted stores against existing positive cases. Keep t_constraint_operators:105 unresolved under the original seed. QUAL-236 and csharp_wordcast.sv already isolate the signed/unsigned disagreement.

## QUAL-292 | Context-sized packed record assignments

Frontend d883b7a050780e684127013a41db65b9ff007e1a and VeloSim commit introducing verification/m10/csharp-packed-record.json. Two more original drivers recovered for packed record patterns. 13/15 accepted, including a rerun of the array slice driver with the updated reader. Full CTest build399 uses this checkpoint. Inventory H predates these changes. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-291 | Unpacked record slices and signed storage bounds

Frontend c02ca89ca0241cdff117e271b5fdee3ebffe7841 and VeloSim commit introducing verification/m10/csharp-record-slices.json. Pinned397 passed 243 units and 116 properties. t_array_in_struct recovered with 16 reached guards on build386. The strengthened recordslice probe exposed an independent negative-bound defect, fixed and tested in build398. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-290 | Interface header nets, modport paths and generated consumers

Frontend 1e4f3fdfd7c27c4ef32d9b681670b547dce29b5c and VeloSim commit introducing verification/m10/csharp-interface-views.json. 12/13 focused original drivers accepted with 10 gains against 394, including t_interface_gen2,3,4,8 and input_port_assign with their no-inline variants. Full packed CTest on QUAL-288 passed in 1725.38 s. H remains separately frozen. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-289 | Fixed array fields in constants and nested type aliases

Frontend 0687bea19cb434cd641663a5dcdfc7b88e5a80a6 and VeloSim commit introducing verification/m10/csharp-record-constants.json. QUAL-289 C# 30/31 original drivers accepted including all 17 t_lparam_dep_iface, with 95/95 observed guards. Full inventory H and packed 392 started earlier on QUAL-288. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-288 | Associative arrays and open contracts, 2026-12-17 UTC

C# only. Verified frontend 8a9ec669602a1bfec83ad4b8be7ec12268f5379d and VeloSim e436b1d3efb933c7fd0ce6b1fdc1bcaef176a60d. See verification/m10/csharp-associative-recheck.json and csharp-cast-mask.json. C++ and Rust parity remains on [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58#issuecomment-7791347367).

Inventory H is active. Check Ubuntu-24.04 /tmp/m10dev1212/cs2238h392 shell.pid 1399863 started 01:10:49 UTC, campaign.log, exit, complete.utc and reconcile.log. Check pinned392/gate.stderr under CODEX_ARTIFACT_ROOT/VeloSim/m10-port222. Keep the run isolated. From the checked H test_regress directory run `sha256sum -c ../inputs.sha256 && python3 -B velosim_compare.py ../../cs2238g382 ../../cs2238h392` on completion. Verify identities and hashes for all 2238, reconcile the 165 focus and 117 historical IDs, investigate losses, publish TSV and JSON as for G. Never add focused results. G at QUAL-280 has 853 accepts, 808 simulated. H uses pinned392 plus build386. Full packed CTest on build389 passed, predating QUAL-286 through 288. Use fresh state465 and pinned393 onward.

Next isolate the two operand contexts at t_constraint_operators:105 with signed and unsigned witnesses, retaining the original seed. Keep three legal source successes separate from the golden diagnostic contracts. Check t_interface_array_parameter_aggregate:36 and t_queue_slice:131 from the live source and packed graph. Preserve no-stop and split-class limitations.

## Inventory G | Frozen QUAL-280, 2026-12-17 UTC

Inventory G independently reconciled with F. 853 accepts, 808 simulated. See verification/m10/csharp-inventory-g.json and csharp-inventory-g.tsv. Current source is newer than this campaign.

## QUAL-288 | Context-size integral masks and check delayed interface outcomes

Frontend 8a9ec669602a1bfec83ad4b8be7ec12268f5379d and VeloSim commit introducing verification/m10/csharp-cast-mask.json. cs392castmask accepted all 17 including four previously failing nested interface drivers. Separate delayed checks passed and rejected a wrong expected value. No four-state run. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-287 | Inherit interface port headers and resolve concatenation widths

Frontend a951af8ad09d15a84be54e501f443e6cfe342d3a and VeloSim commit introducing verification/m10/csharp-inherited-interfaces.json. cs391ifwidth accepted 19/23 including the three new recoveries since cs389iftypes. Separate from the frozen gate. All 17 guards reached across t_interface_hierparam_bits and t_interface_param_dependency. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-286 | Check multidimensional override shape

Frontend 2151a25c95bdbd67078a2c747b5af767d8a09834 and VeloSim commit introducing verification/m10/csharp-row-binding.json. cs390rowbind accepted 13/13. Recovered t_interface_derived_type and separately tested nontrivial matrix values in csharp_rowbind.sv. No updates to frozen G. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-285 | Bind interface aliases through actual receivers

Frontend 9a89b98243ace656f90296305c8c2b6157471a55 and VeloSim commit introducing verification/m10/csharp-interface-types.json. All 24 original t_lparam_assign_iface drivers accepted in cs389iftypes (34/40 overall). Seven of the 24 have no stop sites. Full inventory G predates these changes. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-284 | Return fixed arrays by position

Frontend e3d80fa52844eb8a212d64684c577eb139e4eca6 and VeloSim commit introducing verification/m10/csharp-array-return.json. cs387return accepted 20/20, including all eight t_param_array drivers. Unchanged build386 with pinned387. These focused results are separate from frozen inventory G. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-283 | Typed string, wide and packed record parameters

Frontend c9c62454c3284b572d792cd71097e5327f258df6 and VeloSim commit introducing verification/m10/csharp-typed-params.json. cs386typed recovered t_param_array7. Seven of eight selected t_param_array through t_param_array8 drivers accepted. Investigate the remaining array-valued function in t_param_array5. G predates these changes. See the latest handoff for frozen inventory and CTest revisions. C# only. Port parity deferred under frontend issue 58.

## QUAL-282 | Instance-specific int array parameters

Frontend 5b636538655833a16cc5a4f0add7c398c2f8d129 and VeloSim commit introducing verification/m10/csharp-array-slots.json. cs385arrays recovered t_param_array2 and t_param_array8. G excludes both changes. Next handle typed text and packed struct array overrides. See QUAL-281 for the active run revisions and paths. C# only. Port parity deferred under frontend issue 58.

## QUAL-281 | Portless array constant functions

Use C# 89e2f30392c5107b0a0c58b4e8136b3896928aee and VeloSim commit introducing verification/m10/csharp-static-rows.json. Reader c51f957b3172386f0ea413471e0dae6840562fa5. No other frontend campaigns. Defer parity to [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58). Verify branch, Git status and live jobs before work. Use pinned384 and state453 or newer.

* Inventory G cs2238g382 PID 1230024 uses QUAL-280, pinned382. See below. Verify ../inputs.sha256 from its test_regress and reconcile.log, complete.utc, summary and stderr. Compare against F using python3 -B velosim_compare.py ../../cs2238f377 ../../cs2238g382. F has exit and summary but no complete.utc. Its independent reconciliation is documented under Inventory F. Do not add t_param_array3 to G.
* Full compiler_csharp_packed CTest PID 1246284 started 00:12:17 UTC in build383 with pinned383. Check ct383.log, .exit, .done, pinned383/ct383.err and verify inputs.sha256 cli.sha256 ct383.sha256 from build383.
* Next trace array parameter overrides through instance binding and specialization. Use t_param_array2 and t_param_array8 with passing t_param_array and t_param_array4 controls. Check declaration order and runtime indexing, then t_param_array7. Keep the seven original QUAL-239 contracts open and preserve the t_queue_slice discrepancy.

## QUAL-280 | Packed keys and function calls

Frozen inventory F is in d32cb0c. Inventory G cs2238g382 started 00:06:29 UTC on 17 December with frontend 4245e6316f105bc8f69315ed4fb49e491f3d8c5b and VeloSim reader c51f957b3172386f0ea413471e0dae6840562fa5 (pinned382/build380). Check PID 1230024, stderr, manifests, reconciliation and comparison with F before recording changes. QUAL-278 full packed CTest passed. Next investigate no-port array constant functions and comparison in t_param_array3. Use state452 and pinned383 or newer. C# only, two-state evidence, issue 58 for parity.

## QUAL-279 | C# arrays and records

Use frontend 566ec2700ef1055df3ffa14674a98e1e2a7aafcf (pinned381), build380 reader and the commit introducing verification/m10/csharp-fixed-patterns.json. Check cs2238f377 and build380/ct380.log before launching a new inventory. Investigate numeric keys on packed targets and side effects on keyed unpacked assignments. Preserve the seven open historical driver contracts and the t_queue_slice discrepancy. Other ports deferred to frontend issue 58.

## QUAL-275 | Array values and constant functions • 2026-12-16

Resume codex/m10-completion with C# f1055e201b83cb315e7ee4546229c20750f70128 and VeloSim 5ca1d9504aa71da1c7e35d8c5ca04efca7f4897c plus the evidence commit. Inspect git status and compare HEAD with the remote before changing either checkout. C# only. C++ and Rust frontend parity is tracked in velosim-frontend issue 58. These results are two-state. Read QUAL-270 through QUAL-275 and verification/m10/csharp-focused-270-275.json. The latest focused cs377fold passed all eight t_dynarray drivers, including the original fixed and dynamic function paths. The preceding cs376allocation passed all eight t_assoc drivers. Do not combine selections.

Two jobs are active under Ubuntu-24.04 /tmp/m10dev1212. Preserve all frozen inputs. Windows SDK 11.0.101 Release outputs use CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinnedNNN/net. Use new pinned378, build378 and scope264/state447 onward.

1. Inventory F cs2238f377 on QUAL-275 started 23:08:18 UTC PID 1063895. Check start.utc, shell.pid, campaign.log, exit, summary.json, drivers.jsonl, reconcile.log, complete.utc and pinned377/gate.stderr. Verify inputs.sha256 from test_regress. Uses the frozen build376 reader and runtime with pinned377 CLI. After complete.utc, from F/test_regress run python3 -B velosim_compare.py ../../cs2238e370 ../../cs2238f377. Compare all IDs, hashes, losses, status vectors and accepted rand|constr IDs. Update the inventory TSV and JSON using E as the baseline. Keep source flags, seeds and expected outputs unchanged.
2. build376/ct376.pid 1041689 started 22:57:26 UTC on QUAL-274. Check ct376.log, ct376.exit, ct376.done, pinned376/ct376.err and verify inputs.sha256, cli.sha256 and ct376.sha256. The snapshot predates badalloc and arrayfold. Both probes passed separately in QUAL-275. No other CTest until assessed.

The last finished full campaign is E, 836 accepted including 791 simulations. See csharp-inventory-e.json and .tsv. The seven original rand|constr exceptions under QUAL-239 remain open. Trace the nested size terms and state-dependent upper bound in t_randomize_method_types_unsup, then exercise feasibility with typed and wildcard class maps on the source of t_randomize_null_unsup. Separate successful execution of legal source from the upstream tests requiring Verilator-specific unsupported diagnostics. No substituted expected results. Keep the other five named contracts visible.

For the next container group, examine t_queue_arg and t_queue_unpacked. A selected record member currently becomes an unresolved hierarchical name and nested fixed typedefs fail before storage registration. Trace method inputs and returned values through the same type resolver. Include independent alias mutation checks, non-integral leaves and wide members. t_queue_slice:131 and missing t_queue_class guards remain open. Do not promote an isolated fix into the gate count.

## QUAL-269 | Live C# sequence queries • 2026-12-16

Resume codex/m10-completion with C# frontend 8653a9125e620495dff75d4fbdd9de86ead6007a and VeloSim 72b9229a675a4c63f11e741ffa4e4b970c55c5f6 plus the following evidence commit. Check git status, branches, remotes and newer work first. See verification/m10/csharp-live-queries.json. All 16 targeted original drivers passed in cs371queries. t_queue moved from failed elaboration in D to failed simulation at line 53 in QUAL-268 and now reaches all 101 identified guards. This is a focused result. The last completed 2,238-driver campaign is D with 816 framework acceptances and 772 accepted simulations.

Three isolated runs remain in Ubuntu-24.04 under /tmp/m10dev1212. Check the actual completion files first. Never update an active campaign. Windows artifacts live under CODEX_ARTIFACT_ROOT/VeloSim/m10-port222, with SDK 11.0.101 Release and pinnedNNN/net/bin/Vfe.Cli/release/vfe-cs.dll. Keep C# only and defer C++ and Rust producers via velosim-frontend issue 58. This campaign is two-state. Preserve four-state coverage separately.

1. cs2238e370 started 2026-12-16 22:04:32 UTC with shell PID 892742. The frozen pair is 2ab277db1d202b31e9be114908dfbe855eab7d5c / 4c22a1a24a997763f2cdce711c81a51d08c26b6e. It uses the unchanged build369 reader 8ae1bb032c5d32d4a3f6ef432aa36278f15d9beabd7cead090afc9a02d1c8cf2 with pinned370 Vfe.dll 5b31914b74f5ae8fdd72493bb28ce147b8c8bc036d35a5d4d942794b38c8f2f3 and predates the live query fix. Inspect start.utc, shell.pid, campaign.log, exit, summary.json, drivers.jsonl, reconcile.log, complete.utc and pinned370/gate.stderr. After completion use python3 -B velosim_compare.py ../../cs2238d362 ../../cs2238e370 from its test_regress. Require all 2238 IDs and hashes and review any lost simulations. Record first-run results like verification/m10/csharp-inventory-d.json and .tsv. Never add the later t_queue result to E.
2. build369/ct369.pid 886298 runs the complete QUAL-267 packed CTest, started 21:56:12 UTC. Check ct369.log, ct369.exit, ct369.done, pinned369/ct369.err and sha256sum -c --quiet ct369.sha256 in the build369 directory.
3. build371/ct371.pid 907004 launched 22:09:42 UTC for the latest frozen release. Inspect build.log, build.exit, build.done then ct371.start, ct371.log, ct371.exit, ct371.done and pinned371/ct371.err. The script runs cmake --build build --target velosim_csharp_uhdm -j 2 and then ctest -V -R '^compiler_csharp_packed$' --timeout 6800. Verify ct371.sha256, cli.sha256 and inputs.sha256. The earlier focused checks used the unchanged build369 reader. Next outputs pinned372, build372 and scope264/state440 onward.

Read QUAL-264..269 and verification/m10/csharp-focused-264-268.json. The 165 original rand|constr drivers in cs369full matched cs365full and D exactly, 158 accepted, 110/117 historical failures recovered. The seven remaining include incompatible source and diagnostic contracts under QUAL-239. Do not force fails, set VERILATOR, weaken diagnostics or change the seed. All eight original t_assoc* still passed in cs370rows.

Next work should separate frontend rejection from reader loss for typed nested sequence elements. Reproduce t_queue_array (fixed or associative outer queues), t_queue_assignment (typedef queue element and initialized jagged rows), t_foreach_array, t_dynarray_multid, t_dynarray_concat, t_queue_arg (class queue of string records) and t_queue_unpacked. Compare passing csharp_liverows.sv and t_dynarray_unpacked against these. Verify copying and resize behavior, independent storage, empty-row iteration and member identity. t_queue_slice now reaches a cross-capacity disagreement on line 131. Keep that failure. See QUAL-267 and verification/m10/queue-intervals.cpp. Retain the t_queue_class guard gap and verify print-only tests separately.

## QUAL-263 | C# typed arrays and class casts

Resume codex/m10-completion with frontend 829d9c8098dbf2037ed4afc9759c601da720902e and VeloSim ccceffcb1bfcf7c216f666db3c86b7dfb5bfbc46. Check both branches for newer work first. C# only. Defer C++ and Rust frontend work to [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58). The shared generator and runtime consume packed C# graphs. Preserve two-state execution for this inventory and separate four-state qualification.

Three jobs were running on 2026-12-16 at 21:09 UTC. Inspect their results before launching more tests. Keep existing inputs immutable. All are in Ubuntu-24.04 under /tmp/m10dev1212. The Windows artifact parent is CODEX_ARTIFACT_ROOT/VeloSim/m10-port222.

* cs2238d362 began 20:27 UTC on frozen QUAL-260 (c7939acf7c9ec8794a2d7abdbfdd3abfd46af20c, 1084cc627110e25119ccdee8be2e4264e1068438). This is inventory D with 2,238 original v5.050 simulator and simulator_st drivers, three workers. It predates QUAL-261 through 263. Check shell.pid, start.utc, campaign.log, exit, reconcile.log, complete.utc, drivers.jsonl and pinned362/gate.stderr. Verify all IDs and driver hashes against inventory C. Run the frozen comparator from its test_regress directory and write results to a fresh analysis directory. Never add later focused wins.
* build365/ct365 began 21:04:36 UTC on QUAL-263 with 169 listed probes. Check ct365.pid, ct365.log, ct365.exit and ct365.done plus pinned365/ct365.err. The earlier build363 full compiler_csharp_packed CTest passed 1/1 in 1296.54 seconds. The build364 pack was focused.
* cs365full began 21:06:03 UTC on QUAL-263 for 165 randomization drivers. Check runner.pid, start.utc, campaign.log, exit, complete.utc and pinned365/full365.err. Compare cs363full hashes, phase statuses and driver results with scope264/state425/cs363full.json and .ids. Do not retry for credit.

```bash
set -eu
r=/tmp/m10dev1212
for d in "$r" "$r/build365" "$r/cs365full" "$r/cs2238d362"; do test -d "$d" || exit 1; done
tail -n 5 "$r/build365/ct365.log"
for job in cs365full cs2238d362; do
  tail -n 4 "$r/$job/campaign.log"
  if test -f "$r/$job/complete.utc"; then cat "$r/$job/exit" "$r/$job/complete.utc"; fi
done
if test -f "$r/build365/ct365.done"; then
  (cd "$r/build365" && cat ct365.exit && sha256sum -c --quiet ct365.sha256)
fi
if test -s "$r/cs2238d362/complete.utc"; then
  test -d "$r/cs2238c353" && test -d "$r/cs2238d362/test_regress" || exit 1
  test -s "$r/cs2238d362/drivers.jsonl" || exit 1
  out=$(mktemp -d "$r/compareD.XXXXXXXX")
  test -d "$out" || exit 1
  (cd "$r/cs2238d362/test_regress" && python3 -B velosim_compare.py "$r/cs2238c353" "$r/cs2238d362") >"$out/delta.json"
fi
```

Next work is bounded queues in C#. Preserve scope264/state432/bounded.sv and its pre-fix evidence. The identical reference source is verification/m10/bounded-queue-probe.sv. This is a known failing probe outside the acceptance pack. This independent probe passed Verilator 5.050 with BOUNDED_BEHAVIOR_OK. C# rejected both declarations on lines 5 and 6. Begin new output at state433 and pinned366. Bind the inclusive upper bound in declaration scope, preserve it on the packed queue, and implement consistent truncation across insertion, growth and replacement. Evaluate rejected writes for side effects. Keep invalid bounds, nested shapes and aliasing as controls. Include t_queue_bounded, t_queue, t_queue_slice and t_typename. Then address variable slices, class handles in record returns, and t_param_array9 as described below. Revisit the unimplemented constant formatting in t_display_p_elab without changing conditional compilation.

Use .NET 11.0.101 Release and VFE_FUZZ_ITER=256. Follow the existing fresh extraction procedure with v5.050 revision 848d926ebd4addacacd294dc84e35d9d4ae8078c. Build only velosim_csharp_uhdm with clang++-19 and run ctest -V -R '^compiler_csharp_packed$' in a fresh build. See the exact case IDs, hashes, statuses and guard observations in verification/m10/csharp-{interface-arity,interface-slices,cast-domains,locator-results,null-casts}.json. Match each report to its own pair. See csharp-focused-259-263.json for cross-checks and failure groups.

## Start here | Frozen inventory C reconciled, QUAL-258 implementation ahead

Use the QUAL-258 revision pair and monitor the active packed check below. Inventory C finished and validated 2238/2238. It accepted 800 including 757 simulations. See csharp-inventory-c.json. The historical launch notes below are superseded. cs360full matched cs359full and cs348full at 158/165 accepted, 154 simulated. Prioritize the three regressions still failing on cs360loss. Inspect UhdmElaborator.InterfaceCalls.cs:55 and SyntaxNode.cs:137 for separator counting in t_interface_update. Verify a real two-input call and reject missing arguments. Inspect Types.cs:973 for selectOut part selection in t_inst_dearray_slice and t_inst_slice_part_select. Compare the previously passing whole-array and incompatible-range tests. Then resume the typed array work.

## QUAL-258 | C# typed associative arrays

Use frontend d6f933763fea7ebc365b4054711fc57c97d7cc28 with VeloSim 2e2ec1613f03aa32f3f4c17aee4441a2a255f1ec on codex/m10-completion. Keep C++ and Rust frontend parity deferred under [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58). Preserve original tests. See verification/m10/csharp-{wildcard-literals,enum-dictionaries,map-iterators,handle-maps,sparse-overlay}.json. All eight t_assoc* drivers and both adjacent deletion and file regressions pass in fresh focused tests. Keep the frozen inventory separate for gate accounting.

The complete packed CTest for QUAL-258 started Dec 16 at 20:07:28 UTC in Ubuntu-24.04 under /tmp/m10dev1212/build360. Inspect ct360.pid, ct360.start, ct360.log, ct360.exit and ct360.done before launching work. The Windows launcher logs are under CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned360/ct360.err and ct360.out. Preserve the harness and binaries until complete. The prior build359 packed test passed. New work can use state426 or later under scope264. Try t_cast_types and t_typename_min for the next group. Check expected conversions and failing branches, including the output of min on fixed, queue and sparse storage. For t_param_array9 the typedef pass precedes body parameters. Resolve bounds in declaration order, preserve the unpacked constant-function result through the parameter override, and test all elements in a downstream companion. Compilation alone cannot show that.

Run the Windows Release CLI and tests from pinned360/net/bin using SDK 11.0.101. Use VFE_FUZZ_ITER=256 with ClassConstraintTests. For native tests check directories first and use fresh snapshots rather than launching in an active output tree.

```bash
set -eu
r=/tmp/m10dev1212
test -d "$r" && test -d "$r/build360/build" || exit 1
cd "$r/build360/build"
test -f ../ct360.done && test -s ../ct360.exit || exit 1
cat ../ct360.exit
tail -15 ../ct360.log
```

To reproduce the focused compatibility checks use the existing pinned v5.050 adapter instructions with the C# CLI, build360/build/bin/velosim_csharp_uhdm and matching runtime headers. Use a new extraction and a new obj_velosim directory per selection. cs360typed used three workers with the following 17 IDs.

```text
t_assoc t_assoc2 t_assoc_compare t_assoc_enum t_assoc_method t_assoc_ref_type t_assoc_wildcard t_assoc_wildcard_method t_foreach_class t_foreach_delete t_sys_readmem t_sys_readmem_assoc t_sys_readmem_bad_end t_sys_readmem_bad_notfound t_sys_readmem_eof t_sys_writemem t_sys_writemem_b
```


## QUAL-253 | Inventory C active, focused C# work ahead of it

Use frontend 6fe138fcb963cff2b985c2982b4bf1ca128b8afc and VeloSim c0f65c21bc6b71e700e6c63db6c9e4ebea6c8ffe for new work. The focused build uses pinned354 under CODEX_ARTIFACT_ROOT/VeloSim/m10-port222 and the build348 reader in Ubuntu-24.04 under /tmp/m10dev1212. Verify directories first. Results, coverage and exact revision pairs are under verification/m10/csharp-{nested-interfaces,range-contract,delayed-companions}.json. Frontend parity is deferred to issue 58.

Inventory B completed and was reconciled in af6d641. C started Dec 16 18:55:45 UTC from ea0883ba8e4321a1210d2f43cbd18f5fcaca6630 and 3b4e0abc21dc4f033e29d68aa4c14486fc6bbdbb. This is the earlier QUAL-251 pair. Preserve the frozen cs2238c353 tree, including its launch script and all results. Never duplicate or patch an active campaign. Inspect shell.pid, start.utc, campaign.log, exit, summary.json, reconcile.log and complete.utc. Check pinned353/gate.stderr on Windows if interrupted. The script owns result generation and validation. A nonzero driver exit can be an ordinary test failure. Verify the actual records. After completion use a new destination outside both campaigns.

```bash
set -eu
r=/tmp/m10dev1212
test -d "$r" && test -d "$r/cs2238b346" && test -d "$r/cs2238c353/test_regress" || exit 1
cd "$r/cs2238c353/test_regress"
test -f ../complete.utc && test -s ../reconcile.log || exit 1
out=$(mktemp -d "$r/compare-b-c.XXXXXX")
test -d "$out"
python3 -B velosim_compare.py "$r/cs2238b346" "$r/cs2238c353" >"$out/delta.json"
```

Reconcile all 2,238 original IDs and driver hashes, component hashes, simulation vs driver-only outcomes and the 165 rand|constr statuses. Record losses and gains without retries. The previous 117-failure cohort remains 110 recovered and seven open. Recheck the typed associative failures separately against passing sparse and string-key controls. Inspect t_param_array9 and its passing neighbors for parameter scope and constant array return support. Never replace an unresolved constant with zero. Check independent work in fresh scratch directories while C runs.

cs355ranges accepted all 32 selected simulations. The 12 early finishes reached none of their checks. Separate deadline-driven companions passed 12/12 and detected 12/12 wrong expectations. The ordinary clock host failed to advance those no-clock companion models. Preserve the original schedules and treat this as a contract boundary. See scope264/state418 for replay coverage and state419 and state420 for the clock and deadline experiments.

## QUAL-246 | C# route, generator ahead of inventory B

C# fc97e77 and VeloSim b2faa4e. The generator change fixes t_array_rev for both the procedural assignment and continuous input port. Use the new build347 reader with pinned346 for independent focused work. The full inventory B below uses the preceding reader. Preserve it, including its t_array_rev failure. Do not overlay focused improvements. QUAL-246 accepted 13 of 43 original drivers in 94 seconds with 29 failures and one upstream skip. See verification/m10/csharp-positional-copy.json.

Next inspect t_array_method and t_dynarray_method against passing neighbors. In t_array_method the C# output contains std::sort for the bare method but omits the comparator call before the line 29 check. Trace Parser.Expressions.cs WithKeyword through ArrayOrRandomizeMethodExpressionSyntax, LowerExpr and statement lowering to the existing reader handling for sort and rsort. Check named and implicit iterators and distinguish unsupported predicates from the empty operation. Compare scope and prefix identity to the C++ source without changing that port. Do not count the seven open randomization contracts as fixed.

## QUAL-245 | Active C# inventory B

C# frontend fc97e77 and VeloSim 2bb037b. The verified focused run cs346arrays covered 19 original drivers in 62 seconds. Six accepted including t_unpacked_init and t_array_index_increment. Thirteen failed. The 165-driver recovery history below ends at QUAL-244. Do not project targeted results onto the 2,238.

Inventory B started 2026-12-16 17:42:08 UTC in Ubuntu-24.04 with its own frozen compiler inputs under /tmp/m10dev1212/cs2238b346. No duplicate launch, no writes there. In Bash check the directories before reading. The launch script owns exit, summary, ledger and final validation. When complete, compare with inventory A from the same upstream pin.

```bash
root=/tmp/m10dev1212
a="$root/cs2238a343"
b="$root/cs2238b346"
test -d "$a/test_regress" && test -d "$b/test_regress" || exit 2
cd "$b/test_regress" || exit 2
tail -5 ../campaign.log
test -s ../complete.utc && grep -qx "2238 rows validated" ../reconcile.log || exit 3
cat ../exit ../summary.json
python3 -B velosim_compare.py "$a" "$b"
```

For a launcher failure check gate.stderr in VeloSim/m10-port222/pinned346 under CODEX_ARTIFACT_ROOT. See verification/m10/csharp-snapshot-b.json and csharp-fixed-init.json. Check both gains and losses against their actual source contracts. Prioritize t_array_rev line 33 and compare whole-array assignment with port binding before expanding component lookup and class specialization. Keep the seven blocked original randomization contracts and parity issue 58 separate.

## QUAL-244 | C# only

Pair e91f716 and 2465281. Fresh cs345full 158/165 in 622 s, 7 failures, 0 gains, zero losses. See verification/m10/csharp-map-defaults.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Three of eight original associative drivers now pass in a separate group. Verilator differs on missing-key reads. Seven unresolved contracts as in QUAL-239. No retry credit. Follow QUAL-168, QUAL-177/178 and QUAL-244. Next Verify static unpacked declaration initialization and investigate positional array copies. Prioritize unresolved member and hierarchy families without altering the seven open contracts. See inventory A below for the preceding full C# diagnostic. No other frontend campaigns.

## QUAL-243 | C# only

Pair 17b48f7 and cb67491. Fresh cs344full 158/165 in 594 s, 7 failures, 0 gains, zero losses. See verification/m10/csharp-typed-maps.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Two of eight original associative drivers now pass in a separate group. A stronger test caught an incorrect postincrement missed by the t_assoc2 finish contract. Seven unresolved contracts as in QUAL-239. No retry credit. Follow QUAL-168, QUAL-177/178 and QUAL-243. Next Complete associative aliases and defaults, then investigate fixed unpacked declaration initialization and hierarchical member resolution. Retain all seven open rand|constr contracts. See inventory A below for the preceding full C# diagnostic. No other frontend campaigns.

## C# inventory A completed after QUAL-242

cs2238a343 has finished and reconciled. See verification/m10/csharp-inventory-a.{json,tsv} and the inventory section of m10-qualification.md. The baseline is 760 accepted out of 2,238, including 715 simulations. It predates subsequent focused changes. Keep original contracts and two-state diagnostic results separate from qualification credit. No other frontend campaigns. See [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58) for parity.

## QUAL-242 | C# only

Pair 72a2eff and 14d6074. Fresh cs343full 158/165 in 500 s, 7 failures, 0 gains, zero losses. See verification/m10/csharp-live-receivers.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The live graph oracle agreed on 32,768 combinations. Supplemental register checks caught two injected errors that the original startup blocks missed. Seven unresolved contracts as in QUAL-239. No retry credit. Follow QUAL-168, QUAL-177/178 and QUAL-242. Next Measure the full original 2,238-driver inventory on the C# route and group failures by unsupported contract, elaboration, generation, compilation and runtime. Check passing neighbors for unobserved state before choosing the next feature family. Keep the original seven contracts and the original seed. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-241 | C# only

Pair e65609d and a7cc308. Fresh cs342full 158/165 in 501 s, 7 failures, 0 gains, zero losses. See verification/m10/csharp-row-state.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The original t_randomize_method_types_unsup source returned success twice in supplemental execution. Its error golden stays unresolved. The row oracle checked 17,920 combinations and the nested oracle observed all 281 legal tuples in 16,384 draws. No retry credit. Follow QUAL-168, QUAL-177/178 and QUAL-241. Next Audit the remaining unverified passing randomization examples with independent checks of storage and bindings. Investigate unallocated versus live recursive graph edges and state-dependent bounds across object aliases. Preserve the seven unresolved upstream contracts and the original seed. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-240 | C# only

Pair 5efee45 and 700c165. Fresh cs341cfull 158/165 in 504 s, 7 failures, 0 gains, zero losses. See verification/m10/csharp-wildcard-state.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Corrected two historical false positives in t_math_real_random and t_randomize_real. The original t_randomize_null_unsup source now builds, with six observed check-only calls in supplemental execution. Its incompatible driver contract stays open along with the other six cases. No retry credit. Follow QUAL-168, QUAL-177/178 and QUAL-240. Next investigate ragged dynamic-array row bounds, state-dependent predicates and cross-object comparisons in t_randomize_method_types_unsup. Preserve the negative goldens and all seven open driver contracts. Continue auditing baseline passes for missing predicates. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-239 | C# only

Pair 19701cd and 98faf0c. Fresh cs340full 158/165 in 501 s, 7 failures, 1 gains, zero losses. See verification/m10/csharp-protected-identifiers.json. Of those, 154 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The protected warning driver executed and matched ten diagnostics exactly. See QUAL-239 for the seven remaining cases. No retry credit. Follow QUAL-168, QUAL-177/178 and QUAL-239. Next Investigate remaining C# wildcard-key storage and recursive randomize(null) feasibility independently of the four contradictory golden contracts. Preserve seven open failures and the full gate. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-238 | C# only

Pair 3bb3955 and 2ea0365. Fresh cs339full 157/165 in 497 s, 8 failures, 1 gains, zero losses. See verification/m10/csharp-record-columns.json. Of those, 153 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The complex struct driver passed. Its original replay covered 38/40 guards. Separate populated copies reached the remaining two and both corruptions stopped as expected. No retry credit. Follow QUAL-168, QUAL-177/178 and QUAL-238. Next Implement identifier protection across C# packed output and generated model for the remaining protected-diagnostic driver. Preserve source privacy, runtime message literals, provenance, golden matching and negative contracts. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-237 | C# only

Pair 03125a2 and 0c5ab9d. Fresh cs338full 156/165 in 509 s, 9 failures, 0 gains, zero losses. See verification/m10/csharp-retained-handles.json. Of those, 152 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The handle probe reached 384 member checks. The upstream Foo >= int comparison remains a failure. No retry credit. Follow QUAL-168, QUAL-177/178 and QUAL-237. Next Qualify struct member arrays and multi-container record projections with populated and empty dynamic storage. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-236 | C# only

Pair c7ac3f3 and 296f170. Fresh cs337full 156/165 in 502 s, 9 failures, 0 gains, zero losses. See verification/m10/csharp-word-predicates.json. Of those, 152 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. The separate 257-run operator experiment reproduced seven line 105 stops. No retry credit. Follow QUAL-168, QUAL-177/178 and QUAL-236. Next Preserve container storage identity and size/member restrictions in dynamic handle arrays. Keep the upstream invalid handle comparison visible. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-235 | C# only

Pair 031741c and bac7ef7. Fresh cs336full 156/165 in 506 s, 9 failures, 1 gains, zero losses. See verification/m10/csharp-aggregate-arrays.json. Of those, 152 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Separate instrumented replay reached 18/18 guards. Follow QUAL-168, QUAL-177/178 and QUAL-235. Next Resolve coupled scalar word predicates and review remaining unsupported diagnostic contracts. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-234 | C# only

Pair b4c3c1f and 76ce3cd. Fresh cs335full 155/165 in 515 s, 10 failures, 1 gains, zero losses. See verification/m10/csharp-element-order.json. Of those, 151 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Separate instrumented replay reached 5/5 guards. Follow QUAL-168, QUAL-177/178 and QUAL-234. Next Extend typed associative storage to multidimensional string keys. Verify full sparse traversal and keep unsupported partial lookups explicit. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-233 | C# only

Pair 189f5f2 and 2fda5c6. Fresh cs334bfull 154/165 in 501 s, 11 failures, 1 gains, zero losses. See verification/m10/csharp-guard-trees.json. Of those, 150 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Separate instrumented replay reached 35/35 guards. Follow QUAL-168, QUAL-177/178 and QUAL-233. Next Resolve array element and struct member solve-before ordering, including the selected fixed array and scalar dependency. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-232 | C# only

Pair 43e3815 and 91de114. Fresh cs333full 153/165 in 496 s, 12 failures, 1 gains, zero losses. See verification/m10/csharp-row-domains.json. Of those, 149 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Separate instrumented replay reached 15/15 guards. Follow QUAL-168, QUAL-177/178 and QUAL-232. Next Resolve guarded implications with inline selectors, including disable soft on a child property. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-231 | C# only

Pair 6691468 and 8681c85. Fresh cs332full 152/165 in 495 s, 13 failures, 1 gains, zero losses. See verification/m10/csharp-packed-sets.json. Of those, 148 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Separate instrumented replay reached 5/5 guards. Follow QUAL-168, QUAL-177/178 and QUAL-231. Next Bind mixed queue, dynamic and fixed dimensions with affine constraints and live per-row iteration bounds. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-230 | C# only

Pair b20261e and 108b80f. Fresh cs331full 151/165 in 514 s, 14 failures, 1 gains, zero losses. See verification/m10/csharp-reduction-limit.json. Of those, 147 ran simulations, 1 compiled only, 2 were positive lint only and 1 verified a required compile failure against the golden output. Follow QUAL-168, QUAL-177/178 and QUAL-230. Next Investigate forward-declared class constraints and wide random fields, including t_randomize_method_constraints. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-229 | C# only

Pair 15f050c and 0d45a19. Fresh cs330full 150/165 in 535 s, 15 failures, 1 gains, zero losses. See verification/m10/csharp-random-stream.json. Of those, 147 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 6/6 guards. Follow QUAL-168, QUAL-177/178 and QUAL-229. Next Trace reduction size-limit diagnostics through the C# frontend and upstream expected-failure oracle. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-228 | C# only

Pair 15f050c and ec9ec1c. Fresh cs329full 149/165 in 515 s, 16 failures, 1 gains, zero losses. See verification/m10/csharp-fixed-grids.json. Of those, 146 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 8/8 guards. Follow QUAL-168, QUAL-177/178 and QUAL-228. Next Generate inspectable, compiled initial-process code and preserve the RNG stream for truncated random concatenations. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-227 | C# only

Pair e072979 and fc3d238. Fresh cs328full 148/165 in 483 s, 17 failures, 1 gains, zero losses. See verification/m10/csharp-queue-growth.json. Of those, 145 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 21/21 guards. Follow QUAL-168, QUAL-177/178 and QUAL-227. Next Qualify additional rank-two array expressions and inspect generated startup code for random concatenations. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-226 | C# only

Pair a21b3f4 and 2cd91f2. Fresh cs327full 147/165 in 474 s, 18 failures, 1 gains, zero losses. See verification/m10/csharp-equality-choice.json. Of those, 144 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 21/21 guards. Follow QUAL-168, QUAL-177/178 and QUAL-226. Next Qualify queue-of-queue axes, coupled size lower bounds and transactional growth of class-handle arrays. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-225 | C# only

Pair 4705375 and b8bd7aa. Fresh cs326full 146/165 in 468 s, 19 failures, 2 gains, zero losses. See verification/m10/csharp-sequence-exits.json. Of those, 143 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 8/8 guards. Follow QUAL-168, QUAL-177/178 and QUAL-225. Next Qualify equality choices with inherited constraint_mode and a nested child reached through a base handle. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-224 | C# only

Pair f87778f and 550de66. Fresh cs325full 144/165 in 454 s, 21 failures, 2 gains, zero losses. See verification/m10/csharp-distributions.json. Of those, 141 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 36/36 guards. Follow QUAL-168, QUAL-177/178 and QUAL-224. Next Qualify randsequence tail calls and whole-sequence break separately from production return. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-223 | C# only

Pair 5c8d43d and 959c485. Fresh cs324full 142/165 in 461 s, 23 failures, 2 gains, zero losses. See verification/m10/csharp-dispatch.json. Of those, 139 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 38/38 guards. Follow QUAL-168, QUAL-177/178 and QUAL-223. Next Qualify guarded scalar and foreach distribution tables and independent hard bounds. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-222 | C# only

Pair 6abd662 and d08b6a1. Fresh cs323full 140/165 in 454 s, 25 failures, 2 gains, zero losses. See verification/m10/csharp-reductions.json. Of those, 137 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 55/55 guards. Follow QUAL-168, QUAL-177/178 and QUAL-222. Next Qualify object draws and field modes across empty virtual bases and dynamic descendants. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-221 | C# only

Pair 37209d4 and 6a40f4f. Fresh cs322full 138/165 in 431 s, 27 failures, 2 gains, zero losses. See verification/m10/csharp-previous.json. Of those, 135 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 8/8 guards. Follow QUAL-168, QUAL-177/178 and QUAL-221. Next Qualify required class value parameters, method-local dimensions and large cyclic domains. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-220 | C# only

Pair ee211a7 and 2337d77. Fresh cs321full 136/165 in 447 s, 29 failures, 2 gains, zero losses. See verification/m10/csharp-objectpins.json. Of those, 133 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 12/12 guards. Follow QUAL-168, QUAL-177/178 and QUAL-220. Next Qualify fixed array predecessor equalities, source-parameter bounds and staged child arrays. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-219 | C# only

Pair 0f0f7a3 and b20d236. Fresh cs320full 134/165 in 425 s, 31 failures, 2 gains, zero losses. See verification/m10/csharp-shiftlimit.json. Of those, 131 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 15/15 guards. Follow QUAL-168, QUAL-177/178 and QUAL-219. Next Resolve soft priorities across nested objects, including conditional bit propagation and inherited member ranges. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-218 | C# only

Pair b4a2be9 and 977de7c. Fresh cs319full 132/165 in 429 s, 33 failures, 2 gains, zero losses. See verification/m10/csharp-objectarray.json. Of those, 129 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 16/16 guards. Follow QUAL-168, QUAL-177/178 and QUAL-218. Next Model dynamic shift bounds and sibling random handles with alias-safe rollback and frozen fields. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-217 | C# only

Pair 553b679 and a870c12. Fresh cs318full 130/165 in 407 s, 35 failures, 1 gains, zero losses. See verification/m10/csharp-wholeunique.json. Of those, 127 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 1/1 guards. Follow QUAL-168, QUAL-177/178 and QUAL-217. Next Resolve array-of-object selectors and foreach ordering, including frozen fields, aliasing and strict index relationships. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-216 | C# only

Pair 762d5e4 and b86c1c5. Fresh cs317full 129/165 in 488 s, 36 failures, 2 gains, zero losses. See verification/m10/csharp-members.json. Of those, 126 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 13/13 guards. Follow QUAL-168, QUAL-177/178 and QUAL-216. Next Extend structured domains to arrays with member solve edges, keeping their static index and iterator binding. Verify all fields rather than only the upstream checks. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-215 | C# only

Pair c6297fc and 15085a2. Fresh cs316full 127/165 in 438 s, 38 failures, 1 gains, zero losses. See verification/m10/csharp-chain.json. Of those, 124 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 13/13 guards. Follow QUAL-168, QUAL-177/178 and QUAL-215. Next Share typed bounded-domain handling with aggregate and array members. Prioritize array solve targets and member masks. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-214 | C# only

Pair b84a713 and 4ecae90. Fresh cs315full 126/165 in 424 s, 39 failures, 1 gains, zero losses. See verification/m10/csharp-mixedgraph.json. Of those, 123 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 1/1 guards. Follow QUAL-168, QUAL-177/178 and QUAL-214. Next Extend the existing ordered factors to finite solve-before domains with conditional ranges. Test selector probabilities independently. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-213 | C# only

Pair bfb50f0 and 3be4250. Fresh cs314full 125/165 in 412 s, 40 failures, 1 gains, zero losses. See verification/m10/csharp-powers.json. Of those, 122 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 6/6 guards. Follow QUAL-168, QUAL-177/178 and QUAL-213. Next Combine bounded membership with nested class graph ordering. Check the actual values independently of the upstream finish marker. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-212 | C# only

Pair 7dc0074 and 03104ba. Fresh cs313full 124/165 in 406 s, 41 failures, 2 gains, zero losses. See verification/m10/csharp-guardedpin.json. Of those, 121 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 8/8 guards. Follow QUAL-168, QUAL-177/178 and QUAL-212. Next Verify bounded integer power relations and their inverse when a field is frozen. Keep reviewing array and struct constraints as a group. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-211 | C# only

Pair 340e464 and 54a1a23. Fresh cs312full 122/165 in 511 s, 43 failures, 2 gains, zero losses. See verification/m10/csharp-forkstate.json. Of those, 119 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 4/4 guards. Follow QUAL-168, QUAL-177/178 and QUAL-211. Next Resolve guarded constraints on scalar values and live state. Preserve distinct compilation, lint and simulation counts. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-210 | C# only

Pair cc0150f and dc816b3. Fresh cs311full 120/165 in 459 s, 45 failures, 3 gains, zero losses. See verification/m10/csharp-sharedmode.json. Of those, 117 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 84/84 guards. Follow QUAL-168, QUAL-177/178 and QUAL-210. Next Verify process identities, child RNG binding and delayed start of detached weighted branches. Keep original compile-only, lint and simulation contracts separate. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-209 | C# only

Pair c569984 and 48d7221. Fresh cs310full 117/165 in 465 s, 48 failures, 4 gains, one loss. t_randomize regressed at 66:9 with RAND_ORDERED mixed constraint contracts. The explicit empty rule must use the surrounding ordered distribution representation. This is an intermediate failed checkpoint. See verification/m10/csharp-prototypes.json. Of those, 114 ran simulations, 1 compiled only and 2 were positive lint only. Separate replays reached 5/5 guards in the two guarded drivers. See the report for the unguarded construction and compile-only checks. Follow QUAL-168, QUAL-177/178 and QUAL-209. Next Restore ordered empty conjunctions before promoting this change. Then qualify static field and constraint modes. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-208 | C# only

Pair c47db2a and a8eb83c. Fresh cs309full 114/165 in 440 s, 51 failures, 1 gains, zero losses. See verification/m10/csharp-resetx.json. Of those, 112 ran simulations and 2 were positive lint only. Five seeded executions reproduced the five original bit strings in a separate run. The Python driver checks variability. This case has no SV failure guards. Follow QUAL-168, QUAL-177/178 and QUAL-208. Next Resolve inherited pure constraint prototypes, reject unimplemented concrete classes and exercise dispatch through base handles. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-207 | C# only

Pair d0614ea and c9091d4. Fresh cs308full 113/165 in 394 s, 52 failures, 1 gains, zero losses. See verification/m10/csharp-quotient.json. Of those, 111 ran simulations and 2 were positive lint only. Separate replays reached 5/5 guards. Follow QUAL-168, QUAL-177/178 and QUAL-207. Next Exercise +verilator+rand+reset and seed controls with explicit X declarations and five independent executions per driver. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-206 | C# only

Pair c574fce and 3c35995. Fresh cs307full 112/165 in 355 s, 53 failures, 2 gains, zero losses. See verification/m10/csharp-selections.json. Of those, 110 ran simulations and 2 were positive lint only. Separate replays reached 7/7 guards. Follow QUAL-168, QUAL-177/178 and QUAL-206. Next Resolve inherited quotient sizes, conditional elements and products of queue indices independently of storage width. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-205 | C# only

Pair 00d9add and 79acf40. Fresh cs306full 110/165 in 359 s, 55 failures, 1 gains, zero losses. See verification/m10/csharp-statecheck.json. Of those, 108 ran simulations and 2 were positive lint only. Separate replays reached 50/50 guards. Follow QUAL-168, QUAL-177/178 and QUAL-205. Next Implement explicit all-different groups on selected fixed array elements independently of weighted ordering. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-204 | C# only

Pair 126d4ec and e7cf753. Fresh cs305full 109/165 in 346 s, 56 failures, 2 gains, zero losses. See verification/m10/csharp-lint.json. Of those passes, 107 ran simulations and 2 were positive lint only. Separate simulations reached 2/2 guards in the lint models. Follow QUAL-168, QUAL-177/178 and QUAL-204. Next Add state-only validation of declared class predicates for randomize(null), without advancing cyclic state, including hooks and mixed-width behavior. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-203 | C# only

Pair 7d1bfdc and af36f0d. Fresh cs304full 107/165 in 367 s, 58 failures, 1 gains, zero losses. See verification/m10/csharp-forwarded.json. Separate replays reached 2/2 guards. Follow QUAL-168, QUAL-177/178 and QUAL-203. Next Handle genuine lint-only contracts separately from simulation and recognize the unconstrained empty scope tuple. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-202 | C# only

Pair 1c960ff and 528ea5a. Fresh cs303full 106/165 in 358 s, 59 failures, 3 gains, zero losses. See verification/m10/csharp-typebase.json. Separate replays reached 6/6 guards in one driver. Two drivers have no failure guards. Separate generated copies of each exercised 65,536 distinct cyclic values. Follow QUAL-168, QUAL-177/178 and QUAL-202. Next Preserve both type and width during method-local specialization, with explicit caller input capture. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-201 | C# only

Pair 0da1a9a and b35dd5f. Fresh cs302full 103/165 in 340 s, 62 failures, 2 gains, zero losses. See verification/m10/csharp-functions.json. Separate replays reached 11/11 guards. Follow QUAL-168, QUAL-177/178 and QUAL-201. Next Specialize package and compilation-unit class bases and support independent single-field cyclic draws. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-200 | C# only

Pair 088f894 and cd9f828. Fresh cs301full 101/165 in 342 s, 64 failures, 1 gains, zero losses. See verification/m10/csharp-scopeset.json. Separate replays reached 4/4 guards. Follow QUAL-168, QUAL-177/178 and QUAL-200. Next Preserve input-first dependencies for pure constraint methods returning an argument or its bitwise mask. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-199 | C# only

Pair 986cb13 and a7ba9e2. Fresh cs300full 100/165 in 347 s, 65 failures, 4 gains, zero losses. See verification/m10/csharp-seeds.json. Separate replays reached 15/15 guards. Follow QUAL-168, QUAL-177/178 and QUAL-199. Next Prioritize repeated constraint declaration and type-specialization failures, including inherited and cross-object domains. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-198 | C# only

Pair 986cb13 and 1867373. Fresh cs299full 96/165 in 366 s, 69 failures, 3 gains, zero losses. See verification/m10/csharp-process.json. Separate replays reached 23/23 guards. Follow QUAL-168, QUAL-177/178 and QUAL-198. Next Support the self-driven binary schedule via both original flag channels and preserve seed updates when discarding random results. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-197 | C# only

Pair 5357aa4 and 361b9ac. Fresh cs298full 93/165 in 317 s, 72 failures, 2 gains, zero losses. See verification/m10/csharp-bits.json. Separate replays reached 25/25 guards. Follow QUAL-168, QUAL-177/178 and QUAL-197. Next Qualify process handles, seeded urandom, shallow copies and process-local object seeds. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-196 | C# only

Pair f69712b and 7995cd5. Fresh cs297full 91/165 in 307 s, 74 failures, 3 gains, zero losses. See verification/m10/csharp-methods.json. Separate replays reached 5/5 guards. Follow QUAL-168, QUAL-177/178 and QUAL-196. Next Lower side-effect-free bit counting predicates and check small dense domains and sparse one-hot draws. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-195 | C# only

Pair 746aa50 and d6a083b. Fresh cs296full 88/165 in 314 s, 77 failures, 2 gains, zero losses. See verification/m10/csharp-graphstate.json. Separate replays reached 28/28 guards. Follow QUAL-168, QUAL-177/178 and QUAL-195. Next Resolve implicit random built-ins consistently across type probes and bind scoped static declarations by identity. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-194 | C# only

Pair 746aa50 and 3a13288. Fresh cs295full 86/165 in 297 s, 79 failures, 2 gains, zero losses. See verification/m10/csharp-soft.json. Separate replays reached 14/14 guards. Follow QUAL-168, QUAL-177/178 and QUAL-194. Next Bind signed state through non-random handles and coordinate independent array sizes with graph draws. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-193 | C# only

Pair 9bf826b and 43f6845. Fresh cs294full 84/165 in 297 s, 81 failures, 2 gains, zero losses. See verification/m10/csharp-scope-each.json. Separate replays reached 20/20 guards. Follow QUAL-168, QUAL-177/178 and QUAL-193. Next Resolve independent soft constraints by retaining compatible higher-priority predicates. Keep cross-object and dependent cases explicit. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-192 | C# only

Pair 8718009 and bee56b5. Fresh cs293full 82/165 in 348 s, 83 failures, 2 gains, zero losses. See verification/m10/csharp-modes.json. Separate replays reached 34/34 guards. Follow QUAL-168, QUAL-177/178 and QUAL-192. Next Bind foreach element constraints on std::randomize queues and dynamic arrays. Test empty and unsatisfiable domains. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-191 | C# only

Pair 8718009 and ef96698. Fresh cs292full 80/165 in 327 s, 85 failures, 2 gains, zero losses. See verification/m10/csharp-cyclic.json. Separate replays reached 20/20 guards. Follow QUAL-168, QUAL-177/178 and QUAL-191. Next Support named constraint_mode settings at construction and between draws. Verify per-instance state and cycle invalidation. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-190 | C# only

Pair e414740 and 4bffe51. Fresh cs291full 78/165 in 340 s, 87 failures, 2 gains, zero losses. See verification/m10/csharp-nested.json. Separate replays reached 36/36 guards. Follow QUAL-168, QUAL-177/178 and QUAL-190. Next Preserve ordered enum predicates and implement bounded cyclic draws over disjoint intervals. Exercise the separate constraint_mode gap. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-189 | C# only

Pair e414740 and afe1bf9. Fresh cs290corrected 76/165 in 304 s, 89 failures, 2 gains, zero losses. See verification/m10/csharp-callbacks.json. Separate replays reached 33/33 guards. Follow QUAL-168, QUAL-177/178 and QUAL-189. Next Enable checked draw and callback traversal through independent random child chains, including nested enums. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-188 | C# only

Pair 05ceafc and c9f9fc6. Fresh cs289full 74/165 in 276 s, 91 failures, 1 gains, zero losses. See verification/m10/csharp-nulldraw.json. Separate replays reached 3/3 guards. Follow QUAL-168, QUAL-177/178 and QUAL-188. Next Resolve typed based literals and enum identity, then check virtual callback dispatch through base handles. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-187 | C# only

Pair 05ceafc and 139d2ba. Fresh cs288full 73/165 in 324 s, 92 failures, 2 gains, zero losses. See verification/m10/csharp-joins.json. Separate replays reached 42/42 guards. Follow QUAL-168, QUAL-177/178 and QUAL-187. Next Check built-in null receiver draws through the C# reader while retaining errors for ordinary methods. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-186 | C# only

Pair b587595 and 3732461. Fresh cs287full 71/165 in 286 s, 94 failures, 2 gains, zero losses. See verification/m10/csharp-choices.json. Separate replays reached 17/17 guards. Follow QUAL-168, QUAL-177/178 and QUAL-186. Next Support finite production dispatch, local return, weighted action blocks and ordered interleavings. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-185 | C# only

Pair 558e1d1 and d663ff2. Fresh cs286full 69/165 in 438 s, 96 failures, 2 gains, zero losses. See verification/m10/csharp-sets.json. Separate replays reached 21/21 guards. Follow QUAL-168, QUAL-177/178 and QUAL-185. Next Recover weighted case execution and finite randsequence argument bindings and check constant evaluation. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-184 | C# only

Pair c384fd9 and 34bb988. Fresh cs285full 67/165 in 353 s, 98 failures, 3 gains, zero losses. See verification/m10/csharp-state.json. Separate replays reached 12/12 guards. Follow QUAL-168, QUAL-177/178 and QUAL-184. Next Preserve package container typedefs and emit sequence membership through the C# graph. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-183 | C# only

Pair d4b398e and f6c2ab4. Fresh cs284full 64/165 in 481 s, 101 failures, 2 gains, zero losses. See verification/m10/csharp-handles.json. Separate replays reached 8/8 guards. Follow QUAL-168, QUAL-177/178 and QUAL-183. Next Preserve string storage for random state and lower bare procedure calls, then check seeded reproducibility. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-182 | C# only

Pair 28a0548 and c197fe7. Fresh cs283full 62/165 in 588 s, 103 failures, 4 gains, zero losses. See verification/m10/csharp-iterator.json. Separate replays reached 69/69 guards. Follow QUAL-168, QUAL-177/178 and QUAL-182. Next Preserve singleton queue construction, handle identity and class typedef array extents. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-181 | C# only

Pair c2f9ceb and a492deb. See verification/m10/csharp-entries.json. Fresh cs282full 58/165, 107 remain. Compare against cs281full. Replay reach282 hit 22/24 guards and the other two were checked separately. Follow QUAL-168, QUAL-177/178 and QUAL-181. Next lower typed iterator projections for array reductions. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-180 | C# only

Pair 791a6b0 and ace0940. See verification/m10/csharp-widemap.json. Fresh cs281full 57/165, 108 remain. Compare against cs280full. Replay reach281 hit 12 guards. Follow QUAL-168, QUAL-177/178 and QUAL-180. Next t_constraint_assoc_arr_basic with mixed indices, keyed patterns and arithmetic. Full 2,238 gate outstanding. No other frontend campaigns.

## QUAL-179 | C# only

Pair 44ceb35 and 5cd67a8. Read verification/m10/csharp-associative.json. Fresh cs280full 56/165 in 260 s, eight gains over cs279fixed, no regressions. Replays reach280early and reach280late hit 52 guards. Follow QUAL-168 and QUAL-177/178 for reproduction. Tackle typed wide map key constraints and nested selections next, keeping partial keys distinct from element selects. The full 2,238 gate remains outstanding. No other frontend campaigns.

## QUAL-178 | C# only

Start with frontend 934f897 and VeloSim 7e1a4dc. See verification/m10/csharp-sequences.json and QUAL-168, 170, 177 and 178. 48/165 focused C# driver passes. No 2,238-driver rerun. Keep t_constraint_assoc_arr_others rejected until packed key identity, sparse writes, traversal and randomized values work together. Check original keys survive in generated storage and verify unrelated keys remain absent. Preserve tests for genuine singletons. Keep the two-state and four-state results distinct and update [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58) for parity.

## QUAL-177 | C# only

Use frontend 28196f4 and the QUAL-177 manifest csharp-weighted-tables.json. Keep the 165-driver filter fixed. 40 passed, 125 failed. Next lower verified one-dimensional sequence shapes, size and reduction constraints through existing packed tags. Check nested rand_mode and all nine gains. Keep [frontend issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58) for parity.

## QUAL-176 | C# only

Frontend 11876dd, VeloSim 8ba7e77. Read verification/m10/csharp-diagnostics.json and the qualification procedure in QUAL-168, 170, 175 and 176. All ten default UNSATCONSTR warnings were present. Passing the relative source name fixed the golden mismatch. Suppression and restoration passed on one executable. The group is 17/18. Keep identifier protection unsupported until real protected emission exists. Group the next C# randomization failures by lowering stage and compare passing neighbors. No C++ or Rust frontend changes or campaigns. Track parity under [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58).

## QUAL-175 | C# only

Use frontend 11876dd with VeloSim 95eee5f and read verification/m10/csharp-unsigned.json plus docs/m10-qualification.md QUAL-168, 170 and 175. All seven original C# blockers passed. The 18 drivers finished 16/18 without retries. The default UNSATCONSTR source path mismatch is resolved by QUAL-176. Compare default and nowarn original drivers together and retain negative checks for valid draws. Leave protection explicitly unsupported until it works. Preserve the 2,238 gate. No C++ or Rust frontend campaigns. Parity tracked in frontend issue 58.

## QUAL-174 | C# only

Start with csharp-ordered.json in verification/m10, plus QUAL-174. C# aedd2c7 and VeloSim de12fe7. Seven focused drivers pass, six of the original seven. Finish t_randomize_method_with and verify all 20 divisor results in addition to the original driver checks.


## QUAL-173 | C# only

C# bba6bec and shared implementation 7e7d98c. See verification/m10/csharp-scoped.json. Six original drivers passed, 13 prior generated headers identical. Next t_randomize (ordered distribution and dependent leaves), t_randomize_method_with (unsigned receiver bounds, divisor, hierarchy, static calls, local typedef and driver --fno-inline plus per-class source checks). Do not satisfy the class file oracle with dummy files.


## QUAL-172 | C# only

See verification/m10/csharp-tuple.json and QUAL-172 in m10-qualification.md. VeloSim 3ebbdd1 and frontend b02b55a. C# accepted 15/18 entries, 13 distinct source completions, 2 variant contracts unverified. Five focused original drivers passed without retry. Continue t_randomize_method_with_scoping, t_randomize_method_with, t_randomize. Check lexical captures in inherited fields, queue field initialization and state-only child access before accepting method operands. Preserve QUAL-171 commands and original driver oracles.


## QUAL-171 | C# only

Start with verification/m10/csharp-alignment.json and QUAL-168 through 171 in m10-qualification.md. C# 9965030, VeloSim 25310bf. Rebuild velosim_csharp_uhdm, CTest compiler_csharp_packed, run the three focused upstream drivers through the opt-in packed adapter. Next isolate t_std_randomize fixed arrays and member selection, then t_randomize_method_with_scoping, t_randomize_method_with and t_randomize. BH finished before the pivot, no waiters needed. Do not start native campaigns or modify other frontend ports. Parity issue 58.


## QUAL-169 | C# inherited instance field capture

Use d236eb2 with 39bd23e and verification/m10/csharp-caller.json.
Follow QUAL-168 and QUAL-169 in m10-qualification.md. Both C# scope
checks at lines 62 and 58 from the prior handoff are addressed. The
seven sources still reject. Start at t_randomize_method_with_scoping
line 69, e.c1_f == local::e.c2_f, and compare t_constraint_global_nested_member
line 16. Keep caller and receiver path roots distinct, validate nulls,
handle identity, active child status and rollback before committing.
Check t_randomize_method_with line 42 separately for unsigned receiver
state. Do not drop later unsupported predicates for credit. Restrict
development to C# and downstream consumption of its packed graphs.
Other writers remain deferred under issue 58.

## QUAL-168 | C# only

Use c861280 with 6818a5b and verification/m10/csharp-packed.json. See
the end of m10-qualification.md for the exact compiler_csharp_packed
build and replay. Keep C++ and Rust frontend work deferred under
[issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58).
Only C# parses the input. Native graph loading, shared code generation
and simulation are downstream. Do not revive deferred patches or queued
non-C# gates.

Start with t_randomize_method_with_scoping line 62 and
t_randomize_method_with line 42. Compare filtered_order, InputEqualities,
ReceiverBounds and the successful t_randomize_with_constraint caller.
Bind explicit local:: to the lexical declaration even when a property
shadows it. A missing receiver name must not silently resolve to an
unrelated same-spelled field. Exercise both failure and success before
extending to nested class coupling. Keep every conjunct or reject the
whole block. Then work through the other groups in m10-root-causes.md.

C# status is nine distinct standalone executions, seven elaboration
rejections, two unverified driver variants. The previous native BH
campaign began before the pivot. Check its existing results and
diag162/bg-bh.json without starting another one. No Python gate credit
for the C# standalone results. Keep 2,238 as the denominator.

## QUAL-166/167 block lifetime and activation

Pair field-list.json with 58cce48. list262run gained t_randomize_inline_var_ctl and held 30 successes. Nine of the requested 18 remain, plus a separate implication failure. Check build261 and build263. Next work on filtered receiver scope in t_randomize_with_constraint and caller inputs. Keep the disabled overlap discrepancy visible.

## QUAL-165 inherited modes

Pair inherited-modes.json with 58cce48. modes260run gained t_randomize_rand_mode_constr, reaching 30/41. Ten of the 18 requested drivers remain, plus the separate implication failure. Next inspect the explicit activation list in t_randomize_inline_var_ctl. build257 passed 57/57. Check builds 259 and 261 and the BG, BH and BJ queue.

## QUAL-164 state bounds

Use bd2da30 and the VeloSim revision containing state-bounds.json. state258run gained t_randomize_param_with and held the previous 28 simulations. Eleven of the requested 18 remain plus the separate implication failure. Check build257, build259 and the serialized gates. Next investigate inherited rand_mode and independent child activation in t_randomize_rand_mode_constr.

## Signed field order

Use frontend 32262d1. See field-order.json and order256run, 28/41.
Build253 is blocked at the old inline_select expectation, so its BI
launcher must stop before any full run. Use a fresh Release pair and
fresh campaign after BH. Keep the prior failure recorded. Next compare
t_randomize_param_with and t_randomize_rand_mode_constr.

## Protection adapter

See protection-adapter.json. BI will use the updated adapter with
3653261 / f66b2d9 after BH and 57 clean CTests. The 41-case baseline
is protection254run with 27 successes. Test class ordering constraints
against t_constraint_inheritance_with and frozen-member controls.

## Input capture

Use frontend f66b2d9 and input-capture.json, pins252run. Of the 18
original failures in surelog-18.json, five have first-run successes.
13 remain. Count only driver_ok, since the protected output comparison
fails despite process success. Check build251, BG and BH before starting
any new full campaign. Prioritize failing closed on protection options,
then class inequalities and specialization. Port gap in frontend #56.

## Explicit field activation

Start from explicit-field.json and explicit250run. 25/41, fifteen
original frontend cases outstanding plus the separate implication
failure. Investigate t_constraint_unsat and its two driver variants.
Bind bare input formals only when receiver lookup cannot shadow them.
Check source-located diagnostics, plusargs and protected output separately.
Keep BG and BH serialized and verify the paired Release run.

## Receiver bounds

Use receiver-bounds.json for the latest pair and self248run as the
41-driver baseline. BF reconciled. BG and BH remain serialized. Sixteen
of the 18 remain. Inspect implicit class calls randomize(field) with
a conjunction, using t_randomize_within_func and negative controls.

## QUAL-157

Use frontend 3ef36ab. See selected-solves.json and surelog-18.json.
17 of the original 18 frontend rejections remain plus the pre-existing
backend implication failure. Next inspect this.member binding and sized
decimal comparisons. Keep full runs serialized.

## Selected child probes, December 15 21:31 UTC

Latest implementation 1ef1366 with 7ca4e82. Check build243/ct.exit
and ct.log (57 tests). BF is running. BG and BH wait in order. No BI
scheduled. First reproduce verification/m10/selected-handles.sv as
isolate.sv using selected-handles.json. WSL slot244 holds the probe
artifacts. Start with SIMPLE_CHILD, which fails even without a parent
index. Preserve the selected object's identity across aliases. Keep
the sibling frozen and declared constraints active. The reference tool
reported success with a changed frozen sibling. Continue to require
the explicit predicates. Re-run batch242run's 41 original IDs.

## Object sequences, December 15

Use the handle-foreach.json commit with 7ca4e82. Check build243 (57
CTests after adding compiler_handle_constraints). Check build241 (56)
and the BF, BG and BH launchers. BH is for 4d2d034 / 56698d6 only.
In Ubuntu-24.04 /tmp/m10dev1212 use batch242run as the focused baseline.
Next address t_constraint_foreach_classref line 113. Preserve selected
parent identity and distinguish a single indexed child from uniform
foreach constraints. Check all three ports and keep aliases consistent.
Do not claim upstream success based on the smaller probes.

## Caller fields, December 15

Pair the caller-fields.json commit with 56698d6. Check build241 and
serialized BF, BG and any BH launcher before scheduling more work.
Use caller240run as the focused 41-driver baseline (22 simulations).
Next separate storage, indexed reads and writes, alias identity,
and constraint propagation in t_constraint_foreach_classref.
Do not publish child values one at a time when a later solve can fail.

## BE reconciled, December 15 21:09 UTC

Checked build237 and build239, both 56/56. BE ledger and both gained
simulations replayed. Check BF and BG in order before any new full
gate. Continue from the guarded member checkpoint below.

## Conditional members, December 15

Pair the commit adding guarded-members.json with frontend 56698d6.
Check Ubuntu-24.04 /tmp/m10dev1212/build237 and build239 before
scheduling another full campaign. BE, BF, BG are serialized. Keep
the 2238 driver gate unchanged. Focused when238run gained
t_randomize_member_select with six reached guards. Use its 41 IDs,
compare hashes to guarded-members.json and retain all negative cases.
Next compare j==i inside B.r in t_randomize_from_randomized_class
with the passing receiver and caller probes. A name absent on A may
belong to caller B. Preserve shadowing and reject ambiguous bindings.
For arrays of objects, compare t_constraint_foreach_classref against
ACTIVE_CHILD before extending the transaction across multiple handles.

## Independent child, December 15

Pair the active-child.json commit with 9b1936a. Check build235 and
build237 in Ubuntu-24.04 /tmp/m10dev1212 and BE, BF, BG in order.
Six of seven object probes pass, 20/41 simulated, no new credit.
Next tackle GUARDED_FIELD in all three writers. Preserve both sides of
the conditional, bind local:: separately, and check the new selector
value even if the old selector was true. Check frozen and unsatisfiable
targets, both branch outcomes, and t_randomize_member_select lines 40/44.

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

## December 15 20:10 UTC

BD reconciled, 1,090 framework successes, six gained and zero lost.
See gate-bd.json and gate-bd-replay.json. All three newer runtime
pairs passed 56/56 Release CTests. Most recent runtime 4f8589f and
frontend f2cca9f passed in build231, SHA256 of velosim_cc
4e7118d1f89178c3f020b20a3b0f998c7ba503b5b066fa503ae51c9f8719ea3f.
BE started at 20:07:35 via the corrected launcher after BD exited.
Under Ubuntu-24.04 /tmp/m10dev1212 inspect python2238be and
diag162/bd-be.json first. The existing BF and BG launchers wait on
the preceding run's exit, ledger validation and the matching Release
CTest. Check build227/waiting, build231/waiting, be-bf.json and
bf-bg.json. Never start overlapping runs or give retry credit.
Use the latest velosim_reach.py for diagnostics, including repeated
draws in failure messages. Compare BD to the four focused gains as
they become available. The full gate has not confirmed those four yet.

Next use verification/m10/object-paths.sv and object-paths.json.
Start with CHILD_RELATIVE vs CHILD_QUALIFIED. Guard against discarding
a different receiver. Preserve CALLER_INPUT vs RECEIVER_INPUT scope.
ACTIVE_CHILD needs backend work beyond syntax. Follow QUAL-148 in
m10-root-causes.md. Keep all 20 guard228run controls and cross-check
bound paths after packed reload in all three ports.

## Replay and gate queue, December 15 UTC

Use the QUAL-147 velosim_reach.py for future diagnostics. The four new
focused successes have 43 observed stop conditions in selection-replay.json.
The latest runtime is 4f8589f with frontend f2cca9f. The earlier BF
pair passed Release 56/56. Check build231/ct.exit for this pair.
After BF, build231/waiting gates python2238bg on the validated BF
ledger and Release CTest. Check diag162/bf-bg.json once finished.
Preserve all previous ledgers. Do not run a second gate in parallel.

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

## Scope calls, December 15 UTC

BC reconciled in 63460ee. The next pair is the commit introducing
scope-constraints.json and frontend 02f4422. First check Ubuntu-24.04
/tmp/m10dev1212/build221 for v.sha, f.sha, build.log, ct.log and ct.exit.
The BD launcher checks the BC ledger against diag162/bb-bc.json and
requires clean CTest before starting python2238bd. Inspect waiting,
started, campaign.log, exit and diag162/bc-bd.json before any new run.
Never overlap gates or reuse a ledger. Require all 2238 IDs and hashes.

Compare with scope220run, 16/41 simulated including five new successes.
See verification/m10/scope-constraints.json for all names and diagnostics.
Check any four-state rejections independently. The missing lowering probe
must never reach simulation. Review t_std_randomize_with and
t_randomize_arraysel_membersel against passing t_std_randomize_queue.
Trace selected writable storage from CST through UHDM and reject aliases
before joint publication. Check t_constraint_inside_typedef_array for
member sources and t_constraint_implication_set for lost predicates.
Maintain parity tracking through frontend issue 55.

## Caller inputs, December 15 UTC

BA reconciled in ffdd12a. BB uses 9d3c8a7 and a5c2365 after 54/54
Release CTests. Check Ubuntu-24.04 /tmp/m10dev1212/python2238bb and
diag162/ba-bb.json before any further gate. BB started at 17:27 UTC.
Compare t_randomize_prepost with enum215run and gate-ba.json.

The next build218 pairs the caller backend with frontend 8074347.
Check build.log, ct.log and ct.exit before scheduling python2238bc.
Do not overlap full campaigns. Compare t_randomize_local_paramed with
capture217run and caller-constraints.json. VFE-M10-INTERVAL-006 and
VSIM-M10-QUAL-140 cover explicit input capture. [Issue 54](https://github.com/jeffadickson/velosim-frontend/issues/54)
tracks other ports. Reuse all 11 positive controls. Of 30 generation
failures, 29 still reject inline constraints. Next trace std::randomize
targets from ScopedName through writable storage and checked atomic
assignment. Start with t_randomize_inside_cond, then dynamic membership
in t_randomize_std_inside_queue. Preserve success and failure assertion
arms, reject unsupported lvalues and verify target data independently.

## Scalar rand enum checkpoint, December 15 UTC

Frontend a5c2365 and VSIM-M10-QUAL-139. See enum-constraints.json,
Ubuntu-24.04 /tmp/m10dev1212/enum215, enum215run and enum215extra.
[Issue 53](https://github.com/jeffadickson/velosim-frontend/issues/53)
tracks C# and Rust. Check build214 for the paired Release build and
ct.exit. Confirm BA exits with diag162/az-ba.json covering all 2,238
before starting BB. Compare BA with typed208run for the base-reference
gain. Compare BB with enum215run for t_randomize_prepost. Include the
WaveForge changes in BB with tracing opt-in. Never overlap gates.

Next group the remaining 30 inline rejections by caller versus receiver
bindings and std::randomize target type. Trace local:: in
t_randomize_local_paramed and inspect the opaque c_expr implication
in t_constraint_implication_set. Retain all ten successful controls,
including both prepost tests. Fail closed for shadowing.

## WaveForge integration, December 15 UTC

Verilator 5.050 and 5.020 passed the seven-macro comparison after explicit
assertion width padding. See VSIM-M10-QUAL-138 and
verification/m10/waveforge-verilator.json for replay and coverage.
The Ubuntu scratch directory is wfvl211 beside wave210.

See docs/waveforge.md, VSIM-M10-QUAL-137 and verification/m10/waveforge.json.
Frontend 2fcafb7 is unchanged. The independent wave210 build passed eight
focused CTests and both WaveForge sample runs. Keep this evidence separate
from the 2,238-driver gate. build209 passed 52/52 on the preceding backend
0f21493. AZ finished with 1,081 framework successes, 1,156 failures and one
skip. diag162/ay-az.json matched 2,238 IDs, with 1,023 simulations and no
lost simulations. BA started automatically. Check python2238ba and
diag162/az-ba.json before scheduling another full run.
Include the waveform changes in the next post-BA full build, keeping
--trace opt-in. Continue the lowering work below.

## Sized scalar constraints, December 15 UTC

AZ passed 51/51 CTests and started python2238az at 15:44 UTC. Check
build203 and diag162/ay-az.json as below. BA pairs the typed literal
backend with frontend 2fcafb7. Check build209 build.log, ct.log and
ct.exit. Only stage python2238ba after AZ has finished and the AY to AZ
comparison matches 2,238 IDs. Check t_randomize_prepost_with_baseref
against typed208run and sized-constraints.json. Never overlap full runs.
[Issue 52](https://github.com/jeffadickson/velosim-frontend/issues/52)
tracks C# and Rust. Next trace named constants, enum ownership and
call-site capture using t_randomize_prepost, t_constraint_implication_set
and t_randomize_local_paramed. Preserve the eight passing controls.

## After AY, December 15 UTC

Reconciled AY. Check Ubuntu-24.04 /tmp/m10dev1212/build203 ct.exit
and running jobs. AZ uses 440b05b and 07b454c. It waits for AX to AY
comparison and a successful CTest, then stages python2238az.
Check diag162/ay-az.json, verify t_dynarray_unpacked and
t_queue_assignment against shape202run. Never overlap full runs.

Next pair the iterator and profiling checkpoint with 3b0e37a.
[Issue 51](https://github.com/jeffadickson/velosim-frontend/issues/51)
tracks C# and Rust. See VSIM-M10-QUAL-135, prof205/joint/groups.json
and verification/m10/lowering-ax.json. Original 21-driver comparison
iter204old and iter204run had 7 successes and 14 failures each.
Probe the graph before choosing a correction. AX shows 33 drivers
with VFE_UNSUPPORTED_INLINE_CONSTRAINT including all six loop-constraint
drivers without a graph. Preserve passing t_constraint_dyn_size_inline,
t_randomize_array_elem_with and t_randomize_complex_queue. Split
local:: captures, sized constants, enum lookup, and std::randomize
array targets. Check solver postconditions after frontend acceptance.
Opaque foreach blocks are a separate family. Promote the profile
checkpoint through a clean Release build and full gate after AZ.

## Shape owners, December 15 UTC

Pair with frontend 07b454c. [Issue 50](https://github.com/jeffadickson/velosim-frontend/issues/50)
tracks procedural patterns on C# and Rust. Full AY is on the older
0eba13a/dbfcb01 pair. Check its ledger before launching AZ. Focused
shape202run gained t_dynarray_unpacked and t_queue_assignment and
retained t_queue_array. Compare with shape-owners.json. Follow the
remaining t_constraint_dyn_queue_basic errors through two-index foreach
and mixed constraint shapes. Keep unsupported inner predicates explicit.

## AY queue rows, December 15 UTC

AX reconciled. Pair queue rows with frontend dbfcb01. Regenerate UHDM.
[Issue 49](https://github.com/jeffadickson/velosim-frontend/issues/49)
tracks C# and Rust. Check jobs, Ubuntu-24.04 /tmp/m10dev1212/build198
logs, ct.exit and python2238ay before running anything. Compare AX to AY
via diag162/ax-ay.json. Match t_queue_array against outer-queues.json
and focused transcript. Review all losses. Never overlap full gates.

Ten size failures remain in the focused set. Trace class and struct
receivers especially t_constraint_dyn_queue_basic and t_randomize_queue_size.
Thirteen put failures include mailbox and semaphore calls. Check elaboration
of built-in types and blocking scheduler support before adding methods.
Preserve rejection of unsupported indexed writes through fixed/map rows.

## AX queue, December 15 UTC

AW reconciled. Queue indexing uses frontend 0d37e85. Regenerate old
packed graphs for bounded queue metadata. [Issue 48](https://github.com/jeffadickson/velosim-frontend/issues/48)
tracks the C# and Rust gap. Check Ubuntu-24.04 /tmp/m10dev1212/build195
logs, ct.exit and active jobs first. AX stages python2238ax and compares
via diag162/aw-ax.json. Check t_queue against queue-rows.json and
row194run output. Check all losses including queue and dynamic writes.
Never overlap full gates.

Next trace the remaining 10 size failures and 13 put receivers.
Separate associative arrays of queues from struct members and class
handles. Investigate mailbox and semaphore representation before
implementing shared method dispatch. Require blocking semantics or
honest rejection for calls that cannot proceed.

## AW queue, December 15 UTC

AV reconciled. New startup scalar changes paired with frontend eeea16c.
Check Ubuntu-24.04 /tmp/m10dev1212/build191 logs, ct.exit and jobs
before any new run. AW stages python2238aw and compares through
diag162/av-aw.json. Compare t_interface_typedef header and output to
startup-locals.json and local190run. Inspect any changes outside the
72-driver cohort, especially constructor initialization. Do not
overlap gates.

Next investigate the 67 unresolved method drivers. Twelve report size,
including t_foreach, t_foreach_nested, t_queue, t_queue_array and
t_queue_assignment. Trace receiver resolution and check for other
blockers before choosing the highest-impact shared correction.

## AV queue, December 15 UTC

AU reconciled. New timed task expansion paired with frontend eeea16c.
Check Ubuntu-24.04 /tmp/m10dev1212/build189 logs, ct.exit and jobs
before any new run. AV stages python2238av and compares through
diag162/au-av.json. Compare three gains with timed-tasks.json and
task188run transcripts. Keep gates serialized. See [issue 47](https://github.com/jeffadickson/velosim-frontend/issues/47)
for C# and Rust expanded delay parity.

Next address 12 locals/initial drivers. Distinguish model-backed
scalar storage from C++ stack-local containers. Preserve entry
initialization and reject unsupported lifetimes across suspensions.
Task arguments, wrapper calls without direct delay, conditional
suspension, cancellation and class tasks remain open.

## AU queue, December 15 UTC

AT reconciled. New two-state decimal scheduling shares one tick
conversion with positive-only edge controls. The 72-driver time185run
gained t_stream5. Compare its header and transcript with literal-delays.json
and time185run. Check Ubuntu-24.04 /tmp/m10dev1212/build186 logs,
ct.exit and running jobs first. AU stages python2238au using AT's recipe
and compares via diag162/at-au.json. Never overlap gates.

Next investigate suspending tasks (23 drivers with block/task).
Separate straight-line no-argument tasks from ref arguments, nested
calls, recursion, fork cancellation and automatic lifetimes. Preserve
the caller continuation and check actual elapsed time before credit.
Use the new per-driver context inventory for selection.

## AT queue, December 15 UTC

AS reconciled. Frontend ae3910a supports vfe.dist.4, C# and Rust
tracked in [issue 46](https://github.com/jeffadickson/velosim-frontend/issues/46).
guard180run retained 31/74 and added t_constraint_dist_foreach_if.
Compare its header and log against guarded-dist.json and the focused
replay. Check Ubuntu-24.04 /tmp/m10dev1212/build181 logs, ct.exit
and running jobs first. The AT job stages python2238at with the AS
recipe, compares via diag162/as-at.json. Never overlap full gates.

Next prioritize the 72 procedural delay diagnostics by driver and
actual control-flow shape. Preserve exclusions for delayed checks.
Random antecedents and sized binary bounds remain open separately.

## AS queue, December 15 UTC

AR reconciled. Conditional scalar distribution work uses frontend
3b5aa50. cond178run passed 31/74 retaining 30 and adding
t_randomize_dist_conditional. Compare its header and output with
conditional-dist.json. Track C# and Rust via [issue 45](https://github.com/jeffadickson/velosim-frontend/issues/45).
Next investigate foreach guards, nested implication and sized binary
constants. Do not count any hypothetical gain before a gate.

Check Ubuntu-24.04 /tmp/m10dev1212/build179 logs and active jobs
first. The planned AS run follows the AR recipe with python2238as
and diag162/ar-as.json. Never overlap full runs.

## AR queue, December 15 UTC

AQ reconciled in 489b117. The two distribution gains had identical
headers and output to the instrumented examples. The latest focused
joint175run retained 29 and added t_randomize_dist_foreach. Its two
guards ran 20 and 80 times in a separate replay. Check the header
against joint-dist.json when reconciling AR. Keep the 44 generation
failures open. Probe conditional distributions and implication guards
next. Issues 43/44 cover the other frontend ports.

Inspect Ubuntu-24.04 /tmp/m10dev1212/build176 build.log, ct.log,
ct.exit and running jobs before starting anything. Planned sequence
is a new Release build with frontend 6b1a22e, CTest, python2238ar,
then diag162/aq-ar.json using the AQ recipe below. Never overlap gates.


## AQ queue, December 15 UTC

A fresh build started at 06:36 UTC in Ubuntu-24.04 /tmp/m10dev1212/build173
using git archive of VeloSim 5b3136d and frontend 6b1a22e, Clang 19
Ninja Release -j 2. Inspect config.log, build.log, ct.log, ct.exit and
running processes first. On clean build and CTest success the same job
automatically creates python2238aq with the v5.050 Python adapter,
three workers and 300/900/120 second phase limits. Do not duplicate.
After exit 0 or 10 it writes the ledger once and compares it to AP
via diag162/test_regress into diag162/ap-aq.json. Reconcile all hashes,
gains and losses and verify both distribution headers against
verification/m10/range-dist.json. Never overwrite any prior ledger.

dist172run passed 29/74 including two additions versus AP. All 35
guard conditions ran in the two instrumented replays. C++ frontend
passed 164/164. Issues 43 and 44 cover C# and Rust distribution gaps.
Next investigate joint solving for bounded rand weight dependencies,
including t_randomize_dist_foreach. Keep unsupported cases explicit.

## Offline reducer

See [m10-shrinking.md](m10-shrinking.md), VSIM-M10-RED-001 through
003, and verification/m10/shrink.json. Ubuntu reduce169/run2 and
reduce169/packet-run contain immutable differential attempts. Preserve
real159/velosim_cc (historical AO) and build166/build/bin/velosim_cc
(AP control) for replay. Use new output roots. Shrinking is strictly
separate from the active AP gate. The typed generator and independent
constraint evaluator in RED-003 remain future work.

## AP reconciled, December 15 UTC

AP at 080201d and frontend 3ec77bb completed in 93m23s. All 50 CTests
passed on this pair. See gate-ap.json. The two new simulated successes
match wide-random.json. No losses. The t_real_out_of_bounds header
matches real160run and both real conversions are typed. Retain the
historical delayed and math exclusions. Use Ubuntu /tmp/m10dev1212
python2238ap as the next comparison baseline. Never regenerate ledgers.
Post-AP 11dd965 with frontend b3c332a adds scalar dist. See
scalar-dist.json for 16/16 guard conditions observed on the new gain.
Issue 43 tracks C# and Rust parity. Rebuild before a new full run.

Randomization diagnostics 4aadeb3 split the 49 into 42 opaque blocks,
six array shape errors and one typed domain rejection. See
rand-declarations.json. At 080201d the two wide array drivers passed
full transcript and guard checks. The other 47 still fail. See
wide-random.json. The 33 retention drivers all passed. For source-only
blocks inspect lower_hard_intervals and the vfe.unsolved_constraint
tag before backend changes. Start with weight and range handling in
t_constraint_dist_weight and t_constraint_dist_range. Preserve nonzero
weights and distinguish per-value from per-range allocation. Keep ports
aligned or track explicit issues before changing frontend support.

## AO reconciled, December 15 UTC

See verification/m10/gate-ao.json and ao-probes.json. At a53ae81
with frontend fc53a36, 1,064 driver successes including 1,006 with
simulation. AN had 956 including 898 with simulation. All 108 gains
matched probe headers. No losses. Withhold t_real_out_of_bounds,
leaving 107 new simulated driver successes. Keep all earlier exclusions.
The +100 target is met. Resume normal hourly progress reporting.

Inspect both trees and jobs first. Ubuntu-24.04 /tmp/m10dev1212 has
the completed python2238an and python2238ao directories. Never overwrite
ledgers. build158 passed 50/50 CTests at afd0040 with frontend 3ec77bb
including the optional RISCue compiler case fixed after AO. Then 8bfb6ce
corrected real array elements. real160 and real160run have focused checks
only on this newer pair. Use the latest source for a fresh Release build
before the next gate. Keep three workers and 300/900/120 second limits.

The AO generation index is complete (ao-generation.json, diag162).
49 class solver and 33 inline constraint errors lead the randomization
work. Inspect collect_domains and expression retention across ports.
Start with t_constraint_countones, t_randomize_pow2 and t_constraint_cond.
Check the retained constraints before implementing a solver path.
Prioritize shared causes in class specialization, callbacks and inline
constraints. Validate with the 134 chapter 18 cases on each frontend and
original drivers. Keep issues 28–42 open where parity is outstanding.
Run one fresh gate after a substantive group. Use velosim_compare.py
against AO. Preserve the original v5.050 tests and keep two-state and
four-state results separate.

## Historical notes follow

## Pre-AO work following AN

The two-state focused groups through cast146run contain 100 distinct
new original driver successes with simulation relative to AN. These
are candidates on different compiler revisions. Do not total them as
a full run. Review dynamic-enum.json, ordered-case.json, display-arithmetic.json,
procedural-conditions.json and the earlier reports. Reconcile all
losses and preserve the delayed-check withholds before notifying Jeff.

Use Ubuntu-24.04 /tmp/m10dev1212. Inspect cast146/build.log, vfe.log,
ct.log, str148/unit.log, str148run/campaign.log, regen148/gen.log
and python2238ao before launching anything. cast146 uses a7a937a
and the checked enum backend. str148 is the C++ constant string
experiment, with C# and Rust covered by
[issue 42](https://github.com/jeffadickson/velosim-frontend/issues/42).
Issues 40 and 41 cover interface specialization. callback119 matched
rand118. Keep unsupported paths visible.

## AN reconciled, new target at least 100 additional simulations

See verification/m10/gate-an.json for the historical baseline.
AN on 01d170d and 7e152d3 used 8227c06 adapter, 300/900/120 second
limits, three workers. Compare future fresh runs against all 2,238
IDs and hashes in Ubuntu-24.04 /tmp/m10dev1212/python2238an/drivers.jsonl.
Require 1,056 framework successes and 998 simulated successes or more,
checking gains individually for false acceptance. No retries or mixed
modes. Preserve historical withholds. Rebuild both components before AO.

push121 and focus121 contain the compiler and 86-driver focused evidence
for process outlining. iface125 and iface125run cover interface aliases
against the same backend. Check jobs before starting new campaigns.
The focused results do not change the full gate. Port gap in issue 40.
The sv111 baseline, rand116 and rand118 chapter 18 matrices reconciled
at 134 fixtures x three ports. b91d890 resolved six positives. 68
positive disagreements remain and six positives now fail on all ports.
Frontend 12eb503 resolves sibling type replay in C++ on two UVM probes.
Both still fail. Inspect callback119/chapter/results.jsonl and matrix.log
for the new campaign before restarting. Compare against rand118/chapter.
Check uvm_queue arguments, named event scheduling, constructor arguments
and inline constraints. C# and Rust parity [issue 39](https://github.com/jeffadickson/velosim-frontend/issues/39)
covers callback targets. Preserve issues 28 through 38.

## Gate AG and major deck features

AF is reconciled in verification/m10/python2238af.json. Its 923
framework successes include 865 simulated and 58 without simulation.
Check /tmp/m10dev1212/python2238ag under Ubuntu-24.04 first. AG uses
the 91181f4 compiler sources and adapter with frontend ee83dd1.
Use start-ag.sh and run-ag.sh in that fresh campaign directory. Inspect
pid-active, active.log, campaign.log, exit, source-diff.txt, summary.json
and drivers.jsonl. Compare all 2238 IDs and hashes with AF. Never overlap
another gate. Retain all AF withholds and inspect every loss. Do not count
the three modport expression -fno-inline variants as qualified. The
adapter ignores that option in verilator_flags2. Preserve the original
diagnostic contract for t_interface_modport_expr_partsel.

The 59-driver replay alias99replay moved from 28 to 35 framework
successes including two without simulation. See verification/m10/modport-alias.json.
The source and build snapshots are count01/src, cpp, count01/build
and count01/alias99. Track C# and Rust parity on
[frontend #24](https://github.com/jeffadickson/velosim-frontend/issues/24).

Jeff prioritizes large deck families. The AF first compile-log line
among t_randomize* and t_constraint* shows 59 class solver and 41
inline constraint rejections. Inspect cpp_codegen_random.inc and VFE
ConstraintDeclaration and invocation-with lowering. Extend the existing
typed interval path with a call-local constraint representation and
postchecks. Never drop opaque terms or turn an unsupported form into
a successful draw. Keep enabled fields, unsuccessful calls, frozen
variables, hook ordering, object state and inheritance in negative tests.
Use the pinned upstream tools and record parity for every frontend change.
Older notes below are historical.


## Library decks and priority change

Jeff wants major feature families across decks ahead of isolated fixes
or micro-optimizations. See verification/m10/library-deck.json and
VSIM-M10-QUAL-092. Frontend remains 1f7a253. The compiler and adapter
now pass the complete pinned input.vc through module lookup. The
40-driver replay deck98replay moved from 11 to 15 framework successes
against AE with unchanged upstream hashes. No semantic credit yet.
Check t_inst_first, t_interface_find and t_math_wallace with mutations.
t_func_lib has no functional oracle. All 14 adapter checks passed.

AF was already running on the previous binary and adapter. Reconcile
it as described below. Check count01/deck98/test.log before reusing
count01/build. The 37 compiler groups were launched during AF and
compiler_binary and compiler_patterns already timed out. Rerun timeout
groups separately after AF and record both results. Do not overlap
another heavy job with the next full gate. Stage a fresh copy of v5.050
with current tools/M10Qualification sources and count01/build/bin/velosim_cc
as in the replay recipe, regenerate velosim_driver.py and verify hashes.
The AF adapter is stale for this purpose. Keep the 2238 original IDs.
Investigate the remaining deck families by feature including interface
binding, configuration library maps and constrained randomization.
Named events remain pending. Leave optimization and individual test
tuning for later.


## Gate AF running after scalar wait and fork work

Started 2026-12-14 12:50 UTC under Ubuntu-24.04 /tmp/m10dev1212/python2238af
via run-af.sh with seven workers. Check pid-active, active.log, campaign.log,
exit, source-diff.txt, summary.json and drivers.jsonl. Avoid overlapping
campaigns. Compare all 2238 IDs and hashes against python2238ae.
AF pairs b2496a136f3c6657abb08767e71880e3a5e36ca8 with frontend
1f7a253f12783b83d9202806eae3c6ff3d39b766. Use count01/build,
count01/waits97 and waits97replay. See verification/m10/armed-waits.json.

AE reconciled at 921 framework successes including 863 simulated, 58
without simulation, 1316 failures and one skip. Inspect all losses,
new VFE_UNSUPPORTED_EVENT_TRIGGER diagnostics, signals and timeouts.
Check the three mutation-sensitive gains and t_wait_order phase change.
Withhold the 13 missed checks in python2238ae.json and t_math_cv_bitop.

Next trace named event syntax through UHDM NamedEvent and EventStmt
and target direct module-local event triggers and waiters. Study
t_timing_pong, t_event and t_event_copy. Use actual occurrence identity
and region-aware scheduling. Test late subscribers, repeated triggers
in one tick, triggered lifetime and blocking versus NBA timing. Keep
the explicit rejection for unimplemented cases including array/class
aliasing. Track frontend parity on #18. Earlier running notes are historical.

## Gate AE running after finite edge scheduling and decimal widths

Started 2026-12-14 11:55 UTC under Ubuntu-24.04 /tmp/m10dev1212/python2238ae
via run-ae.sh with seven workers. Inspect pid-active, active.log,
campaign.log, exit, source-diff.txt, summary.json and drivers.jsonl.
Avoid overlapping gates. Compare all 2238 IDs and hashes to python2238ad.
AE uses 44f1ffbf1c26ae0c164fc2cc1e4e71f1e4bf58cf with unchanged frontend
236df26feea065c51a9cbcf58821a9decca64307. Use count01/build, edges96replay
and count01/edges96. See verification/m10/finite-edges.json.

AD reconciled at 916 framework successes including 858 simulated, 58
without simulation, 1321 failures and one skip. Inspect every loss,
signal and timeout, and five focused gains. Withhold AD's 12 missed
checks plus t_paramgraph_paramtype_default (finish before posedge)
and t_math_cv_bitop (golden unchanged with seq0 removed). No automatic
credit. Preserve t_opt_expand_keep_widths monitor mismatch for review.

Next trace event_control suspensions in t_scheduling_different_edges
and t_array_event, then fork children in t_fork_join_none_stmt and
t_fork_cfunc_finish. Keep unsupported combinations explicit. Prioritize
race-free directed checks with mutation-sensitive parent observations.
Earlier running notes below are historical.

## Gate AD running after static virtual interface inputs

Started 2026-12-14 10:54 UTC under Ubuntu-24.04 /tmp/m10dev1212/python2238ad
via run-ad.sh with seven workers. Check pid-active, active.log, campaign.log,
exit, source-diff.txt, summary.json and drivers.jsonl. Avoid overlapping
campaigns. Compare all 2238 IDs and hashes with python2238ac. AD uses
4080bcdebafdfd008faaabee3a10573d5d671f16 and frontend
236df26feea065c51a9cbcf58821a9decca64307. Build count01/build,
vif95replay and count01/vif95. See verification/m10/virtual-inputs.json
for hashes, exact commands, two reference modes and reduced discrepancy.

AC reconciled in 40ed495 with 916 framework successes including 858
simulated and 58 without simulation. 1321 failures and one skip. Inspect
losses, signals and timeouts. Withhold the 12 missed checks recorded
in python2238ac.json. Focused t_interface_array3 now simulates but finish
preempts ready processes. No credit. Do not change the oracle.

Next isolate internal timed clock edges using count01/vif95/samples.sv
(rejected), osc.sv (passes), t_scheduling_initial_event and t_math_cv_bitop.
Trace startup, edge detection, NBA snapshot and commit, simultaneous
events and external clocks. Preserve guards for unverified combinations.
Then address event control and fork families. Class-held interface
handles still need runtime storage. Earlier running notes are historical.

## Gate AC running after class property widths

Started 2026-12-14 09:47 UTC, Ubuntu-24.04 /tmp/m10dev1212/python2238ac
via run-ac.sh with seven workers. Verify pid-active, active.log,
campaign.log, exit, source-diff.txt, summary.json and drivers.jsonl.
Avoid overlapping campaigns. Compare all IDs and hashes to python2238ab.
AC pairs d79b74fc7bd70446d9edec7cf3cfafd48f8cb9cb with frontend
a6040209567b9d7ca15eaa027a19c98df7da06c1. Build, pinned suite, compiler
hash, checks and reproduction commands in verification/m10/class-widths.json.
Use count01/build, count01/widths94 and widths94replay.

AB reconciled in ad9432b. 915 framework successes include 857 simulated
and 58 without simulation. 1322 failed and one skipped. Verify focused
gain t_interface_generic_submod_param, inspect all losses, signals and
timeouts. Withhold 12 missing delayed checks listed in python2238ab.json.
Framework successes alone earn no semantic credit.

Next isolate virtual interface storage identity in t_interface_array3
and t_interface_array4. Both use class virtual handles. Separate array
selection from event and NBA scheduling via a small directed two-receiver
case. Then prioritize the fork and event families in m10-root-causes.md.
Track frontend parity on #18. Earlier running notes below are historical.

## Gate AB running after scalar interface dispatch

Started 2026-12-14 08:46 UTC under Ubuntu-24.04 in
/tmp/m10dev1212/python2238ab via run-ab.sh (seven workers). Check
pid-active, active.log, campaign.log, exit, source-diff.txt, summary.json
and drivers.jsonl before any new campaign. Compare all IDs and hashes
to python2238aa. AB uses VeloSim a81d6e74be8ff8a110c2a694ef32cc5f1a05ed00
and frontend 050844fb88e100783cb9777bf6e18b08c79eace9. See
verification/m10/interface-calls.json for executable hash, v5.050 pin,
build commands and focused results. Compiler source and adapter unchanged
from AA. Use count01/build and calls93replay.

AA is reconciled in cf0c317. Of 2238 original drivers, 908 succeeded
including 850 with simulation and 58 without, 1329 failed and one
skipped. No losses against Z. Inspect all AB losses, timeouts, signals
and the four focused gains. Withhold the ten generic-interfaces.json
misses and both new function misses. Neither retries nor framework
success establish qualification.

Next reproduce t_interface_generic_submod_param using the seven
count01/calls93/widths cases. Inspect eval_bits_of_expr in the frontend
and the handling of unevaluated overrides. Test null class handles without
dereferencing, packed member widths and package sums. Require diagnostics
for unresolved members. Follow with array receivers and fork handling.
Track frontend parity under issue #18. Earlier running notes below are
historical.

## Gate AA running after constructors and generic interface binding

Ubuntu-24.04 /tmp/m10dev1212/python2238aa started 2026-12-14 07:48 UTC
with run-aa.sh, seven workers and Z3/jq preflight. Inspect pid-active,
active.log, campaign.log, exit, source-diff.txt, summary.json and drivers.jsonl.
Do not overlap gates. Compiler source 0a04d93cae63dacc2c03de9855e1746aecedae6a,
paired testing commit 30663e1b36d962024c3d9f63fc0bf019faa45702,
frontend b8c0a0ac691bccb956bc2f54d84580fce17df37a, adapter
78eda4eaf3211b8d2e036f8659e3d35d4494c44a, v5.050
848d926ebd4addacacd294dc84e35d9d4ae8078c. Build count01/build,
focused ctor90replay, iface91replay and count01/iface91/slots.
See verification/m10/{constructors,generic-interfaces,interface-readers}.json.
Companion test 8074cba did not change the gate binary.

Compare every ID and hash with completed Z. Z had 892 framework
successes including 834 simulated and 58 without simulation, 1345
failures and one skip. Inspect every loss, signal and timeout. Check
the 16 focused gains, including both constructor cases. Withhold the
ten missed delayed checks in generic-interfaces.json. Do not pool retries
or equate slot entry with semantic success. Keep four-state distinct.

Next bind interface task and function calls to their actual instance
scope (four generic generation failures), preserving receiver identity
and modport access restrictions. Investigate t_interface_generic_submod_param
and the missing second array axis. Then address resumable fork execution
including the compile-only t_timing_func_fork withdrawal. Extend the
delayed-check reachability analysis beyond generic interfaces. Track
port parity in frontend issues 2 and 18.

## Historical handoff

## Gate Z running after interval, weighted statement and class copy changes

Ubuntu-24.04 /tmp/m10dev1212/python2238z started 2026-12-14 07:00 UTC
with seven workers, run-z.sh and Z3/jq preflight. Check pid-active,
active.log, campaign.log, exit, source-diff.txt, summary.json and
drivers.jsonl before another gate. Compiler 1305de09f38938c2acbbe2ccb81fcccbb65154e3,
frontend 0cea6c7b51642081129748c8744dece517746cf2, adapter
78eda4eaf3211b8d2e036f8659e3d35d4494c44a, v5.050
848d926ebd4addacacd294dc84e35d9d4ae8078c. Build count01/build.
See verification/m10/{intervals,weighted-choice,dynamic-copy}.json and
focused runs rand86replay, rand88replay and copy89replay.

Reconcile every ID and hash against completed Gate Y. Y had 890
framework successes including 59 without simulation, 831 with simulation,
1347 failures and one skip. Check every loss, especially functions
preserved after aborting incomplete constant evaluation. Verify
t_constraint, t_randcase and t_class_new_copy_polymorphism. Confirm
the five randsequence diagnostics and t_randomize_null_object failure.
No pooled retries, automated semantic credit or mode substitutions.

Next fix implicit super constructor calls and extends arguments as one
initialization-order problem. See docs/m10-root-causes.md. Exercise
explicit and implicit constructors, side effects, defaults, derived
initializers, required arguments and multi-level inheritance. Check
t_class_extends_arg and t_class_super_new while preserving explicit
t_class_new_base_call and t_class_super_new2. Then prioritize shared
interface resolution and resumable fork execution against Z diagnostics.
Keep frontend ports aligned or track missing parity in frontend issues.

## Historical handoff

## Gate Y running after object RNG and constraint parser changes

Ubuntu-24.04 /tmp/m10dev1212/python2238y started 2026-12-14 05:59 UTC.
Seven workers, run-y.sh, Z3/jq preflight passed. Check pid-active,
active.log, campaign.log, exit, source-diff.txt, summary.json and drivers.jsonl
before launching any new gate. Compiler 4470a1365d00f9f3253e934a425c464e99789e7a,
frontend a6c0e243ab39a59a0df24aa71dfbeb5d2f3fa24b, unchanged adapter
78eda4eaf3211b8d2e036f8659e3d35d4494c44a, suite v5.050
848d926ebd4addacacd294dc84e35d9d4ae8078c. See verification/m10/object-random.json
for hashes and commands. Build count01/build, directed count01/rand85,
focused rand85replay. X is complete, with 884 framework successes,
826 simulated successes, 58 without simulation, 1353 failures and one skip.
Compare all 2238 IDs and SHA256s to X, inspect every loss and signal.
Verify the five focused gains and both former parser timeouts. No automatic
credit or pooling of retries. Keep the two simulation modes distinct.

Next, group the 64 focused first diagnostics requiring solving by actual
syntax. Start with integral equalities and fixed intervals, contradictory
constraints, disabled fields as constants and inherited constraints. Preserve
typed expressions in the frontend before solving. Reject any incomplete
lowering and check candidates independently before writeback. Keep all
three ports aligned or extend [issue 23](https://github.com/jeffadickson/velosim-frontend/issues/23).
Also investigate the eight remaining focused simulation failures.

## Historical handoff

## Gate X running after inertial delays and host contract fixes

Ubuntu-24.04 /tmp/m10dev1212/python2238x started 2026-12-14 04:48 UTC
using run-x.sh with seven workers and Z3/jq preflight. Inspect pid-active,
active.log, campaign.log, exit, source-diff.txt, summary.json and drivers.jsonl.
Avoid overlapping campaigns. Compiler 45b3e3c63923ef05543851175170c35989c2caff,
adapter 78eda4eaf3211b8d2e036f8659e3d35d4494c44a, frontend
faa768e66674b0d32958a85f8927968ade7adb2a, v5.050
848d926ebd4addacacd294dc84e35d9d4ae8078c. Check hashes against
verification/m10/inertial.json and host-contract.json. Linux build in
count01/build, final directed runs in count01/net79 and net79replay.
The earlier net78 replay exposed two array exceptions. Both should now
produce VFE_UNSUPPORTED_NET_DELAY at line 9.

Reconcile every ID and driver hash against W. Separate framework successes
from simulated successes. W had 889 framework, 829 simulated successes,
60 without simulation, 1348 failures and one skip. Verify both gains
t_net_delay_timing and t_timing_nested_assignment_on_lhs. Both use
t_net_delay.v. Check withdrawals t_trace_string_fst_sc and t_trace_scstruct
and inspect every further change. Never grant credit based on driver status.

Prioritize the class randomization family. First identify what survives
elaboration of rand, randc, constraint blocks and inline with in C++,
C# and Rust. Probe packed reload. Start with a simple rand byte next to
a non-random field, inherited fields, a disabled field, an unsatisfiable
constraint and same-seed replay. Missing constraint metadata must block
generation before unrestricted randomization is enabled. Keep unsupported
diagnostics for unresolved cases. Inspect t_process_rand_state for RNG
ownership and t_randomize_method for aggregate scope. A separate open
timing group is t_risefall_delay including primitive buf delays.
Keep four-state qualification separate. See M10-qualification.md in the
frontend checkout for all three port commands and evidence references.

## Gate W running after assertion and output handle fixes

Ubuntu-24.04 /tmp/m10dev1212/python2238w started 2026-12-14 03:54 UTC
with run-w.sh and seven workers. Check pid-active, active.log, campaign.log,
exit, source-diff.txt, drivers.jsonl and summary.json. Avoid concurrent
campaigns. Compiler a97c68c4c5b9cfab306c6594ec01fc9960fad6c1 and frontend
2fbbdd609478e235488a946820a59835b83771ec, suite v5.050
848d926ebd4addacacd294dc84e35d9d4ae8078c. Compare compiler SHA256 with
verification/m10/class-output.json. Check the adapter against wait-status.json.
The count01/build and port77 executables were identical. Z3 and jq passed
preflight. No changes to frontend or upstream test sources.

Reconcile each ID and driver hash against python2238v. Separate driver_ok
from driver-ok-* classifications. V had 883 framework successes including
60 without simulation, 823 simulator successes, 1354 failures and one skip.
Investigate every loss and all six gains listed in class-output.json.
Inspect wait signals on timeouts and t_constraint_global_randmode_subobj.
Preserve raw first run. No qualification by marker or retry.

Next reproduce inertial delay cancellation in t_net_delay_timing and
t_net_delay_timing_sc and distinguish t_timing_nested_assignment_on_lhs.
Compare rapid pulses and delayed updates against the separate pinned
reference under ref5050 with VERILATOR_ROOT set to that directory and
VERILATOR_BIN unset for reference work only. Add a failing short pulse
test before changing scheduling. Also revisit the reset and final NBA
disagreement recorded in strong-eventually.json. Keep compatibility
and four-state modes separate. The class randomization backlog remains
large and needs constraint representation and validation across ports.

## Gate V running after dependent defaults and clock recognition

Ubuntu-24.04 /tmp/m10dev1212/python2238v started 2026-12-14 02:39 UTC.
Check pid-active, active.log, campaign.log, exit, source-diff.txt and
summary.json. Avoid overlapping campaigns. Seven workers, Z3 and jq
preflight passed. Compiler 0d4f6f8688d37d6fcf22170a3ebe57b68f06ebff
and frontend 2fbbdd609478e235488a946820a59835b83771ec. Suite v5.050
848d926ebd4addacacd294dc84e35d9d4ae8078c. Check the binary against
verification/m10/initial-clocks.json. Reconcile all 2,238 ID and driver
hash pairs against U. U reported 878 raw, 1,359 failures, one skip,
60 successes without simulation and zero automatic qualification credit.

The focused class comparison restored all four U losses and gained
t_resize_lvalue. Check every loss in V. See dependent-types.json and
https://github.com/jeffadickson/velosim-frontend/issues/22 for deferred
C# and Rust work. The port73 command in initial-clocks.json isolates
t_multidriven_class. Implicit port after an output loses the initialized
handle. Explicit input works. Verify against pinned Verilator 5.050
and distinguish direction from aliasing before changing port semantics.

Clock recognition passed timed API tests but changed no driver outcome
in the 54-case subset. Inspect t_timing_clkgen3, t_clocking_out_on_change
and four s_eventually drivers with operator 92. Prioritize the measured
remaining family with live positive and negative probes. For delayed
edge bodies account for precision rounding, NBA visibility and ignored
reentrant edges while suspended. Keep two-state and four-state separate.

## Previous handoffs

## Gate U running after extern binding and method copy-back

Ubuntu-24.04 /tmp/m10dev1212/python2238u started 2026-12-14 01:47 UTC.
Verify pid-active, active.log, campaign.log, exit, source-diff.txt and
summary.json before scheduling any further full run. Seven workers.
Z3 and jq preflight passed. Compiler 7df03025aa5706bb4b824339e495b3230e5ccac3
and frontend a8db6beed7ef3924163da9982ea39fd9abfc4961, v5.050
848d926ebd4addacacd294dc84e35d9d4ae8078c. Binary hash and build
commands are in verification/m10/task-copyback.json. Compare all 2,238
IDs and hashes against T. T had 873 raw, 1,364 failures and a skip.
There were 60 successes without simulation and no qualification credit.

The two overlapping subsets are documented in extern-specialization.json
and task-copyback.json. Check every loss, especially t_class_new_noparen
(real arguments) and t_class_param_typedef_extends (trailing dependent
defaults and nested actuals). Implement canonical primitive type keys,
then bind defaults in declaration order using the earlier actuals.
Reject unresolved types. Preserve coverage for unsupported real storage
until generated storage and arithmetic are genuinely supported.
Check t_multidriven_class line 104 and t_resize_lvalue line 63.
Track C# and Rust with https://github.com/jeffadickson/velosim-frontend/issues/21.

For broader prioritization, remeasure U. In T, 105 generation failures
began with class randomization diagnostics, 36 with procedural delay,
28 with fork_stmt and 23 with forever_stmt. These first-error groups
do not measure the full number of affected tests. Prioritize a measured
scheduler group after the new losses. Never grant credit to stubs.

## Historical handoffs

## Gate T running after specialization and model ownership

Ubuntu-24.04 /tmp/m10dev1212/python2238t started 2026-12-14 00:45 UTC
with seven workers. Z3 and jq preflight passed. Check pid-active,
campaign.log, active.log, exit, source-diff.txt and summary.json. Avoid
overlap. The copied release executable hash matches static-identity.json.
Compiler f66daef2a26336385ca2ad0b7e37ef8342cc4ad9 and frontend
61720efd721a9cbbd4a8dbd4083cd178295ceb6f use the unchanged v5.050
suite at 848d926ebd4addacacd294dc84e35d9d4ae8078c. Reconcile all
2,238 IDs and driver hashes against S. Inspect every loss. S ended at
868 raw, 1,369 failures, one skip and zero qualified. S gained
t_foreach_class and lost t_class_param_extends3 versus R.

See verification/m10/static-identity.json for focused results and replay.
Investigate t_class_extern2 with the Atail/Btail counterexample first.
The C++ elaborator currently binds out-of-line bodies to the root class.
Retain definitions by declaring graph and replay after populating local
type bindings. Extend type keys beyond class pointers, preserving string
identity through method formals, temporaries, return and assignment.
Check long equal-suffix strings and unequal lengths with live reads.
The 5.020 reference only ran the inline variant. Investigate the void
declaration in t_class_type_param_upcast_all. Keep frontend issue 20
current for deferred ports. Run focused tests before the next full gate.

## Earlier handoffs

## Gate S running after scoped handles and package aliases

Check Ubuntu-24.04 /tmp/m10dev1212/python2238s pid-active, active.log,
campaign.log, exit, source-diff.txt and summary.json. Do not overlap.
Seven workers, Z3 and jq preflight passed. Compiler
285fb5e2f1a0f7391836b48e27ce7331160fba86, frontend
2079bf3ad908e8980c1445a40b59c84bd4f389ac. Compare S with python2238r.csv
by all 2,238 IDs and hashes. R had 868 raw, 1,369 failed and one skip,
zero qualified. Focused runs gained t_foreach_class and lost
t_class_param_extends3 on a previously fabricated null in an uncalled
static method. Check for other losses. See verification/m10/scoped-handle.json
and package-self-type.json for binaries, commands and mutation evidence.

Next resolve qualified class static properties in t_class_param_extends3,
with a permanent live read/write test. Investigate distinct specialization
storage before accepting default parameters. See docs/m10-root-causes.md
for remaining constructor groups. Scratch count01/ctor67debug has the
pre-fix diagnostic compiler and logs. Current release count01/build has
both fixes. [Frontend issue 19](https://github.com/jeffadickson/velosim-frontend/issues/19)
tracks missing nonparameterized class aliases in C# and Rust. All three
ports passed packed package alias tests. Prior launches are historical.

## Gate R running after three-port streaming repair

Inspect Ubuntu-24.04 /tmp/m10dev1212/python2238r pid-active, active.log,
campaign.log, exit, source-diff.txt and summary.json. Seven workers,
Z3 and jq preflight verified. Do not overlap. Compare all 2,238 IDs and
driver hashes with Q. Q had 866 raw successes, 1,371 failures, one skip,
zero qualified. Recheck t_stream2 and t_stream3 cycle, CRC and sums and
watch t_reloop_local native time (86.7 seconds on Q, deadline 90).
Compiler 8422c89361a752e3e595f55843444fb90495be0d with frontend
69f0994fd138d377f80ad83a2fb664ca7c01cd6c. See partial-stream.json
in verification/m10 for commands, hashes and measured scope. Release
build under count01 includes compiler_partial_stream.

Next investigate the 23 unresolved new calls using docs/m10-root-causes.md.
Start with t_class_param_mod and t_class_param_pkg. Separate constructor
resolution from missing library behavior. Keep all ports aligned.
Previous launch notes are historical.

## Gate Q running after compiler partitioning

Check Ubuntu-24.04 /tmp/m10dev1212/python2238q pid-active, active.log,
campaign.log, exit, source-diff.txt and summary.json. Avoid overlap.
Seven workers, Z3 and jq preflight passed, original v5.050. Compiler
f4718d8960fef4c712e20b946735c0f4f57c070b and frontend
5434d8d45578d7387a01b486275b0bd01c2f124a. See verification/m10/comb-chunks.json
for binary hash and replay. Reconcile Q with python2238p.csv on all 2,238
IDs and hashes. P had 865 raw, 1,372 failures and one skip. No promotion.
Inspect stage times for t_reloop_local, t_gate_chained and t_stream3.
The focused reloop run only emitted the completion marker.

Next fix partial reversed streaming slices across C++, Rust and C#.
See docs/m10-root-causes.md. Red example in stream66red/partial.sv
under the WSL root. Keep fresh builds separate from the frozen gate.
Previous launch notes are historical.

## Gate P launched after relative wait implementation

Check Ubuntu-24.04 /tmp/m10dev1212/python2238p pid-active, active.log,
campaign.log, exit, source-diff.txt and summary.json first. Do not
overlap campaigns. Seven workers and the original v5.050 suite with
Z3 and jq preflight. Compiler 76d2d02814d220a55b8d650d8235c8cdb2cb6e24,
frontend 5434d8d45578d7387a01b486275b0bd01c2f124a. See relative-wait.json
in verification/m10 for binary and suite hashes, focused results and
the Icarus limitation. Compare P against python2238o.json and .csv on
all 2,238 ID and hash pairs. Verify t_timing_wait2 output against its
golden file and retain the t_timing_wait1 check. O finished with 864
raw acceptances, 1,373 failures and one skip, zero qualified.

Next investigate compiler timeouts using native-timeouts-o.json and
docs/m10-repair-plan.md. Profile data in compile64/t_stream3/profile.json
under the same WSL root. Prototype combinational item partitioning in
isolation. Preserve scheduling order and measure both compile cost and
simulation throughput before promotion. Prior launch notes are historical.

## Gate O active on corrected wait implementation

Inspect Ubuntu-24.04 /tmp/m10dev1212/python2238o, pid-active, active.log,
campaign.log, exit, source-diff.txt and summary.json. Seven workers with
Z3 and jq verified. Gate N and cond63final completed. Do not rerun those
jobs or overlap the live campaign. See verification/m10/conditional-wait-release.json
for the source pair, binary hash, 11 passing CTests, 122 C++ frontend tests
and 23-driver replay. All ten t_timing_wait1 stages ran. The missing queue
mutation reached the timeout stop. No new raw gain from this repair.

Compare all 2,238 IDs and hashes to python2238n.json and python2238n.csv.
N recorded 864 acceptances, including 60 with no simulation and one
confirmed false acceptance. Check the actual O t_timing_wait1 output
before assigning a disposition. Investigate prior native timeouts
t_reloop_local, t_gate_chained and t_stream3 separately. The next
conditional-wait case t_timing_wait2 requires pure indexed predicates
and a delay relative to the actual wake time. Keep fork, edge and
four-state limitations explicit. Earlier entries below are historical.

## Conditional wait correction pushed, release verification queued

Gate N below uses the older binary. Check both jobs before starting any
campaign. In Ubuntu-24.04 /tmp/m10dev1212/count01, cond63final.pid
and cond63final.log identify the queued release job (script cond63final.sh).
It waits for Gate N summary.json and the earlier cond63-test.log summary.
The first cond63 build **predates the pin correction**. Its conditional
test can fail on the added input transition. Do not publish it as the
final result. The queued job checks hashes, copies wait63final/cpp_codegen.cpp
into the release tree, rebuilds, runs frontend and focused CTests, then
replays original wait drivers and controls in ../wait63replay. Check
cond63final-build.log, cond63final-fe.log, cond63final-test.log,
../wait63replay/campaign.log, and COMPLETE in cond63final.log. Never
launch an overlapping replay. Inspect failures and preserve all outputs.
If the job fails before starting the build, inspect the guard and logs
before restarting from the workspace root. Use fresh output paths.

Pair VeloSim dbe3a042f4199511df8129a45ee593bf4243bbf2 and frontend
5434d8d45578d7387a01b486275b0bd01c2f124a. See conditional-wait.json
under verification/m10 for instrumented evidence. The 24 seeded transitions
matched Icarus including the last at time 147. Reconcile N against M
separately, retain the t_timing_wait1 historical false acceptance and
review timeouts under concurrent load. Verify the new binary on the
original driver including the actual completion text and failure path.
Run a fresh full gate only after both jobs and focused checks finish.
Further work includes dynamic delays following a wait, mixed edge and
level controls, predicate side effects and four-state semantics.

## Historical P0 conditional wait finding

After checking the live Gate N job below, prioritize VSIM-M10-QUAL-063.
See verification/m10/wait-condition.json. Gate M accepted t_timing_wait1
after omitting the wait bodies and finishing at tick 1 with no output.
Preserve raw ledgers and withhold credit. Both M and N binaries reproduce
the minimal failure. Conditional wait is distinct from wait fork.
Preserve WaitStmt, condition and controlled statement in all three ports,
verify round trips, and fail closed with a located diagnostic until
suspension and re-evaluation work. Keep the positive checker strict.

## Gate N launched after static fork changes

Inspect Ubuntu-24.04 /tmp/m10dev1212/python2238n pid-active, active.log,
campaign.log, exit, source-diff.txt and summary.json first. Do not overlap
a running campaign. Started seven workers with Z3 and jq verified.
Compiler 8491a341fd1b0bfd2081fcebd60244d5b4da8ed2 and frontend
54bbd3e6ad141879557cbe9c75044397b178b7ac, same original v5.050
848d926ebd4addacacd294dc84e35d9d4ae8078c and adapter as M.
See verification/m10/detached.json for binary hash and replay commands.
Compare N to M by all 2,238 IDs and hashes. Review any newly exposed
failures from wait fork and disable fork previously omitted by frontend.
M finished at 861 acceptances, 1,376 failures and one skip, zero qualified.
The separate 90-driver replay went from five to nine including one new
compile-only acceptance. Do not add these to M.

Continue from docs/m10-repair-plan.md. Preserve the distinction between
static schedules and dynamic controls. All three frontend ports changed.
Use the paired CMake target with its feature definitions and rebuild all
old UHDM. Verify wait statements survive frontend lowering before enabling
more fork child forms. Prior launch notes below are historical.

## Gate M launched after postponed monitor fix

Inspect Ubuntu-24.04 /tmp/m10dev1212/python2238m pid-active, active.log,
campaign.log, exit, source-diff.txt and summary.json first. Do not overlap
a running campaign. Original 2,238 v5.050 drivers, same frontend, adapter,
seven workers and Z3/jq environment as L. Compiler 476e3a82d8462ab8ee162f10ebe4a3b2691eb307,
binary SHA256 0fccece2a90d55f3d0ba0896de2d8766c9b4409eebf7633047986a88b305fef9.
Reconcile all IDs and hashes against L and review gains and losses.
L is complete at 857 raw acceptances, 1,380 failures, one skip, zero
qualified. See verification/m10/python2238l.json and postponed-monitor.json.
The four focused recoveries are separate until M finishes.

For the next scheduler group, 143 distinct L drivers reported fork_stmt,
event_control or forever_stmt. Find their sorted IDs in monitor60/*.ids
under the same WSL root or grep the L vlt_compile.log files for
^codegen error: unsupported statement followed by each kind. Thirteen
drivers have both fork and event controls, five fork and forever, seven
forever and event controls. Inspect actual join and delay shapes before
implementation. See docs/m10-repair-plan.md. Previous launch notes below
are historical.

## Gate L launched after two-state calendar repair

First inspect Ubuntu-24.04 /tmp/m10dev1212/python2238l, pid-active,
active.log, campaign.log, exit, summary.json and source-diff.txt.
Do not overlap a live campaign. Started with seven workers and successful
Z3 and jq preflight on dd646314f2333c95933993f7c2373cc2dcf40be4,
frontend e321424eb59f8f52018f35bff0864de9b0d00f1f, original v5.050
848d926ebd4addacacd294dc84e35d9d4ae8078c. The tested compiler binary
is identical to calendar59/test_regress/velosim_cc. Adapter and binary
both changed since K. Compare L against K by driver ID and hash,
review gains, losses, skips and native failures, and publish a separate
ledger. Preserve all 2,238 IDs. No qualified total yet.

See verification/m10/clock-calendar.json and docs/m10-repair-plan.md.
Eight focused CTests passed plus the expanded calendar API replay.
To reproduce after checking the build directory, run the ctest options
in that JSON from the count01 source/build parent. The focused replay
gained two clock cases beyond the three earlier wait gains. Next isolate
t_sys_monitor_changes and group remaining mixed delay/event controls
by process shape. Keep the fast two-state scheduler and four-state
semantics separate. Older sections below are historical.

## Gate K reconciled and scalar waits replayed

K repeated J with Z3 and jq available. Across 2,238 original drivers K
recorded 852 acceptances (793 simulated, 59 without simulation), 1,385
failures and one skip. Zero qualified. Four gains and no losses against I.
Treat t_concat_string as unstable after an earlier compiler crash.
See verification/m10/python2238k.{json,csv} and edge-replay.json.
The separate 67-driver replay on 3bc264d gained three acceptances over K.
Keep these results separate. Older instructions about waiting for K are obsolete.

## Directed initial waits implemented after Gate K launch

Check Gate K below first. After K finishes, reconcile it against I.
The active Linux count01/build/bin/velosim_cc has since been rebuilt
with [direct scalar initial waits](../verification/m10/initial-edges.json).
Run a focused original driver replay using this binary in a fresh copy
of v5.050. Copy current tools/M10Qualification velosim_backend.py,
velosim_results.py and upstream_host.cpp, run python3 velosim_backend.py
from test_regress and use python3 velosim_driver.py --velosim -j 4 with
explicit t/ID.py paths. Export the tools2238 paths from run-k.sh
and VERILATOR_BIN=/usr/bin/verilator_bin. Compare against K, including
t_case_priority_overlap, t_assert_preponed_nba, t_event_control,
t_event_control_timing, t_interface_array3, t_nba_hier and positive
clock controls. Verify checks still reach failure when outputs are
corrupted. No focused replay yet because K is in progress. Extend
continuations to mixed deadlines and inactive regions with evidence.
Historical instructions to sync the old incremental build are obsolete.

## Gate K launched after a dependency failure in J

Check Ubuntu-24.04 /tmp/m10dev1212/python2238k pid-active, active.log,
campaign.log, exit, source-diff.txt and summary.json. PID 1820479 began
with verified Z3 and jq from tools2238/pkg/usr/bin and libraries in
tools2238/pkg/usr/lib/x86_64-linux-gnu. Same compiler, frontend and
adapter as J. Compare to I by ID and driver hash. Preserve J separately
as infrastructure-affected (124 missing dependency skips). The new
adapter preflight is for subsequent runs. No overlapping campaigns.
Gate J launch instructions below are historical.

Use the [failure-driven repair order](m10-repair-plan.md) and
[per-driver queue](../verification/m10/repair-h.csv). Gate I is the
latest full ledger. Use the focused results below separately.

## Gate J running after assertion action changes

First check Ubuntu-24.04 /tmp/m10dev1212/python2238j. Use pid-active
and active.log. The initial detached launch exited before creating
campaign.log or test_regress/obj_velosim. The Windows-held WSL run
started as PID 1799727. Check campaign.log, exit, source-diff.txt,
drivers.jsonl and summary.json. Reconcile every ID and driver hash
against I. Report gains, losses, timeouts, aborts and any missing rows.
No concurrent campaigns. Compiler d44969ca66426ee4d8f891534d39a207a6c06048
and frontend e321424eb59f8f52018f35bff0864de9b0d00f1f. The binary is
count01/sva56final/velosim_cc. This uses the final release codegen object
linked before the static compiler archive. The incremental count01/src
and build still have the earlier single-worker correction. Sync the
current compiler source and tests/native/sva_actions.cmake into that
isolated build before further changes and rebuild with CMake.

[Assertion replay](../verification/m10/sva-actions.json) advanced both
previous native failures. Removing each generated counter update in
scratch models produced the expected failures of 0 versus 26 and 66.
No unverified driver credit. t_assert_sampled still fails on default
assertion termination and final hit counts. Check sampled-value and
failure policy separately. Move to scheduling and event controls in
the repair plan, starting with the suspended initial and periodic edge
pair, zero delay and repeated evaluation controls. Check the current
Gate J distribution before sizing the group.

## Indexed updates complete for direct fixed-array tests

Pair this checkout with frontend e321424. See the
[12-driver replay](../verification/m10/indexed-updates.json).
Ubuntu /tmp/m10dev1212/rhs19 contains the latest focused replay.
t_select_bound_side_effect no longer fails simulation but the original
driver checks --stats. Do not fake this artifact. The current two-state
work does not address the separate four-state emitter.

Historical reproducer for [assertion action NBA storage](../verification/m10/sva-action-red.sv).
From an isolated build with the source available as action.sv, use
velosim_cc --cc --verilator-compat --prefix Vt --top t --Mdir model action.sv
then clang++-19 -std=c++20 -x c++ -fsyntax-only -Imodel model/Vt.h.
Both n_s3_passes and n_s4_failures are undeclared. Baseline scratch
is count01/sva-action-red. Discover action writes before finalize_parts
and account for scheduling. _sva_tick currently runs before eval_p0,
whose snap0 overwrites N0 with R0. Ensure the action survives and is
visible after the event, even with no sequential design process.
Drive reset, pass, fail and pass on four rising edges. Check passes,
failures and sampled at falling edges for (0,0,0), (1,0,0), (1,1,0),
(2,1,1). Include t_assert_bang_in_seq and t_property_disable_iff_held.
Check live jobs before launching the next focused or full campaign.

## Gate I reconciled and frontend actions corrected

[Gate I](../verification/m10/python2238i.json) has 2,238 unique first
attempts matching H by ID and Python hash. 848 accepted including 59
without simulation, 1,389 failed, one skipped, zero certified. Four
gains and one loss (Clang crashed compiling t_concat_string). The
[separate five-driver replay](../verification/m10/actions18.json)
retains the loss and the two newly diagnosed unsupported assumptions.
Frontend 940069b supersedes 458f7b4 for new work. See frontend
M10-qualification.md for the three-port results and limitations.

Historical starting point for single evaluation of indexed updates. At 940069b
lower_expr_as_stmt lowers the LHS twice for compound and ++/-- forms.
Do not infer identity from matching text or source coordinates. Carry
explicit update identity and cache the resolved index through the old
value, write and result in cpp_codegen.cpp. Include an ordinary
assignment with two distinct method calls as a negative control.
Then address assertion NBA shadows. Inspect eval_p0 initialization
before moving action discovery since _sva_tick runs before eval_p0.
Check for live jobs before further work. Gate I is complete and its
launch instructions below are historical. WSL replay root is
/tmp/m10dev1212/actions18. Keep the next full campaign separate.

## Gate I launched

Inspect Ubuntu-24.04 /tmp/m10dev1212/python2238i before any new run.
Check pid, campaign.log, run-i.log, exit, source-diff.txt, summary.json
and drivers.jsonl. Reconcile all IDs, hashes, gains, losses and
timeouts against Gate H. VeloSim 9622e5e and frontend 458f7b4 ran
the [94-driver replay](../verification/m10/oscillators.json) before
the full launch. Raw focused evidence is in /tmp/m10dev1212/oschost01.
Prioritize event controls and suspended initial processes, or isolate
the missing assertion-action NBA shadows in t_property_disable_iff_held.
Keep four-state periodic scheduling explicitly unsupported until tested.

## Gate H completed

Use [Gate H](../verification/m10/python2238h.json) and matching CSV.
Reconciliation complete. Earlier launch details are historical.

## Gate H launched

Inspect Ubuntu-24.04 /tmp/m10dev1212/python2238h first. Check pid,
campaign.log, run-h.log, exit, source-diff.txt, summary.json and
drivers.jsonl before any new campaign. Compare all hashes, gains,
losses, timeouts, native crashes and finish races against Gate G.
This run pairs VeloSim a43bf86 with frontend 458f7b4, seven workers.
[Interface replay](../verification/m10/interface-type-widths.json)
is in /tmp/m10dev1212/ifacehost01. C# and Rust parity remains
[issue 18](https://github.com/jeffadickson/velosim-frontend/issues/18).
Inspect remaining interface failures and prioritize large families
such as internal oscillator scheduling and randomization. Preserve
the first-run evidence and two-state/four-state separation.

## Gate G reconciled

Use [Gate G](../verification/m10/python2238g.json) and the matching CSV
as baseline. The following launch entries are historical.

## Gate G launched

Read Ubuntu-24.04 /tmp/m10dev1212/python2238g first. Check pid, campaign.log,
run-g.log, exit, summary.json, drivers.jsonl and source-diff.txt. Reconcile
all 2,238 records against F, including all gains, native crashes and any
status 5. The compiler uses VeloSim 6f9e614 and frontend b17dbc8. See
[focused results](../verification/m10/class-type-widths.json) and
[open C# and Rust parity](https://github.com/jeffadickson/velosim-frontend/issues/17).
Avoid overlapping runs. Next trace interface localparams through
resolve_actual_iface_params and eval_const_struct_param. Preserve the
mixed argument and alias regressions and keep two-state results separate.

## Gate F completed

Use [Gate F](../verification/m10/python2238f.json) and its CSV as baseline.
All 2,238 drivers have been reconciled. The native Clang crash for
t_concat_string has a preprocessed reproducer under
python2238f/test_regress/obj_velosim/t_concat_string/build0.
The following launch details are historical.

## Gate F launched

Inspect Ubuntu-24.04 /tmp/m10dev1212/python2238f before any new campaign.
Check pid, campaign.log, run-f.log, exit, source-diff.txt, drivers.jsonl
and summary.json. This is 8dd625d with frontend cda67ed, seven workers.
Reconcile against E including every driver digest and status 5 finish
race. Do not count t_mod_param_class_typedef7 as a success.
See [child delays](../verification/m10/child-delays.json) for focused
evidence under /tmp/m10dev1212/childhost03. Next isolate the interface
parameter and type width failures in m10-root-causes.md. Preserve
three-port frontend parity or file an issue for outstanding ports.

## Gate E completed

Use [Gate E](../verification/m10/python2238e.json) and its CSV as baseline.
Ubuntu-24.04 /tmp/m10dev1212/python2238e contains the original evidence.
All 2,238 driver IDs and digests matched D. No pending collection.
Prioritize hierarchical delays and review the native t_reloop_local timeout.

## Timing adapter checkpoint

See [310-driver replay](../verification/m10/timing-host.json).
Gate D remains the full baseline. The timing host reduced focused adapter
rejections from 306 to 237. Inspect the 54 newly reached generation
failures and the seed diversity failure under Ubuntu-24.04
/tmp/m10dev1212/timinghost03/test_regress. Check for active jobs before
a new full campaign. No frontend change required for host scheduling.

## Current baseline — Gate D completed

Use [Gate D](../verification/m10/python2238d.json) and the matching CSV.
The isolated Ubuntu-24.04 campaign /tmp/m10dev1212/python2238d finished
and was reconciled. No remaining collection work. Check current jobs
and tips first. Continue from 4ad4990 and frontend cda67ed or newer.
Prioritize the 306 adapter rejections and 748 generation failures by
family. Keep nested shape checks and lexical scope tests as controls.
See [current status](m10-development-status.md) for comparisons.

## Nested sequence checkpoint

Use frontend cda67ed with the current simulator. Both previously false
successes passed the corrected oracle in [focused testing](../verification/m10/nested-sequences.json).
C# and Rust parity remains [issue 16](https://github.com/jeffadickson/velosim-frontend/issues/16).
Check Ubuntu-24.04 /tmp/m10dev1212/python2238d for an active or completed
campaign before scheduling more work. Keep replays separate. Next review
the shared t_dynarray and queue failure families and timing rejections.
Nested indexed access and four-state sequence support remain open.

## Post-C scope correction

[Scope evidence](../verification/m10/display-scope.json) covers a
70-driver focused group using the stricter oracle. t_class_name now
passes without diagnostics. Address t_dynarray_concat next. Trace
nested shape and element typing from the frontend through storage
and %p formatting. Keep counts separate from C and retain the
diagnostic check. No full run followed this focused change.

## Latest handoff — Python simulator gate C

Three campaigns completed. Check the branch and active jobs before
starting another. See [ledger C](../verification/m10/python2238c.csv),
[replay](m10-qualification.md) and [failure matrix](m10-root-causes.md).
Preserve A, B and C separately. All use the same 2,238 IDs. The latest
adapter adds VSIM_ORACLE after C. Run the next complete gate after a
meaningful correction. Prioritize remaining silent errors, especially
%m scope names and nested container %p formatting. Use t_class_name
and t_dynarray_concat as negative controls until corrected. Review
the 187 host/PLI/timing rejections and 121 randomization diagnostics
as groups. Keep four-state checks independent. No pending collection
is required for campaigns A through C.

## Historical startup notes

The gate is now the 2,238 original v5.050 Python simulator drivers.
See [replay](m10-qualification.md#current-gate--2238-original-python-simulator-drivers).
First check Ubuntu-24.04 /tmp/m10dev1212/python2238a/campaign.log,
exit and active jobs. Do not overlap the first run or modify its inputs.
After exit copy tools/M10Qualification/velosim_results.py into that
run's test_regress and run python3 velosim_results.py there once.
Reconcile against scheduler counts and compare original t/ file hashes.
Publish the CSV and summary. The [fixed-array replay](../verification/m10/fixed-compare.json)
passed after the fix. Preserve the original failure. Check member slices
in t_array_in_struct next. Keep directed tests, the 758-source
screen and the old 1,112 inventory separate.

## Prior diagnostic screen

Resume from [literal coordinates](../verification/m10/literal-coordinates.json)
using 08e918b and frontend cfafed7. Verify both development tips and jobs
before reusing the independent clones. Rebuild the C++ frontend and compiler
together because the options layout changed. Review [checked indices](../verification/m10/checked-indices.json)
and [indexed patterns](../verification/m10/indexed-patterns.json). The
[per-ID screen](../verification/m10/generation-08e918b.csv) covers 758
diagnostic inputs. The 1,112 historical contracts remain unavailable.
Deferred C# and Rust work is in frontend issues
[14](https://github.com/jeffadickson/velosim-frontend/issues/14) and
[15](https://github.com/jeffadickson/velosim-frontend/issues/15).
The earlier checkpoints follow.

Start with [fixed results](../verification/m10/fixed-results.json)
using 232b6fe and b1fbb4a, then [sequence effects](../verification/m10/sequence-effects.json).
The upstream set of 758 sources is a generation screen only.
Keep the three newly exposed rejections visible. Earlier history follows.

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

1. Start with t_slice_init. The old model stopped at line 36 after
   losing dimension direction. The new length guard rejects lines
   24 and 27. Preserve original unflattened dimensions for nested
   initializer traversal, whole assignments and partial row writes.
   Use mixed ascending and descending ranges and explicit out-of-range
   coordinates. Keep t_array_pattern_side_effect, t_mem_multidim,
   checked_index and indexed_pattern as controls. Test declaration
   initializers separately from direct indexed assignments.
   Next implement fixed class method returns
   and conditional array selection for t_slice_cond_side_effect and
   t_slice_cond_2d_side_effect. Recheck the t_class_new_this clone.
   For t_func_automatic_clear require the counter, row and two-model
   probes in addition to the screen marker. Keep delay and NBA
   lifetime rejections until scheduling supports them.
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

## Root selection and dependencies

[Focused evidence](../verification/m10/root-selection.json) records the
two timed-out CTest scripts and separate replays. The initial Python
campaign remains on 08e918b with adapter 0246c4f. Its completion watcher
creates drivers.csv, drivers.jsonl, source-diff.txt and summary.json
after exit. Check for these before invoking the exclusive collector.
Keep focused-drivers.csv separate. The dependencies replay selected the
first 57 solver/jq skips. Root selection replay included the first 38
name failures and 16 more from dependencies. Check for later failures
by ID. The Ubuntu tools are under /tmp/m10dev1212/tools2238/pkg/usr
in bin and lib/x86_64-linux-gnu. Scope PATH and LD_LIBRARY_PATH to
the replay only.

## Wave 231 Complete (VSIM-M10-QUAL-394 / VFE-M10-INTERVAL-232) — Next Steps

Wave 231 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `fdfc0f79ff99506fba2a2c96af643619bf030c2d`, `pin512`; `VeloSim`: `build451`, `velosim_csharp_uhdm` `b5558ae5953166579ba4d99255aad2a7d8e3bb4a4ce339f27f89d5fe4c758d89`, `velosim_cc` `a5b0663afaa99b4da3c3c8dc15f1e71998d58e7d6108af1602bddbeff4e91fca`). All fast gates passed (`352/352` `Vfe.Tests`, `233/233` `Vfe.FuzzTests`, `59/59` fast CTests, `41/41` `velosim_contracts.py`, `3/3` `host_contracts.py`, `40/44` focused Verilator v5.050 drivers).

Recommended next steps:
1. Run the full 2,238-driver **Inventory X** (`cs2238x512`) against `pin512` + `build451` and reconcile against Inventory W (`cs2238w511`: `1,384/2,238` `driver_ok`, `1,316` simulated, `68` `no-simulation`, `1` skip, `853` failed).
2. Run `velosim_reach.py` on all newly recovered positive simulations and re-audit `All Finished` early-termination cases (including `t_assigndly_dynamic` / `t_assigndly_dynamic_delay`).
3. Start **Wave 232**: nested unpacked struct arrays (`t_unpacked_struct_eq`), non-zero clocking input/output skews and intra-assignment cycle delay `##N` (`t_clocking_timing1`), and the top remaining failure families from Inventory X.
4. Re-run `compiler_csharp_packed` (318+ probes) and Coverlet/mutation checks once Wave 232 lands (or before milestone sign-off).

## Waves 236–241 Pushed (VSIM-M10-QUAL-400 / VFE-M10-INTERVAL-236) — Next Steps

Waves 236–241 are committed and pushed on `codex/m10-completion` (`velosim-frontend`: `8a304b157560742d34e90b7bcf24b3187014a27f`). Both repos are compile-verified (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: `velosim_csharp_uhdm`, `velosim_cc`, `velosim_compiler_tests` `[6/6]`). Runtime test execution is deferred per user direction; Wave 242 fixes continue on top of this checkpoint.

## Wave 242 Pushed (VSIM-M10-QUAL-401 / VFE-M10-INTERVAL-237) — Next Steps

Wave 242 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `ad52621be75523c3d3e81886fb681049d04c6abc`). Both repos are compile-verified (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: `velosim_csharp_uhdm`, `velosim_cc`, `velosim_compiler_tests` `[6/6]`). Runtime tests are deferred per user direction.

Next candidates to tackle (from Inventory X `cs2238x514`):
1. Run `Vfe.Tests`, `Vfe.FuzzTests`, `velosim_compiler_tests`, fast CTests, and Inventory Y when ready to execute tests.
2. `t_class_format` (`m_other` implicit return variable shadowing in `UhdmElaborator.Classes.cs` / `Modules.cs`).
3. `t_concat_init_array_functions` (fixed unpacked array call argument lowering for unpacked concatenations).
4. `t_math_shortreal` line 85 (`$bitstoshortreal($shortrealtobits(1.414)) != 1.414` literal precision).
5. `t_queue_slice` line 131 (bounded queue assignment truncation `qi[$:5] = ri;`).
6. `t_stream_unpacked_struct` line 166 (left-justified streaming RHS assignment).

## Wave 243 Pushed (VSIM-M10-QUAL-402 / VFE-M10-INTERVAL-238) — Next Steps

Wave 243 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `53d2435e3e6c5b8b2c89a5780642ef206c11d206`). Both repos are compile-verified (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: `velosim_csharp_uhdm`, `velosim_cc`, `velosim_compiler_tests` `[6/6]`, zero warnings). Runtime tests are deferred per user direction.

Implemented in Wave 243:
- `t_sys_fread` (`VpiNullOp` omitted positional args in `$fread`/`$readmem*`/`$writemem*`).
- `t_unconnected` (per-module `` `unconnected_drive pull0|pull1 `` / `` `nounconnected_drive `` / `` `resetall ``).
- `t_select_mul_extend` (self-determined untyped `VpiCastOp` width/signedness barrier).
- `t_gen_self_return` (multi-dim packed variable slice assignment & fill width in `ConstEval`).
- `t_display` (UTF-8 Latin-1 decoding of `0x80..0xFF` bytes in `parse_const` `STRING:`).
- `t_class_trigger_null` (`HierPath` class-member event coroutine detection & null-handle deferral).
- `t_wait_iface_vif` (initial time-0 pass for coroutine `always @*` with timing controls).
- `t_concat_init_array_functions` (`gen_arr_arg` fixed-size unpacked array concatenation marshaling).

Next candidates to tackle (from Inventory X `cs2238x514`):
1. Run `Vfe.Tests`, `Vfe.FuzzTests`, `velosim_compiler_tests`, fast CTests, and Inventory Y when ready to execute tests.
2. `t_multidriven_simple` (combinational settling after blocking `sel = 1` in synchronous `initial`).
3. `t_static_task_args` (static task `output`/`inout` formal storage persistence across calls).
4. `t_force_release` (verify IEEE 1800-2023 §10.6.2 variable vs net `release` semantics vs Verilator expectation).
5. `t_class_null_struct`, `t_mem_multidim` / `t_mem_multidim_trace`, `t_gate_array`, `t_hier_block_struct_nohier`.

## Wave 244 Pushed (VSIM-M10-QUAL-403 / VFE-M10-INTERVAL-239) — Next Steps

Wave 244 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `32bd782faf6ffcc92aa84d6dafb9be407cd5d123`). Both repos are compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: `velosim_csharp_uhdm`, `velosim_cc`, `velosim_compiler_tests` `[6/6]`, zero warnings). Runtime test execution is deferred per user direction.

Implemented in Wave 244:
- C# frontend: `vfe.md_index` + constant per-dim bounds checks (`t_mem_multidim`, `t_mem_multidim_trace`), multi-dim packed dynamic `+:`/`-:` element-stride `IndexedPartSelect` (`t_math_insert_bound`), `SynthesizeTopUdpModule` (`t_udp_binary`), ranged real parameter rounding (`t_math_yosys`), `TimeVar`/`EnumVar` array initializers (`t_scheduling_initial_event`), and gate/UDP instance-array expansion (`t_gate_array`, `t_tri_array_bufif`).
- Native compiler/runtime: `%-Nd`/real/`%v` formatting (`t_display`), 2-state/4-state `vfe.md_index` checks, `eval_const_4state` in `$isunknown`/`$countbits`/`==?`/`!=?`/`===`/`!==`, fixed unpacked `Arr*` -> packed/`VpiConcatOp` LHS packing (`t_hier_block_struct_nohier`), SVA vacuous pass and deferred `CaseProperty` `default` (`t_property_if_else`, `t_property_case`), `nmos`/`pmos`/`rnmos`/`rpmos` + multi-driver tristate gate merging (`t_gate_fdup`, `t_tri_array_bufif`), 2-state sequential UDPs (`t_udp_sequential`), wide periodic oscillators (`t_trace_wide_initial_wait`), non-`$finish` startup peer ordering (`t_interface_array2`, `t_interface_array2_noinl`, `t_mod_param_class_typedef7`), split-`always` read-before-write feedback (`t_order_multialways`), and Active-before-NBA `eval_p<k>()` loops (`t_scheduling_1`).

Next candidates (Wave 245+, once tests are authorized or continuing compile-verified fixes):
1. Run `Vfe.Tests`, `Vfe.FuzzTests`, `velosim_compiler_tests`, fast CTests, Python contracts, and full Inventory Y to score Waves 236–244.
2. `t_static_task_args` (static task formal storage vs recursive static `factorial1`/`factorial2`).
3. `t_multidriven_simple` (combinational evaluation between blocking `sel = 1` and immediate checks).
4. Remaining SVA tests (`t_assert_disable_count`, `t_assert_procedural_gated`, `t_assert_sampled`, `t_assert_nonconsec_rep`, `t_property*`, `t_sequence*`, `t_prop_followed_by`).
5. Remaining `t_display` diffs (`%l`, `%m` in named blocks, concatenated format strings, `\r`/multiline escapes) and tristate/strength/interface-tristate families (`t_tri_*`, `t_strength_*`, `t_interface_tristate_*`).
6. Remaining Inventory X items (`t_timing_off`, `t_func_public`, `t_class_format`, `t_math_shortreal`, `t_queue_slice`, `t_stream_unpacked_struct`, `t_force_release`, `t_class_null_struct`).

## Wave 251 Pushed (VSIM-M10-QUAL-410 / VFE-M10-INTERVAL-246) — Next Steps

Wave 251 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `ca3f7d81d28cae4bebf47f40f0dacde14205b163`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452` `[5/5]`, zero warnings). Next: Waves 252–257 (inertial delays & mixed sensitivity, drive strength resolution, tristate interfaces & `inout` struct ports, string-byte inits & param lookup, sub-arrays/ternaries/`ref` queues, runtime & compiler polish).

## Wave 252 Pushed (VSIM-M10-QUAL-411 / VFE-M10-INTERVAL-247) — Next Steps

Wave 252 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `bd3e01361f2faa2d4712ef2298b9e7a221624065`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452` `[5/5]`, zero warnings). Next: Waves 253–257.

## Wave 253 Pushed (VSIM-M10-QUAL-412 / VFE-M10-INTERVAL-248) — Next Steps

Wave 253 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `7a86e8aea563295dacbb65dc7f4e8e384c9b86ac`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452` `[7/7]`, zero warnings). Next: Waves 254–257.

## Wave 254 Pushed (VSIM-M10-QUAL-413 / VFE-M10-INTERVAL-249) — Next Steps

Wave 254 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `d223552379b0fed5cdcd591aa7b239a2c101fb4b`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452` `[6/6]`, zero warnings). Honest IEEE divergences documented (`t_interface_inout_tristate` 2-state `'z`, `t_multidriven_simple` §4.4 Active-region race). Next: Waves 255–257.

## Wave 255 Pushed (VSIM-M10-QUAL-414 / VFE-M10-INTERVAL-250) — Next Steps

Wave 255 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `224e5d2c2fb290541f84f675470cbb7412cee4d4`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452` zero warnings). Honest IEEE divergences documented (`t_string_byte`, `t_param_avec`, `t_display_p_elab`). Next: Waves 256–257.

## Wave 256 Pushed (VSIM-M10-QUAL-415 / VFE-M10-INTERVAL-251) — Next Steps

Wave 256 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `f8ca4d0b068d4d35b6e476f8d0343bf9dbbd06ea`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452` zero warnings). Next: Wave 257.

## Wave 257 Pushed (VSIM-M10-QUAL-416 / VFE-M10-INTERVAL-252) — Next Steps

Wave 257 is committed and pushed on `codex/m10-completion` (`velosim-frontend`: `93d3cc650b379091cc0c25bcc088cfc2464cb0b6`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452` zero warnings). Honest IEEE 1800-2023 divergence documented (`t_param_type5.v:37`: `"logic"` vs `"MEMBERDTYPE 'a'"`). Next: run deferred unit/fuzz/compiler/contract test suites and Inventory Y when directed by the user.


## Wave 258 Local Commit (VSIM-M10-QUAL-417 / VFE-M10-INTERVAL-253) — Next Steps

Wave 258 is locally committed on `codex/m10-completion` (push deferred until end of Wave 267; `velosim-frontend`: `8e24ac564231acaa967edd93b41d7ede09fde71b`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 259–267.

## Wave 259 Local Commit (VSIM-M10-QUAL-418 / VFE-M10-INTERVAL-254) — Next Steps

Wave 259 is locally committed on `codex/m10-completion` (push deferred until end of Wave 267; `velosim-frontend`: `b15bf66d4a85c178f9779a718722b3c6ae1ece26`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 260–267.

## Wave 260 Local Commit (VSIM-M10-QUAL-419 / VFE-M10-INTERVAL-255) — Next Steps

Wave 260 is locally committed on `codex/m10-completion` (push deferred until end of Wave 267; `velosim-frontend`: `71afe1fd33d77091d4a5404a78f05be1119d0849`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 261–267.

## Wave 261 Local Commit (VSIM-M10-QUAL-420 / VFE-M10-INTERVAL-256) — Next Steps

Wave 261 is locally committed on `codex/m10-completion` (push deferred until end of Wave 267; `velosim-frontend`: `52e2e9b7d7b9b606bdff2673beec302f798bfd22`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings; `py_compile` clean). Next: Waves 262–267.

## Wave 262 Local Commit (VSIM-M10-QUAL-421 / VFE-M10-INTERVAL-257) — Next Steps

Wave 262 is locally committed on `codex/m10-completion` (push deferred until end of Wave 267; `velosim-frontend`: `78ac91b13730adfabc303b6c09ad06b1ec518bff`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings; `py_compile` clean). Next: Waves 263–267.

## Wave 263 Local Commit (VSIM-M10-QUAL-422 / VFE-M10-INTERVAL-258) — Next Steps

Wave 263 is locally committed on `codex/m10-completion` (push deferred until end of Wave 267; `velosim-frontend`: `4ffdaffeed2acbe69c17f4a8519a3c9123f8cd5a`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings; `py_compile` clean). Next: Waves 264–267.

## Wave 264 Local Commit (VSIM-M10-QUAL-423 / VFE-M10-INTERVAL-259) — Next Steps

Wave 264 is locally committed on `codex/m10-completion` (push deferred until end of Wave 267; `velosim-frontend`: `690e12eed4e5e6e2c7910c5ffdfd8a26d861e613`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 265–267.

## Wave 265 Local Commit (VSIM-M10-QUAL-424 / VFE-M10-INTERVAL-260) — Next Steps

Wave 265 is locally committed on `codex/m10-completion` (push deferred until end of Wave 267; `velosim-frontend`: `14c30462f8076ad89945530e0457bf054f453ba6`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 266–267.

## Wave 266 Local Commit (VSIM-M10-QUAL-425 / VFE-M10-INTERVAL-261) — Next Steps

Wave 266 is locally committed on `codex/m10-completion` (push deferred until end of Wave 267; `velosim-frontend`: `7e2c5582f8c9ac2ff1fbeaced1f752211e3bd438`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings; `py_compile` clean). Next: Wave 267.

## Wave 267 Local Commit (VSIM-M10-QUAL-426 / VFE-M10-INTERVAL-262) — Ready to Push

Wave 267 completes the 10-wave batch (Waves 258–267) on `codex/m10-completion` (`velosim-frontend`: `aa3b53ab0bd49d721324e932e762c6923e44730f`, including `--replication-limit 0` = unlimited). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings; `py_compile` clean). Next: push both repos to `origin codex/m10-completion` and post consolidated summary comment on `velosim-frontend#58`. Runtime test execution and Inventory Y remain deferred until requested.

## Wave 268 Local Commit (VSIM-M10-QUAL-427 / VFE-M10-INTERVAL-263) — Next Steps

Wave 268 is locally committed on `codex/m10-completion` (push deferred until end of Wave 277; `velosim-frontend`: `bad1cf47e7c692980308442017eec27e8171b286`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings; `py_compile` clean). Next: Waves 269–277.

## Wave 269 Local Commit (VSIM-M10-QUAL-428 / VFE-M10-INTERVAL-264) — Next Steps

Wave 269 is locally committed on `codex/m10-completion` (push deferred until end of Wave 277; `velosim-frontend`: `0758ff9004bff5ed20364e12f6095cd9a7742bd9`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 270–277.






## Wave 270 Local Commit (VSIM-M10-QUAL-429 / VFE-M10-INTERVAL-265) — Next Steps

Wave 270 is locally committed on `codex/m10-completion` (push deferred until end of Wave 277; `velosim-frontend`: `9d086920842fa5a2727de7166567f964b76dfde2`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 271–277.

## Wave 271 Local Commit (VSIM-M10-QUAL-430 / VFE-M10-INTERVAL-266) — Next Steps

Wave 271 is locally committed on `codex/m10-completion` (push deferred until end of Wave 277; `velosim-frontend`: `df8205d21db0330040dd009ab326242a408ed01b`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 272–277.

## Wave 272 Local Commit (VSIM-M10-QUAL-431 / VFE-M10-INTERVAL-267) — Next Steps

Wave 272 is locally committed on `codex/m10-completion` (push deferred until end of Wave 277; `velosim-frontend`: `42415e3b733978874e45a3207e70449c0bb01b6d`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 273–277.

## Wave 273 Local Commit (VSIM-M10-QUAL-432 / VFE-M10-INTERVAL-268) — Next Steps

Wave 273 is locally committed on `codex/m10-completion` (push deferred until end of Wave 277; `velosim-frontend`: `a3d6e2878448145d19dd07c0f74f39bde229f658`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 274–277.

## Wave 274 Local Commit (VSIM-M10-QUAL-433 / VFE-M10-INTERVAL-269) — Next Steps

Wave 274 is locally committed on `codex/m10-completion` (push deferred until end of Wave 277; `velosim-frontend`: `fa119cf22eaec04049383f2b7fc60774e57bcc71`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 275–277.

## Wave 275 Local Commit (VSIM-M10-QUAL-434 / VFE-M10-INTERVAL-270) — Next Steps

Wave 275 is locally committed on `codex/m10-completion` (push deferred until end of Wave 277; `velosim-frontend`: `9aecf75315131de539ef62a61da4a83474799879`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: `[6/6]` zero warnings). Next: Waves 276–277.

## Wave 276 Local Commit (VSIM-M10-QUAL-435 / VFE-M10-INTERVAL-271) — Next Steps

Wave 276 is locally committed on `codex/m10-completion` (push deferred until end of Wave 277; `velosim-frontend`: `8002e74e570557e48a6134c672968bb398c45bf1`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: `[5/5]` zero warnings). Next: Wave 277, then push both repos and post consolidated `#58` comment.

## Wave 277 Local Commit (VSIM-M10-QUAL-436 / VFE-M10-INTERVAL-272) — Next Steps

Wave 277 is locally committed on `codex/m10-completion` (`velosim-frontend`: `f393792fa43b7162b244d720fc4cd87c26c3136c`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: `[6/6]` zero warnings). All 10 waves (268–277) are complete; next: push both repos to `origin codex/m10-completion` and post consolidated comment on `jeffadickson/velosim-frontend#58`.

## Wave 278 Local Commit (VSIM-M10-QUAL-437 / VFE-M10-INTERVAL-273) — Next Steps

Wave 278 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `e157c2a4805d33aab7172f3c07d240e321827f2d`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 279–300.

## Wave 279 Local Commit (VSIM-M10-QUAL-438 / VFE-M10-INTERVAL-274) — Next Steps

Wave 279 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `c6952b9a253521b691038a7a5e944f64462682f9`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 280–300.

## Wave 280 Local Commit (VSIM-M10-QUAL-439 / VFE-M10-INTERVAL-275) — Next Steps

Wave 280 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `b0d2761e6eaaaed7154b6b01f712a9e2a312d9b1`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 281–300.

## Wave 281 Local Commit (VSIM-M10-QUAL-440 / VFE-M10-INTERVAL-276) — Next Steps

Wave 281 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `a5cb702e8d405c2b2d8fa044c3af17b77e2b7b7b`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 282–300.

## Wave 282 Local Commit (VSIM-M10-QUAL-441 / VFE-M10-INTERVAL-277) — Next Steps

Wave 282 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `3c67d0bff166145682919d56fad27654fab283d2`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 283–300.

## Wave 283 Local Commit (VSIM-M10-QUAL-442 / VFE-M10-INTERVAL-278) — Next Steps

Wave 283 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `924d4314f52c2748ba39bba847456ebbc903a6e5`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 284–300.

## Wave 284 Local Commit (VSIM-M10-QUAL-443 / VFE-M10-INTERVAL-279) — Next Steps

Wave 284 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `66f2b23799afd689b0badf4be11100a507d0636d`). Batch 1 (Waves 278–284) complete, compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Batch 2 (Waves 285–292) and Batch 3 (Waves 293–300), then push both repos and post consolidated `#58` comment.

## Wave 285 Local Commit (VSIM-M10-QUAL-444 / VFE-M10-INTERVAL-280) — Next Steps

Wave 285 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `a1ecac85c3785f7c61adfa9d4167365719c88381`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 286–300.

## Wave 286 Local Commit (VSIM-M10-QUAL-445 / VFE-M10-INTERVAL-281) — Next Steps

Wave 286 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `8eff05bca987ceaa3f7fab9b7a006f0d6dc45ad5`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 287–300.

## Wave 287 Local Commit (VSIM-M10-QUAL-446 / VFE-M10-INTERVAL-282) — Next Steps

Wave 287 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `0dd71446e26c2cbfa97173effd5679bb29ed179f`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 288–300.

## Wave 288 Local Commit (VSIM-M10-QUAL-447 / VFE-M10-INTERVAL-283) — Next Steps

Wave 288 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `8b4e8c80170f1b208cf98dadd046681530f6a058`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 289–300.

## Wave 289 Local Commit (VSIM-M10-QUAL-448 / VFE-M10-INTERVAL-284) — Next Steps

Wave 289 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `3075f735a620998358e6cece07a0f153e3deada3`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 290–300.

## Wave 290 Local Commit (VSIM-M10-QUAL-449 / VFE-M10-INTERVAL-285) — Next Steps

Wave 290 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `81ea135df7b8d34b6b9ae7f99cc1392886cb9b79`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 291–300.

## Wave 291 Local Commit (VSIM-M10-QUAL-450 / VFE-M10-INTERVAL-286) — Next Steps

Wave 291 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `7c34b9ef585afe6fd82cc5e8cd216229e89f8f5b`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 292–300.

## Wave 292 Local Commit (VSIM-M10-QUAL-451 / VFE-M10-INTERVAL-287) — Next Steps

Wave 292 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `198c2c1657a16bc20afc135b7af505fc4f1ac776`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 293–300.

## Wave 293 Local Commit (VSIM-M10-QUAL-452 / VFE-M10-INTERVAL-288) — Next Steps

Wave 293 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `f35f729e99626bff1dbf1589d1a1fb3bd33cbacc`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 294–300.

## Wave 294 Local Commit (VSIM-M10-QUAL-453 / VFE-M10-INTERVAL-289) — Next Steps

Wave 294 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `8b7fcfca6160b0c1bea3dd306b638b8db50b193b`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 295–300.

## Wave 295 Local Commit (VSIM-M10-QUAL-454 / VFE-M10-INTERVAL-290) — Next Steps

Wave 295 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `6e51b17e6780ccdab600a5180164a226d301e21d`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 296–300.

## Wave 296 Local Commit (VSIM-M10-QUAL-455 / VFE-M10-INTERVAL-291) — Next Steps

Wave 296 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `9ae2fdd5579e8d4056e2ad1fbff5b92581d7d989`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 297–300.

## Wave 297 Local Commit (VSIM-M10-QUAL-456 / VFE-M10-INTERVAL-292) — Next Steps

Wave 297 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `efde25be5f0bbe60f6cb5a9c963487230ad4b815`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 298–300.

## Wave 298 Local Commit (VSIM-M10-QUAL-457 / VFE-M10-INTERVAL-293) — Next Steps

Wave 298 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `30bb1d53322c248f81d2d3092e37a141b8d1a160`). Both repos compile-verified only (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Waves 299–300.

## Wave 299 Local Commit (VSIM-M10-QUAL-458 / VFE-M10-INTERVAL-294) — Next Steps

Wave 299 is locally committed on `codex/m10-completion` (push deferred until end of Wave 300; `velosim-frontend`: `375801806857b4adba9947700ff53e1035253275`). Both repos compile-verified only (`py_compile` exit `0`; `dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings). Next: Wave 300 consolidation, push, and consolidated `#58` comment.

## Wave 300 Complete (VSIM-M10-QUAL-459 / VFE-M10-INTERVAL-295) — Next Steps

Waves 278–300 (`INTERVAL-273..295` / `QUAL-437..459`) are complete and pushed on `codex/m10-completion` (`velosim-frontend`: `71696aa3d9859c81eb049ee77243777712e318a8`; `VeloSim`: Wave 300 commit). All 23 waves were compile-verified only per user direction (`dotnet build -c Release --no-restore`: `0 Warning(s), 0 Error(s)`; `build452`: zero warnings; `velosim_backend.py`: `py_compile` exit `0`).

**Next when runtime verification is requested:**
1. Run C# test suites (`Vfe.Tests`, `Vfe.FuzzTests` with `VFE_FUZZ_ITER=256`).
2. Run native `velosim_compiler_tests` and `compiler_csharp_packed` probes.
3. Run Python adapter/host contracts (`velosim_contracts.py`, `host_contracts.py`).
4. Run the full 2,238-driver Verilator v5.050 Inventory Y campaign using the freshly built `vfe-cs.dll`, `velosim_csharp_uhdm`, `velosim_verilated.hpp`, `velosim_lv.hpp`, and `velosim_backend.py`, then reconcile any regressions against the honest out-of-scope and IEEE-divergence ledger in `docs/m10-known-limitations.md`.
