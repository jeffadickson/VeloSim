# Milestone 10 completion plan — Verilator test_regress eligible suite

Target: all 1,112 eligible tests passing (randomize/constraints included).
Harness: `C:\Users\dickson\scratch\verilator` — `run-all.ps1 -List eligible.txt -Jobs 8 -Result eligible-rN.txt`,
`run-one.ps1 -Test <name>`, triage CSV via `C:\Users\dickson\scratch\classify.ps1 -Result <file>` → `feat.csv`.

Rules: work by root-cause feature, not per test. Every general fix gets a ctest repro. One full regression
per sub-feature; commit only when no previously passing test fails. Push both repos every 6 hours.

## Baseline (r20, 2026-12-10)

658 / 1,112 PASS (59%). Failures by status: CODEGEN_ERROR 213, NO_ALL_FINISHED 115, ERROR_OUTPUT 66,
RUNTIME_ABORT 40, CPP_COMPILE_ERROR 15, TIMEOUT 8.

| Root cause | ≈Tests |
|---|---|
| Name resolution (hier paths, interface ports/modports, generate scopes, members, selects) | 118 |
| Silent wrong results (`$stop` fired; no message before Phase 0) | 51 |
| Wrong values printed (`%Error got=… exp=…`) | 66 |
| Randomize / constraints | 83 |
| Runtime segfaults | 21 |
| Function-call resolution (param-class specializations, methods) | 41 |
| Other (C++ compile, timeouts, unknown module, SVA, parse) | ~74 |

## Phases

### Phase 0 — Instrumentation (in progress)
- [x] `$stop`/`$fatal` print `%Error: file:line: Verilog $stop` (Verilator format).
- [ ] Full rerun; reclassify NO_ALL_FINISHED by failing source line; add `failline` to the triage CSV.

### Phase 1 — Unified name resolution (~118)
Design first (short note in this file), then implement one resolver that walks a path element by
element; each step may land on: module/generate scope, interface instance/port/modport, struct/union
member, class handle/member, array/select, parameter. All codegen consumers (rvalue, lvalue, width,
method calls, `$bits`) go through it. Retire the ad-hoc paths (`resolve_hier`, `resolve_cls_hier`,
`base_of`, scattered `lookup_name` fallbacks) once covered.
Sub-features: (a) interface ports + modports, (b) generate-scope hierarchy + `genblk`, (c) member
access on struct/class/interface uniformly, (d) select bases (slices, unpacked concat targets).

#### Phase 1 design note

**Today (survey, `cpp_codegen.cpp`).** Names resolve through about 10 overlapping routines:
- Scalar and struct paths: `lookup_name`, `resolve_actual`, `resolve_ref`/`base_of`, and `resolve_hier`, which returns a `Slice`.
- Class paths: `resolve_cls_hier`, which returns `ClsAccess`, and `infer_cls`.
- Arrays: `resolve_arr_expr`/`arr_expr_cpp`, plus a side channel through the globals `ov_arr_`/`ov_expr_`.
- Lvalues: `parse_lv`, which accepts only `Ref.sig`, and `lv_of_base`.
- Selects: `gen_base_value`.

Consumers call different subsets. For example, `parse_lv` on a HierPath tries only `resolve_hier`, while `gen_self` tries `resolve_cls_hier` first.

Hard gaps:
1. **Interfaces are invisible.** `walk_scope` never reads interface instances, so they get no scope or `child_scopes_` entry.
   - Interface *ports* exist only as flattened signals named `port.member` (frontend `elaborate_interface_ansi_port`).
   - Only data and net members are flattened. Header ports (`interface i(input clk)`) and parameters are not, hence `a.clk` fails.
2. **Generate arrays lose their indices.** `child_scopes_[scope][gsa]` is overwritten per iteration, and path elements are matched by name only, so `g[2].x` cannot resolve.
3. **Path walking supports only sig/param leaves and packed struct members.** An Arr, class handle, or select in the middle of a path all fail. Examples: `s.arr[i].f`, `ifc[1].sig`, `obj.q[0]`.
4. **Lvalues are narrower than rvalues.** `parse_lv` RefObj rejects Arr and param, and HierPath ignores classes.

**Design.** One resolver, `Resolved resolve_path(Node* expr, Ctx)`, used by every consumer.
- **`Entity`** is a tagged variant: `Scope{Node*}` (a module, interface, gen scope or package), `Sig`, `Arr`, `ClassHandle{expr, Cls*}`, `Param{Node*}`, `Fn`.
- **`Resolved`** holds:
  - the final `Entity`;
  - a C++ access expression;
  - an optional bit-slice (`lo`, `w`, `sgn`), for packed struct members and constant selects;
  - an `is_lvalue_ok` flag.
- **The walk is one loop over `Path_elems`.** Each step takes `(current Entity, element)` and gives the next `Entity`. Element kinds: a name, a name with an index, or a name with a range.
  - On a Scope: look the name up in that scope's table, which holds child scopes, interface instances, sigs, arrs, params and fns. Child scopes are keyed by `name` and by `name[idx]` for generate and instance arrays, and the index is evaluated as a constant.
  - On a Sig with a struct typespec: the member gives a slice, which composes with any outer slice.
  - On an Arr with an index: the result is an element Entity (Sig-like, elem width), with the access `acc[idx]` or the container read/write helpers.
  - On a ClassHandle: the field, arr field, method or param, using the existing class tables.
  - On a Param: a constant member or select.
- **Interfaces become scopes.**
  - `walk_scope` registers interface instances, and interface arrays as `name[i]`, as Scope entities.
  - An interface *port* is a scope alias: resolving the port name yields the connected instance's Scope. The frontend records the actual through `iface_ports_` and `Low_conn`/`High_conn`.
  - The flattened `port.member` signals the frontend creates are kept as a fallback until aliasing is complete.
  - A modport restricts which members are visible. Visibility only: it changes no storage.
- **Consumers.** `self` (width), `gen` (rvalue), `parse_lv` (lvalue), `gen_cls_expr`, `is_str_expr`/`gen_str_expr`, `gen_method_call_expr`, `resolve_arr_expr` and `gen_base_value` all call `resolve_path` and switch on the Entity. The old helpers become thin wrappers, then get deleted.
- **Frontend changes.**
  1. Flatten interface header ports and parameters into the per-port expansion, as `a.clk`, matching the data members.
  2. Emit `Interfaces` (instance list) on module instances, if not already present. This lets codegen register them as scopes.

**Order (each step is a full regression and a commit).**
- **1a.** Introduce `Entity`/`Resolved`/`resolve_path`, covering exactly today's behaviour: route `resolve_hier`/`resolve_cls_hier` through it. There should be no pass delta.
- **1b.** Make lvalues symmetric: `parse_lv` uses `resolve_path` and accepts Arr, class and param where legal.
- **1c.** Generate- and instance-array indices in path elements.
- **1d.** Interface instances as scopes, interface ports as aliases, interface header ports and parameters.
- **1e.** Mid-path Arr and class steps (`s.arr[i].f`, `obj.q[0]`), and select bases on Arr.

Each step comes with a ctest repro in `native/compiler` tests.

### Phase 2 — Wrong-result correctness (~320 runtime aborts after the `$stop` fix)
Group the Phase-0 failing lines by operation, and fix each operation once in runtime/codegen with a unit repro.
Groups from the r22 "core" bucket (113 tests, every one located):
- **4-state X/Z semantics** (~10), e.g. `!1'bx`, `==?`, `$isunknown`, `$countbits(…,'x)`, `casex` with `?`, and `!==` against x.
  - The runner compiles 2-state. Decide per test: honour `--x-assign`/4-state when the test needs it (`--4state` exists), or make the 2-state X-propagating ops conservative.
- **Parameters** (~15): named and `defparam` overrides, mintypmax, `$bits` of params, param arrays, param function calls, and implicit string params.
- **Force/release** (8): `force`/`release` on vars, nets, subnets and multiple drivers.
- **Alias** (3): the `alias` statement is not implemented.
- **Enum methods and `$bits`** (5): `next(n)`, `last`, huge enums, and `$bits(enum_t)`.
- **Functions/tasks** (8): task writes to globals, recursion depth, io order, and hierarchical task calls.
- **Math** (8): signed `>>>` on based literals, `**` wide, `/` on 106-bit signed, `<<` width, and unsized constants.
- **Scheduling/order** (6): initial `<=`, double loops, multi-always order, `#0`, and clocked release.
- **Selects** (5): negative ranges, runtime ranges, and packed-array reverse/write.
- **Strings** (4): string↔bit conversion, `$bits("")`, and byte-array string assignment.
- **randsequence/randcase** (4): counts toward Phase 4.
- **Misc**: unconnected/tie-out ports, `\escaped` identifiers, and `$isunbounded`.

### Phase 3 — Classes & containers (~60)
Parameterized-class specialization (one C++ class per specialization), array methods with `with`
clauses, streaming operators, container element types (string/class/wide), segfaults (debug build).

### Phase 4 — Randomize & constraints (83)
Design note first: constraint IR from UHDM, solver strategy (range propagation + bounded search with
backtracking; `randc` permutation; `dist`; `solve…before`; `inside`; implication/if-else; array
`foreach`/`size`/reductions; `rand_mode`/`constraint_mode`; `pre/post_randomize`; `std::randomize`
with `with`). Implement as a runtime library in `velosim_verilated.hpp`, codegen emits constraint
lambdas.

### Phase 5 — Long tail
Parse/preprocessor gaps, SVA clocking/sampled functions, gate/UDP primitives, unknown-module
elaboration, timeouts.

## Status log

- 2026-12-10 r20: 658 PASS. Plan written. Phase 0 started.
- 2026-12-10 r21: Phase 0 location reporting exposed a codegen bug. `$stop` and `$fatal` set flags but did **not** halt the
  running process, so statements after a failing check still ran and the test still printed `*-* All Finished *-*`.
  144 of the 658 "passes" were false: a `$stop` fired at runtime and was ignored.
  Fix: `$stop`/`$fatal` now print the Verilator-format location, flush, and `std::exit(1)`.
  The true baseline is set by r22, and the baseline table above should be read with that correction.
- 2026-12-10 r22: **TRUE BASELINE 513 / 1,112** (504 plus 9 class-method `$stop` compile fixes, verified alone).
  - Status: RUNTIME_ABORT 310, CODEGEN_ERROR 205, CPP_COMPILE 37, NO_ALL_FINISHED 29, TIMEOUT 7.
  - Commit f857647. Phase 0 is done; Phase 1 (1a) is next.
- 2026-12-10 r23: Phase 1a (`resolve_path`/`Resolved` routing for HierPath width/rvalue/lvalue): 513, identical to r22. Commit c740827.
- 2026-12-10 r24: **517** (+4). Phase 1c: frontend keeps constant indices on loop-generate block names in dotted paths
  (`ScopeContext::gen_arrays`), so `t.gblk[1].u.IN` resolves to the indexed GenScope.
  t_gen_for_overlap, t_gen_forif, t_gen_intdot and t_genfor_hier pass alone.
- 2026-12-10 r25: **519** (+2: t_foreach_nested, t_select_crazy). Phase 1e (part): `a[i].f` member of an
  unpacked struct-array element (`Arr::ets`, `RK::ArrElemSlice`), nested HierPath prefixes and `this.super.m`
  (`path_elems`), and the "unsupported hierarchical reference" error now names the path elements and line.
- 2026-12-10 r26: 519 (no delta). Nested `'{'{default:v}, ...}` on arrays of structs fills every member (frontend).
  Found: `foreach (cl.arr[i])` on a class-field array iterated with the wrong bound.
- 2026-12-10 r27: **520** (+1: t_struct_array_assignment). `foreach` over a non-identifier array expression runs to `size()`.
- 2026-12-10 r28: **522** (+2: t_interface_import_param, t_interface_notpublic). Phase 1d (part): interface header
  ports flattened through interface ports (`a.clk`).
- 2026-12-10 r29: **525** (+3: t_inst_darray, t_interface_array_parameter_access, t_interface_gen11). Interface-array
  port elements: `port[i].member` resolves via the flattened signal name (longest dotted prefix in resolve_hier),
  `port[i].PARAM` folds in the frontend.
- 2026-12-10 r30: **527** (+2: t_interface_gen2, t_interface_gen3). `ifc_inst.modport.member` paths; interface
  members inside `generate` regions flattened through interface ports.
- 2026-12-10 r32: **534** (+7: t_interface1, t_interface_down, t_interface_gen4, t_interface_hidden, t_interface_modport,
  t_interface_nansi, t_interface_star). Flattened interface-port members alias the connected instance member (or the
  parent's own flattened member) instead of a one-way port copy, so writes through `port.member` reach the instance.
- 2026-12-10 r33: **540** (+6: t_for_funcbound, t_func_v, t_interface_gen, t_interface_modport_import, t_interface_mp_func,
  t_mem_twoedge). Hierarchical function/task calls `inst.fn()`, `ifc[i].task()` resolve to the Fn in that scope
  (they were silently emitted as 0).
- 2026-12-10 r34: **541** (+1: t_interface_nest). Nested interface instances flattened through interface ports
  (`foo.i1.var1`); port aliasing/bindings run after all sibling instances are walked.
- 2026-12-10 r35: **543** (+2: t_interface_gen8, t_interface_twod). Headerless ANSI ports inherit the previous
  interface port type; implicit nets no longer shadow enclosing interface instances in generate scopes.
- 2026-12-11 r37: **544** (+1: t_interface_gen12; r36 had lost t_select_crazy/t_struct_array_assignment, fixed).
  Downward paths through instance interface ports (`x.u.bus.data`, `a.bus[1].data`): constant-indexed path elements
  walk as `name[k]` (scope_elem_name), `(inst.port)[k]` prefixes are spliced; implicit nets no longer shadow a
  module's own interface port.
- 2026-12-11 r38: **545** (+1: t_interface_modport_hier). Interface-array elements get their header-port
  connections (`bus_if b[2] (clk)`).
- 2026-12-11 r39: **548** (+3: t_interface_array_nocolon, t_inline_varxref_inlineddots, t_opt_assemble_cellarray). Module instance arrays elaborate per element (`subs[k]`), array-width actuals sliced per element (23.3.3.5); initial blocks now run after constant drivers/comb settle. No losses vs r38.
- 2026-12-11 r40: **549** (+1: t_interface_ar3). Array-range actuals (`iinst[0:1]`, `primsig[2:0]`) split per instance element; t_inst_array_connect/t_inst_array_struct/t_inst_slice moved CODEGEN -> RUNTIME. No losses (3 clang OOM CPP_COMPILE flakes rerun clean).
- 2026-12-11 r41: **551** (+2: t_inst_array_connect, t_inst_array_struct). Unpacked-array concatenation keeps nested items as elements; array actuals pair with instance elements by declared position. No losses vs r40.
- 2026-12-11 r42: **553** (+2: t_inst_slice, t_type_match). Whole-array copies record reads/writes (continuous array-port copies are comb, not one-shot static); procedural '{..} on descending arrays fills the left index first. No losses vs r41.
- 2026-12-11 r43: **563** (+10: t_case_call_count, t_class_copy2, t_class_extends_alias, t_class_new_base_call, t_class_split, t_class_static_member{,_pkg,_sel}, t_class_super_new3, t_inside_extend). Phase 3 start: constant class-property initializers become C++ default member initializers (were dropped without an explicit new); `extends T` on a type parameter; unqualified inherited method calls. No losses vs r42.
- 2026-12-11 r44: **566** (+3: t_class_extends1, t_class_extends2, t_class_extends_this3). Non-constant class-property initializers (`In foo = new;`, `int z = x + 4;`, `'1` fills) run in a per-class __sv_finit() before new(), base first. Run stalled ~55 min at 06:49 (host idle/sleep; 3 hung processes killed); t_for_comma/t_for_count/t_for_funcbound/t_for_loop rerun alone PASS, so no losses vs r43.
- 2026-12-11 r46: **567** (+1: t_hier_task). Queue-valued min/max (`qv = q.min`), parenthesis-free `q.sort;` and `inst.task;`, assoc-array reductions/unique use the value. r45 (broader bare-method lowering) lost t_foreach_nested/t_rand_stability_class/t_randomize_this on class handles; narrowed to arrays and instance paths. No losses vs r44.
- 2026-12-11 r47: **569** (+2: t_array_method, t_constraint_dyn_size_inline). Array-method `with` clauses: frontend lowers them (were dropped); codegen binds the iterator/`.index` per element for sort/rsort, sum/product/or/and/xor, find*/min/max/unique/map. 7 non-passing tests moved RUNTIME->CODEGEN (unsupported `with` forms now visible). No losses vs r46.
- 2026-12-11 r48: 576 (+7, none lost). force/release: per-bit force mask + held forced value per signal; stores keep forced bits (incl. NBA commit); release clears mask, nets re-settle drivers. Whole/part-select/concat/hierarchical targets. Open: >64-bit, unpacked-element and real targets, alias, continuously re-evaluated force RHS.
- 2026-12-11 r49: 580 (+4: t_alias_force, t_alias_sub_select, t_alias_transitive, t_force_release_net; none lost). Net `alias`: frontend lowers NetAlias to tagged ContAssign pairs; codegen merges the aliased nets onto one storage Sig.
- 2026-12-11 r50: 578 (+1 t_param_no_parentheses; t_enum_func/int/large_methods lost in the run but PASS alone = flakes -> 581). Forward-referenced localparams: frontend orders body param statements by dependency (value params keep positional order).
- 2026-12-11 r51: 582, lost t_package_abs/t_randomize_this (real fn args/ret not marked real; is_real_expr probe leaked an unresolved-call error). Fixed, not committed.
- 2026-12-11 r52: 585 (+4: t_param, t_castdyn, t_inst_pin_realnreal, t_func_real_exprstmt; none lost vs r50). Real values: codegen computes real arithmetic/compare/logical/?: in double, converts on assignment (real<-int by value, int<-real rounds); real fn args/returns; frontend evaluates real params and real #() overrides.
- 2026-12-11 r53: 586 (+1 t_param_real; none lost). Real parameters/variables reached through instance paths (`mod1.HZ`) are real-typed in expressions.
- 2026-12-11 r54: 588 (+2: t_func_real_abs, t_math_real_random; none lost). Real: integral casts of reals round; real'(signed) sign-extends; >64-bit <-> real (Wide::to_double/from_double); $itor by value; %W.Pf/e/g width+precision; $shortrealtobits/$bitstoshortreal via float; real r++/assignment-as-expr; frontend: real literals store the parsed value (1_00_0.0_1), non-ANSI `input n; real n;` retypes the argument, real'(..) carries a RealTypespec.
- 2026-12-11 r55: 592 (+4: t_math_real, t_math_real_round, t_math_shortreal, t_math_trig; none lost). Real: integral actuals to real formals convert by value; inf/nan print portably; real->vector keeps the integer's low bits (sv_real_to_u64); $realtime is real; shortreal round-trip; frontend folds constant real math ($ceil/$sqrt/$pow/trig, real'(..)).
- 2026-12-11 r56: 593 (+3: t_gen_defparam, t_param_named, t_param_named_2; t_enum_func/t_enum_int lost in the run but PASS alone = flakes -> 595). defparam: frontend collects `defparam inst.P = v` per scope and applies it as a named override when `inst` is elaborated (also inside generate). Harness: a clang++ compile of t_enum_huge_methods hung ~1h and was killed.
- 2026-12-11 harness: run-one.ps1 Run() now bounds the final WaitForExit (10 s, then taskkill /T) and force-stops a child that survives taskkill; the unbounded overload could block forever on a leaked grandchild holding the redirected output open (r44, r56 hangs).

## Push log

- 2026-12-10 19:58: first push, VeloSim feat/schematic-net11 (9dbf3ec) at r30 = 527.
- 2026-12-10 20:12: velosim-frontend main pushed (2fedb9e), after rebasing 28 local commits onto the remote SVA commit
  6922a0a (clean rebase); ctest 8/8, frontend unit 85/85, r31 = 527 (no delta).
- 2026-12-11 01:57: both repos pushed at r38 = 545 (VeloSim feat/schematic-net11, velosim-frontend main).
- 2026-12-11 07:49: both repos pushed at r44 = 566 (VeloSim feat/schematic-net11 ebb3b7d; velosim-frontend main a6149bf). Remotes had no new commits.
- 2026-12-11 13:57: both repos pushed at r53 = 586 (VeloSim feat/schematic-net11 8b09e9e + this push-log commit; velosim-frontend main 759c1e2). Remotes had no new commits.
- 2026-12-11 19:45: both repos pushed at r56 = 595 (VeloSim feat/schematic-net11 7769884 + this push-log commit; velosim-frontend main 6cfcef7). Remotes had no new commits.
