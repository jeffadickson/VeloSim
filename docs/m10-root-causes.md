# M10 root causes

See the [Gate H repair plan](m10-repair-plan.md) and
[all 2,238 original driver outcomes by queue](../verification/m10/repair-h.csv).
The older inventories below cover different scopes.

At 08e918b the [758-source inventory](../verification/m10/generation-08e918b.csv)
contains 142 rejections. These counts use the first diagnostic per input.
Function calls account for 23, assignment targets for 16, references for
14, select bases for 14 and hierarchy for 11. Class parameters, intrinsic
operations and randomization appear in the same call group. Establish
the receiver and type environment before choosing a shared correction.

| Defect | Observed | Example | Dependency and remedy | Complexity | Evidence |
|---|---:|---|---|---|---|
| Numeric keys collapsed to last value | 1 | t_array_pattern_side_effect | Resolve declared indices and stage nonliteral values | medium | focused marker and swap oracle |
| Cross-row aliases | 1 confirmed directed family | checked_index.sv | Retain axes before linearization | medium | both modes, 20,000 two-state fuzz inputs |
| Multi-axis runtime disagreement | 1 | t_mem_multidim | Check each coordinate in the native index path | medium | cycle 99 now matches Verilator 5.020 |
| Shape mismatches | 3 | t_slice_init, t_array_pattern_unpacked, t_unpacked_concat | Preserve nested shape and handle slices | high | generation rejects, prior t_slice_init stopped at line 36 |

The 232b6fe release exposes three former runtime failures at generation.
One keyed unpacked assignment in t_array_pattern_side_effect needs
index-aware lowering and staged writes (medium). Two class slice
tests require conditional array results and recursive method execution
(high). For t_func_automatic_clear per-model static locals, block
entry and fixed-array storage now have focused behavioral checks.

Focused two-state observations at 068a356. Counts overlap.

| Defect | Observed | Example | Dependency and remedy | Complexity | Evidence |
|---|---:|---|---|---|---|
| Wildcard formatting | 1 | t_assoc_wildcard_method | Preserve key domain at formatting | low | host marker |
| Dropped effects | 2 | t_queue_struct, t_func_automatic_clear | Decline scalar folding, lower struct fields | high | queue method rejected, member increment executes |
| Container aliasing | 1 | t_func_automatic_clear | Per-call storage and staged splice | medium | directed transcripts pass, upstream credit withheld |
| String struct storage | 1 | t_unpacked_str_pair | Typed aggregate return | high | stops at 42 |

Counts below identify directed cases. Upstream impact is unknown for each row.
The r56 scripts and identities remain unavailable. Avoid summing overlapping
causes. A compiler rejection keeps its original positive contract unsatisfied.

| Issue | Directed cases | Dependency and treatment | Complexity | Evidence through timed startup |
|---|---:|---|---|---|
| F01 randomization | 5 | Preserve constraints and solver state, reject fabricated success | high | five unsupported, including prior vacuous replay |
| F02 diagnostics | 4 | Model-owned abort and counters, unwind startup failure | medium | module/class errors and assertions matched |
| F03 termination | 1 | Collect final processes and unwind startup | medium | finish matched |
| F04 four-state operations | 5 | Dispatch typed calls, observe X/Z externally | medium | xz_four, xselect, xz_ports, xselect_ports, case_ports matched |
| F05 delays and NBA | 5 | Static slot deadlines, inactive iterations, masked NBA commit | high | delay_zero, nba, regions, units and mixed_nba matched in two-state mode |
| F06 dynamic force | 4 | Live bindings and net restoration | high | force_dynamic and force_rebind matched, force_replace and force_min disputed |
| Q03 reference evidence | 3 | Require exact transcript and validate hashed logs for opted-in probes | medium | force_rebind matched, two conflicting transcripts excluded |
| F07 member interpretation | 1 | Preserve declared type through slice lowering | medium | struct_array corrected to -2 in r3 |
| F08 unknown task | 1 | Diagnose missing system dispatch | low | rejected before generation, original runtime contract unmet |
| F10 conditional merge | 1 | Compare both planes | low | conditional_z matched, 64 scalar triples checked |
| Q01 suite provenance | 1112 upstream | Recover immutable identities, drivers and oracles | high | all unverified |
| Q04 candidate version differences | 3 of 84 plan mentions | Compare driver and source hashes across releases | medium | t_case_call_count, t_enum_huge_methods, t_struct_array_assignment held out |
| T01 candidate time comparison | 2 of 84 plan mentions | Align default source units and host ticks | medium | Both stops cleared under explicit 1ps/1ps with unchanged host. No qualification credit |
| Q02 build portability | 2 build defects | Direct standard include and complete recursive test type | low | clean Clang build and 9 CTests passed |

## v5.050 diagnostic baseline

See [release-wide evidence](m10-upstream.md). These counts apply only
to the diagnostic screen. First diagnostics are symptoms, not proof of a
shared cause. The 1,112 historical cases are still unclassified.

| Symptom | Count | Investigation | Complexity |
|---|---:|---|---|
| Generation timeout | 2 | Bound inheritance walks in t_class_extends_this and t_class_virtual | high |
| Execution exit 139 | 10 | Reproduce t_cast_class and t_select_bound3 with sanitizers, group by stack | high |
| Execution exit 1 | 175 | Inspect first divergent value against each driver contract | varies |
| Unresolved function, assignment, select or reference | 70 | Unify typed lookup before expression emission | high |
| Unsupported hierarchy or member access | 21 | Check nested storage and type identity | high |
| Generated C++ rejects fixed array reductions | 1 | Request sequence helpers for fixed array method calls in both syntactic forms | low |

## Follow-up to the diagnostic baseline

The [paired run](../verification/m10/paired-release.json) replays 13 sources
at the new revisions. The baseline remains immutable. Two inheritance
timeouts are traced to reuse of an inherited same-name nested type.
Of the ten exit-139 cases, six now reach markers after class storage,
cast and conditional fixes. Four crash paths remain. The fixed-array
reduction reproducer also reaches its marker. Marker-only outcomes stay
outside qualification. See m10-next-session.md for the next investigations.

The guard follow-up rejects the four remaining crash paths with coordinates.
Its first diagnostics include 23 unresolved functions, 17 assignment targets,
16 selects and 14 references. Prioritize shared lookup for these 70 cases.
The 15 newly rejected generation cases include two previously printed
markers. Review all newly rejected cases for supported alternatives as
resolution improves. Keep the two inherited-class timeout reproducers.

## Constructor follow-up

One of four blocked exit-139 inputs, t_class_new_typed, required both an
explicit allocation target and retained formal defaults. This medium
complexity path now executes with a sanitizer and a killed zero mutation.
The other three rejections still require interface identity and dispatch.
Those are high complexity and have no new runtime credit.

## Interface dispatch

Three previously rejected crash paths shared a missing implements relation.
t_class_imp2 requires sibling views, t_class_hier_construction requires a
parent interface and t_class_new_this passes this during property setup.
The two-state C++ fix preserves all direct links and one concrete owner.
A fourth input, t_implements_collision, already generated and exercises
identical method names on two parent interfaces. Complexity remains high
for signatures and missing frontend ports. Next investigate associative
iteration without inserting missing keys in t_math_shortcircuit_assocsel.

## Associative array follow-up

Seven diagnostic replays after b912799. The earlier unresolved next at
t_math_shortcircuit_assocsel:12 now executes with the expected 1.
t_assoc reaches line 65 and t_assoc_wildcard_method reaches line 31,
both with incorrect %p key formatting. Restore declared key types before
choosing presentation. t_assoc_compare:29 emitted 0ULL == 0ULL for
distinct maps, a confirmed silent comparison defect. Handle container
equality before scalar lowering and reject unsupported key identities.
t_assoc2:40 lost a nested store or read, t_assoc_enum:35 returned an empty
string from a class property lookup, and t_assoc_method:82 rejects p.x.
These last three need independent isolation. Aggregate type resolution
and nested storage are high complexity. Scalar map comparison is medium.

## Map equality follow-up

The whole-map scalar fallback in t_assoc_compare:29 is corrected in
f7f4937. The class-key portion also required retaining class identity
in e0d0316. The other five failing associative replays have unchanged
first mismatches. Track the two formatting failures separately from
nested storage, class initialization and iterator member resolution.

## Four-state numeric output

Two independent failures were reproduced. fmt_logic previously terminated
the process before rendering X or Z. After enabling output the declared
65-bit literal 65'bx exposed a second defect, with only one unknown bit.
The radix parser now fills the declared width before expression extension.
See VSIM-M10-QUAL-022. Next check four-state side effects and evaluation
order. Equal truth tables alone cannot establish short-circuit behavior.

## Operand evaluation

| Defect | Measured cases | Reproducer | Dependency and correction | Status |
|---|---|---|---|---|
| Eager generated C++ arguments | 128 of 256 directed rows | lazy-operators.sv | Small change to four-state lowering and runtime callbacks | Fixed in 2a5dbfa |
| Four-state fatal message dropped | One directed probe | lazy-trap.sv | System task argument formatting and source reporting, moderate | Open |
| Nested dynamic elements in a map | One of five upstream probes | t_math_shortcircuit_dynsel | Preserve element shape through frontend, storage and member resolution, large | Generation rejects dict.size at line 14 |

These counts are local to the probes. Historical eligible incidence is unknown.

## Task failure handling

| Defect | Measured scope | Reproducer | Repair and status |
|---|---|---|---|
| Four-state lowering ignored failure arguments and rejected $error | Three startup tasks | binary.cmake diag_fatal, diag_stop and diag_error | Small change reusing display and raw strings, verified f86b108 |
| Startup-only unwind allowed fallthrough and repeated edges | One embedded host, four task variants | context.cmake edge.sv | Moderate change to generated model boundaries, verified 88fb06d |
| Quoted include selected the two-state header in the new test | One integrated host build | compiler_context | Isolated host source and repeated full suite |

Upstream incidence remains unknown.

## Two-state host exit

VSIM-M10-QUAL-026 found two causes. A startup-only guard allowed
$finish and failing immediate assertions to fall through on a clock.
$stop and $fatal used process exit, bypassing host cleanup. The fix
requires a model boundary and a completion signal from every worker.
The tests cover six actions in two thread configurations. The prior
release screen contained direct exit calls in 495 generated headers.
No eligible-suite incidence can be inferred from the header count.

## Associative diagnostics from t_assoc

| Defect | Directed reproducer | Dependency and correction | Complexity | Evidence |
|---|---|---|---|---|
| Fabricated scalar or malformed pattern | assoc_pattern.sv | Dispatch on key and element types in formatting | Medium | Eight exact output lines and handle rejection |
| Missing fallback and replacement ordering | assoc_default.sv | Preserve tagged default, stage whole-map assignment | Medium | Seven lines including noninserting reads |
| Unbounded string iteration | assoc_foreach.sv | Scoped cursor and existing first/next | Medium | Empty, continue, break and outer variable |
| Upper bits discarded | assoc_wide.sv and assoc_sweep.sv | Packed key metadata, conversion and comparator | Medium | 256 pairs coexist and retain independent values |

These are five directed fixtures affecting one investigated upstream
case. Its original same-key readback missed the collision. No estimate
of the number of historical failures in these families is available.

## Wildcard and startup diagnostics

| Defect | Directed reproducer | Dependency and correction | Complexity | Evidence |
|---|---|---|---|---|
| Wildcard literal rejected despite zero upper limbs | assoc_wildcard.sv | Check literal limbs before accepting scalar conversion | Low | 79, 90 and 100-bit spellings accepted, nonzero high limb rejected |
| Declaration reduced to a scalar, then ignored at startup | assoc_init.sv | Set declaration target in frontend, share staged pattern emission at startup | Medium | Four outputs, two loop iterations, removal mutant detected |
| Automatic declaration discarded | auto.sv in patterns.cmake | Allocate and initialize per activation including suspension | High | Diagnosed at input.v line 23 of t_assoc_wildcard_method, still unsupported |

## Reduction index binding

VSIM-M10-QUAL-032 covers one directed model with three container
domains. A second binding pass replaced the first index reference with
the element. The reduction lambda also passed zero for every position.
Removing the overwrite and supplying the true position or key fixed
both causes. Complexity was moderate. See array-index.json for the
zero-index mutant, metamorphic comparison and clocked fuzz run.

## Automatic block activation

VSIM-M10-QUAL-033 supersedes the blanket rejection at line 23 of
t_assoc_wildcard_method. The frontend previously dropped explicit
automatic lifetime on uninitialized maps. The backend allocated
model-wide storage. One reentry test and a clocked fuzz harness cover
sequential block lifetime with moderate implementation complexity.
The upstream test still fails at line 31 on wildcard formatting.

The 758-input screen also exposed function-returned map initializers
in t_func_automatic_clear lines 136 and 141. The earlier generated model
already stopped at line 107 on stale queue contents. Diagnose the queue
lifetime and the return type independently. Keep this case unqualified.

## Fixed unpacked comparison

One confirmed upstream failure, t_array_compare. Both array references
became scalar zero before comparison. The shared lowering now checks
fixed domains, records reads and pairs elements in declaration order.
The two-state path uses std::equal and the four-state path folds
lv_eq or lv_ceq with lv_and. The focused replay passed. See
[coverage and replays](../verification/m10/fixed-compare.json).
Limit scope to matching integral widths through 64 bits and signedness
with one unpacked dimension. Multidimensional type information and
container conversions need separate handling. The distinct member
slice failure in t_array_in_struct remains open.

## First 2,238-driver campaign

Generation failed for 683 drivers, including 135 for forced top t.
The adapter rejected 305 contracts, including 187 custom host, PLI
or timing requests. Native compilation failed for 12. Six processes
timed out, five native builds and one simulation. Of 252 simulation
failures, 212 had status 1, 39 had status 3 and t_class_null_bad had
status 11 instead of a diagnostic. Another 46 expectation or driver
failures and 70 driver failures include file checks and missing
external tools. These categories identify the observed stage, not a
unique compiler cause. Of 125 skips, 123 lacked a solver, one lacked
jq and one requested a Clang fix. See python2238a.csv for IDs.

## Null instance access

C++ instance access lacked a null guard, and copy construction returned
an empty handle on a null source. Both negative driver contracts now
match their original golden files on the focused two-state build.
[Evidence](../verification/m10/null-handles.json). The distinct null
struct and interface trigger failures remain open. Gate B predates this
change. Do not add replay successes to its total.

## Gate C observed failure stages

| Stage | IDs | Next investigation |
| --- | ---: | --- |
| Generation | 747 | 659 start with codegen errors. 121 generation logs mention unsupported randomization methods. |
| Adapter | 306 | 187 custom host, timing or PLI contracts. Separate the timing and VPI requirements. |
| Native | 15 | Check generated types and compiler errors. |
| Simulation | 272 | 216 status 1 and 56 status 3. Preserve stop locations and no-finish outcomes. |
| Expected output or driver | 46 | Inspect actual and expected bytes per driver. |
| Other driver failures | 74 | Includes coverage tool and missing artifact errors. |
| Timeout or kill | 7 | Four native, two generation, one simulation. |

The 1,467 failures exclude the Clang skip and two newly identified
false successes. The two-driver timeout replay concurrency reproduced
five timeouts. t_assoc passed, and t_stream3 reached a mismatch at
line 101. Treat these as distinct follow-up observations.

## Lexical scope and string results

The model-wide %m fallback obscured the actual source of each call.
Static method lookup also selected a same-named class by insertion order,
and hierarchical string results passed through a 64-bit conversion.
The compiler now attaches an immutable scope to literal format arguments,
resolves qualified static calls using their owners and retains hierarchical
strings. See [focused evidence](../verification/m10/display-scope.json).
The focused group recovered the previously false t_class_name success.
Nested container %p remains incorrect and is rejected by the oracle.

## Nested sequence declaration shape

t_dynarray_concat exposed two losses of information. The frontend
retained only the outer domain and collapsed empty and singleton
patterns. Storage and formatting then treated every row as an integer.
Nested ArrayVar children and positional operation nodes now describe
the container recursively. The emitter constructs typed rows and the
runtime formats their actual contents. Both prior false successes now
pass the focused oracle without diagnostics. See [evidence](../verification/m10/nested-sequences.json).
t_dynarray_multid still needs indexed reads, writes and row allocation.
Do not generalize the declaration result to arbitrary container methods.

## Gate E hierarchical delay investigation

[Focused evidence](../verification/m10/child-delays.json) covers 139
generation failures with delay-related text and 33 prior successes.
The broader substring selection includes five outside the exact 134
procedural-delay first diagnostics. Generation failures fell to 106.
Of 33 newly generated cases, three simulated successfully, one failed
the driver's log comparison and 29 failed at simulation. Sixteen
t_lparam_dep_iface cases and five t_mod_param_class_typedef cases exposed
wrong parameter or type widths. Trace elaborated type overrides through
interface bindings and constant folding before changing emission. Generic
interface member resolution still blocks generation in 11 cases with
member v. Another 88 reports still mention procedural delay.

In t_mod_param_class_typedef7 the parent finishes at tick 1 before
a child can check its parameter at tick 1. Generated code contains an
unconditional failure after the finish. The check is order-dependent.
The guard rejected this apparent success without changing the scheduler
to run work after termination.

## Parameterized class member types

VFE-M10-TYPE-016 binds the class arguments before resolving dependent
member typedefs. The new table follows class aliases through module
parameter overrides. The [50-driver replay](../verification/m10/class-type-widths.json)
gained seven class-width successes and lost none. Struct-valued arguments
remain outside the tested integer and type subset. The former finish race
in t_mod_param_class_typedef7 now encounters an elaboration diagnostic.
Next examine interface parameter transport, especially constant struct
members and interface arrays in t_lparam_dep_iface0 and 1.

## Interface member transport

VFE-M10-TYPE-017 binds the elaborated instance's types before consumer
typedef registration. Nested localparams now survive named, positional
and forwarded connections. The [focused replay](../verification/m10/interface-type-widths.json)
reports 53 provisional simulation successes, one compile-only success,
53 generation failures and four simulation failures. Two remaining
reproducers are t_lparam_dep_iface0 (unpacked member element expected
8, observed 0) and t_lparam_dep_iface13 (localparam referencing an
instance before its values are available, expected 4, observed 0).
General dependency ordering remains open. Gate G also recorded 105
class randomization method rejections, 81 procedural delay and 53
fork_stmt first diagnostics.

## Periodic clock replay

Of 88 Gate H generation failures mentioning procedural delay, 14 advanced
past generation. Four produced provisional simulation successes. Five
failed simulation including t_interface_nested_port with 06 instead of
f8 at cycle 4. Four failed driver checks involving coverage. The native
failure in t_property_disable_iff_held uses undeclared NBA shadows in
assertion action blocks. Trace assertion target discovery before
partition finalization and qualify the assertion action region before
counting these tests. Eight generation failures now expose unsupported
event controls. See the [oscillator report](../verification/m10/oscillators.json).

## Gate P and focused compiler replay

Two native timeouts reached execution after ordered partitioning
(VSIM-M10-QUAL-065). One still failed for missing optimizer statistics.
No synthetic stats or extra credit. See verification/m10/comb-chunks.json.

One confirmed streaming failure, t_stream3. On compiler f4718d8 with
frontend 5434d8d, the following two-state input printed 7 and stopped
at line 8 with exit 1 using velosim_cc --binary --top t --Mdir model partial.sv
then model/Vt.

```systemverilog
module t;
 bit [3:0] x;
 bit [3:0] y;
 initial begin
   x = 4'h7;
   y = {<<3{x}};
   $display("actual=%h expected=e", y);
   if (y !== 4'he) $stop;
   $finish;
 end
endmodule
```

C++ uhdm/elaborator.cpp around 11406, Rust uhdm/elaborator.rs around
13052 and C# UhdmElaborator.Expressions.cs around 591 only reverse
evenly divisible streams. For a descending zero-based packed identifier,
emit low groups first in concat order with a short high group last.
Compute group count as 1 + (width - 1) / slice for positive widths.
Cap the last high bound without overflow. Test all widths and slice sizes
through 16 against an independent bit mapping and rerun t_stream3.
Guard nonzero and ascending ranges and avoid duplicating side effects.
Larger groups, multiple operands and invalid slices need separate review.

## Gate Q first diagnostics and streaming repair

The first matching error line per generate-failure compile log gives
105 class randomization diagnostics, 63 unresolved calls, 51 hierarchical
references and 37 procedural delays. These are symptoms, not disjoint
semantic causes. Of 63 calls, 23 name new. Split parameterized class
construction (t_class_param_mod, t_class_param_pkg) from built-in
mailbox and semaphore behavior before implementing changes. Trace
specialization, constructor resolution, arguments and handle identity.
See class66 and ctor66 in partial-stream.json for exact queries.

Reverse streaming now passes both t_stream2 and t_stream3 in the
22-driver focused run. Both checksums and CRCs verified. No promotion.
See VFE-M10-STREAM-023 and VSIM-M10-QUAL-066 for test scope.

## Gate R constructor investigation

A diagnostic compiler copy traced inferred storage before emission.
t_class_param_mod loses src_int and src10 (new at 85 and 88) because
the self type aliases are not resolved. t_class_param_pkg loses c8 at
70 through Pkg::Cls#(8). These also need static parameter and enum
binding. Never substitute defaults for explicit arguments.
t_class_param_upcast loses local T obj in factory::create. In
t_class_extends_dot, compilation-unit imports lose compat_packer.
t_gen_class loses generated ChildAgent. t_class_vparam loses the
specialized member type. These require distinct elaboration fixes.

In contrast t_foreach_class preserved Cls in the generated scope.
VSIM-M10-QUAL-067 resolves that storage and reaches its checksum test.
The stricter conversion exposed t_class_param_extends3 line 41.
Gate R emitted lv2_qr = nullptr in an uncalled method where a qualified
static property was required. Retain that failure until the property
chain resolves. VSIM-M10-QUAL-068 fixes earlier nonparameterized
package aliases. See scoped-handle.json and package-self-type.json.

## VSIM-M10-QUAL-069 focused replay

| Family | Observed cases | Dependency and solution | Status |
| --- | --- | --- | --- |
| Class lifetime and property identity | Six newly successful drivers including t_class_static and t_class_param_extends3 | High complexity. Resolve declaring class in UHDM and allocate per model. | Directed tests passed. Individual driver causes still need review. |
| Primitive type specialization with extern methods | One lost raw success, t_class_extern2 | High complexity. Canonical primitive type keys and out-of-line method binding in the specialized scope. | S narrowed Atail and Btail to the same integer. Now rejected. |
| Type-parameter upcasts | One stage change, t_class_type_param_upcast_all | Inspect generated void parameter and method signature before C++ emission. | Generation now reaches native failure. |

The 127-driver subset moved from 75 to 80 raw successes. The 47 failures
comprise 25 generation, 14 simulation, four unsupported, three native
and one expectation or driver failure. These are pipeline stages. See
verification/m10/static-identity.json for exact transitions.

## VSIM-M10-QUAL-070

Six raw gains in the 131-driver class subset include all five Gate T
losses. Two new losses need frontend work. t_class_new_noparen uses
two real type arguments and t_class_param_typedef_extends needs a
trailing default referring to the previous parameter and nested class
specializations. Both fail during elaboration. The upcast case still
fails during native compilation because task copy-back attempts to
declare a void result.

## VSIM-M10-QUAL-071

Five T headers captured method results in output lambdas. A task
returns void, so a result variable made native compilation invalid.
Separating task and function emission recovered t_class_type_param_upcast
and t_class_type_param_upcast_all. Two newly executable cases now fail
at runtime. t_multidriven_class dereferences null at line 104 and
t_resize_lvalue reaches $stop at line 63. Inspect the object lifetime
and lvalue conversion independently. Neither receives success credit.

## VSIM-M10-QUAL-072

Two partial argument lists were rejected before default substitution.
Two other classes used real and virtual interface arguments solely for
specialization identity. Binding defaults in declaration order and
retaining canonical keys restored the four U losses in focused tests.
Package method definitions previously lowered as unrelated functions
left the derived read method empty in t_resize_lvalue. Binding to the
class prototype restored both output assignments and the driver passed.
The child handle direction problem in t_multidriven_class remains open.

## VSIM-M10-QUAL-073

Gate U first generation diagnostics included 106 class randomization
methods, 36 procedural delays, 28 fork statements, 23 forever statements
and 18 unresolved calls to new. These groups record the first error.
Twelve generic forever errors disappeared in a 54-driver replay.
Four s_eventually drivers still report operator 92, t_timing_clkgen3
needs fractional delays inside edge bodies, and t_clocking_out_on_change
requires procedural delays. No driver changed classification.

A separate reduced port probe reproduces t_multidriven_class with an
implicit class port following an output. Explicit input works. Local
Verilator 5.020 prints 1 for both variants. Check port collapsing and
direction in the pinned reference before deciding the language rule.

## VSIM-M10-QUAL-074 through 077

| First observed cause | Drivers gained vs V in 90 | Scope and next check |
|---|---:|---|
| Fractional edge continuation | 1 | t_timing_clkgen3, keep inertial net delays separate |
| Strong eventuality rejected as operator 92 | 4 | Unbounded single sample, compare cancellation and finish semantics |
| Output slot overwrote class handle with null | 1 | t_multidriven_class, direct same-class compatibility only |

Pinned 5.050 reports output direction after an output, including an
inherited direction. Both explicit and inherited probes observe two
parent replacements then one child replacement. Reuse the parent slot
before child variable registration. Preserve normal bindings for inputs,
conversions, expressions and non-compatibility modes. This is a narrow
storage rule, with multiple drivers and general alias resolution open.

## Gate W and VSIM-M10-QUAL-078 through 079

| Cause | Affected | Representative | Dependency and status |
|---|---:|---|---|
| Missing inertial delay | 3 drivers sharing one design | t_net_delay_timing | Two recovered in focused replay, third needs SystemC |
| Unsupported SystemC host | 5 changed classifications | t_trace_string_fst_sc | Explicitly rejected pending real host integration |
| Unpacked delayed net | 2 observed exceptions during development | t_timing_intra_assign | All ports now diagnose, array scheduling open |
| Class randomization | 101 first codegen errors, 119 logs with a matching error | t_process_rand_state | High complexity, preserve field and constraint metadata before enabling a native path |
| Procedural delay | 33 first codegen errors | t_clocking_out_on_change | Extend continuation support after timing review |
| Unsupported fork statement | 29 first codegen errors | fork_stmt | Needs suspension and process ownership |

Counts for code generation use the first line matching codegen error
per W compilation log. Groups overlap with the focused replay and
are not additive. A first diagnostic need not be the only cause.

## Gate X and 171-driver randomization replay

| Symptom | Count | Example | Dependency and next action | Status |
|---|---:|---|---|---|
| Wrong host | 7 withdrawn X successes | explicit SystemC | real SystemC harness, large | rejected |
| Random field calls | 5 gains | t_randomize_srandom | packed metadata and dynamic draws, medium | focused only |
| Brace parser loop | 2 | t_constraint_operators | balanced lookahead and progress, small | now solver rejection |
| Solver required as first compile log line | 64 | t_constraint_cond | typed constraint lowering and validated candidate, large | unsupported |

Rows overlap. The last count is from rand85replay, not an estimate of
simple constraints. Extern prototypes must participate even when the
body lives outside the class.

## Gate Y first diagnostics

verification/m10/python2238y-generation.csv accounts for all 723
generation failures by ID. The JSON companion records the grouping
command. 418 match the selected templates, 305 remain other. These
are disjoint first diagnostics. A single diagnostic can have many causes.

| Group | IDs | Example | Next investigation | State |
|---|---:|---|---|---|
| Solver needed | 64 | t_constraint | typed bounds first, coupled constraints later, large | partial |
| Unresolved function | 45 | t_class_extends_dot | distinguish missing class metadata from DPI, large | open |
| Non-aggregate member | 43 | t_interface_generic | resolve interface port identity before struct fallback, large | open |
| Unresolved reference | 36 | t_array_pattern_default_recursive | trace scope and declaration, large | open |
| Procedural delay | 31 | t_assign_deassign_concat | resumable process state, large | open |
| Unsupported fork_stmt | 29 | t_randcase_fork | schedule children and observe join, large | open |

In the 171-driver group, t_class_extends_arg returned the initializer 2
instead of 5. The emitted explicit constructor lacks a base call and
the implicit case uses the default 3. t_class_super_new fails on an
empty derived constructor with no explicit super.new. Frontend Extends
already carries Arguments. Review binding and initialization order before
adding implicit calls. t_class_new_copy_polymorphism sliced a derived
instance using make_shared of its static base. t_randomize_null_object
requests a null method result and still fails the runtime null check.

## Gate Z and paired interface replay

| Cause or observable symptom | Count | Example | Action | State |
|---|---:|---|---|---|
| Implicit base calls or extends actuals | 2 | t_class_super_new | per-level initialization, medium | focused gains |
| Generic interface actual binding | 20 | t_interface_generic | specialize before expansion, medium | 14 framework gains |
| Upstream finish precedes delayed checks | 10 of 14 | t_interface_generic2 | independent acknowledgement probes | withheld |
| Missing interface methods | 4 | t_interface_generic_function | bind callable scope and receiver, large | open |
| Multi-dimensional interface array | 1 | t_interface_generic_array2 | preserve all axes, large | open |
| Child parameter value | 1 | t_interface_generic_submod_param | trace package constant and class member width, medium | simulation failure |

Counts overlap. The final three rows describe failures after binding,
with five generation diagnostics and one simulation failure. See verification/m10/generic-interfaces.json.

## AA interface dispatch follow-up

Four generation failures shared missing forwarded targets. C++ frontend
050844f resolves all four in focused testing. Two task checks detected
call deletion and two function checks were never reached. Separately,
t_interface_generic_submod_param isolates a constant-evaluation failure.
The seven reduced cases in interface-calls.json emit zero for both
class member widths and for the sum using one. Next trace the member's
declared type and prevent unevaluated overrides from becoming zero.

## AB class member width failure

t_interface_generic_submod_param reduced to $bits(b.x) in a parameter
override. The frontend handled struct ranges but missed class properties.
The unresolved expression became zero, also losing the package addend.
Frontend a604020 resolves the member or reports VFE_CLASS_BITS for the
tested cases. One confirmed upstream recovery in focused execution.
Other unevaluated overrides still need a general diagnostic policy.

## AB diagnostic inventory for next work

Counts below deduplicate codegen messages by driver file and normalized
text in obj_velosim/*/vlt_compile.log. Categories overlap and describe
symptoms. Unresolved references occurred in 72 drivers, unsupported
hierarchical references in 69, unresolved function calls in 68,
procedural delays in 67, class constraint solving in 67, non-struct
member access in 60, unsupported fork statements in 49, event controls
in 49 and complex fork children in 33. Examples include t_interface_array3
(member access), t_interface_array4 (select base), t_clocking_timing1
(fork), t_array_event (event control) and t_disable_fork2 (child shape).

Reproduce against the staged AB tree from the WSL workspace.

```bash
set -eu
r=/tmp/m10dev1212
test -d "$r/python2238ab/test_regress"
cd "$r/python2238ab/test_regress"
awk '/^codegen error:/ {s=$0; sub(/^codegen error: /,"",s);sub(/^VSIM_UNSUPPORTED [^ ]+ /,"",s);gsub(/\047[^\047]*\047/,"...",s);gsub(/[0-9]+/,"N",s);if(!seen[FILENAME,s]++){n[s]++;if(n[s]<4) {split(FILENAME,a,"/");ex[s]=ex[s]" "a[2]}}} END{for(s in n)print n[s],s,ex[s]}' obj_velosim/*/vlt_compile.log|sort -rn|head -12
```

## AC virtual inputs and edge scheduling

The original t_interface_array3 failure combined a virtual formal treated
as a packed value with an unresolved array argument. Static input binding
now generates two separate writes. On the fourth rising edge, seq0 calls
both functions and finishes while seq1 and seq2 are ready. The unchanged
oracle rejects this run. The 123-driver replay stayed at 57 framework
successes including two without simulation. No losses. t_interface_array4
also needs class-held mutable handles and suspended methods.

A separate periodic-clock test observed both writes through NBA sampling
at 34 and 21. Explicit timed clock transitions still fail the external-only
edge guard. Investigate internal versus externally driven edge scheduling
without relaxing the guard or reordering simultaneous events for credit.

## AD finite edges

Six prior generation failures progressed. t_math_cv_concat,
t_scheduling_initial_event and t_struct_array_assignment_delayed detected
deleting seq0. t_math_cv_bitop reached seq0 but its golden output was
unchanged after deletion. t_paramgraph_paramtype_default finished at
10 before the first rising edge at 15. t_opt_expand_keep_widths now
fails its golden comparison because the monitor emits only the final
value at tick 15. Preserve the mismatch and investigate monitor semantics.

## AE event controls and detached children

Three recoveries on 148 original drivers, all sensitive to mutation.
t_scheduling_different_edges requires two processes to exchange transitions
without waking on their own prior writes. t_fork_join_none_stmt needs a
single-pass check wrapper and t_fork_cfunc_finish needs a zero-time task.
Deleting the latter call yields NO_FINISH with the original host flags.
The explicit trigger diagnostic appears in 32 focused drivers including
t_array_event. All 32 previously failed, 31 during generation and
t_wait_order in the driver. These are overlapping feature dependencies,
not an estimate of how many would pass after named event support.

## AF constrained randomization inventory

Of the randomize and constraint driver logs, 59 first failed on class
solving and 41 on inline lowering. See the per-driver
[AF sample](../verification/m10/constraint-families-af.csv). Source
paths come from the first diagnostic. The counts below are overlapping
text matches, including comments or code outside constraint bodies.
They are indicators for engineering prioritization, not projected gains.

| Source feature | Matches | Example or next step |
| --- | ---: | --- |
| inside | 51 | Normalize constant sets and closed ranges to disjoint intervals before sampling |
| foreach | 27 | Elaborate array sizes before iteration and preserve element identity |
| .size | 14 | Separate size feasibility from allocation and publish on success |
| dist | 8 | Keep per-item and per-range weighting distinct |
| soft | 6 | Preserve priority and distinguish relaxation from inconsistent hard terms |
| solve before on one line | 4 | Separate selection order from satisfaction |

The first vertical slice reuses independent hard intervals at object
call sites. It does not address all 41 inline drivers. A field compared
to a changing argument, as in t_constraint_unsat, needs typed runtime
operands and lexical resolution before extending the solver.

## Hard constraints after the 117-driver membership replay

Of the 100 AF constraint blockers, eight simulated successfully and
92 failed generation. Two gains already appeared in the inline replay.
Five nested handle cases now detect corrupted field writes. The sixth
new success checks rand_mode arguments only, with no draw. All six
mutations triggered $stop. No losses against AG on 117 IDs. See
verification/m10/constant-membership.json for all outcomes and commands.

The queue variant fails resolving sc_inst2 in a constructor assigning
a queue of class handles. Investigate typed queue assignment and handle
identity alongside the 32 foreach or size source matches. These counts
overlap, include checker code and do not predict additional passes.

## Sequence investigation of Gate AH

| Defect | Observed drivers | Dependency and solution | Effort | Evidence |
| --- | ---: | --- | --- | --- |
| Lost singleton unpacked operation | 1 (t_randomize_complex_queue) | Preserve outer operation and operand ownership | Small | Frontend 93ee21c, graph round-trip |
| Skipped queue declaration patterns | 1 (same driver) | Share typed staging for construction and assignment | Medium | sequence_declaration.sv |
| Queue comparison reduced to two zero constants | 1 (t_queue_compare) | Resolve sequence domains before scalar emission | Medium | sequence_equal.sv |
| Constraint array shape and indexed terms | 32 source candidates | Resolve sizes and indices before element domains | Large | Open, not a forecast |

The last row comes from the 100 AF constraint blockers. Select rows with
foreach or size_call. Of those, 12 distinct source files match the
declaration expression `^\s*rand .*\[\$?\]`. This includes nested arrays
and handles. t_randomize_queue_size_element needs a dependent size,
per-element range checks, first/last restrictions and relations across
elements. A resize-only implementation would leave required checks unsolved.
Keep complete-block rejection until candidate storage, disabled fields
and independent postconditions cover the implemented conjunction.

## Array constraint checkpoint

The 39-driver release replay on frontend cd2dcc6 ran all 32 AF candidates
and seven controls. Nine simulated successfully, including the prior
queue gains. Two new gains (t_constraint_dyn_size_inline and
t_randomize_queue_size_element) detected corrupted generated values.
Thirty failed generation. The subsequent diagnostic-only fix passed the
instrumented object_random.cmake group. See array-constraints.json.

| Remaining family | Source candidates | Dependency | Effort | Status |
| --- | ---: | --- | --- | --- |
| Reduction expressions | 5 | Width-aware folds and iterator semantics | High | Two simulated, three open |
| Existing associative keys | 3 | Map candidate values, preserve keys | Medium | Open |
| Symbolic array indices | At least 2 | Resolve index and value jointly | High | Open |

Counts overlap. The reduction candidates are AF source files containing
calls to `sum`, `product`, `and`, `or` or `xor`. The map candidates are
t_randomize_assoc_size, t_constraint_assoc_arr_basic and
t_constraint_assoc_arr_others.

## Array reductions

On the same 39 drivers, t_constraint_dyn_array_reduction and
t_constraint_array_reduction_inherit joined the nine prior successes.
Both tests stopped when generated values were corrupted. Of the 28
generation failures, t_constraint_array_index, t_constraint_array_index_simple
and t_constraint_array_sum_with still need joint index or iterator support.
These counts precede the fixed-depth contradiction correction. See
verification/m10/array-reductions.json for the separate final checks.

## Associative constraints and procedural traversal

Of the three map candidates, the value solver alone advanced
t_randomize_assoc_size. t_constraint_assoc_arr_others then stopped at
line 26. Its procedural loop incorrectly started at index seven, derived
from the eight-bit element. Resolving the actual key type and following
first and next fixed that second driver. Both simulated successes
detected mutations. The size oracle checks cardinality only, so retain
the independent value checks. t_constraint_assoc_arr_basic still
requires constant string and numeric keys and coupled arithmetic
across entries. This is a high-complexity joint solve.
See verification/m10/associative-random.json.

## Iterator reductions

The original t_constraint_array_index driver advanced in an instrumented
three-driver replay. It checks 13 return values. An independent C++
observer validated all 13 stored arrays and rejected an injected
corruption. t_constraint_array_index_simple still has six rejected
calls, including dependent foreach bounds and a comparison between
folds. t_constraint_array_sum_with needs occurrence counts and predicates
over other elements. Both remain generation failures. Generalizing the
projection to multiple clauses on one candidate is the next dependency.
See verification/m10/indexed-folds.json.

## Coupled fold checkpoint

Six previously unsupported calls in t_constraint_array_index_simple
now generate. The feature group spans signed comparisons, identity
projections, two clauses on one array, scaled element bounds, paired
reductions and logical conditions. The original simulation passed
and the independent observer rejected a deliberately inverted half-sum
comparison. t_constraint_array_sum_with still requires correlated
occurrence counts. The native timeout in t_constraint_array_index
is a separate unresolved observation. See coupled-folds.json.

## Occurrence counts and masked folds

All five previously rejected randomize calls in t_constraint_array_sum_with
generated and simulated. The independent observer checked each stored
array on 20 draws per class. The supported shapes now cover multiplicity,
uniqueness except one value, products over nonzero values, masked bitwise
aggregates and nonzero counts. General implications, multiple coupled
targets and cross-array arithmetic remain open. See occurrence-counts.json.

## Symbolic index selection, 2026-12-14

Two AL generation failures reproduced on count109. Both require
binding an index inside a constraint. t_constraint_rand_array_index
also requires ordered readback and sized decimal ranges.
t_randomize_queue_constraints also needs replicated queue initialization
and signed offset inversion. Medium complexity with existing interval
domains. Both passed focused instrumented simulation. Full gate pending.

## Packed typespecs and common UVM failures

Two of six focused designs reproduced lost packed dimensions on all
three ports. The C++ variable retained them separately. Three-port
typespec correction verified on six probes and 256 model inputs.
No upstream driver count assigned. The earlier 13/14 release focused
run still rejects t_constraint_assoc_arr_basic. The sv-tests baseline
also shows UVM class type specialization errors and unknown streaming
source width in uvm_reg_map.svh. These dependencies recur across many
tests. Separate library elaboration from actual test-body behavior.
The procedural wire negative is tracked in frontend issue 36.

## 2026-12-14 — Separate identity failures from host contention

|Observation|Scope|Dependency and next check|
|---|---|---|
|Packed class argument collisions|One directed reproducer, six checks, upstream impact unknown|C++ key now preserves ordered bounds, rank, sign and state. Medium effort to port and verify in C# and Rust, issue 37.|
|UVM class elaboration|uvm_agent_env.sv still rejected|Inspect uvm_resource_db.svh line 66 and recursion before attributing further failures to identity. High complexity.|
|Native timeout or kill|2 of 8 packed replay drivers, both successful on isolated retry|Low implementation complexity. Compare fresh AN phase times under three workers. No semantic recovery credited.|

## Chapter 18 baseline on 7e152d3

|Positive C++ rejection group|Count|Evidence and disposition|
|---|---:|---|
|UVM dependencies|63|61 first report uvm_misc.svh:308. Scalar and packed keys remove repeated failures on 18.10. Callback recursion, named events and other UVM errors remain. High complexity.|
|Standalone random sequences|12|Six original positives compiled and executed on b91d890. Six require additional production semantics. Medium to high complexity.|
|Standalone inline calls|5|18.12.1 and 18.7 require scope randomization, lexical capture and explicit identifiers. High complexity.|

Counts describe the first observable failure, not the number of
constraints that a solver would need to handle. Preserve the 15
chapter negatives and independently review their diagnostics.

## 2026-12-14 — Chapter 18 reconciliation

The intermediate scalar fix changed no outcomes. b91d890 yielded 45
positive agreements, 68 positive disagreements, six unsupported positives
across all ports and 15 negatives. Of the negatives, eight were missed
by all ports, four rejected by all and three rejected by C++ only.
Across 66 UVM logs the callback specialization diagnostic appeared
1,188 times. These are repeated messages, not additional tests.
Frontend 12eb503 removed that diagnostic in two focused reruns.
Other errors still prevent qualification. See frontend issue 39.

## AN adapter and hierarchy

Explicit no-inline in the generic flags blocked 33 drivers. Outlining
and model-driven binary ownership together recovered 32 cases in
86 focused drivers (30 and 2 respectively). Keep 42 unresolved.
Interface member types in local parameter defaults blocked 21 of
24 interface alias drivers. Resolve the actual instance before
lowering the consumer and preserve formal array indices.

## AN to AO investigation

* String function results previously became zero. Four new simulated
  results in eight focused drivers, including two golden variants.
  Bounded positional calls now use the existing constant interpreter.
  Other conversions, wider values and port parity remain open.
* Scalar enum casts previously always assigned. Two direct driver gains
  from checking membership, two more from explicit numeric field width.
  Compound enum expressions and custom cast diagnostics remain open.
* Constant string guards retained an unreachable memory load in the
  optional RISCue compiler test. Fixed in 3ec77bb across all frontends.
  AO itself is pinned to the prior frontend fc53a36.
* Several original generate drivers exercise elaboration but finish at
  time zero. Additional externally checked cases are in ao-probes.json.
  The absence of a stop marker cannot certify behavior.

## AN to AO

The 108 new simulations previously failed in generation (37), unsupported
operations (32), simulation (26) and driver expectations (13). One of
the simulation gains needs special scrutiny for zero-only values, see
QUAL-119. AO still has 634 generation, 206 unsupported, 206 simulation,
10 native, 88 driver and 29 expectation or driver failures. These are
first failing stages. Group diagnostics before assigning a language cause.

## AO generation inventory

[All 634 IDs](../verification/m10/ao-generation.json) map to 124
first-diagnostic groups. Multiple underlying defects may share one
message. Fixing one stage can expose later failures.

| First diagnostic | Drivers | Example | Next investigation |
|---|---:|---|---|
| Class constraint solving | 49 | t_constraint_countones | Inspect collect_domains and retained UHDM expressions |
| Hierarchical reference | 44 | t_assoc_method | Resolve container and receiver type |
| Named event trigger | 36 | t_array_event | Preserve event identity and wake waiting processes |
| Unresolved reference | 33 | t_bind | Classify by scope before changing lookup |
| Inline constraint | 33 | t_constraint_foreach_classref | Retain iterator binding and capture scope in each port |
| Procedural delay | 31 | t_assign_deassign_concat | Inspect process suspension and resume points |

The 49 class and 33 inline failures are disjoint by first diagnostic.
They are independent of the sv-tests chapter 18 rejection count.

## Randomization follow-up

The 49 generic class failures split into 42 source-only blocks, six
unsupported shapes and one typed domain failure at 4aadeb3. Wide arrays
accounted for two shape failures. Both now pass focused replay. The
remaining 47 and the separate 33 inline failures still need investigation.
Do not infer that lowering alone will solve opaque blocks.

## Weighted scalar progress

t_constraint_dist_weight previously stopped at an opaque distribution
block. Typed packed items and object-local sampling now reach all 16
generated guards, including 20 all-zero trials. The remaining 46 of 49
original class-solver failures in this replay still fail. The next
distribution group needs foreach element binding, field-dependent bounds
and signed ranges. Do not count this focused gain in AP.

## Fixed foreach and range distributions

t_constraint_dist_range previously stopped at opaque constraints.
Both this driver and t_constraint_dist_weight now pass focused runs.
t_randomize_dist_foreach still needs random weight dependencies and
joint solving with scalar bounds. Preserve issue 44 for C# and Rust.

## AS diagnostic inventory

Count each matching obj_velosim/*/vlt_compile.log once per phrase.
These overlapping groups indicate investigation scope, not predicted gains.

| Diagnostic phrase | Drivers | Example | Dependency and proposed work | Status |
|---|---:|---|---|---|
| procedural delay | 72 | t_assigndly_deep_ref | High, classify suspension points and resume through scheduler | Open |
| unresolved method | 67 | t_array_query_with | High, separate containers from class resolution | Open |
| class randomization requires constraint | 51 | t_constraint_dist_foreach_if | Medium for stable guards, high for joint solving | One focused gain |
| event_control requires | 40 | t_clocking_input_default | High, typed event subscriptions and resumption | Open |
| fork child requires | 21 | t_disable_fork2 | High, task lifetime and cancellation | Open |
| conditional wait requires | 7 | t_mailbox_class | High, reevaluate on dependencies | Open |

## AT suspension contexts

[72 driver replay](../verification/m10/literal-delays.json) counts
each matching context once per driver, walking the UHDM ancestors
from inner to outer. 23 have block/task (e.g. t_assigndly_deep_ref),
12 locals/initial (t_interface_typedef), seven block/initial and
four block/always. Many have additional blockers. 99 occurrences
of block/if/block/initial are all from t_timing_long. Task frames
and resumable control flow are high complexity. Initial locals need
storage-lifetime checks before splitting at suspension points.
One focused gain from explicit unit conversion, 71 generation failures.

## AV local suspension and receiver diagnostics

Private model fields can survive direct delays and edge waits.
One of 12 local-block cases gained in the focused run. Other failures
include fork cancellation, unsupported interface references and array
operations. The AV compile logs show 67 distinct drivers with unresolved
methods. Counting each name once per driver gives 13 put, 12 size,
11 get and six push_back. These groups overlap. Inspect receiver
types before separating mailbox operations from container lookup.

## Nested sequences, December 15

70 AX drivers had generation logs matching the shape cohort. 67 still
failed generation in shape202run. The following examples overlap.

| Problem | Drivers demonstrated | Dependency and approach | Complexity | Status |
|---|---:|---|---|---|
| Lost fixed row direction in t_dynarray_unpacked | 1 | Preserve first index and stride | Medium | Six checks observed |
| Procedural pattern collapse in t_queue_assignment | 1 | Residual rank and automatic storage | Medium | Twelve comparisons observed |
| Two-index loops, e.g. t_constraint_dyn_queue_basic | 6 AX logs with unresolved j, cause unconfirmed for others | Bind each iterator to an axis | High | Open |
| t_randomize_queue_size | 1 | Relational length constraints and object arrays | High | Outer rank-two length now exercised independently |

## Structural comparison of AX, December 15

[Observed groups](../verification/m10/lowering-ax.json) overlap.
28 original drivers contain parsed loop constraints. 11 succeeded,
11 failed with at least one opaque constraint in an elaborated graph
and six had no graph. All six reported VFE_UNSUPPORTED_INLINE_CONSTRAINT.
The accepted t_constraint_assoc_arr_others constrains map entries
independently. t_constraint_foreach instead binds scalar x to indices
of a non-random queue, including conditional and repeated iterations.
Treat these as different dependency directions.

| Family | Evidence | Next implementation | Complexity |
|---|---|---|---|
| Opaque constraint blocks | 51 generation failures in 52 drivers. t_constraint_pure only constructs the object | Preserve typed constraint expressions and index scopes before solving | High |
| Inline lowering | 6 of 28 loop-constraint drivers stop before the graph | Compare t_constraint_foreach_classref and t_constraint_implication_set to successful inline calls. Share target and capture binding | High |
| Procedural foreach | 55 parsed, 16 simulated successes, 32 generation failures, 1 native failure, 6 simulation failures | Retain t_foreach_class. Exercise t_foreach_array multi-key maps separately from t_foreach_const folding | High |
| Rank-two cursor capture | Wrong shadowing reproduced and corrected in directed executable. 7/21 upstream successes unchanged | Expand fixed-dimension and associative lowering with separate controls | Medium |

These are historical driver outcomes. Group counts alone cannot assign
the cause of a failure to a syntax node. No driver receives qualification
credit automatically.

## Inline operand classification

The typed208run cohort preserved eight positive controls and advanced
one of 33 AX failures. t_constraint_implication_set advanced from a
sized literal at line 142 to an enum at line 148. t_randomize_prepost
requires named constant resolution. Distinguish object-visible names
from local:: captures and from the std::randomize target list. Do not
replace unknown names with a default or infer local scope from spelling.

## After enum binding, December 15 UTC

| Observed group | Evidence | Next action | Complexity |
|---|---|---|---|
| Scalar rand enum and inherited callbacks | t_randomize_prepost gained, nine controls retained | Check the next full gate for the same trace | Medium |
| Opaque implication | t_constraint_implication_set resolves the label but c_expr at line 29 is opaque | Lower implication with both branches and verify the resulting predicate | High |
| Remaining inline rejection | 30 of 41, including t_randomize_local_paramed | Separate lexical capture from object names and std::randomize target lists | High |
| Object field rejection | 17 AZ logs with nonstatic rand integral diagnostics still fail, including t_randomize_subobj_enum | Distinguish subobject traversal, randc and static fields before selecting domains | High |

These groups describe observed diagnostics. A driver may have multiple
causes. No retry or additive gate credit.

## Caller arguments and receiver fields

| Observation | Affected in the 41-driver cohort | Action | Complexity |
|---|---:|---|---|
| Explicit equality to copied input | 1 gain, t_randomize_local_paramed | Verify in next paired gate | Medium |
| Unsupported inline syntax or binding | 29 remaining | Split std::randomize lvalues from method calls and implicit receiver lookup. Check t_randomize_inside_cond and t_randomize_std_inside_queue against positive scalar and sequence controls | High |
| Opaque named block after inline binding | 1, t_constraint_implication_set | Preserve c_expr and its implication semantics before solving | High |

Ten prior simulations were retained. The 29 are a diagnostic group,
not evidence of a single cause. See caller-constraints.json.

## Scope calls in the 41-driver group, December 15 UTC

Counts below partition the 25 remaining generation failures by observed
diagnostic combination. They describe the first visible obstacles.

| Shape | Drivers | Example | Dependency and next step | Complexity |
|---|---:|---|---|---|
| Inline object constraints only | 19 | t_randomize_member_select | Bind member paths and captured values to typed storage | High |
| Scope target only | 4 | t_std_randomize_with | Extend target representation to checked selections and joint updates | High |
| Both families | 1 | t_randomize_arraysel_membersel | Share selection and alias checks across object and scope calls | High |
| Opaque implication | 1 | t_constraint_implication_set | Preserve the predicate tree before solving | Medium |

Compare against t_randomize_inside_cond, t_randomize_std_inside_queue and
t_std_randomize_queue for simple declarations, runtime membership and
foreach. All five gains and the 11 controls have focused execution
evidence in scope-constraints.json. No credit inferred for the full gate.

## Selected membership, December 15 UTC

The member set in t_constraint_inside_typedef_array is now resolved on
its owning instance. The new group has 17 simulations and 24 generation
failures. t_randomize_arraysel_membersel still needs checked fixed
matrix selection and object-state constraints. t_std_randomize_with
requires joint comparisons, including a runtime bound. t_std_randomize
also requires wide arrays. t_std_randomize_static_member requires a
conditional predicate on an indexed class handle.

## Fixed matrix and subobject checks, December 15 UTC

t_randomize_arraysel_membersel passed after repairing ordinary matrix
access, checked selected draws and read-only subobject constraints.
All previous 17 controls survived. The 23 remaining failures occur
during generation. The next general step is binding a tuple of
writable scalar paths and distinguishing each one from captured inputs
before solving relational constraints. Check t_std_randomize_with
and the wide cases in t_std_randomize separately.

## QUAL-145, joint operands

One of the previous 23 generation failures required resolving more than
one target, mixed local and instance storage and a captured caller limit.
t_std_randomize_with now simulates and checks the dynamic array member
too. 22 generation failures remain in the same group. Examples include
t_std_randomize_static_member (conditional bounds via a queue element)
and t_randomize_member_select (receiver and inline constraint interaction).
Both require preserving selection context across scope boundaries. Neither
is covered by the scalar relation solver.

## QUAL-146, indexed receiver under a conditional

t_std_randomize_static_member now simulates. 21/41 still fail generation.
The ordinary C++ member expression already resolved the static property.
The constraint elaborator rejected the conditional. In C# and Rust a
second defect dropped the whole indexed receiver on non-dotted access,
even though a superficial operation-count test passed. All ports now
check the indexed path and index binding after serialization.

## QUAL-148, resolving the next object failures

19 of 21 remaining focused cases first report unsupported inline syntax.
t_std_randomize is a scope rejection. t_constraint_implication_set
reaches an opaque class expression at line 29. Counts describe the first
blocker, not the total cost of implementation.

The seven-case [probe](../verification/m10/object-paths.sv) separates
the requirements of t_randomize_member_select. Relative child access
and literal equality already work. Keeping the same receiver and
qualifying its field fails elaboration. Reading a receiver input, using
local:: on a module variable and guarding a field equality also fail
elaboration. Removing inline syntax exposes a second blocker in
prepare_random. It rejects a random child even if its only constraint
is a supported interval. Verilator 5.050 passes all seven probes.

1. Resolve target paths by declaration and receiver identity. Keep
   explicit local, unqualified receiver state and independently captured
   inputs distinct. Use CHILD_RELATIVE and FIELD_LITERAL as controls.
2. Turn the guard into an implication over candidate values when its
   operands are random. The signed read-only scope guard cannot do this.
3. Build one candidate per reachable active object and handle cycles
   and aliases before publication. Preserve rand_mode, constraint_mode,
   failure atomicity and callback ordering. The recursive marking in
   [Verilator V3Randomize.cpp](https://github.com/verilator/verilator/blob/848d926ebd4addacacd294dc84e35d9d4ae8078c/src/V3Randomize.cpp#L210-L229)
   illustrates the class and element type traversal. A traversal alone
   does not validate the joint solution. Retain t_constraint_foreach_classref
   and t_constraint_global_nested_member as separate cross-object cases.

## QUAL-150, qualified fields and module inputs

CHILD_QUALIFIED, CALLER_INPUT and RECEIVER_INPUT joined CHILD_RELATIVE
and FIELD_LITERAL in the passing object probes. The inline error at
t_randomize_member_select line 41 disappeared, with lines 40 and 44
still rejected. The 41-driver group remained at 20 successes and
21 generation failures. Next solve conditional equality on a candidate
field and nested active object publication. Keep the state-only
predicate checks independent from candidate generation.

## QUAL-151

ACTIVE_CHILD now passes after adding deferred parent assignment and
one independent leaf solve. One of seven path probes still fails.
t_randomize_member_select requires guard binding and candidate selection
at lines 40 and 44 before the end-to-end effect can be measured.

## QUAL-152

One gain, t_randomize_member_select. The focused 20 generation failures
now start at 17 unsupported inline predicates, one scope call and two
backend rejections. These are first diagnostics. Related but distinct
next steps include caller-field fallback in t_randomize_from_randomized_class
(line 19, method scope, medium), child-domain projection in
t_constraint_global_nested_member (line 34, sized literal, high) and
arrays of object handles in t_constraint_foreach_classref (line 49,
joint transaction with alias handling, high). No closure assigned.

## QUAL-154

t_randomize_from_randomized_class failed because the bare operand
belonged to the caller. Resolving that operand passed the driver
with both guards reached. Of 41 drivers, 19 still fail at generation.
Next isolate container storage and alias identity before lowering
foreach constraints on class handles.

## QUAL-155

t_constraint_foreach_classref formerly rejected four inline calls.
The two dynamic foreach cases and queue case no longer report lowering
errors. The final indexed parent and selected child at line 113 still
block generation. The original driver remains a failure. Next bind the
parent index once and project restrictions only onto the selected object,
including aliases. Check explicitly sized comparisons and empty inputs.

## QUAL-156

PARENT_ONLY confirms a parent selected by runtime index can already
perform a plain draw. Even a simple parent and constant child slot
fails at elaboration. Start at SIMPLE_CHILD, then bind RELATIVE_CHILD
and FULL_PATH. A restriction belongs to the object at the selected
slot, including aliases, and must leave all sibling constraints active.
Do not impose it on every object. SIZED_RANGE adds sized bounds.

## Indexed child projection

One of the 18 frontend rejections in handle-foreach.json now simulates.
The parent index and optional receiver prefix had obscured the child slot.
See surelog-18.json for 18 source probes with Surelog 1.87. Eleven
exited cleanly, five reported errors and two reported syntax failures.
The classref dump had eight vpiWith lines but no constr_foreach spelling.
Graph presence alone cannot validate the predicate or the runtime.

## Receiver bounds

One original driver needed both receiver-relative this and declared
unsigned ranges. These two changes removed t_randomize_this_inline from
the 18-source frontend inventory. Sixteen remain plus the separate
backend implication failure.

## Activation lists

t_randomize_within_func required implicit receiver resolution and
temporary activation of a non-rand field. t_randomize_inline_var_ctl
also exercises multiple fields and nested objects, outside this slice.
Keep it in the failed inventory.

## Source-located input pins

The three unsat drivers share one SV source. Input binding plus actual
interval contradictions and exact warning control fixed two. The third
requires identifier protection. Thirteen of the original 18 remain,
including this output mismatch. t_constraint_implication_set is a
separate pre-existing backend failure.

## Relational order

Inherited rand int inequalities and a conjunctive inline chain fixed
t_constraint_inheritance_with. Next separate the runtime state member
and specialization bounds in t_randomize_param_with from the separate
mode and child-handle interactions in t_randomize_rand_mode_constr.

* t_randomize_param_with now exercises specialized signed comparisons and live state bounds. 29 of 41 focused drivers simulated, one gain and no losses. Seven of the original 18 have passed in focused testing.

* t_randomize_rand_mode_constr combined a rejected signed exclusion, a restricted child graph and two forms of property lookup. All three now execute together. 30/41 focused simulations and no losses.

* t_randomize_inline_var_ctl needed explicit activation and correction of premature nested initialization. 31/41 focused successes. Nine of the requested 18 have now run successfully.

## QUAL-168 | C# standalone constraint cohort

18 IDs resolve to 16 distinct .v files. Nine ran to explicit finish with
the strict host and matching instrumented replay. Two warning and
protected-ID driver variants share t_constraint_unsat.v. Both contracts
remain unverified. Group the other seven by the first blocked operation
and the dependencies visible later in the source.

| Operation | Sources | Example | Next change | Complexity |
|---|---:|---|---|---|
| Caller or receiver relation | 2 | t_randomize_method_with_scoping | Distinguish local::, inherited state and method calls in a typed bound operand | High |
| Nested property coupling | 2 | t_constraint_global_nested_member | Bind handle identity and collect coupled domains before writes | High |
| Shift-derived alignment | 1 | t_constraint_shift_width | Resolve width and signedness before implication and mask lowering | High |
| Mixed scalar and array declaration blocks | 1 | t_randomize | Empty conjunction, solve order, uniqueness and distributions need independent checks | High |
| Scope array destinations | 1 | t_std_randomize | Represent foreach and selected destinations up to 95 bits with explicit conversion edges | High |

See csharp-packed.json for source lines, first diagnostics and scope.
These are C# elaboration failures. Their first rejection does not identify
every missing backend capability.

## QUAL-169 | Remaining scoping work

Explicit local:: on inherited instance int fields now binds correctly.
t_randomize_method_with_scoping advanced from line 62 to the nested
member equality on line 69. t_randomize_method_with no longer rejects
line 58, but line 42 still needs a non-strict bound involving inherited
state. Seven sources still reject at elaboration.

### QUAL-170/171

Two nested sources needed joint object and alias resolution. One shift source needed typedef widths and guarded modulo. Passing drivers 3/3. Remaining first stops are selected scope draws (1), class and inline scope resolution (2), and mixed class constraints (1).

### QUAL-172

One scope source resolved by fixed-array domain projection, independent caller storage, selected members and private iterator names. Two method sources and mixed Packet constraints still rejected.

### QUAL-173

Caller and receiver identity, getters, enum ambiguity and missing queue contents accounted for the scoping driver. Remaining failures are a mixed distribution and a caller-dependent unsigned method source.

### QUAL-174

One mixed source resolved. Initial lowering lost two bare randomize calls within an assertion. Tracing now shows five draws. Remaining source involves unsigned method constraints and no-inline code inspection.

### QUAL-175 | 18 C# driver contracts

The seven resolved failures comprise two nested signed object graphs, one width and alignment problem, one selected array and member tuple, one scoped predicate, one ordered distribution and one unsigned divisor and capture case. Two different contracts remain open on the same unsatisfiable source. Default diagnostic mismatch (1, t_constraint_unsat) came from the absolute host path passed to the CLI. See QUAL-176. Protected identifiers (1, t_constraint_unsat_protect_ids, high) require a consistent name mapping and diagnostic policy. t_constraint_unsat_nowarn matched the golden but cannot independently establish switch behavior.

### QUAL-177 | Broader C# sample

Five weighted drivers, three constrained rand_mode drivers and one object RNG driver gained. 77 stops in elaboration include module-local classes that now reach declaration checking. Investigate data.size() and reduction projections as a group using t_constraint_dyn_array_reduction and t_constraint_array_reduction_inherit. See the driver-by-driver comparisons in verification/m10/csharp-distributions.json.

### QUAL-178 | First stops on the C# route

Eight new passes cover inherited and dynamic reductions, inline lengths, symbolic indices, queue constraints and wide elements. Remaining elaboration stops comprise class constraints (37), array shape (11), inline constraints (7), class templates (4), randsequence (4), class bases (3), incomplete classes (3) and scope randomization (1). Another 22 stop in generation, 19 at unsupported contracts, four in simulation and two during driver checks. Address typed associative keys and foreach semantics together. t_constraint_assoc_arr_others requires enum, packed struct and packed array keys. Compare with valid singleton controls and noncontiguous keys.

### QUAL-179

Four gains use associative arrays and four additional gains use scalar set membership on nested receivers. The 109 unresolved cases split into 60 elaboration, 24 generation, 19 unsupported contracts, 4 simulation and 2 driver checks. Two high-complexity cases t_constraint_assoc_arr_basic and t_constraint_assoc_arr_wide need typed selected keys across dimensions. Preserve full widths and avoid key creation on failure.

### QUAL-180

Preserving exact indices across writes, reads and constraints resolved t_constraint_assoc_arr_wide. The 108 remaining include t_constraint_assoc_arr_basic, which combines keyed patterns, mixed axes, membership and cross-entry arithmetic.

### QUAL-181

Keyed patterns, mixed axes and independent modular equations resolved t_constraint_assoc_arr_basic. Of 107 remaining, the two array_index drivers need typed projections over item and item.index.

### QUAL-182 | Iterator projections and activation lifetime

The array_index and array_index_simple drivers required preserving scoped iterator operations. The sum_with driver also needed automatic method-local storage to avoid retaining prior counts. The same lifetime correction changes t_randomize_rand_mode from a stop at line 79 to a pass because one_ne10 and two_ne10 initialize on every task activation.

### QUAL-183 | Class arrays and queue construction

Two generation failures came from a lost class alias extent and a collapsed singleton queue. An independent member replacement test detected a silent omission beyond these two driver checks.

### QUAL-184 | String state and seeded replay

Two random-state drivers failed generation because string storage was lost. One simulation failed with equal seeds after a bare call resetting the hash became a null statement. All three passed after both fixes.

### QUAL-185 | Package container aliases and membership

Two generation failures fixed by preserving package class declarations and collection shapes and emitting whole-sequence membership. t_constraint_global_randMode now reaches RAND_OBJECT_GRAPH and t_randomize_class_inherit_size_foreach now identifies the unsupported uvm_sequence template at elaboration. Both remain failures.

### QUAL-186 | Weighted choices and production argument capture

C# omitted weighted statements and incorrectly folded a containing function to its unchanged local value. Parameterized production calls were rejected. Both t_randcase and t_randsequence_func now pass.

### QUAL-187 | Ordered joins and production control

Two elaboration failures resolved using production case selection, weight blocks and bounded ordered action streams. t_randsequence_svtests still rejects sequence-wide break and duplicate production definitions.

### QUAL-188 | Null object draws

t_randomize_null_object aborted on an unconditional instance check. Built-in randomization now returns failure on a null target. The remaining 91 cases stop in elaboration, contract checks, generation or driver checks.

### QUAL-189 | Typed bounds and randomization hooks

Two drivers required based endpoints and inherited callback dispatch. Bound decoding alone left the base reference bound to the wrong function. A scoped-label regression caught in a rejected build also showed why enum declaration identity matters.

### QUAL-190 | Independent random child chains

The old one-leaf restriction rejected two nested drivers. Their scalar domains need neither joint solving nor handle replacement. Each level now defers writes until the next has succeeded.

### QUAL-191 | Finite cyclic domains

The frontend lost enum ordering or resolved labels as state variables. The generator rejected cyclic fields. Resolve labels first and sample the intersected, deduplicated legal values without replacement.

### QUAL-192 | Per-instance named constraint modes

The reader could not resolve constraint_mode on a named block. Both constructor initialization and live domain changes require per-instance activity, independent of rand_mode.

### QUAL-193 | Whole-sequence draws and dynamic rows

Whole-queue std::randomize was being sent to the free scalar and associative path. Foreach terms need each selector bound to the destination declaration. A separate rank-two selection lost both dynamic dimensions at elaboration.

### QUAL-194 | Independent soft scalar preferences

Two drivers require conflicting preferences to be discarded individually. Hard intervals can partly overlap preferred ranges and compatible older constraints on other fields must survive.

### QUAL-195 | Graph state and transactional array writes

Two original graph drivers combined scalar equalities with non-rand child state or independently sized arrays. Both previously failed at graph validation.

### QUAL-196 | Class-qualified static references and implicit draws

Two drivers lost the class owner through source-only names. One constructor failed when class and string probes looked for a declaration of the randomize built-in.

### QUAL-197 | Bit-counting predicates and failure guard replay

Two drivers needed typed system functions in constraints. Their checks include fatal calls and explicit FAIL displays that the stop-only observer missed.

### QUAL-198 | Process identity, stream ownership and shallow copies

Three drivers needed genuine process handles, stream restore across calls, object seed propagation and shallow class copies. The previous writer lost new followed by a handle.

### QUAL-199 | Seed writeback and model-driven binary schedules

Three original Python drivers requested a model-driven main in v_flags2. A discarded random draw still advances state. The seed driver also requires inout writeback distinct from urandom.

### QUAL-200 | Scoped literal membership conjunctions

Scoped draws previously rejected a comparison and set in one constraint body. Bind all operands to the sampled declaration and retain every alternative.

### QUAL-201 | Pure method calls in constraint bounds

Five constraints on projected or masked inputs failed elaboration. A call must see the new value of a randomized input even when the destination occurs earlier in the declaration list.

### QUAL-202 | Type specialization and inherited cyclic activation

Parameterized bases failed declaration binding. After resolving the types, cyclic single-field draws rejected the activation before any method code could run.

### QUAL-203 | Type and width forwarding with explicit caller captures

Separated parameter lists include commas. After binding both parameters, explicit caller input names on local object draws were still rejected.

### QUAL-204 | Positive lint-only contracts and empty scope draws

The two original lint drivers disable both harness components. The adapter treated these as a custom host. One source also exposed an unresolved empty std::randomize call.

### QUAL-205 | Validation-only instance randomization

Inclusive member comparisons failed elaboration. Constant lowering could not identify null activation and the reader lacked validation of unchanged longint fields.

### QUAL-206 | Explicit array subsets and struct state reads

Unique selects were only recognized under weighted solve ordering. The object graph solver also rejected read-only structure members as if they required class handles.

### QUAL-207 | Inherited array lengths and iteration predicates

After preserving the three clauses through elaboration, the reader rejected raw 64-bit elements and index products. A directed test then exposed inherited array mode lookup against only the receiver class.

### QUAL-208 | Seeded initialization of explicit X fills

The graph retained unbased X, but the two-state generator folded it to zero. Both reset setters were empty and the driver saw five identical results.

### QUAL-209 | Class constraint declarations and external bodies

Pure and external prototypes failed class elaboration. Qualified definitions went to the compilation unit. A Verilator-only warning option blocked inspection of four sources. Unsupported constraints still fail closed. t_randomize regressed at 66:9 with RAND_ORDERED mixed constraint contracts. The explicit empty rule must use the surrounding ordered distribution representation. This is an intermediate failed checkpoint.

### QUAL-210 | Shared mode ownership and ordered neutral factors

Class qualifiers rejected shared constraints. The reader lost the declaring type for static fields, and per-instance activation could not represent their shared state. QUAL-209 also regressed a previously passing ordered distribution when the generic empty constraint marker displaced an empty ordered factor.

### QUAL-211 | Forked process scopes and deferred weighted branches

The packed C# graph kept the two child scopes but collection skipped their variables. Straight-line timing checks rejected their local blocks. A for-loop containing join_none had no deferred child launch site.

### QUAL-212 | Guarded pins and live module queue state

An if with a conditional equality was unsupported. Module class bodies were bound before module queues were registered. The reader had no partition for a conditional pin with frozen state.

### QUAL-213 | Bounded integer powers and inverse draws

The interval solver could not bind a bounded exponent to a sized power result. A shift rewrite would obscure the signed exponent in the packed predicate.

### QUAL-214 | Joint sampling for small nested interval graphs

Mixed interval and nested order terms did not survive elaboration together. Even when all constraints were honored, equal successor probabilities biased the joint distribution.

### QUAL-215 | Total solve order with conditional membership

Only weighted ordered constraints preserved solve edges. A joint sampler gives extra probability to selectors with more legal suffixes.

### QUAL-216 | Qualified struct members and shared union storage

The frontend omitted member rand qualifiers. The generator treated aggregate fields as unsupported leaves and lacked a single backing value for random draws across union views.

### QUAL-217 | Whole-array uniqueness across inherited enum fields

The frontend recognized selected-element uniqueness only. The generator rejected fixed enum arrays and the sparse permutation sampler assumed all bit encodings were legal.

### QUAL-218 | Fixed handle array ordering and live queue bounds

Array fields containing class handles were restricted to dynamic storage. Neither guarded predecessor selection nor a complete explicit chain was representable in a class constraint. State queue loops also needed per-loop iterator identity and bounds derived from live sizes and contents.

### QUAL-219 | Dynamic shift limits and sibling identity

The common count linked a guard to a variable shift. Its explicit zero extensions and multiple random children were outside the existing independent chain solver.

### QUAL-220 | Priorities across nested and inherited handles

A hard condition on a child bit and outer soft preferences were outside the signed equality graph. Visiting the same child again through a second path could promote its defaults above an enclosing preference.

### QUAL-221 | Fixed array recurrences and interface class construction

An unguarded predecessor selection was not representable and fixed child arrays were rejected before interval validation. Interface contracts were dropped and a scoped constructor expression lost the explicit base arguments.

### QUAL-222 | Width parameters, wide cyclic draws and packed reductions

A required parameter could not defer layout. The simulator materialized every cyclic domain and had no solver for one-bit reductions. A descending foreach compared a wrapped unsigned index against zero, making the exit unreachable.

### QUAL-223 | Virtual child draws and nested enum fields

The field-mode path tried to solve all siblings as scalar intervals. Empty bases prevented object graph preparation. A base-typed slot was rejected regardless of its actual value. Unqualified structures containing sparse enums lacked a validated leaf layout.

### QUAL-224 | Implication gates and independent weighted tables

Scalar implication chains and foreach gates fixed by other constraints were rejected. The original sampler allowed a single table without hard bounds. Positional array initializers and collection-valued list entries were missing.

### QUAL-225 | Production exits and public flat access

A production return was local, but a break needed the entire sequence boundary. The adapter rejected separate function calls and flat public storage.

### QUAL-226 | Inherited modes and signed equality choices

The frontend lacked a disjunction contract and signed negative inline constants. Constraint switches were indexed only in the static class. Inline draws and parent handles could not use the switch table.

### QUAL-227 | Joint queue sizing and retained handle arrays

Nested unbounded queues were rejected. A singleton row was collapsed to a scalar. A bare array.size was misread as a class path, and size bounds involving a random scalar could not share a solve with the sequence.

### QUAL-228 | Guarded predecessor constraints on fixed arrays

Multidimensional foreach used only its first index. The packed graph lacked links from guarded predecessor relations to bound axes. A discarded randomize return could hide incomplete sampling.

### QUAL-229 | Compiled startup fragments and width-aware random draws

An original driver inspected startup code that existed only inside the header. Homogeneous random concatenations also emitted full-width temporaries even when high bits were discarded.

### QUAL-230 | Fixed-array reduction limit diagnostics

Explicit maximum reduction extent was absent. The standalone adapter refused negative compilation contracts, then a preview failed byte comparison on Windows line endings.

### QUAL-231 | Forward-bound finite sets and wide nonzero random fields

Rules were processed before later declarations. Correcting order alone still left four unsupported constraint blocks covering enum sets, disjoint alternatives, constant arithmetic, reduction and slice predicates. The scalar sampler could not represent nonzero 80-bit draws.

### QUAL-232 | Mixed row domains and complete iteration

The frontend rejected fixed axes beside queues and lost empty queues. A preview let the original self-check pass after visiting only the first element of each ragged loop.

### QUAL-233 | Guarded implications and conditional soft cancellation

Implication arms and conditional soft cancellation were rejected, including child targets. The enum pin reader also needed a sized unsigned literal alongside the enum label.

### QUAL-234 | Element and record solve order

Solve-before endpoints lost constant coordinates, iterator and member identity. A first preview also encoded coordinates as unsigned where the reader required signed INT.

### QUAL-235 | Sparse string tuples and aggregate arrays

Multidimensional maps and class-local record declarations lost shape. Wide unsigned fields required an active nonzero predicate. Array draws could not share a handle transaction. Early default expansion also initialized only the low record member.

### QUAL-236 | Factored scalar predicates and signed literal provenance

Class-local scalar predicates could not share general arithmetic operations, and based signed literals lost signedness. The upstream operator driver also omits the constraint's explicit int cast in the line 105 check.

### QUAL-237 | Transactional retained handle projections

The frontend could not combine declared foreach projections with size equality. The generator previously rejected projected resizes. The original driver then orders a Foo handle against an integer, independently rejected by Slang.

### QUAL-238 | Arrays of records and nested containers

Nested foreach names and member selection expressions used different syntax nodes. A scalar packed word could not carry per-record shapes, sparse membership or independent non-rand state.

### QUAL-239 | Keyed scalar class export and protected conflict diagnostics

The driver requested identifier protection. The adapter refused it because ordinary graphs, generated identifiers and UNSATCONSTR warnings contained source names and predicate text.

### QUAL-240 | Wildcard state and binary64 checks

Wildcard keys lacked a domain and constant indexing erased high bits. Check-only activation excluded arrays and handles. Illegal real-key testing revealed that real storage was a single bit and real literals became zero, invalidating two historical passes in every checked QUAL-178 through QUAL-239 report. See QUAL-240 for exclusions and independent numeric replay.

### QUAL-241 | Ragged dynamic sizes and live signed state

The C# constraint matcher accepted only a bare size receiver and could not preserve a state offset. The code generator rejected nested rows and typed maps in the cross-object solver. The t_randomize_method_types_unsup source now completes both calls in supplemental execution. The driver still demands an incompatible negative golden. Seven driver contracts remain open.

### QUAL-242 | Live recursive receivers and nested state windows

The C# writer recognized only a single strict bound with addition. Nested state bounds were rejected and live self links lacked an identity-aware transaction. The two register drivers leave equality or failed draw status unchecked. Supplemental oracles detect both mutations. All seven earlier driver failures remain open.

### QUAL-243 | Handle keys, paired logic keys and prefix and postfix updates

Inventory A exposed eight associative failures outside the focused cohort. Class and paired logic domains failed to bind. Restoring them exposed a silent zero in postincrement expressions. The t_assoc2 finish check missed the lost updates. An independent value check now guards this. Two of eight accepted in cs344maps. Five elaboration failures and one native failure remain.

### QUAL-244 | Typed aliases and non-mutating defaults

The C# writer skipped block aliases with dimensions and rejected a default as an invalid key. After binding the alias and preserving a terminal fallback, t_assoc joins t_assoc_compare and t_assoc2. Four elaboration failures and one native build failure remain among the eight.

### QUAL-245 | Fixed module initializer placement

t_unpacked_init and t_array_index_increment needed declaration values that were absent from the graph. Position-sensitive checks pass after attaching an initializer. t_array_rev now passes the initialization checks and stops at line 33 on whole-array copy. Compare declaration position in array assignment and opposite-direction port binding next.

### QUAL-246 | Direction-sensitive fixed array copies

A raw copy paired numeric storage slots across opposing declarations. A two-site experiment isolated procedural copy and port connection independently. Both were required for t_array_rev. Remaining cases in the sample include 11 generator failures, nine runtime mismatches, six frontend failures, two unsupported driver contracts and one native compile error. The next example is t_array_method where a with-clause disappears from generated code.

## QUAL-247 through QUAL-253 | Interfaces and arrays

| Observed cause | Sample and scope | Dependency and approach | Complexity | Evidence |
| --- | --- | --- | --- | --- |
| Lost iterator projection | t_array_method and t_dynarray_method | Carry the with expression and iterator binding through call lowering | Medium | Both drivers recovered |
| Generic interface identity and forwarding | 20 generic drivers including t_interface_generic2 | Resolve actual instance before method and parameter lookup | High | 20 accepted, only eight reached guards in original runs |
| Child array paths and index domains | 12 multidimensional drivers including t_iface_array_multidim_ranges | Preserve declared bounds, qualify nested storage, retain exact range option contract | High | All 12 reached generated checks |
| Enum constants in initializer | t_param_array | Resolve typed labels before flattening | Medium | Recovered in focused run |
| Parameter-dependent constant functions | t_param_array9 | Resolve predeclaration bounds and array-valued return without inventing a zero | High | Open compile-only loss |

Samples overlap the full inventory and must not be added to it. See the QUAL-253 evidence for the separate delayed-check experiments.

## QUAL-254 through QUAL-258 | Focused two-state observations

| Cause | Restored drivers | Evidence | Remaining scope |
|---|---:|---|---|
| Missing wildcard literal domain and enum owner | 2 | t_assoc_wildcard and t_assoc_enum | Escapes and broad enum compatibility, medium |
| Record field projection, evaluation count and sparse indices | 2 | t_assoc_method and t_assoc_wildcard_method | More record layouts and signatures, high |
| Class argument shape and formal input domain | 1 | t_assoc_ref_type | Other alias and template combinations, high |
| Shifted queue successor skipped | 1 | t_foreach_delete | Nested receivers and effect analysis, medium |
| Sparse loader clears unrelated addresses and writer adds @0 | 1 | t_sys_readmem_assoc | Bounded writes and address conversion, medium |

The exploratory cs359typed sample deliberately selected eleven earlier failures and accepted none. Two were restored on cs360typed. Nine require more work. Check the native assignment domains in t_cast_types, collection-valued returns and static lifetime in t_func_automatic_clear, result type and formatting in t_typename_min and t_display_p_elab, then template and alias binding in t_class_param, t_class_extends_param, t_class_typedef, t_uvm_typeof_type and t_param_typedef2. They are not nine newly introduced regressions.

## Inventory C | Driver deltas from inventory B

| Change | Count | Representative | Disposition |
|---|---:|---|---|
| Generic interface simulations gained | 20 | t_interface_generic | Hierarchy and method binding, review reach separately |
| Multidimensional interface simulations gained | 9 | t_iface_array_multidim_3d | Index and port projection, delayed companions required for early finishes |
| Array methods and reversal | 3 | t_array_method | New simulation acceptances |
| Array parameters and package assignments | 3 | t_param_array | New simulation acceptances |
| Interface slice regressions | 2 | t_inst_dearray_slice and t_inst_slice_part_select | VFE_INTERFACE_SHAPE rejects a selectOut subrange as if it were the entire instance. Resolve endpoints and map ordinals in generate scope, medium to high |
| Interface call regression | 1 | t_interface_update | Compile-only. VFE_INTERFACE_CALL rejects a two-argument function. InterfaceCalls.cs uses Parameters.Count including separators. Validate actual nodes and preserve missing-argument rejection, small |

The three regressions still fail on d6f9337 and 2e2ec16. cs360loss is an independent diagnostic run, never a replacement. Ten other phase changes did not change verdicts. Five now report unsupported methods, three report interface shape, one reports a hidden interface method, and t_inst_port_reverse reaches simulation but fails.

## QUAL-263 | First observed failure by family

The disjoint 18 failures in cs364queues are grouped in verification/m10/csharp-focused-259-263.json. Counts indicate the first barrier. Additional failures may follow.

| Count | Family | Example | Required change | Effort |
|---:|---|---|---|---|
| 4 | Bound lost or rejected | t_queue_bounded | Carry maximum index through shape binding and every queue mutation | Medium |
| 4 | Nested and aliased shape | t_queue_array | Retain each unpacked dimension on array elements and formal types | High |
| 3 | Runtime part select | t_queue_back | Resolve queue slices independently of packed constant part selects | Medium |
| 3 | Selected records or class handles | t_queue_inherit_call | Use the element type when binding member access and storing handles | High |
| 1 | Iterator projection | t_queue_method | Preserve nonintegral projection domains | High |
| 1 | Empty port binding | t_queue_empty_pin | Carry the formal collection shape into the actual | Medium |
| 1 | Task delay | t_queue_persistence_inl | Resume a suspended call without dropping local storage | High |
| 1 | Driver options | t_queue_persistence_noinl | Check the standalone driver contract | Medium |

In cs365casts, t_cast_string loses the explicit this array receiver, t_class_compare fails to resolve nested handle construction and t_class_trigger_null reports an unresolved interface. t_class_null_struct stops on line 33 after returning a record containing a live handle. t_sys_file_null produced a wrong file size despite process exit zero. t_randomize_null_unsup still has the QUAL-239 lint contract conflict.

## D and later focused deltas through QUAL-268

| Cause | Example and count | Dependency and corrective action | Evidence |
| --- | --- | --- | --- |
| Premature enum evaluation | One lost D simulation, t_enum_value_assign | Medium. Order binding after localparams, preserve actual values and reject missing labels | QUAL-265 reached 4/4 guards |
| Lost packed enum axis | t_enum | Medium. Preserve declared axes and consume flattened offsets once | QUAL-266 reached 33/33 |
| Capacity conflated with length | t_queue_bounded | Medium. Enforce capacity at writes, retain argument evaluation | QUAL-264 reached 13/13 |
| Scalar collapse and variable endpoints | Three gains t_queue_back, t_queue_slice_assign and t_queue_var_slice | Medium. Bind live end, preserve patterns, snapshot overlapping data | QUAL-267, 30 guards plus manual variable range output |
| Cross-capacity assignment | t_queue_slice | One open reference disagreement at 131. Keep six under [$:5] | QUAL-267, no credit |
| Lost row origin and direction | t_dynarray_unpacked | Medium. Preserve two axes and iterate from declared left to right | QUAL-268 reached 6/6 |

Counts describe demonstrated examples. No extrapolation to untested members of a family. The remaining seven constrained cases are unchanged at cs369full. See QUAL-239 for source and contract disagreements.

QUAL-269. t_queue:53 was a dynamic dimension folded to an element bound. Direct named runtime queries now use the current signed size or size minus one. All 101 identified t_queue guards were reached. Further member and row expressions need receiver-aware resolution.

## QUAL-270 to QUAL-275 | Separate original driver evidence

| Defect or boundary | Representative drivers | Count | Dependency and disposition |
| --- | --- | ---: | --- |
| Typed outer storage and row patterns | t_queue_array, t_dynarray_concat | 2 | Medium, shape before expression lowering. Accepted in cs372rows |
| Tuple cursor and selected fixed rows | t_foreach_array | 1 | Medium, declaration identity and per-axis bounds. Accepted in cs373tuple |
| Jagged typedef and automatic expected values | t_queue_assignment | 1 | Medium, per-call initialization. Accepted in cs374alias |
| Row copies, bare methods and keyed dynamic values | t_dynarray_multid | 1 | High, staged values and member identity. Accepted in cs375rows |
| Discarded new source or automatic allocation | t_dynarray, t_dynarray_cast_write | 2 | High, common allocation path. Accepted in cs376allocation |
| Array-valued localparam call | t_dynarray_param | 1 | High, typed call frame. Accepted in cs377fold |
| String record member selection and composite alias | t_queue_arg, t_queue_unpacked | 2 | High, unresolved storage and type composition. Open in cs375rows |

Counts identify examples, not extrapolated prevalence. Frozen E separates 639 adapter rejections from 164 elaboration, 327 generation, four native, 225 simulation and 42 driver/expectation failures. First signals in csharp-inventory-e.tsv are diagnostic hints.

## QUAL-279 | C# arrays and records

String field lookup lost record and instance identity in t_queue_arg. Counting commas in free scope calls cut the actual destination limit from eight to four. Fixed array pattern stores needed declared-order binding in three recovered array drivers. Five cs381patterns failures remain in t_array_in_struct, t_array_mda, t_array_pattern_concat, t_array_pattern_packed and t_array_pattern_side_effect. Separate packed destination typing from call evaluation and aggregate copies.

## QUAL-280 | Packed keys and function calls

Numeric keys collapsed to the last value, and unsized elements took 32 bits per item. Recovered t_array_pattern_packed and t_array_pattern_side_effect in cs382packed using destination typing. Additional coverage requires a clocked probe because initial $finish prevents traversal of 14 sites.

## QUAL-281 | Portless array constant functions

Recovered t_param_array3 after separating body ports from zero arguments and supporting comparison of two int array constants. Of the four open cs383static failures, t_param_array2 and t_param_array7 use whole parameter overrides. The latter also requires strings, structs, wide leaves and runtime indices. t_param_array8 requires hierarchical parameter access and a positional override. t_param_array5 uses a logic array typedef return at elaboration and runtime.

## QUAL-281 follow-up | Open instance binding counterexample

Run verification/m10/csharp-array-bind.sv as a separate diagnostic using pinned383 and build380, never as inventory credit. The sanitized model stopped at line 14. All three generated digest expressions used the default {3,5,7}. In cs383static the original t_param_array2 generated comparisons 1!=5 and 2!=6. At UhdmElaborator.Modules.cs lines 1548–1604 no array value channel accompanies string, type and scalar overrides. Inspect both declaration paths at 86 and 362. Preserve positional argument slots even when a value cannot be lowered. t_param_array8 also fails hierarchical access to sub12.VAL and sub34.VAL.

Slang 12.2.0 --std 1800-2023 --top t --ast-json gave {11,13,17}, {23,29,31} and {3,5,7}. Verilator 5.050 --binary --timing -j 2 --top t stopped at line 14 too. A disposable display just after the delay showed 171311, 232931 and 30507, reversing the first source. Investigate opposite-direction assignment independently before claiming compatibility. Add same-direction controls. Keep the declared-order expectation pending review. No upstream edits.

## QUAL-282 | Instance-specific int array parameters

Two cs383static failures recovered. The lack of a value channel caused the default to replace an explicit argument. The separate member-selection path had only handled mutable child storage. t_param_array7 needs full typed leaves.

## QUAL-283 | Typed string, wide and packed record parameters

Packing declared strings into integers made ordering depend on byte count. Explicit typing is necessary even where equality happens to pass. Static array inputs with nominal packed struct elements need identity checks before copying.

## QUAL-284 | Return fixed arrays by position

The scalar call evaluator collapsed fixed-array function results to one leaf. Preserve every write in declaration order and reject partial, effectful or incompatible constructors.

## QUAL-285 | Bind interface aliases through actual receivers

Local interface type aliases were rejected before the owning instance existed. Bind the actual declaration once, retaining specialization through bare formals, modports and slices. The expanded group exposes one loss versus F, t_interface_derived_type on the one-dimensional actual guard, plus aggregate member, concat width, dependent parameter, inherited port header and nested port issues.

## QUAL-286 | Check multidimensional override shape

The guard introduced while binding one-dimensional arrays also rejected valid matrices forwarded to interface parameters. Preserve all extents and strides, including nested replications. Reject transposed shapes even if the total element count matches.

## QUAL-287 | Inherit interface port headers and resolve concatenation widths

Binding discarded the second headerless interface port. Width queries fell back to a default parameter for nonconstant concatenations. Direct local constant references ran before the interface was created. The three fixes recover t_interface_typedef2, t_interface_hierparam_bits and t_interface_param_dependency.

## QUAL-288 | Context-size integral masks and check delayed interface outcomes

The constant folder resized an unbased fill literal as an ordinary unsigned bit. That made the input XOR mask one regardless of interface depth. Applying destination sizing recovers the nested port and nested port type families including no-inline variants.

## Inventory G | Frozen QUAL-280, 2026-12-17 UTC

Five array-pattern cases, one scoped parameter pattern and two queue cases reached driver acceptance. The full failure distribution has 639 unsupported, 322 generation, 219 simulation, 158 elaboration, 30 expectation or driver, 12 driver and four native failures. See verification/m10/csharp-inventory-g.tsv for identities.

## QUAL-288 | Associative arrays and open contracts, 2026-12-17 UTC

Four adapter contract conflicts, two source or generation rejections and one simulation stop remain in cs392focus. See the exact source and golden hashes and supplemental outcome columns in verification/m10/csharp-associative-recheck.json.

## QUAL-289 | Fixed array fields in constants and nested type aliases

Ten nested aliases used a receiver before its interface existed. Typed aggregate fields also consumed the width of one element, losing three bytes in a 65-bit record. External clock absence is an independent failure after correcting the layout.

## QUAL-290 | Interface header nets, modport paths and generated consumers

Four modport paths treated the view as a sub-instance. Two bare generate regions lost data declarations. Two interface inputs lacked formal signals and two generate bodies created a scalar net shadowing the receiver. All ten advanced through original execution. Control t_array_in_struct selects one bit per 32-bit element.

## QUAL-291 | Unpacked record slices and signed storage bounds

t_array_in_struct wrote one bit per 32-bit element. A further defect read masked negative bounds as positive integers, turning a four-element field into a maximum-width store and overwriting neighboring storage.

## QUAL-292 | Context-sized packed record assignments

Field widths were absent from untyped pattern concatenation. Declaration-order binding and per-field casts fixed t_struct_pat_width and t_struct_packed_value_list. Next separate type-key precedence from initialization of omitted unpacked fields.

## Inventory H | Frozen QUAL-288, 2026-12-17 UTC

Of 1331 failures, 639 were unsupported driver contracts, 303 generation, 171 elaboration, 173 simulation, 4 native, 29 expectation or driver and 12 driver failures. These are phase counts. See the TSV for first signals. 37 transitions into VFE_INTERFACE_TYPE include the one lost acceptance. Compare against QUAL-292 before attributing any of these to missing types.

## QUAL-293 | Constant declaration defaults in unpacked records

Unpacked scalar record field initializers were discarded at type construction. Width-aware storage restores the 94-bit ones mask and parameter field. The mixed pattern parser rejection in t_struct_init is separate.

## QUAL-294 | Specialized interface widths through nested receivers

Receiver type query confused with data access | 7 unresolved direct graphs and one wrong signal width | t_paramgraph_nested_iface_typedef | bound types and declaration axes | medium | walk actual receivers for both | focused pass. Module parameter and selected output chains in t_iface_nested_width2 and t_iface_param_type_derived_range remain open.

## QUAL-295 | Resolve integral record pattern type keys

Typed assignment keys | t_struct_pat plus one directed differential | integer atom resolution and scoped aliases | medium | explicit fields then last compatible type then default | flat keys pass. Nested array stores still block the driver.

## QUAL-296 | Place constant array keys and spliced ranges

Constant array placement | two H simulation failures | t_array_pattern_concat, t_param_pattern_init | parameter and package lookup | medium | splice array elements and route scalar values by declared index | 75/75 guards reached on these two.

## QUAL-297 | Resolve class member types in the selected specialization

Class member typedefs | 8 H failures | t_mod_param_class_typedef2 | specialized class scope and dependent vector type | medium | resolve scoped type requests and module arguments against one definition | focused passes. Record-valued actual still open.

## QUAL-298 | Canonicalize caller class arguments

Caller parameter and vector identity | two more H failures | t_param_pattern3 and t_class_param_typedef6 | explicit value and layout keys | medium | resolve before entering the body | focused passes.

## QUAL-299 | Keep full packed record values in class specialization identity

Record-valued class argument | one H template failure | t_mod_param_class_typedef7 | class and module parameter binding | medium | full width key plus field extraction | simulated, failed due to finish before guard. The independent classconfig probe passes.

## QUAL-300 | Bind static members to concrete class specializations

Lost receiver in static method invocation | three H failures | t_class_param_typedef5 | canonical class identity and return type | medium | share ClassReceiver with scoped type lookup | t_class_param_typedef3,4,5 accepted.

## QUAL-301 | Select the declaring class through nested scopes

Nested static owner resolution | two H failures | t_class_static_member and t_class_static_member_pkg | package and class type dictionaries | medium | follow declaring namespace to canonical class | focused passes.

## Inventory I | Frozen QUAL-292, 2026-12-17 UTC

957/2238 original driver acceptances, 912 with simulation. Net +51 versus H and no losses. 1,280 failed and one skipped. Frozen C# d883b7a050780e684127013a41db65b9ff007e1a and VeloSim 4271dc37b7f0ec0aae860f5c740ed2bc635e98c6. See verification/m10/csharp-inventory-i.json and csharp-inventory-i.tsv. No retries or semantic qualification credit.

Of the 51 new simulations, 32 previously failed elaboration, 14 generation and 5 simulation. One previously failing test moved earlier. t_struct_pat now rejects an unbound type key at elaboration. QUAL-295 later restored elaboration, but nested array writes remain unsupported. I has 639 unsupported contracts, 290 generation failures, 171 simulation failures, 135 elaboration failures, 4 native failures and 41 driver or expectation failures. Treat these as phases until traced. The TSV first_signal column now preserves the # in C# adapter errors.

## QUAL-302 | Distinguish type template declarations from executable defaults

Unrequested generic defaults compiled as concrete code | two I failures | t_class_param_typedef2 and t_class_param_unused_default | bound graph references | medium | select executable roots after elaboration | both passed along with invalid live-default control.

## QUAL-303 | Required type parameters and concrete bases

Missing type defaults previously rejected two static forwarding examples during declaration. Resolve nested actuals before entering the derived lexical environment. t_class_param_upcast remains compile-only by contract.

## QUAL-304 | Typed associative keys supplied as class type parameters

Class actual domain previously depended on the default. Explicit scalar, vector and forwarded handle layouts now determine identity. Exact-width constraints on sized key literals incorrectly rejected widening. Two class drivers recovered.

## QUAL-305 | Enum class identity, static map storage and inherited constants

An enum is identified by its declaration. Replacing that identity with width merged two maps in the mutation run. Inherited constants also require both member-access and scoped-name syntax to look up the concrete base.

## QUAL-306 | Enum order and names across class specializations

Bind first, last and num using declaration order in the same helper for simple enum variables. The remaining navigation failures require typed constant-function locals, runtime values or packed member identity.

## QUAL-307 | Enum navigation inside constant functions

A frame retained numeric locals without their nominal enum. This lost sparse declaration order even where module-level endpoints worked.

## Inventory J | Frozen QUAL-302, 2026-12-17 UTC

989/2238 accepted, 944 simulated, 1248 failed and one skipped. The 32 gains from I all ran simulation. No lost acceptances. This counts original driver outcomes only. See verification/m10/csharp-inventory-j.json and matching TSV. Separately pin417 passed compiler_csharp_packed and repeated 158/165 randomization outcomes, 110/117 historical recoveries including 106 simulations. Seven contracts remain open.

13 elaboration, 13 generation, one native and five simulation failures became accepted simulations. Four unresolved cases moved earlier. t_class2 and t_class_compare now reject unresolved class types, t_display_class and t_virtual_interface_gen_for_ref reject unsupported class arguments. t_mod_param_class_typedef7 and t_unpacked_to_queue now fail simulation. t_struct_pat now fails generation. Remaining phases are 639 unsupported, 273 generation, 168 simulation, 124 elaboration, three native and 41 driver or expectation failures. Phase counts are not semantic diagnoses.

## QUAL-308 | Runtime enum method chains and packed fields

Chained methods and selected fields had no enum signal to look up. Resolve the actual declaration from the graph prefix. Numeric literal formatting still needs nominal identity.

## QUAL-309 | Queue and dynamic input defaults

The frontend had discarded unpacked formal dimensions and the static call path emitted 0ULL. Preserve an ArrayTypespec and share typed input binding across calls. 33/40 accepted, two gains from J.

## QUAL-310 | Nominal literals and aggregate enum presentation

A folded literal lost its declaring enum. Record fields shared a scalar signal and handles used numeric conversion. Preserve the label or a complete assignment pattern alongside numeric formatting.

## QUAL-311 | Synchronous forever with a loop-local break

The packed graph already contained ForeverStmt and a correctly nested BreakStmt. The shared consumer lacked a synchronous branch. Timing-dependent loops require a suspendable process.

## QUAL-312 | Group the first packed reader diagnostic

The previous tool grouped 265 of J's 273 generation failures by the reader's class, call and task counts. The corrected tool accounts for all 273 IDs exactly once across 67 groups in csharp-diagnostics-j.json. These are initial diagnostics, not verified causes. The largest groups include 30 hierarchical references, 25 unresolved references, 21 nested fork frames and 15 unresolved functions. Six of the first 30 use modport expressions. Compare simple identity aliases, forwarded interfaces and nested views before attempting general expression ports.

## QUAL-313 | Bind explicit scalar modport views

ExtractModportDirs captured the external names but Expose only matched the raw declarations. Use the specialized physical path when connecting an instance and the visible name for a forwarded view. Investigate missing clock propagation to array elements separately.

## QUAL-314 | Arrayed interface connections and fixed-bit clock drivers

Replicated interface elaboration returned before actual connections were applied. s8_clk and s10_clk had no driver although the sequential process wrote both data slots. An additional startup eligibility check lost provenance across a constant clock slice.

## QUAL-315 | Instance arrays and whole unpacked words

A module array was built as a single unindexed child. Hierarchical accesses discarded the index and parallel output connections shared a destination. Instance paths now use module or interface scope identity, independently of array storage.

## QUAL-316 | Packed slices and concatenated destinations

A sliced aggregate needs its own base index before distribution. Concatenated destinations must retain distinct parent storage. Indexed direction chooses endpoints while declaration direction chooses ordering.

## QUAL-317 | Unpacked parameter slices in local constants and overrides

A slice is an array value. The caller previously lost that value before an instance override could specialize. Local declarations and overrides now copy validated source offsets in declaration order.

## QUAL-318 | Packed words in fixed unpacked arrays

Packed leaves were rejected during declaration binding or flattened during procedural assignment. Fixed-array handling now retains one word per array slot, including packed struct values.

## QUAL-319 | Rooted and enclosing module references

The reader walked instance names but omitted $root and enclosing module definitions. It now validates absolute paths and resolves a definition only against its enclosing instance.

## Inventory K | Frozen QUAL-311, 2026-12-17 UTC

The sole lost acceptance, t_randomize_std_static, failed generation on the scope draw at line 37. Its writable enum target was mistaken for an enum method receiver. All 165 randomization/constraint identities matched J and 164 phase vectors and verdicts matched. K accepted 157/165, 153 simulated. Of the 117 historical failures, 109 recovered including 105 simulations and four compile-only cases. The original seven and the new regression remain failures in K.

K phases include 639 unsupported contracts, 117 elaboration failures, 266 generation failures, two native failures, 166 simulation failures and 41 driver or expectation failures. The TSV records all 25 phase changes. The new compile-only result is t_class_param_upcast.

## QUAL-320 | Resolve array storage through generated hierarchy

An initial block could precede declaration of the receiver, and generated scopes lacked indexed entries. Array reads and writes now resolve a declaration in a particular iteration before evaluating dynamic addresses in the caller.

## QUAL-321 | Restore scope randomization with enum targets

Scope draws encode the writable destination in Prefix. Treating the destination as an enum method receiver routed a valid randomization request to the wrong emitter.

## QUAL-321 | C# continuation after inventory K

Corrected K first_signal to retain the full adapter diagnostic instead of truncating at punctuation. 522 labels changed. All other TSV columns compare byte-identically. Of 639 unsupported cases, 438 have the generic C# standalone driver contract message and five have specific C# option messages. Among the 438, 59 driver files literally mention expect_filename, 335 have no matching named .out, 25 have an .out with an error line and 78 have other .out content. Those are independent source observations. They do not establish which runtime condition fired.

## K | Standalone driver rejection split

The same message has two producers. The 438 zero-event rows in csharp-adapter-k.json split into 417 option rejections and 21 later checks. Join drivers.jsonl on the exact generic adapter error and empty events. Check for an existing obj_velosim/<id>/build0 before cleanup. Lines 226–230 return before its creation and lines 258–261 after. This distinguishes branches in the fresh isolated run, without identifying exact rejected flags. t_randomize_method_types_unsup reached the later check. Preserve input hashes and diagnostic goldens.

## QUAL-322 | Explain standalone C# driver rejections

The source language cannot explain these 438 failures. Exact rejected lists include 30 --stats, 22 -trace, 15 --trace-vcd and 6 --cc. Check what the original scripts inspect before implementing any option. Compiler-specific counters and compile-time goldens require genuine output. Counting rejected tokens separately can double-count drivers.

## QUAL-323 | Scoped integral class specializations and factory returns

Of 37 K class template first errors, 15 reported scoped class and 22 rejected a compilation-unit shape. All three t_uvm_return_type variants now execute, including the six-type driver. t_class_nested_link now exposes an unresolved unit variable. Next resolve class-scoped constants and their aliases.

## QUAL-324 | Resolve dependent class constants through concrete owners

A declaration-time rejection masked a second issue. Alias qualification was searched as a package. Both direct and typedef-based accesses now resolve concrete value class constants in the tested cases. The two new drivers reach all 22 guards.

## QUAL-325 | Forward class layouts and render the dynamic integral object

Ten focused simulations recovered from K's 37 class template first errors across QUAL-323 through 325. Three of the ten exposed a second failure when %p rendered the handle address. Next prioritize multiple class type formals and nested defaults.

## QUAL-321 | Frozen C# inventory L

The 26 gains comprise two earlier elaboration failures, sixteen generation failures and eight simulation failures. The L first failures include 639 unsupported contracts, 115 elaborations, 250 generations, two native builds, 158 simulations, 29 expectation or driver mismatches and 12 other driver failures. These are phase counts. Map them to causes using the exact driver scripts and first diagnostics in csharp-inventory-l.tsv.

## QUAL-326 | Bind multiple class type ports in declaration order

17 of the 37 L class-template first failures now have focused simulation acceptances. This includes t_param_resolve_args, t_class_default_type_param, t_class_extends_param_scope, t_class_param_static, t_class_param_comparator and both t_iface_param_class_type variants. The latter two share a source.

## QUAL-327 | Resolve bases supplied by a formal class type and inherited static slots

Both remaining elaboration failures in the QUAL-326 group now simulate successfully. A missing extends edge and incomplete static lookup were independent faults. The separate 37-driver replay provides the full class-template cohort denominator.

## QUAL-327 | Residual class template shapes

Ten of the original 37 still issue VFE_UNSUPPORTED_CLASS_TEMPLATE. Two others stop on a member or an argument. Four expose reader issues with unit storage, mailbox methods, fork frames or factory calls. See the per-driver table under remaining in csharp-class-template-cohort.json. Prioritize multiple integral arguments and dependent defaults. Keep type and value arguments distinct and do not change solver seeds or diagnostic contracts.

## QUAL-328 | Mixed and multiple integral class parameters

Class template cohort now has eight elaboration and four generation failures. t_class_typedef now reaches class members and t_class_vparam reaches a pure virtual prototype. Investigate nominal typedef defaults and abstract method contracts next.

## QUAL-329 | Preserve associative aliases through class defaults, unit and package scopes

Previously the compilation unit dropped non-class unpacked dimensions and packages used a second partial shape decoder. Both now share ResolveAlias. Next distinguish helper specializations created by defaults from reachable bodies, then resolve qualified package applications.

## QUAL-330 | Executable reachability through class helper types

Initializing the unused Bar#(int) default created a Foo helper. Treating that helper as a simulation root pulled an unresolved S::x into generation. Following concrete class, storage, inheritance and static-call edges preserves the two valid targets and rejects reachable invalid helpers.

## QUAL-331 | Qualified class specialization with caller arguments

Qualified classes previously entered a single value parameter path. The shared class resolver now receives the exact package definition and the caller environment separately.

## Inventory M

Of 1194 failures, 639 were unsupported, 104 elaboration, 251 generation, two native compilation, 158 simulation, 12 driver and 28 expectation or driver failures. Five failures changed phase. t_class_class and t_class_param_typedef8 now stopped during elaboration. t_class_nested_link, t_mailbox_struct_param and t_virtual_interface_method reached generation. QUAL-331 subsequently recovered t_class_param_typedef8 in isolation. Use csharp-inventory-m.tsv for every first signal and prior kind.

## QUAL-332 | Abstract class methods with specialized signatures

Pure virtual signatures were only represented on interface classes. A missing body by itself cannot distinguish an empty implementation from a pure declaration. t_class_virtual is a separate scoped nested base problem.

## QUAL-333 | Qualified bases in nested classes

A nested class declaration previously rejected every extends clause. Scoped selectors now resolve the owning class first. t_class_class_extends requires a class application rather than a qualified inner type.

## QUAL-334 | Nested classes extending a specialization

Inherited and outer type lookups need separate environments. Nested base applications now retain the outer type when an unrelated base formal is used. Next isolate the two remaining generation errors for t_class_class_extends. Pin449 rejected transaction_sequence at elaboration. Pin450 now resolves its applied base and reports unresolved uvm_root::m_uvm_get_root and an unsupported nested fork at line 50. Inspect deferred package method body binding and static calls through forward declarations. Keep the fork diagnostic until activation lifetime and join_none scheduling are represented. Cross-check t_timing_at_class and existing passing fork cases. t_mod_param_class_typedef7 is a separate simultaneous #1 finish and ready-process issue, explicitly rejected by the oracle. Keep that rejection until the check is exercised. See docs/m10-compatibility.md for the three active runs and exact pinned inputs. Do not add focused gains to frozen inventory M or N.

## QUAL-335 | Continuous constant unpacked arrays

An unpacked unit alias exposed the absence of a runtime reference for a folded constant. Assign one cell per declaration position and reject incompatible cardinality. The older scalar-zero output would have passed compilation alone.

## QUAL-336 | Package method declaration order

Late class groups used to bind an earlier method before registering later methods. Detach pending bodies before traversing them so nested package loading cannot re-enter the outer traversal.

## QUAL-337 | Detached class input handles

A detached child could outlive its enclosing method. Accept only a complete method containing one join_none branch calling a zero-argument method through a by-value class input. Check receiver identity on the packed graph. Other captures, event waits and delays stay rejected.

## QUAL-332 | Inventory N results

The 28 changed phase outcomes include 20 additional simulations, one new compile-only acceptance, one lost compile-only acceptance, four changes from elaboration to generation failure, and two earlier failures in conditional slices. Inspect the first_signal and M_kind fields of csharp-inventory-n.tsv. First diagnostic counts are triage data.

## QUAL-338 | Inherited nested types and local enums

The intermediate and final :: selectors ignored inherited types. Module data could demand an enum before its declaring local class was populated. A missing intermediate name could result in one-bit storage. All three cases now have permanent tests.

## QUAL-339 | Nested external functions and tasks

Out-of-block methods lost enclosing names or were restricted to void zero-input functions. Bind the complete class path and compare each supported prototype with its implementation before creating a task or function.

## QUAL-340 | External constructor and result specialization

A definition scoped by Box::T must bind in the current specialization. Resolving the implementation signature against the default class produced 32-bit results even for a two-bit specialization in a mutation. Verify the constructor formal and function result separately.

## QUAL-342 | Unsigned class keys and external factories

t_class_extern2 needed distinct signed and unsigned specialization keys and a symbolic owner comparison for externally defined factories. The type argument and unsigned base rejection also blocked typed associative maps.

## QUAL-343 | Compilation-unit package types in modules

A missing lexical scope between module and compilation unit hid imported classes from t_uvm_static_func1 and two related tests. The other two expose deeper package-specific elaboration errors.

## QUAL-344 | Package bases and external methods

Qualified lexical package types did not enter the extends resolver. Package external task bodies were treated as unrelated free tasks. Both blocks now resolved in the C# 20-test selection.

## QUAL-345 | Typed allocation and extends inputs

The C# path rejected scoped new and dropped support for positional extends inputs already understood by the generator. Both new original cases exercise the existing constructor prologue.

## QUAL-346 | External constructor defaults and real type arguments

The class type argument resolver lacked real. The external signature checker rejected all constructor defaults even when the declaration and definition matched. Both affected t_class_new_noparen.

## QUAL-341 | Frozen C# inventory O

O had 639 unsupported, 256 generate, 156 simulation, 71 elaboration, 28 expectation or driver, 12 driver and two native failures. These are first failure categories. The unresolved semantic and infrastructure totals require individual evidence. See the immutable TSV for all rows.

## QUAL-348 | Mixed declaration axes in procedural foreach

Two drivers passed the prior rank rejection. t_foreach reaches an unresolved size call on a packed record field. t_foreach_const returns zero for a nonzero checksum. Three other foreach drivers remain blocked before simulation.

## QUAL-350 | Nested packed member foreach

Record field width loses the declaration sequence. Preserve each packed dimension so a three-lane field is traversed three times instead of six. t_foreach now visits three outer positions despite break. t_foreach_const stops at 185 and t_foreach_nested still has unresolved size.

## QUAL-351 | Whole-loop breaks and string bounds

Each generated loop previously consumed break locally. A scalar string traversed its storage width. Both paths now simulate correctly. t_foreach requires compile-time unrolling and constant propagation through calls, verified by inspecting the actual split startup fragment. Both unexecuted sites belong to t_constraint_assoc_arr_basic.

## QUAL-352 | Constant function fixed foreach

Constant interpreter previously aborted every foreach, then the module parameter fallback silently used zero. PAR6 requires elaboration-time display, PAR11 needs assignment patterns across nested records, PAR16 iterates an empty string. t_const_string_func and t_foreach_noivar also failed on O.

## QUAL-353 | String bounds and elaboration output

Two formerly unresolved calls required byte lengths independent of packed width and observable elaboration displays. t_const_string_func stops at 18 and needs string-return assignment with formatted concatenation.

## QUAL-354 | Constant nested packed record iteration

PAR11 was the last unresolved direct call in t_foreach_const. Local record storage lacked the element typespec, packed positional lane conversion and the selected field shape needed for traversal.

## QUAL-347 | Reconciled C# inventory P

Failures by first observed phase include 639 unsupported, 65 elaboration, 253 generation, 2 native, 156 simulation, 28 expectations or driver and 12 driver failures. These are symptoms. Confirmed semantic and infrastructure totals remain unclassified. All 165 rand|constr hashes and status vectors matched O, with 158 accepted including 154 simulated. The original 117 have 110 recoveries including 106 simulations and the same seven open per QUAL-239/309.

## QUAL-355 | Class record matrix iteration

An explicit this receiver failed column lookup and treating selected rows as runtime containers generated unresolved size. Reuse static declaration bounds for the unselected suffix. t_foreach_sideeff_uvm needs a separate typed sparse representation, t_foreach_iface still fails generation and t_foreach fails its unrolling contract.

## QUAL-357 | Unsigned sparse record owners

Iteration over an associative field of an associative record used unresolved size. Project both unsigned int keys into a single 64-bit key and traverse distinct high words, then entries for one owner. t_foreach_iface still needs top-level unpacked ports and t_foreach requires actual loop unrolling and constant propagation.

## December 17 | C# pin474 continuation

Next investigate t_const_string_func on pin474. The original source passed Slang 12.2.0 and completed in Verilator 5.050 with --binary -Wno-fatal --top-module t. The QUAL-270 sanitized C# path stopped at line 18. Its generated startup comparison has 80-bit zero on the left and FOOBAR0123 on the right. Check TryFoldStringResult, named function result assignments, $sformatf and the module parameter fallback together. Preserve validation of unsupported formats and partial execution. Inventory P has 40 driver names matching string|sformat|format. Ten simulated successfully, nine failed simulation, one each failed generation and elaboration, two failed driver expectations and 17 reported unsupported contracts. This is a search group, not a shared diagnosis.

## QUAL-358 | Constant string results and decimal formatting

Named function return assignments lost text inside constant evaluation. The resulting numeric zero retained an apparent width of 80 in t_const_string_func.

## QUAL-359 | Independent sparse record member traversal

Inner foreach previously needed the live cursor of an enclosing traversal. A saved lower bound now handles independent literal and integer owners without altering allocation.

## QUAL-356 | Inventory Q reconciled

639 unsupported contracts, 252 generation, 156 simulation, 63 elaboration, 28 expectation or driver, 13 driver and 2 native failures. These are stage counts. The generated-source contract for t_foreach requires actual constant propagation through calls. Preserve its failure until that behavior is implemented and observed.

## QUAL-360 | Fixed byte literals and integer atom signedness

Literal byte arrays lost assignment shape and explicit unsigned atoms were read as signed. Probe 255 now compares as positive without altering the signed byte case.

## QUAL-361 | Wide string casts in the C# consumer

Dynamic string conversion first lost bytes above 64 bits. The existing runtime helper then discarded the high partial byte for non-byte-aligned casts.

## QUAL-362 | Separate literal and dynamic text widths

Width-one empty literals and packed parameter widths lost to text storage broke $bits. Direct equality also used host string equality before integral extension. t_string_size now reaches finish, then fails its golden.

## QUAL-364 | Packed fields and dynamic string formatting

Both format paths dropped packed NUL bytes. Dynamic string parameters also lost their domain. Distinguish counted literal text, packed fields, and dynamic strings at emission.

## QUAL-365 | Typed associative owner and member queries

Counting physical entries conflates rows with cells. Read the axis from the call and require a distinct sparse shape on the 64-bit unsigned backing map.

## QUAL-366 | Typed sparse navigation and missing-value warnings

A flat next can visit the same owner repeatedly. Form composite keys at the first and last cell of each row. Reject neighbors from other rows before writing the caller cursor.

## QUAL-363 | Inventory R reconciled

New simulations t_const_string_func, t_display_string, t_for_local, t_foreach_sideeff_uvm, t_param_implicit_string, t_string and t_string_to_bit. Two earlier failures now stop during elaboration (t_display_p_elab and t_unroll_nested_param). t_string_size reached golden comparison and still failed in R. 639 unsupported, 251 generation, 149 simulation, 65 elaboration, 27 expectation or driver, 13 driver and two native failures. These are phase classifications.

## QUAL-367 | Typed map selection, enum values and format arguments

The C# producer lost enum declaration identity on selections and conditional arms, and narrowed labels to 64 bits. The consumer lost minimal-pattern intent on an unnamed encoding, read the wrong storage for wide characters and failed to consume %t arguments.

## QUAL-369 | Text locators and pure sort keys

t_array_query_with previously failed on text results and conditional sort keys. Resolving those exposed missing bare class function calls and lost array initializers. t_with also requires projected calls used as statements, casts and nested reductions.

## QUAL-370 | Local query initialization and iterator predicates

C# dropped local sequence patterns and index projections. Unqualified class getters lost the call edge. Static method dispatch also concealed automatic block storage. Returning typed maps by value still fails in t_func_automatic_clear.

## QUAL-371 | Projected scalar casts and fixed-axis folds

Projected reductions lacked cast binding and nested fixed-array handling. Module-only positional stores rejected a block-local matrix. Discarded locators also require iterator evaluation.

## QUAL-372 | Single evaluation of class membership subjects

Expanding a membership test to repeated comparisons duplicated side-effecting subjects. Handle projection binding lacked the iterator class. Ordinary functions still repeated at this checkpoint.

## QUAL-373 | Single evaluation of integral function membership

t_inside_impure_unsized checked the Boolean results without checking counter. The reader previously evaluated the subject once per bound. The first successful membership changed counter twice. csharp_callset.sv detects this even if the result stays correct.

## QUAL-374 | Text and unequal-width sequence membership

t_inside_dyn and t_inside_queue_elem needed whole strings in declarations and membership. Equal-width checks also rejected unsized needles. A narrowed comparison accepted 3 against {0,1} in Verilator 5.050. The C# path and Slang agree on the stronger test.

## QUAL-368 | Inventory S reconciled

First reported stages for 1142 failures include 639 unsupported, 250 generation, 148 simulation, 65 elaboration, 25 expectation or driver, 13 driver and two native. These are observations, not independent root causes. See csharp-inventory-s.tsv. Five later focused recoveries span initializer lifetime, projection binding and membership. Next inspect t_queue_method and associative return types in t_func_automatic_clear. Keep the seven contract conflicts separate.

## QUAL-376 | Full text projection keys and integral iterator selections

Converting string iterators to numeric operands loses bytes beyond 64 bits. Preserve the value while computing text keys. t_queue_method still rejects 5 class or packed record expressions.

## QUAL-377 | Class key projection and index identity

Class fields need both a call-local receiver and a class-owned declaration. A projected value must not replace a handle or source index.

## QUAL-378 | Nested packed record locators

A 96-bit packed record locator needs both the original element width and the enclosing low offset when addressing p.x. The source queue can also be the destination.

## QUAL-379 | Typed associative results at automatic declarations

The signature lost the map domain, the scalar folder could replace a call with a scalar and the loop scope dropped automatic lifetime. Inspecting generated C++ also exposed scalar declaration calls hoisted before the loop.

## QUAL-380 | Array result shape on loop entry

Omitted dynamic and fixed initializers left model defaults in place. Carry the dimension on the function return and the call on the automatic declaration.

## QUAL-381 | Automatic scalar re-entry and static locals

Automatic scalar calls were hoisted to function entry and explicit static counters were either folded or freshly allocated per call. Preserve the call and keep persistent state inside the model.

## QUAL-382 | Explicit static function result identity

The generated result was always a fresh local and constant folding erased some stateful calls. Each explicitly static scalar function now uses a single result variable in its model instance.

## QUAL-375 | Inventory T reconciled

Frozen VeloSim 2fe9bfec738eb79a3e20960bb0e22d3e0afda56a, frontend d26664633152e6efd65f96e8b23f523c651f6016, pin492 build443 as above. Dec 17 15:13:54 UTC. Original Python framework exit 10 in 3706 seconds. All 2238 IDs and hashes matched S. 1100 accepted including 1053 simulated (1030 without a file golden, 19 golden, four negative). 47 without simulation (44 compile-only, two lint and one diagnostic), 1137 failed and one skip t_array_pattern_enum. No forced outcomes, retries, timeouts or kills. Flakiness and total semantic failures unmeasured. See verification/m10/csharp-inventory-t.json and csharp-inventory-t.tsv (LF SHA256 0da9eeab72e526c0ea289355d7c755c4208b76594348c3835db15cca922e66a8).

Five simulation gains, zero losses. t_array_query_with, t_inside3 and t_with formerly failed elaboration, t_inside_dyn and t_inside_queue_elem failed generation. The split t_inside_impure_unsized fragment contains two get_val calls versus four in S. All 165 rand|constr phase status vectors unchanged with 158 accepted including 154 simulated. Historical 117 failures unchanged with 110 accepted including 106 simulated and seven conflicts outstanding.

## QUAL-383 | Inventory U reconciled

All 2238 Inventory U drivers reconciled in cs2238u499 (1106 accepted / 1059 simulated, +6 gains, 0 losses; 1131 failed: 639 unsupported, 247 generate, 145 simulate, 59 elaborate, 25 expectation, 13 driver, 3 native; 1 skip). Full diagnostic reclassification completed: major remaining semantic families include Fork/Disable/Dynamic-Process lifetimes (named_fork, FORK_FRAME, fork child straight-line, disable_target), silent statement/expression drops (force/release, assign/deassign, event trigger ->, wait_order, NetAliasSyntax, MinTypMax), two-pass function signatures & named/default arguments, compilation-unit ($unit) variables, and timescale/width/net-resolution gaps.

## QUAL-384 | Force/release live soundness, MinTypMax and procedural drop fixes

1. C# LowerStmt previously fell through to NullStmt on ProceduralAssignStatementSyntax (force/assign), ProceduralDeassignStatementSyntax (release/deassign), EventTriggerStatementSyntax (->/->>), and WaitOrderStatementSyntax, while MinTypMaxExpressionSyntax evaluated to 0 in LowerExpr/ConstEval. Fixing these recovered 7 Verilator drivers and closed silent no-ops on t_event_control_{assign,double_excessive,double_lost}.
2. Native cpp_codegen.cpp guarded unsupported_live_force_ behind (has_delay_ || !force_links_.empty()), causing non-delayed dynamic slice/expr forces (t_force_struct_partial) to silently snapshot instead of failing or tracking dynamically, and conflated constant-RHS slice force with dynamic live force. Separating constant-RHS leaf disconnection from dynamic-RHS live force and enforcing unsupported_live_force_ unconditionally eliminated the snapshot hazard while preserving constant concatenation/slice force semantics.

## QUAL-385 | Named block scopes, synchronous forks/disables and non-delayed lifetimes

1. C# previously dropped `DisableStatementSyntax` to `NullStmt` (causing `t_disable_empty` false passes), ignored non-block statement labels (`lbl: for (...)`), did not record `NamedBlockScopes`, leaked `NamedFork` sequence initializers into concurrent child statements instead of `ArrayVar.Expr`, conflated `constCallDepth` with AST expression `depth` (breaking recursive constant functions at `n=13`), refused `function static` even in `localparam` constant contexts, and omitted restoring shadowed non-static block locals in `ConstEval`.
2. Native `cpp_codegen.cpp` handled `ForkStmt` without `NamedFork`, omitted `ForkStmt`/`NamedFork` variable collection and non-function automatic block reinitialization, emitted `vfe.static_local.1` only inside non-class functions instead of arbitrary procedural blocks, and lacked `OT::Disable` lowering. Adding synchronous pre-spawn init, `NamedFork`/`NamedBegin` automatic reinit, model-owned block `vfe.static_local.1` storage, and structured synchronous `OT::Disable` exit paths recovered 7 Verilator drivers while preserving honest `DISABLE_TARGET` / `FORK_FRAME` rejections for async runtime cancellation.

## QUAL-386 | Priority B forward calls, live aliases, supply nets, $unit storage, unbounded bounds and ConstEval context width

1. C# previously lowered modules in a single pass before later-declared function signatures existed (breaking forward array initializer calls), lacked aligned `BindCallArguments` for named/empty-hole/dynamic-default arguments, ignored `NetAliasSyntax` (`t_alias_simple` cycle-0 false positive) and `supply0`/`supply1` constant drivers, omitted `$unit` variables/nets/aliases from `AllPackages`, failed to inherit types across comma-separated `for` initializers, lacked `->`/`<->` constant folding and `$isunbounded`/`$` range bounds, substituted `ConstBits.Zero` for omitted constant-function formals, and evaluated constant binary/ternary/return/assignment subexpressions at self-determined width rather than propagating IEEE 1800 §11.6.1 `contextWidth` (`t_func_defaults:34`).
2. Native `cpp_codegen.cpp` did not save/restore `cur_scope_` around `emit_array_call` or process compilation-unit `Package` (`VpiUnit`) items/aliases/drivers inside `AllPackages`; `velosim_lv.hpp` returned `{0,0}` from `lv_x1()` and misclassified `lv_iff` unknown inputs without `a == 2 || b == 2`, breaking 14 four-state truth-table checks.

## QUAL-387 | Coroutine fork/disable/VDynScope capture, NBA scheduling, and forward named-block resolution

1. C# previously lowered statements in single-pass order without pre-registering named procedural blocks, breaking forward sibling and cross-process `disable <named_block>` targets (such as forward `begin : begin_blk` inside `fork` or later `initial begin : later_blk`), and left `ForLoopStatementSyntax` header-declared variables without `VpiAutomatic = true` per IEEE 1800 12.7.1, preventing per-iteration `VDynScope` capture across forked child coroutines.
2. Native `cpp_codegen.cpp` / `velosim_verilated.hpp` lacked an opt-in C++20 coroutine runtime (`EmitOptions::enable_coroutines`), gated coroutine detection imperfectly on synchronous `NamedFork`, omitted `ForkStmt`/`NamedFork` child coroutine `{nullptr, true}` and `disabled_targets_` `NamedBegin` `{s, true}` `CoroDynScope` boundary frames plus `vkind == 1` `real` sig init, emitted coroutines without trailing `co_return;` (UB under Clang 19), suspended on `OT::EventControl` without running `_coro_check_triggers()` + kill check before `await_trigger`, and misordered `snap0()`/`commit0()` around `_coro_sched.resume_timed(_now)`, `_coro_start()`, `_coro_settle()`, and `eval_p0()`, causing NBAs emitted after timed resumes or chained `wait()` triggers to corrupt or miss wakeups.

## QUAL-388 | Inventory V reconciled

All 2,238 Inventory V drivers reconciled in `cs2238v503` (`1,169` accepted / `1,118` simulated, `+63` accepted / `+59` net new simulations, `0` lost acceptances, `0` lost simulations; `1,068` failed; `1` skip). Top `diagnostics_v.json` remaining failure clusters across 56 diagnostic groups: `unresolved reference` (23), `unsupported hierarchical reference` (12), `unresolved function call` (11), `VSIM_INVALID_INPUT_GRAPH` (8), `member access on non-struct/union` (8), `unresolved assignment target` (8), `initial wait requires one direct scalar edge` (7), `unresolved select base` in assignment/expr (7+6), and `unsupported SVA clocking event` (7), plus 3 newly exposed coroutine class `native-failure`s (`t_scheduling_7` calling non-static `Vt::fn1_wait_for_nba_region` from nested class `cls_0_Foo` without `_g_top->`, and `t_clocking_iff_class` / `t_timing_at_class` emitting unqualified class member names `f_clk`/`f_req`/`f_rsp` inside `Vt::_coro_sample_init` / `_coro_check_triggers`).

## QUAL-389 | Wave 227 root causes resolved and scope/test findings

1. **Streaming LHS & inverse unpack**: Native previously inverted `lv_stream_rl` / `vsim_stream_rl` on LHS targets and C# collapsed concatenation targets; per IEEE 1800 §11.4.14.1–§11.4.14.4 (`{<< s {a,b}} = rhs`), unpacking applies `stream_rl` directly with MSB-aligned slicing.
2. **Coroutine class methods/members & dynamic triggers**: Added `_g_top->` qualification and `VDynTrigger` scheduler polling alongside event-control `iff` (`VpiPosedgeOp`/`VpiNegedgeOp` 2nd operand and `VpiIffOp`), eliminating the 3 Inventory V coroutine class `native-failure`s.
3. **Impure `inside`, wildcard masks, inline assign, `unique0` & 4-state parity**: Fixed single-evaluation `VpiInsideOp` with care-masks and unbounded `Range` bounds, inline `VpiAssignmentOp` destination width truncation, deep ternary flattening, `unique`/`unique0`/`priority` violation reporting, and 4-state `lv_pow`/`lv_weq`/`lv_wne`/assignment parity (updating `scope_constraints.cmake:367` after `**` became supported in `--4state`).
4. **Negative driver harness finding**: `t_uniqueif_fail*.py` passes `fails=test.vlt_all`, where `velosim_driver.py` sets `vlt_all = vlt or vltmt` (`False` under `--velosim`), plus `t_uniqueif_fail1.out` expects `'unique if'` (addressed post-run at `cpp_codegen.cpp:8358`).

