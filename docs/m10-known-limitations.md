# Open qualification limits

## Inventory W open defects and remaining failures (`QUAL-393`, `cs2238w511`)

Across the 198 new positive simulations in Inventory W (`cs2238w511`, `pin511` `34f78ae` + `build451` `7fffa9f`), seven `driver-ok-other` runs exit `0` prematurely without reaching `*-* All Finished *-*` (`semanticFailureCount = 7`; masked because their upstream `.py` drivers do not set `check_finished=True`, vs. `0` in Inventory V): `t_assigndly_dynamic`, `t_delay_1step`, `t_event_array_fire`, `t_fork_join_none_any_nested`, `t_interface_array_parameter_aggregate`, `t_process_propagation`, and `t_virtual_interface_member_trigger_real`.

In `rand|constr` (`159/165` accepted, `155` simulated) and historical `117` (`111/117`), `t_constraint_operators` passed without modifying the seed or weakening line 105 solely because coupled-component `_rng` call order shifted away from the `7/257` seeds hitting the `QUAL-236` upstream signedness discrepancy; `QUAL-236` remains open, alongside `t_constraint_global_cls_arr`, `t_randomize_inline_var_ctl_unsup_{1,2}`, `t_randomize_method_types_unsup`, `t_randomize_null_unsup`, and `t_randsequence_svtests`.

Remaining Inventory W non-accepted distribution (`853` failures + `1` upstream skip `t_array_pattern_enum`): `534` `unsupported-failure`, `155` `simulate-failure`, `105` `generate-failure`, `20` `driver-failure`, `17` `expectation-or-driver-failure`, `15` `elaborate-failure`, and `7` `native-failure`.

Conditional waits require frontend 5434d8d or newer and fresh elaboration.
Earlier graphs can omit the entire wait and controlled statement. The
two-state startup path handles finite straight-line conditional waits.
Periodic clocks combined with this path, suspension inside control flow,
zero or variable delays following a wait and mixed fork controls remain
unsupported. Positive literal delays are relative to the wake time.
Assignments and increment or decrement in predicates are rejected. This
does not establish general event-region or four-state conformance.

The checked coordinate contract requires frontend cfafed7 or newer.
Rebuild the native frontend and compiler together. Other consumers
and older serialized arithmetic do not retain per-axis information.
Two-state dynamic coordinates wider than 64 bits are rejected.
Partial multidimensional slices and nested initializer direction
remain open. A length mismatch now exposes t_slice_init at generation.
See [issue 14](https://github.com/jeffadickson/velosim-frontend/issues/14)
for indexed patterns and [issue 15](https://github.com/jeffadickson/velosim-frontend/issues/15)
for checked indexing in C# and Rust. The scoped pattern implementation
covers direct named assignments. Recheck declaration initializers and
constant-only contexts separately.

At 232b6fe the counter, eight-element row and loop initializer
defects below have directed coverage. Fixed result support targets
matching one-dimensional integer arrays in module functions. Class
methods, multidimensional returns, very large automatic arrays and
general implicit lifetime semantics remain open. Port tracking is
[issue 13](https://github.com/jeffadickson/velosim-frontend/issues/13).

At 068a356, t_func_automatic_clear prints a marker despite incorrect
fixed array shape and counter lifetime. Withhold credit. Nested maps,
class map returns, mixed sequence conversions, full wildcard string
conversion and structs containing strings or queues need independent
qualification. Frontend C# and Rust follow-ups are
[10](https://github.com/jeffadickson/velosim-frontend/issues/10),
[11](https://github.com/jeffadickson/velosim-frontend/issues/11) and
[12](https://github.com/jeffadickson/velosim-frontend/issues/12).

No exact r56 Verilator Git tree, eligible list, per-test contracts, original
drivers, classifier, feature CSV or raw runs were recovered. An unrelated
older scratch classifier did not establish r56 identity. The audit importer
requires explicit stable inputs. It cannot infer original pass IDs from 593.

Randomization remains unsupported. Timing qualification covers only literal
integer delays in straight-line top-level two-state startup. Dynamic delays,
complex timed forces, worker partitions, VPI and edge processes combined with timing
are outside this subset. Check mixed directives within a single file, explicit
module time units, rounding, real formatting, delayed display, overflow of
formatted values and the STB host before extending the claim. Top-level
timescale metadata can lose earlier directives. Source defaults differing
between trees are rejected for timed models. Simultaneous active processes
can race. The directed observations avoid reliance on their relative order.

The untimed two-state host-driven case now passes 65,536 input pairs.
Acyclic variable chains settle in dependency order. Potential cycles are rejected even if the bindings would be active at different times.
Timed force coverage is limited to whole integral targets through 64 bits
and literal or equal-width variable sources at settling boundaries. Avoid
inferring same-active-region ordering, cyclic binding support, multiple net drivers,
general untimed force fidelity or four-state support. Direct replacement
of a live binding by a literal is disputed across simulators. Keep both
force_replace and force_min unqualified pending independent resolution.
Four-state numeric output covers the directed binary, octal, hexadecimal
and decimal cases. Unknown arguments for other conversions still fail
explicitly. Arbitrary format flags, string tasks, all signed decimal
padding rules and full four-state language semantics remain unqualified.
Four-state completeness, delayed assignments, force dependencies, all
termination contexts, concurrent assertions, STB failure propagation,
class operations across simultaneous model instances and solver semantics
remain unqualified. The class owner uses the existing global model pointer.
The non-CLI structural emission API can still erase delays with its default
options. Capability validation must eventually precede every lossy lowering.

The runner executes one design at a time. It samples the direct child peak
working set at 100 ms intervals. Missing counters remain null. A parent that
exits before its children can leave descendants outside tree termination.
The output deadline bounds inherited pipes. Group ownership, OS sleep,
external interruption and reliable OOM attribution need platform evidence.
Exit 137 alone cannot establish an OOM. The earlier blind campaign's timeout
inputs need a deterministic frontend progress test. No claim of complete
Windows native, managed solution, upstream, performance or IEEE coverage.

## Release screen follow-up

Four generated executables exited 139 in the paired checkpoint. The subsequent guard rejects these inputs at generation.
Do not rely on class interface conversions or scoped constructor creation.
The focused sanitizer failures include null method calls. Unchecked
non-class casts, unresolved handle fallbacks, delayed writes and output
binding at side-effecting indices require additional negative tests.
The nested inheritance fix is C++ only. See
[frontend issue 1](https://github.com/jeffadickson/velosim-frontend/issues/1).

## Constructor scope

The two-state C++ backend handles simple unique class names and positional
literal defaults. Nonliteral defaults, unresolved types and excess or missing
required actuals produce diagnostics. Named arguments and interior holes
are rejected in the C++ frontend. See [frontend issue 2](https://github.com/jeffadickson/velosim-frontend/issues/2).
Implicit base constructor chaining, interface dispatch, complex specialization
and four-state class behavior remain unqualified.

## Interface class scope

The C++ two-state path covers defined, nonparameterized interface classes
and explicit virtual implementations. Unresolved forward targets, array
formals and an unrelated concrete base supplying a method without an
interface forwarding override are outside this path. Signature checks
are partial. Parameter names, defaults, all type distinctions and
conflicting inherited prototypes still need independent qualification.
Four-state dispatch and [C# and Rust elaboration](https://github.com/jeffadickson/velosim-frontend/issues/3)
remain unverified.

## Associative traversal scope

The exercised two-state path uses scalar variable cursors and the existing
int64_t or string key storage. Input strings passed by const reference,
compound cursor lvalues and cursors wider than 64 bits are rejected.
Arbitrary packed key types, unsigned 64-bit ordering, out-of-range folded
indices, user-defined defaults and four-state traversal remain unqualified.
t_assoc exposes a separate decimal versus hexadecimal key formatting
difference in %p. Do not infer coverage of later assertions from that run.

## Map comparison scope

Two-state equality covers matching map representations. Class-key
traversal, wide packed value comparison and mixed-domain equality remain
unsupported. The frontend still collapses some integral key types to
the same storage. No claim covers all incompatible source types.
[Issue 4](https://github.com/jeffadickson/velosim-frontend/issues/4)
tracks missing class-key lowering in C# and Rust.

## Short-circuit follow-up

Before f86b108 the four-state compatibility path set the abort flag for
$fatal in lazy-trap.sv and exited 1 without text or location.
Termination alone cannot qualify this case. The finite short-circuit
checks do not establish ordering between side effects of two ambiguous
arms. No portability or throughput claim follows from this run.

Follow-up on 2a5dbfa with --binary --top t and optionally --4state
used a single initial block printing entered, executing $stop or
$error("check_error"), printing continued and calling $finish.
Both $stop runs exited 1 before continued. Only two-state printed the
located diagnostic. Four-state rejected $error at generation with
VSIM_UNSUPPORTED at error.sv:1:46. Two-state printed check_error,
continued and exited 1. These probes do not qualify error handling.

## Diagnostic scope after VSIM-M10-QUAL-024 and VSIM-M10-QUAL-025

The startup and clocked contracts cover four-state compatibility mode.
Compact output, full diagnostic formatting, VPI callbacks, malformed
finish numbers and two-state clocked host survival remain unqualified.
An omitted argument after the comma in $fatal(1, ) generated only the
location. Icarus 12.0 also rendered a blank message. No equivalence claim
covers empty arguments. The 1,112 historical contracts are still missing.

## Two-state clocked coverage

The host survival limitation above was addressed for the six directed
cases in c1a813d. Simultaneous failures from different workers, VPI
callbacks, global class-owner state and races between processes still
require qualification. The bounded stress loop is not a race detector.
No performance claim follows from removing direct process exits.

## Associative arrays

The two-state probes cover declared packed keys in module storage.
They do not establish wildcard, nested container, parameter passing,
X/Z index conversion, four-state or all numeric foreach semantics.
A wide map cursor of another width is explicitly unsupported. The
C# and Rust frontend ports still need [default patterns](https://github.com/jeffadickson/velosim-frontend/issues/5),
[string foreach](https://github.com/jeffadickson/velosim-frontend/issues/6)
and [packed key metadata](https://github.com/jeffadickson/velosim-frontend/issues/7).
No throughput claim follows from host-contended compile times.

## Static declaration scope and differential results

The associative models exercise two-state storage. Static
declarations and procedural replacement share emission. Automatic
sequential block maps have stack storage. Delays crossing those
blocks and nonblocking writes to those maps are rejected. Function and class local
map lifetimes, nested maps, struct iterators and arbitrary-width
wildcard expressions need separate coverage. See [issue 8](https://github.com/jeffadickson/velosim-frontend/issues/8)
for the declaration targets in the other ports.

Verilator 5.020 refused assoc_init.sv with STATICVAR, reporting a
conversion of the explicit static declaration to automatic. Its
assoc_wide.sv output agreed on the numeric checks, but printed the
signed map in unsigned order and added trailing spaces to patterns.
VeloSim orders the signed 65-bit key with bit 64 set before positive
one. Preserve the exact transcript and resolve the disagreement with
a newer reference before claiming output parity.

## Indexed reductions

The tested two-state reduction uses queues, dynamic arrays and int
map keys. Indexed sorting, fixed array indexed reductions and wider
or nonintegral associative index domains remain unsupported. The fuzz
target exercises the generated runtime through public ports. It does
not fuzz SystemVerilog parsing or prove arbitrary reduction correctness.

## Automatic maps

Verilator 5.020 refused the static control inside the loop with
STATICVAR. With the control moved to module scope it retained entries
in the explicitly automatic uninitialized map across iterations.
Keep that disagreement open for another independent reference.
The directed scope excludes suspended activations, concurrent forks,
implicit lifetime inference and four-state maps. See
[issue 9](https://github.com/jeffadickson/velosim-frontend/issues/9)
for C# and Rust.

Only assignment-pattern initialization of automatic block maps is
implemented here. Function-returned map initializers in
t_func_automatic_clear now report unsupported behavior. This is one
new generation rejection. The older model failed at line 107 on queue
size before reaching those initializers.

## Gate C

The native host covers the default clock schedule. PLI, custom timing,
library search and diagnostic equivalence remain incomplete. Driver
success can coexist with ignored checks and missing functionality.
The diagnostic guard catches two observed patterns and cannot establish
assertion coverage. Only two-state compatibility was exercised across
the full gate. Neither a performance lead nor full language conformance
has been demonstrated.

## Hierarchical startup

Static two-state initial calendars do not implement arbitrary procedural
delays, suspending calls, or a combined scheduler
for timed startup with edge-triggered processes. The mixed-clock guard
uses the available UHDM exponents. Explicit one-second units and absent
fields both read as zero, and combined unit/precision declarations can
lose precision metadata. These cases remain unqualified. Driver
verilator_flags2 entries now inform --binary scheduling, but this does
not establish that other Verilator-specific flags have equivalent effects.

## Periodic clocks (VSIM-M10-QUAL-054)

The two-state periodic subset supports positive bare integer delays,
one-bit blocking self-inversions and existing edge consumers. Unsupported
combinations include delayed startup with a periodic process, VPI or
trace emission, multiple workers, forced clocks, clock NBAs, arbitrary
timed bodies and four-state periodic execution. A free-running clock
without termination needs a bounded host. The qualification adapter
retains its wall timeout. Earlier startup-only descriptions are historical.

## Reversed streaming scope

A single packed identifier supports a short high group within 64 groups.
Single-source reversals with unknown source widths, nonpositive constant
sizes, over 64 groups or unsupported partial expressions now fail
elaboration. Multiple operands, negative indices, nonconstant or unresolved
slice sizes, unpacked and multidimensional storage, effectful expressions
and four-state execution remain outside this qualification. Audit remaining
fallbacks before accepting successes for those constructs.

## Class specialization limits (VSIM-M10-QUAL-069)

The two-state tests cover a subset of class-valued positional arguments
and single signed 32-bit integral specialization. Primitive types such
as string, extern method replay, recursive specialization, mixed formal
lists, fully general inferred types and inherited parameter overrides
remain open. Unsupported explicit static lookups can report VFE_STATIC_TYPE
at the declaration. This does not establish that all unsupported class
uses are diagnosed. The previous t_class_extern2 header stored "one"
and "two" as packed integers in uint32_t fields, masking missing string
specialization. Keep the loss visible. Test longer unequal strings with
matching low bytes before restoring credit. Frontend C# and Rust follow-up
is tracked in [issue 20](https://github.com/jeffadickson/velosim-frontend/issues/20).
No four-state qualification is inferred.

## Update for VSIM-M10-QUAL-070

The specific scalar string factory and equal-suffix defect above now
have passing directed coverage. General extern definition order, module
captures, mixed parameter lists, other primitive type overrides and
four-state evaluation remain open. A specialization created before the
definition needs a deferred body binding pass. C# and Rust follow-up is
[frontend issue 21](https://github.com/jeffadickson/velosim-frontend/issues/21).

## Method output boundaries

VSIM-M10-QUAL-071 covers direct string variables and selected handle
destinations. A string field or indexed string destination can still
be rejected. General ref aliasing, access control and destinations
with side effects need independent testing. No four-state extension
was exercised by this directed case.

## Dependent defaults

Scalar real and virtual interface arguments are supported as specialization
keys only. Do not infer runtime field support. The interface key covers
no parameters or one int with a constant actual or default. Named actuals,
modports, more complex formal lists and general package extern signature
validation remain open. C# and Rust work is tracked by
[frontend issue 22](https://github.com/jeffadickson/velosim-frontend/issues/22).

## Free-running clocks

VSIM-M10-QUAL-073 covers the single-worker two-state timing path only.
It does not cover clocks started after a wait, fractional periods,
multiple loop statements, variable periods, nonblocking clock writes
or suspension inside edge-triggered bodies. No new raw driver success
is attributed to clock recognition alone.

## Delayed edges

Support is restricted to direct positive literal delays at the top
level of an edge process with an internal periodic clock. Conditional
suspension, retained block locals, zero delay and four-state scheduling
are outside this slice. Three newly executable net delay drivers still
fail. In particular, passing this scheduling probe does not demonstrate
inertial net delay semantics.

The negative-edge strong eventually reset probe cancels pending attempts
when reset asserts. Pinned 5.050 retains a prior attempt in this probe.
It also displays a final counter of 8 where VeloSim unwinds at $finish
before committing the last NBA and displays 7. Keep both differences
open. No claim for arbitrary temporal nesting, action ordering across
properties, or four-state evaluation. Separately, 5.050 matched every
numeric line of the delayed-edge probe that differed under 5.020.

Inertial delays currently cover direct integral two-state compatibility
assignments up to 64 bits with uniform precision and positive literal
delays. Unpacked net declarations, four-state delays, unsupported port
bindings and separate rise/fall delays remain open. The initialized
driver plus direct assignment example matches the pinned trace. This
does not establish general multi-driver or strength resolution.

## Object randomness

Only the single-thread two-state compatibility path supports these calls.
The deterministic model seed sequence does not implement process RNG
hierarchies or simulator-wide seed control. State text is toolchain-local.
No matching Verilator bitstream or statistical distribution guarantee.
Preflight conservatively rejects a whole family if any descendant has
unsupported constraints or fields. Inline and named constraints, selected
variables, randc, complex types and widths over 64 remain outside this
path. The frontend retains opaque declarations for rejection, not solving.
C# and Rust metadata parity remains open in frontend issue 23.

## Interval exception to the object randomness limits

Named hard blocks now support simple field comparisons against decimal
0 through INT_MAX, joined by && or separate items. Constrained fields
must be integral rand fields up to 32 bits. Overrides, soft constraints,
coupled fields and constraint_mode remain unsupported. Object inline
blocks now accept the same hard interval subset with no explicit field
or scope list. Excluded forms include local:: references, signed negative
bounds, distributions, std::randomize and inline arithmetic. Use only
the paired frontend and backend in verification/m10/inline-intervals.json.
The earlier backend did not interpret constraints on method calls.

## Weighted statements

Single-thread two-state compatibility only, integral weights through
64 bits. No process-local random stability or bitstream parity claim.
Four-state weights and randsequence remain unsupported. The upstream
fork variant still fails generation on fork_stmt.

## Constructor binding

Only ordered arguments and trailing literal defaults are qualified in
these probes. Named arguments, holes and super.new(default) are rejected
to avoid lossy positional rebinding. Full default-expression scope,
non-input formal directions and constructor argument evaluation order
remain unqualified. See frontend issue 2 for port parity.

## Generic interface qualification

The current subset does not establish indirect modport write protection,
implicit or wildcard connections, multidimensional interface arrays or
general forwarded method calls. Ten upstream tests terminate before
delayed checks. Use independent probes for those contracts. C# and Rust
parity remains open in frontend issue 18.

## Scalar forwarded methods

Coverage is limited to ordered inputs and simple named imports.
Do not infer support for suspending tasks, array receivers, default
arguments or ref/output copyback. Named arguments are diagnosed.
Frontend issue #18 tracks C# and Rust. Withhold the two generic function
drivers listed in interface-calls.json because their checks never ran.

## VFE_CLASS_BITS

Simple fixed integral properties are covered. The diagnostic points to
the handle declaration. Parameterized layouts, string properties and
other unsupported property types require additional resolution. Nested
member chains remain unverified. C# and Rust follow-up is on frontend
issue #18. No four-state scope expansion.

## Virtual interface scope

Only immutable input bindings to scalar or constant-indexed concrete
instances in ordinary input-only subroutines are demonstrated. Restricted
views and parameterized definitions are rejected. Class-held handles,
dynamic dispatch, runtime indices, mutable inputs and four-state virtual
calls remain outside scope. Frontend #18 tracks C# and Rust parity.

## Finite edge scope

The new scheduling path covers scalar clocks from timed startup slots
and direct bindings. It does not generalize to multiple blocking pulses
within a slot, arbitrary expression clocks, inactive-region interactions,
worker partitions, four-state scheduling or simultaneous external input
driving. The existing bounded edge loop remains a limitation. Decimal
runtime checks exercise widths 1 through 64. No Windows run this round.

## Named events and finite suspensions

VFE_UNSUPPORTED_EVENT_TRIGGER rejects -> and ->> including delayed forms.
No event object storage, triggered lifetime, event arrays, handle aliasing
or NBA trigger queue is claimed. C# and Rust follow-up is on frontend
issue #18. Scalar initial waits do not implement arbitrary task suspension,
loop reentry, fork cancellation or delays after the first event wait.
The finite settling bound can reject longer legitimate dependency chains.

## Constant membership scope

VSIM-M10-QUAL-095 covers two-state object draws on supported integral
fields up to 32 bits with nonnegative decimal bounds through INT32_MAX.
It does not qualify weighted distributions, expressions as bounds,
dependent fields, array constraints, four-state behavior or general SMT
solving. The rank tests exercise finite support without proving statistical
quality. C# and Rust parity is pending in velosim-frontend issue #26.

## Singleton sequences

VFE-M10-CONSTRAINT-042 preserves the outer sequence concatenation in
the C++ frontend. [Frontend #27](https://github.com/jeffadickson/velosim-frontend/issues/27)
tracks C# and Rust. The first replay exposed a second failure, skipped
declaration initialization of class queues, in t_randomize_complex_queue.
See verification/m10/singleton-sequence.json.

The subsequent VSIM-M10-QUAL-097 change handles the declaration
patterns in this driver. It does not establish support for arbitrary
initializer expressions, fixed-array splices, nested sequence equality,
or four-state queue comparisons. See verification/m10/sequence-values.json.

## Two-state random arrays

VSIM-M10-QUAL-098 covers one unbounded queue or dynamic axis per field
with integral elements up to 32 bits, optionally sharing a scalar length
with other fields. Selected same-width unsigned hexadecimal singleton
sets preserve signed bit patterns. It excludes bounded queues, arbitrary
symbolic indices, nested arrays, general dependent equations, reduction
constraints and four-state solving. The supported offset relation needs
an unrestricted 32-bit destination. Sampling legal values does not qualify
a joint distribution. C# and Rust parity remains on [frontend #28](https://github.com/jeffadickson/velosim-frontend/issues/28).

## Reduction subset superseding the earlier blanket exclusion

VSIM-M10-QUAL-099 supports one unfiltered reduction per nonempty array.
Array and result must be independent of other element or result predicates.
OR inequality is restricted to a zero right-hand side. Avoid relying on
conditional distribution quality for fixed-result products, AND or OR.
Fixed axes support index-independent draws. General symbolic indices,
with-clauses, multidimensional reductions, empty reduction constraints and
four-state solving remain unqualified. [Issue 29](https://github.com/jeffadickson/velosim-frontend/issues/29)
tracks the other ports.

## Associative draws and traversal

Supported draws preserve pre-existing integral and string keys. They do
not infer a missing key set from size. Per-key predicates, arithmetic
between keyed reads and map reductions remain unsupported. Scoped
procedural foreach here covers named arrays. Nested maps, wildcard
and class keys, arbitrary member expressions and four-state solving
remain outside the demonstrated subset. C# and Rust traversal parity
is tracked in [frontend #30](https://github.com/jeffadickson/velosim-frontend/issues/30).

## Indexed with clauses

One signed 32-bit index-dependent fold is supported per nonempty,
zero-based array of known length in two-state compatibility mode.
Arithmetic and conditional expressions are restricted. Item-only
filters, dependent foreach bounds, paired folds and symbolic element
access remain unsupported. Bounded rejection can exhaust on rare valid
solutions. No distribution claim is made. [Frontend #31](https://github.com/jeffadickson/velosim-frontend/issues/31)
tracks C# and Rust.

## Coupled iterator subset superseding the single-fold restriction

Comparisons between two projected folds require the same array.
Signed int identity projections, signed decimal bounds, logical
conditions, unary negation and multiple predicates are supported in
the two-state subset. Scaled foreach domains require one zero-based
fixed signed int array and a nonnegative decimal factor. Arbitrary
captures, cross-array comparisons and combinations of scaled ranges
with additional element filters remain unsupported. The 1,024-draw
search can exhaust on rare feasible solutions. No distribution claim
is made. [Frontend #32](https://github.com/jeffadickson/velosim-frontend/issues/32)
tracks C# and Rust parity.

## Aggregate constraints

Exact positive occurrence counts require an independent random scalar
of the same width and a fixed integral array. The unique-except
implication is limited to the same iterator and target. Zero targets
are legal values, but requesting zero occurrences is unsupported.
Masked AND and OR use exact-width unsigned hexadecimal patterns up to
31 bits. Arbitrary captures and general implications remain open.
[Frontend #33](https://github.com/jeffadickson/velosim-frontend/issues/33)
tracks C# and Rust. These checks cover two-state operation.

## Symbolic indices

Only a single selection per sequence with an independent scalar index
is supported. The index domain must fit the existing storage. Resizing,
shared indices, reversed solve order, signed sized ranges, multiple
writers and arbitrary offsets need additional modeling. Sequence
replication here covers a constant integral item and constant count
greater than one. The frontend changes target C++ with parity tracked
in velosim-frontend issues 34 and 35. No four-state qualification.

## Busy-host evidence limits

Changes to scheduling and deadlines confound cross-run timing comparisons.
Keep timeout, signal, unsupported operation and simulation mismatch separate.
The packed class fix covers explicit packed types in C++ only. It does
not establish general type equivalence or UVM support. Frontend issues
36 and 37 track procedural net diagnostics and class specialization parity.
The differential comparison covers single-top ANSI logic port shapes.
Slang supplies AST facts and Surelog supplies UHDM. Agreement on these
facts cannot qualify arbitrary UHDM nodes or four-state execution.

## AO exclusions

Zero-only pattern output hid incorrect typing in t_real_out_of_bounds.
The focused correction covers fixed real array elements in two-state
mode. Four-state behavior, whole-array conversions and dynamic containers
remain unverified. Prior delayed checks and t_math_cv_bitop remain withheld.

## Wide sequence constraints

The wide path supports indexed equalities to nonnegative decimal int
constants and unconstrained elements. It does not solve size changes,
arbitrary expressions, associative wide values or nonzero fixed lower
bounds. Element widths 33 through 64 remain outside both sequence solvers.
Fixed arrays and queues were exercised. Replacing q[$] with q[] in the
wide_draw fixture passed 128 paired draws with the same seed and checks
on the focused compiler. No four-state randomization claim.

## Scalar distribution boundary

Supports one distribution with disjoint intervals, a simple rand
integral field or fixed-array foreach elements up to 32 bits, signed
unsized decimal or non-random integral field bounds, and literal or
non-random integral field weights. The loop must select its own array
with its own index. No iterator-dependent weights, overlap semantics,
random weight inputs, combined constraints, nested objects or four-state
sampling. [Issue 44](https://github.com/jeffadickson/velosim-frontend/issues/44)
tracks the distribution extension in C# and Rust. A negative live weight terminates with
VSIM_INVALID_DIST_WEIGHT. All-zero weights follow the original v5.050
compatibility fixture. This does not specify other language modes.
C# and Rust parity is tracked in
[frontend issue 43](https://github.com/jeffadickson/velosim-frontend/issues/43).

## Indexed sequence scope

The two-axis path supports integral leaves through 64 bits in dynamic
arrays and queues. Fixed inner bounds, whole-row reassignment, nested
associative storage, nonblocking nested writes and general ref alias
semantics remain outside this evidence. New C++ frontend metadata
allows explicit rejection of indexed writes to tagged bounded queues.
It does not enforce capacity on all other operations. Older graphs
lack the marker. Re-elaborate before testing.

## Scope update for VSIM-M10-QUAL-134

Rank-two fixed inner bounds and positional row replacement now have
directed evidence. Randomization covers outer lengths on unbounded
dynamic or queue fields with integral leaves through 32 bits. Nested
per-element constraints, arrays of handles, associative indexed stores,
general subarray copies and arbitrary hierarchical pattern targets remain
open. No four-state extension or cross-port parity claim.

## Iterator and observation limits

VFE-M10-QUEUE-004 covers direct two-axis nested declarations with named
indices. Sparse multidimensional maps, already flattened dimensions,
omitted indices, mutation of the active range and nested solver iterators
remain separate work. C# and Rust parity is open in issue 51.

An absent graph can reflect elaboration or library resolution. The
profile contains aggregate syntax and graph features, without source
correspondence or execution frequency. The AX replay left ten generation
inputs unobserved because file reads failed. Another 208 IDs had no
generation command to replay. Keep all 2,238 IDs in the denominator.

## Typed hard scalar literals

Known 1 to 32 bit sized right operands in supported scalar comparisons
are covered in two-state object randomization. This does not add sized
range endpoints, symbolic operands, arithmetic constraint expressions,
general std::randomize, or four-state solving. Re-elaborate older inputs.
C# and Rust parity remains open in issue 52.

## Enum operands

Two-state scalar rand enums up to 32 bits only. Restrict named RHS
operands to unqualified == and != with an unambiguous owner. Class-local
labels exported as parameters can be conservatively rejected. Do not
infer support for enum arrays, randc, four-state constraints, general
constant expressions, local::, class specialization or compound implications.
Some errors still use the generic unsupported inline constraint diagnostic.
The C# and Rust lowering gap is [issue 53](https://github.com/jeffadickson/velosim-frontend/issues/53).

## Explicit local:: inputs

Only same-width equality to a supported 1–32 bit integral input formal
in an inline object constraint was exercised. No claim for broader
specializations, ref/output arguments, function results, global or class
state, implicit capture, selectors, inequalities, local:: on the left,
or a solve combining captures and array domains. C# and Rust still need
[issue 54](https://github.com/jeffadickson/velosim-frontend/issues/54).
The supported path requires single-thread two-state compatibility mode.

## Scope calls, December 15 UTC

Explicit std::randomize is limited to a single simple mutable 1–32 bit
integral variable or an unbounded queue or dynamic array of such elements
in single-thread two-state compatibility mode. No size changes, general
joint solving, process RNG isolation, arbitrary lvalues or four-state
support are established. Dynamic membership requires equal element and
target widths. Unsupported four-state expressions can now surface as
compilation errors where an earlier build emitted X. This is an intentional
qualification change. [Frontend issue 55](https://github.com/jeffadickson/velosim-frontend/issues/55)
tracks C# and Rust parity.

## Selected draws, December 15 UTC

QUAL-143 extends the single-target scope path to one inside predicate
on simple selected storage. The C# and Rust tests establish selected
call graph parity after serialization. General class elaboration,
whole queue randomization and execution parity are still open.
A separate probe exposed incorrect ordinary two-dimensional class array
access where a second subscript becomes a packed bit. Keep that shape
outside qualification until checked reads and writes agree.

## Matrix correction, December 15 UTC

QUAL-144 fixes the earlier matrix probe for complete coordinates on
supported integral fixed members. Regenerate older serialized input to
retain the original axes. Partial subarrays, arbitrary indexed receiver
chains, four-state draws, mixed joint solving and general recursive
class randomization remain outside the demonstrated subset.

## Joint signed draws (QUAL-145)

Only single-thread two-state compatibility mode has this lowering.
The bounded relational path excludes nonlinear arithmetic, unresolved
overflow, unsigned and wide tuples, indexed tuple destinations and
conditional clauses. The supported RHS addition is target plus a
nonnegative decimal literal. No statistical distribution claim. Three
ports share packed graph fixtures, with simulation via C++ only. See
frontend issue 55 for remaining parity gaps.

## Guarded scope draws (QUAL-146)

One hard conditional block, no else. Only a signed int target and signed
comparisons with independent inputs are supported. Static members can
be read through a pure indexed receiver. Arbitrary instance state,
random-dependent guards, variable exclusions, soft terms, object-level
implications and four-state draws remain outside this contract.

## QUAL-150 input scope

The new object path covers one hard scalar comparison. Module captures
and receiver state inputs require equal 32-bit widths. No mutable caller
snapshot across pre_randomize hooks. Nonrandom receiver state and
explicit module input names have distinct bindings. Ambiguous, foreign
or active random inputs remain unsupported. The packed graph tests
exercise three writers. Only the C++ writer drove a simulation.

## QUAL-151

The active-child path assumes a non-null handle. A null probe failed
with a null dereference diagnostic pointing to the first cached draw
site. No claim of correct null semantics or random stream rollback.
Exclude inheritance, callbacks, more than one active child, cross-object
predicates and random arrays in this path. Conditional member predicates
still block the upstream driver at this checkpoint.

## QUAL-152

Supports one if without else, decimal selector comparison, distinct
32-bit scalar selector and target, and equality to a supported int input
or literal. Reject dependent arrays, self guards, unsupported widths,
distributions and solve order combinations. No probability distribution
claim. C# and Rust coverage stops at packed graph reload. The simulator
tests used the C++ frontend in two-state compatibility mode.

## QUAL-154

Bare caller fallback covers 32-bit int instance fields in methods.
A shadowing formal, unsupported receiver type, static context or
pre_randomize callback blocks this path. The existing explicitly
bound local:: formal mechanism stays separate. No new support for
nested handles or cross-object cyclic constraints.

## QUAL-155

One non-null layer of scalar objects in an existing dynamic array or
unbounded queue, uniform hard member comparisons to decimal integers,
single-thread two-state compatibility only. Null entries fail the draw.
No guarantee of random stream rollback. Excludes callbacks, inheritance,
multiple sequences, size solving, dependent elements and per-index
restrictions. Packed reload checks cover the three writers. Runtime
execution used only the C++ writer.

## QUAL-160

Only one writable integral instance property up to 32 bits with decimal
integer comparisons is covered. More complex explicit lists including
subobjects remain open. C# and Rust verified the external inline call
after serialization. Full class lowering and implicit receivers in
class methods depend on frontend issue 23.

## QUAL-161

Protected identifiers remain unsupported. The existing Python adapter
ignored the protection options. The protected driver's simulator exited
zero while its golden comparison failed at byte 93. Do not use the
current adapter to produce protected output. Class method input captures
in C# and Rust are tracked in frontend issue 56.

## QUAL-162

The adapter now rejects protection options in the driver flag lists.
Protected output is still unavailable. Earlier gates up to BH use the
prior adapter and must be interpreted accordingly.

## QUAL-163

Strict order does not cover non-rand state inputs, noncontiguous sets,
mixed types, cyclic distributions, arbitrary arithmetic or joint uniform
sampling. Verilator emits additional warnings on infeasible cases.
Do not promote a checkpoint until Release tests pass.

* QUAL-164 covers signed int endpoints and one signed int specialization parameter. Other parameter forms, four-state behavior and C# and Rust class declaration support remain unqualified. See frontend issue 57.

* QUAL-165 accepts one independent scalar child without hooks. Multiple child declarations and recursive graphs are rejected. Verilator 5.050 failed code generation on the independent directed fixture. The differential result covers the original upstream design.

* field_list.sv selects an object and explicitly names its disabled member. VeloSim activates that member transiently (mask 15). Verilator 5.050 with seed 2238 left it unchanged (mask 14). Retain this open differential. Lists reject constrained or hooked families, static members and multiple selected objects. Initializer timing follows VpiAutomatic metadata. No general reentrant or four-state qualification.

## QUAL-168 | C# scope

Only source elaboration through the C# CLI and packed graph reader has
been exercised here. The graph reader is a qualification target using
the shared native compiler. It does not run the original driver's flags,
warning controls, protected identifiers or golden-file comparisons. Tests
are single-thread and two-state. Four-state execution, general class
templates, arbitrary method captures, all array constraints, conformance
and speed relative to Verilator remain open. Generated inherited methods
triggered Clang missing-override warnings. Other frontend parity is
tracked in [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58).

## QUAL-169 | Capture limits

The new path covers explicit caller instance int equality. Nested
handles, method results and general local:: expressions remain open.
The nine unchanged emitted headers were compared without rerunning
their executables. No fresh Stryker score is available.

### QUAL-171

Object graph draws and power-of-two alignment are separate two-state subsets. No general modular equations, arbitrary alias graph callbacks, or four-state randomization claim. C++/Rust frontend parity tracked by frontend issue 58.

### QUAL-172

Wide fixed draws require a proven unsigned bound fitting 64 bits. The tuple path supports one signed-int or unsigned <=31-bit domain at a time. Loop variables now have unique storage but reentrant lifetime remains unverified. Inline function and nested state predicates remain open.

### QUAL-173

Direct getter projection is a compatibility subset, not full function constraint semantics. Additional virtual overrides, impure getter bodies, general class array initializers and multi-index queue predicates remain outside this slice.

### QUAL-174

The bounded solve-before projection covers one weighted variable and one bounded key. The unique group must cover the whole fixed vector. Only an adjacent exact soft/disable pair cancels. No general soft solver or probability guarantee.

### QUAL-175

C# passed the nowarn output comparison. The default warnings used incorrect source paths until QUAL-176. Identifier protection is unsupported. Do not infer general constraint solving, warning behavior, four-state results or frontend parity. Split class fragments are included in a single translation unit. Two generated virtual helpers lack explicit override specifiers.

### QUAL-177

Class templates inside modules, package class imports, arbitrary conditional support changes and overlapping bins remain open. In the 165-driver cohort the earlier t_randomize_prepost_super completion omitted both module classes. It now compiles both methods but executes neither hook.

### QUAL-178

Typed associative storage and keyed foreach remain unqualified. Count zero in a class is rejected. The pre-existing zero-count module convention still produces graph metadata for a compatibility test and is not evidence of runtime correctness. Replays measure generated guard lines on single-header cases only. Split classes and custom runtime arguments are excluded from that diagnostic.

### QUAL-179

Only a single typed map dimension is bound. Selected-key constraints, nested maps and full alias handling remain open. Free map draws require writable integral entries through 64 bits in single-thread two-state mode. No four-state or other frontend credit.

### QUAL-180

Tuple storage is restricted to complete literal pairs of declared unsigned bit widths. Rows may not escape. Selected equality requires equal widths. No general nested map, four-state or other frontend claim.

### QUAL-181

Mixed axes require full literal access. Fixed inner rows support at most 64 cells. General systems of map equations remain unsupported. No general nested map, four-state or other frontend claim.

### QUAL-182 | Iterator projections and activation lifetime

Signed int projections and selected explicit casts only. A bounded search failure remains distinct from an unsatisfiability result. No general iterator syntax or nested block lifetime claim.

### QUAL-183 | Class arrays and queue construction

Fixed, single-axis unpacked class aliases at compilation-unit scope and direct queue concatenation. Indexed and arbitrary computed receivers remain outside this check.

### QUAL-184 | String state and seeded replay

Engine checkpoint strings are toolchain-specific. Original t_randstate_func and t_randstate_obj omit their VERILATOR-only equality checks. Separate -D VERILATOR runs included those guards and passed. The permanent directed test also checks distinct draws and rejected state.

### QUAL-185 | Package container aliases and membership

Equal-width integral elements through 32 bits, one-dimensional aliases and unbounded dynamic storage. Static class methods and members, parameterized package classes and nested arrays need further work.

### QUAL-186 | Weighted choices and production argument capture

Weighted runtime choice uses the existing single-thread compatibility generator with integral weights through 64 bits. Production inputs here are explicit int formals, positional calls and trailing defaults. No recursion or named arguments.

### QUAL-187 | Ordered joins and production control

Two expression-block streams, eight blocks combined, literal bias in millionths. No general recursion or sequence-wide break. Replays measure guard reachability and separate order-sensitive probes challenge the upstream counter-only oracle.

### QUAL-188 | Null object draws

Only a null receiver on a built-in draw has this return behavior. Ordinary instance calls still abort. An explicit null argument is a different operation. No native-wide or four-state campaign.

### QUAL-189 | Typed bounds and randomization hooks

Exact supported unsigned endpoints only. An unrelated enum is rejected with a generic diagnostic. Nested child dispatch remains open.

### QUAL-190 | Independent random child chains

Single active child per level with concrete child types. Graph mutation inside callbacks, polymorphic children, sibling transactions and joint constraints are outside the qualified chain path. Callback side effects and RNG advancement are not rolled back.

### QUAL-191 | Finite cyclic domains

Unsigned scalar randc through 32 bits and finite enum labels through 62 bits with at most 65,536 legal values. Dynamic cyclic constraints, coupled solving, cyclic state replay and seed resets remain unsupported. Permutation coverage does not establish distribution equivalence.

### QUAL-192 | Per-instance named constraint modes

Concrete non-inherited classes with up to four named scalar constraints and no inline draws or activation lists. Cyclic mode changes require one rule and one random field. Static or whole-object mode settings remain outside this implementation.

### QUAL-193 | Whole-sequence draws and dynamic rows

One integral queue or dynamic array with simple element predicates and decimal interval membership. Rank-two dynamic class members are limited to uninitialized bit, logic and int through 64 bits. Joint randomization of nested sequences remains open.

### QUAL-194 | Independent soft scalar preferences

One scalar comparison or closed range per soft block in a non-inherited class. Cross-object preferences, compound soft expressions, coupled solves and soft inline clauses are outside the qualified subset.

### QUAL-195 | Graph state and transactional array writes

Signed int state one level below root. Independent root dynamic arrays and queues up to 32-bit elements. No cross-candidate length dependencies, graph inheritance or hooks in this path.

### QUAL-196 | Class-qualified static references and implicit draws

Directly declared statics through simple class qualifiers. Does not establish inherited static resolution or full process RNG support.

### QUAL-197 | Bit-counting predicates and failure guard replay

Up to 16 dense bits or single-field mandatory one-hot values up to 64 bits. No arbitrary user calls, inline clauses, activation lists, polymorphism or statistical qualification. Replay identifies recognized emitted guards only.

### QUAL-198 | Process identity, stream ownership and shallow copies

Immediate initial blocks with explicit process handles only. Timed self lookups and calls from inactive contexts fail. No general process scheduler, cross-tool stream equivalence or fork RNG qualification.

### QUAL-199 | Seed writeback and model-driven binary schedules

Only simple writable 32-bit random seed variables. No bit-identical RNG claim, custom host support or general fork timing. Unsupported source features retain their original eligibility.

### QUAL-200 | Scoped literal membership conjunctions

Literal scalar sets only. No general side-effecting endpoints, soft scoped constraints or four-state qualification.

### QUAL-201 | Pure method calls in constraint bounds

Single-level nonvirtual pure projections of integral inputs with optional constant AND/OR. Matching types and independent scalar intervals only. No implicit conversion or general call-graph solving.

### QUAL-202 | Type specialization and inherited cyclic activation

One type formal defaulting to int. Single-field independent integral activation only. Two upstream drivers have no failure guards. Supplemental generated copies separately checked one complete 16-bit cycle each.

### QUAL-203 | Type and width forwarding with explicit caller captures

One int-default type and one positive int width up to 64. Matching caller captures through 32 bits. No arbitrary expression actuals.

### QUAL-204 | Positive lint-only contracts and empty scope draws

Positive lint does not exercise the simulator. The two supplemental runs are separate. Unsupported expected diagnostics and custom harnesses remain rejected.

### QUAL-205 | Validation-only instance randomization

Validation covers matching integral member comparisons without inline constraints. Live cyclic lower bounds require unsigned matching widths through 16 bits. No general aggregate validation or four-state qualification.

### QUAL-206 | Explicit array subsets and struct state reads

One constant unique subset per fixed array with independent unrestricted integral elements up to 32 bits. State reads cover signed 32-bit direct members of non-random structures up to 64 bits. No arbitrary mixed groups, nested structures or randomized aggregate writes.

### QUAL-207 | Inherited array lengths and iteration predicates

One contiguous nonnegative numerator domain with a positive constant divisor. No coupled quotient domains, unrestricted intervals over 64-bit elements or arbitrary nested iteration expressions.

### QUAL-208 | Seeded initialization of explicit X fills

Explicit unbased X on scalar logic declarations through 64 bits in two-state compatibility mode. No claim about every X/Z expression, uninitialized storage, exact Verilator bit streams, procedural RNG seeding or four-state behavior.

### QUAL-209 | Class constraint declarations and external bodies

Compilation-unit class definitions, supported predicate shapes and argument-free external void functions only. Construction alone does not demonstrate solving. The compile-only driver has no finish contract.

### QUAL-210 | Shared mode ownership and ordered neutral factors

Two-state single-thread integral rand fields. Named modes remain restricted to supported independent interval rules on a single class. Shared randc invalidation, activation lists with callbacks and arbitrary joint predicates are unsupported. The three gains include the restored QUAL-209 regression.

### QUAL-211 | Forked process scopes and deferred weighted branches

Single-thread two-state startup only. Immediate process handles require non-suspending branches. A single direct for-loop fork site with a single weighted action and persistent scalar operands is supported. General suspended frames, cancellation, dynamic join_any and loop-local captures remain outside this scope.

### QUAL-212 | Guarded pins and live module queue state

Single scalar guarded pin on a non-polymorphic class with at most two one-bit selectors, simple state or module queue zero tests and a nonnegative decimal literal. Additional random fields and general conditional solvers remain unsupported.

### QUAL-213 | Bounded integer powers and inverse draws

One integral pair, positive decimal radix, cast matching an unsigned result up to 32 bits, at most 65,536 representable exponent choices. No general exponent solver or four-state claim.

### QUAL-214 | Joint sampling for small nested interval graphs

Small products up to 4096 tuples after propagation. Large ordered products still use constructive draws with possible bias. Signed int leaves, concrete classes and two-state only.

### QUAL-215 | Total solve order with conditional membership

Total orders spanning all rand bit fields, up to 16 bits combined. Partial orders, foreach solve targets, aggregates and signed fields are outside this contract. No four-state claim.

### QUAL-216 | Qualified struct members and shared union storage

One rand aggregate per class, fixed layouts, scalar membership, simple descending zero-based slices and non-overlapping domains. Complex nested arrays, enum-valued member draws, general intersections and four-state qualification remain open.

### QUAL-217 | Whole-array uniqueness across inherited enum fields

Fixed unsigned arrays through 32 bits per element and 4096 positions with equivalent interval bounds. No general distinct matching across unequal domains or four-state support.

### QUAL-218 | Fixed handle array ordering and live queue bounds

One fixed zero-based array through 4096 entries with a single unsigned bit field up to 32 bits, no child constraints or polymorphism, one range or complete forward order. Partial chains are unsupported. No four-state claim. State queues of int with strict comparisons and up to one bit selector. No nested iterators.

### QUAL-219 | Dynamic shift limits and sibling identity

One instance rule, one unsigned scalar through 64 bits and an unsigned int state count. Siblings require one concrete leaf type without callbacks or inherited state. C# two-state only.

### QUAL-220 | Priorities across nested and inherited handles

Up to 12 bit fields across paths, 64 total leaves, random unsigned int ranges and Boolean implications with a single bit consequent. No callbacks, mixed hard and soft rows in one block, constraint overrides or new fields in dynamic subclasses. Two-state only.

### QUAL-221 | Fixed array recurrences and interface class construction

Fixed one-dimensional int or bit elements through 32 bits and positive constant strides only. No guarded recurrence, four-state or unconstrained invalid index generalization. Interface parents use simple names and methods use pure virtual signatures. No new support for parameterized contracts.

### QUAL-222 | Width parameters, wide cyclic draws and packed reductions

One decimal int or implicit class parameter. Full unsigned bit cycles from 17 through 32 bits use a family of keyed permutations, without a claim that every order is equally likely. Only the 17-bit path was exhausted twice. Restricted cycles over 65536 values remain unsupported. Reduction equalities require a single unsigned bit source, distinct one-bit destinations and no other fields. No four-state result.

### QUAL-223 | Virtual child draws and nested enum fields

Only independently staged single-child chains and signed int joint graphs with empty ancestors. Unsupported sibling and direct recursive declarations retain diagnostics. Finite chains use the process stack. Whole integral structures require a complete unqualified layout, no constraints and enum leaves through 32 bits. No four-state claim.

### QUAL-224 | Implication gates and independent weighted tables

Requires hard singleton bit guards for implication trees. No general solution for correlated guards. Partially clipped shared-mass ranges remain unsupported. Bundles require independent signed int targets. Two-state results only.

### QUAL-225 | Production exits and public flat access

Direct tail calls only, without arguments, weights or multiple rules. No acceptance of duplicate productions. Flat VPI verified on a byte and its dependent combinational output. No four-state or general VPI qualification.

### QUAL-226 | Inherited modes and signed equality choices

Up to four instance rules per lineage. One equality disjunction over three distinct signed int fields with contiguous domains. Inline negative decimals with magnitude at most INT_MAX. Static switches stay on the separate existing path. No four-state qualification.

### QUAL-227 | Joint queue sizing and retained handle arrays

Two unbounded dynamic or queue axes only. One signed int lower bound per bounded size domain. Constant handle array lengths require concrete children without custom callbacks. Mixed fixed and runtime dimensions and general row-indexed constraints remain open.

### QUAL-228 | Guarded predecessor constraints on fixed arrays

Zero-based fixed axes of rank 2 through 8, one grid block per field, same-width nonwrapping bounds, unsigned elements up to 31 bits and at most four cells per connected component. Mixed dynamic grids and general cross-axis arithmetic remain open.

### QUAL-229 | Compiled startup fragments and width-aware random draws

Only direct two-state assignments from unseeded homogeneous $random concatenations are fused. Seeded and mixed operands remain on the general path. No separate fragment for delayed startup, lint, public-flat or split-class mode. Generated size measurements do not establish throughput.

### QUAL-230 | Fixed-array reduction limit diagnostics

Only supported direct projected sequence folds on a fixed rank-one field. The CLI fails closed without implementing lint suppression or treating a rejected fold as a solvable constraint. Negative compilation is not simulation.

### QUAL-231 | Forward-bound finite sets and wide nonzero random fields

Only same-target positive point unions and proven non-overflowing arithmetic on the packed-set path. Unsigned fields beyond 64 bits require an independent nonzero predicate. General wide inequalities, signed wide constraints and coupled models remain open.

### QUAL-232 | Mixed row domains and complete iteration

Only rank-one unbounded and supported two-axis signed int rows, ordered selectors, nonnegative affine coefficients and literal point restrictions. Missing required cells fail. Joint resizing, dynamic outer allocation of fixed rows, and general coupled systems remain unsupported.

### QUAL-233 | Guarded implications and conditional soft cancellation

This specialization accepts independent unsigned fields, literal restrictions, small fixed arrays and one guarded preference. Guard selector width through 31 bits, 32 regions and 1,024 expansion steps. No claim of uniform sampling across satisfying tuples or general mixed constraint solving.

### QUAL-234 | Element and record solve order

Fixed axes and supported bit records up to 32 bits. Conditional sampling supports one selector equality with point and range alternatives. General multi-variable conditional solve order remains open.

### QUAL-235 | Sparse string tuples and aggregate arrays

All-string maps of int with two to eight complete components, zero-free strings, no prefix maps or cross-map constraints. Restricted literal defaults and records up to 64 bits. Single fixed rand array member storage excludes general record copies. Multiple handle arrays require compatible unprojected draws.

### QUAL-236 | Factored scalar predicates and signed literal provenance

Single-thread two-state flat bit and int fields through 32 bits with supported constant power predicates. No inference of unsatisfiability from sample exhaustion. The uncast upstream guard can reject a valid assignment. Retain the original verdict.

### QUAL-237 | Transactional retained handle projections

One dynamic handle array or queue with a supported member projection. No growth by fabricating objects. The invalid upstream Foo >= int comparison remains a failure.

### QUAL-238 | Arrays of records and nested containers

Two-state class-local bit/int member projections through 32 bits. Bounded fixed owners of string maps (up to 64). Whole-record copies and arbitrary record constructors remain unsupported. The upstream dynamic constructor enters an empty foreach before its allocation, so the original replay did not visit source lines 320 and 321.

### QUAL-239 | Keyed scalar class export and protected conflict diagnostics

Qualified on scalar class probes and the original protected UNSATCONSTR driver. This provides source-name obfuscation only. User-visible data strings, tool paths and driver-selected filenames remain observable. Identifier protection for arbitrary SystemVerilog designs, netlists and protected libraries is unqualified.

### QUAL-240 | Wildcard state and binary64 checks

Two-state C# only. Limited to one-dimensional int wildcard members, at most 64 significant key bits and no wildcard random draws or traversal. Check-only receiver predicates remain restricted. Binary64 draws are unconstrained independent instance fields only. No binary32, numeric interval distribution or general real constraints. No claim of IEEE compliance.

### QUAL-241 | Ragged dynamic sizes and live signed state

C# two-state path only. Two dynamic dimensions, constant nonnegative row indices, bounded literal sizes and one strict signed int comparison against state plus a decimal int per state block. Joint draws require independent sequences. Active allocated recursive graph edges are unsupported. No large-domain uniformity or IEEE compliance claim.

### QUAL-242 | Live recursive receivers and nested state windows

C# two-state only. Local signed-int graph traversal excludes mutual recursion, cross-edge constraints, callbacks and recursive container storage. No automatic collection of shared ownership cycles was verified. Seven original rand|constr contracts remain open. The independent checks do not grant driver credit.

### QUAL-243 | Handle keys, paired logic keys and prefix and postfix updates

Known exact paired indices only, no row operations. Index sample replay has no first-run credit. t_array_index_increment advances past string updates, then stops at 84. The generated fixed array lacks declaration initialization. No four-state or cross-port result. The full C# inventory predates this change.

### QUAL-244 | Typed aliases and non-mutating defaults

Single associative alias dimension. No nested default rows or duplicate defaults. The reference tool inserts a missing element on the directed default lookup. Slang rejects the empty pattern. Keep the read-only check and mark the empty spelling as compatibility behavior.

### QUAL-245 | Fixed module initializer placement

Static module literal patterns and concatenations only. The focused 19-driver selection contains one of the 165 randomization cases. No fresh 165-only score belongs to this commit. Reversed array copy and general variable side-effect ordering remain unverified. Default read behavior differs from the Verilator reference as described under QUAL-244.

### QUAL-246 | Direction-sensitive fixed array copies

No new guarantees for whole-array NBA timing, element conversions, or multidimensional assignment. Other frontend ports have not been exercised. An exhaustive 512-case sweep covers three three-bit values and the tested bounds only.

## QUAL-253 | Time-zero completion

Twelve generic drivers print completion and finish before their delayed checks. Even a matching replay cannot establish that such a check worked. Generated guard discovery recognizes specific emitter shapes and cannot find a check absent from the emitted model. Separate delayed companion experiments are diagnostic only. Preserve the original driver timings. The full C inventory predates QUAL-252 and QUAL-253. The seven open randomization cases remain unresolved.

## QUAL-258 | Scope and residual risk

C# two-state only. Four-state semantics, throughput and all-port parity remain unqualified. Track frontend parity in [issue 58](https://github.com/jeffadickson/velosim-frontend/issues/58). No Stryker score was obtained. The mutation evidence is directed. VeloSim and Verilator differed on a missing wildcard read in the additional QUAL-254 companion. Retain that discrepancy separately from original driver acceptance.

Unimplemented bounded associative output now reports VSIM_UNSUPPORTED. The overlay tests establish nonnegative sparse addresses and valid data, not general key-domain conversion or transactional handling of malformed input. An indirect or nested sequence receiver is outside the new foreach extent rule. Do not infer general IEEE semantics from the deletion extension. The three source conflicts and four diagnostic contracts at QUAL-239 still prevent claiming 117 recoveries.

## QUAL-263 | Limits of the new evidence

No full four-state, cross-port or performance result is implied. Equal-width integral map conversion is a two-state compatibility decision with a documented Slang disagreement. The unprojected locator scan covers flat integral values. More complex type queries can now fail explicitly. The signed minimum companion exposed a Verilator disagreement. Full declaration ordering and aggregate identity are still open. Some interface drivers finish before every check and the guard instrumentation does not cover every split model. Task failure output is verified on the tested scopes. No blanket claim about all time units, assertion switches or SystemVerilog compliance is made.

## C# queues and enum storage through QUAL-268

The new paths do not qualify arbitrary class, port, automatic or nested bounded storage, nonblocking slice stores, wide or heterogeneous slice elements, randomization of packed enum arrays, or general dynamic member queries. The generated interval helper was checked over a finite domain including signed extremes. No distribution guarantee or proof follows. Unobserved t_queue_class guards and unguarded drivers remain a qualification risk. See QUAL-264 and QUAL-267 for observed Verilator disagreements on insert, out-of-range endpoints and assignment to a bounded destination. Keep t_queue_slice as a failure. C++ and Rust producer parity is tracked under issue 58. Four-state execution and throughput remain unmeasured in these campaigns.

QUAL-269. The direct named sequence query change does not resolve arbitrary hierarchical receivers or an inner dynamic axis. An independent Verilator 5.050 probe reported the live outer shape for dimension 2 of a dynamic array of packed nibbles. Retain the explicit [3:0] expectation and report that discrepancy. Fresh full regressions for the query change are outstanding.

## QUAL-275

Typed row work is limited to the tested two-state integral domains. General record copying, nested class and wide/string values, complex allocation conversions and four-state nested storage remain open. Array-valued constant calls cover named one-dimensional int return types with positional inputs and whole-element writes. A reference tool's constant-conversion failure did not determine the expected answer. Slang AST values and upstream guards supplied independent checks. Coverage and directed mutations are scoped per QUAL entry. No global mutation score or performance comparison was collected.

## QUAL-279 | C# arrays and records

Only unbounded homogeneous string record queues with positional construction and input forwarding are covered. Class %p support here requires a complete record-only layout. Mixed structs, keyed records and general object formatting remain open. t_queue_struct still fails. Fixed patterns cover bounded 1D/2D arrays of at most 4,096 elements, integral leaves up to 64 bits and blocking, side-effect-free assignments. No extension to four-state behavior.

## QUAL-280 | Packed keys and function calls

The packed lane subset covers bit and logic with explicit ranges up to 4096 bits. Type-keyed patterns, side effects in defaults and arbitrary unpacked call layouts are unqualified. A delay inside repeat remains unsupported. Keep the three cs382packed failures and all seven QUAL-239 contracts open.

## QUAL-281 | Portless array constant functions

No general non-ANSI argument binding, implicit function lifetime inference or comparison of arbitrary array types. No new evidence for other ports or four-state simulation. Active full runs must finish and reconcile separately.

## QUAL-282 | Instance-specific int array parameters

Typed strings, structs, multidimensional parameters and keyed array actuals are outside this checkpoint. Mixed-direction binding matches Slang on the recorded example and disagrees with Verilator.

## QUAL-283 | Typed string, wide and packed record parameters

Simple runtime string selectors are bounded to 1024 elements. Out-of-range string selection in the directed check disagrees with Verilator 5.050. Arbitrary string expressions, alternate record layouts and four-state behavior are unqualified.

## QUAL-284 | Return fixed arrays by position

Bounded pure constructor calls only. No generic aggregate call ABI or arbitrary control flow. Four-state not exercised. The packed pattern driver still misses 14 checks.

## QUAL-285 | Bind interface aliases through actual receivers

Direct instance type references follow the Verilator dialect. Slang rejects two in csharp_iftype.sv. Generic modport guard coverage remains incomplete. Array-valued struct fields and nested interface array wiring remain open.

## QUAL-286 | Check multidimensional override shape

No-stop t_interface_derived_type provides no value oracle. Verilator rejects the stronger selected constant expression. Slang agrees with the directed probe. The strict count path covers overrides only.

## QUAL-287 | Inherit interface port headers and resolve concatenation widths

Generic iface, mod and modport parameter drivers missed all five guards on replay. The direct q.N constant is a compatibility extension. t_interface_nested_port_type, nested_struct_param, param2 and parameter_access remain red at this pin.

## QUAL-288 | Context-size integral masks and check delayed interface outcomes

No guard counts in split no-inline outputs. The original generic parameter drivers finish at time zero before time-one checks. csharp_delayedif.sv provides a separate oracle. X and Z behavior remains outside this campaign.

## Inventory G | Frozen QUAL-280, 2026-12-17 UTC

The 117 historical failures now split into 106 recovered simulation contracts, four recovered non-simulation contracts and seven open contracts. Across all 2238 drivers semantic qualification and flaky counts remain unestablished.

## QUAL-289 | Fixed array fields in constants and nested type aliases

One fixed array dimension in supported constant integral record fields. This does not establish general variable record slices. A supplemental clock is outside a --binary driver. Separately, t_queue_slice:131 expects only five entries after an oversized copy to [$:5]. Pinned Verilator 5.050 reproduces that expectation with resize(N_MaxSize - 1) in verilated_types.h, while VeloSim preserves six. Keep open for reference adjudication.

## QUAL-290 | Interface header nets, modport paths and generated consumers

Explicit modport expression aliases are outside named storage views. Counter replay does not measure split classes or establish correctness of unguarded prints. The four-state target was not run.

## QUAL-291 | Unpacked record slices and signed storage bounds

Signed and dynamic subscript arithmetic beyond the tested cases remains open. t_array_pattern_packed stops in its initial block via $finish before 14 clock-dependent guards. Keep the original verdict separate from reach evidence.

## QUAL-292 | Context-sized packed record assignments

The new packed record path handles flat integral fields. Type keys, nested aggregates and variable initializers require additional work. t_struct_pat now diagnoses the unsupported type keys instead of reaching generation.

## QUAL-293 | Constant declaration defaults in unpacked records

The compatibility fallback for omitted named constants is rejected by Slang. t_struct_unpacked_init checks fields but not the aggregate formatting. Decimal %p output is insufficient. Nested default layouts, nonconstant expressions and four-state initialization are unqualified.

## QUAL-294 | Specialized interface widths through nested receivers

Hierarchical $bits compatibility extension. Slang rejects the fixture. Verilator 5.050 reports a default width for the nested signal localparam but a specialized inline width. Separate arrays bridged through an interface formal still encounter an unresolved assignment target. No four-state result.

## QUAL-295 | Resolve integral record pattern type keys

Record type keys cover integer atom types and aliases in the flat subset. Nested aggregate, real and vector type keys remain separate. The partial reach of t_array_pattern_packed excludes full semantic credit.

## QUAL-296 | Place constant array keys and spliced ranges

Only the Verilator-style splice in a one-dimensional constant pattern enumerates numeric source indices in ascending order. Slang rejects this extension. Mixed widths, multidimensional splicing and general array expressions are outside this result.

## QUAL-297 | Resolve class member types in the selected specialization

Dependent local type follows a single integer parameter. Literal use and aliased class types are supported in this slice. A declaration in the compilation unit may force a typedef-only body early. Method bodies and inheritance need separate work. Verilator 5.050 reuses the first width for a second specialization in csharp_schema.sv.

## QUAL-298 | Canonicalize caller class arguments

Single nonnegative integer literals and caller parameter identifiers only. The vector type argument extension targets a single scalar logic default and at most one packed dimension. Multi-parameter forwarding, general expressions and static calls are separate.

## QUAL-299 | Keep full packed record values in class specialization identity

A single required packed record on a typedef-only class accepts a named constant of the declared type. Same-time finish in t_mod_param_class_typedef7 preempts the actual comparison. Guard coverage is distinct from a driver pass. No evidence of general scheduler equivalence or four-state compatibility.

## QUAL-300 | Bind static members to concrete class specializations

Static class calls using direct value specializations and their aliases have focused coverage. Package and nested owners, unused defaults and static default arguments require separate checks.

## QUAL-301 | Select the declaring class through nested scopes

Direct class names in package and nested scopes are covered. This does not establish complete package-scoped class specialization or inherited static resolution.

## QUAL-302 | Distinguish type template declarations from executable defaults

Class root selection covers type templates. It relies on declaration edges in the packed graph. Purely textual references remain a risk. It does not suppress frontend diagnostics or defer syntax and type checks.

## QUAL-303 | Required type parameters and concrete bases

No general multiple type parameter inference. The directed 64-level recursion guard is an implementation limit. See csharp-required-bases.json for remaining driver failures.

## QUAL-304 | Typed associative keys supplied as class type parameters

Key conversion here concerns single-axis literal keys of int-valued maps. A pattern or constraint expression does not imply variable-width runtime axis support. No X/Z qualification in this two-state run.

## QUAL-305 | Enum class identity, static map storage and inherited constants

A graph-local ordinal is not an identity across builds. t_class_enum now reports a numeric handle instead of member formatting for %p. No four-state or dynamic receiver qualification.

## QUAL-306 | Enum order and names across class specializations

The default inner class still generates an uncalled method. Do not infer its coverage from the two executed specializations. Constant-function frames and value-dependent next, prev and name require independent qualification.

## QUAL-307 | Enum navigation inside constant functions

The upstream enum syntax in t_enum_const_methods was rejected by Slang. Use the portable enumframe fixture for reference values. Runtime receiver paths remain separate.

## QUAL-308 | Runtime enum method chains and packed fields

Runtime typed paths tested only in two-state mode up to 64 bits, on simple enum variables and direct packed fields. No four-state claim. Dynamic step rejected by the Verilator reference.

## QUAL-309 | Queue and dynamic input defaults

Integral one-dimensional inputs only. Class array covariance, bounded or nested formals and defaults needing declaration-time name resolution remain unsupported. t_queue_class missed two recognized guards.

## QUAL-310 | Nominal literals and aggregate enum presentation

Formatting covered directly bound literals up to 64 bits, flattened unpacked enum-only structs through 64 bits and plain enum-only class objects, including a 96-bit field. Mixed layouts, inheritance and four-state values need separate work.

## QUAL-311 | Synchronous forever with a loop-local break

A lexical break is necessary for the synchronous lowering, and cannot prove progress or termination. Keep the external simulation timeout. Timed generators use separate scheduling. No four-state qualification.

## QUAL-313 | Bind explicit scalar modport views

Explicit modport aliases support simple and nested signal paths. Computed expressions, arbitrary selected lvalues and remapping between different restricted views are unqualified. The array modport clock failures remain.

## QUAL-314 | Arrayed interface connections and fixed-bit clock drivers

Explicitly unsupported replicated shapes include computed expressions and shared output drivers. Only direct scalar port copies and constant one-bit slices propagate startup clock eligibility. No four-state change or qualification.

## QUAL-315 | Instance arrays and whole unpacked words

Module arrays requiring interface port specialization and replicated connections with partial packed selects still need support. t_inst_array_partial now diagnoses the unsupported width at elaboration instead of running incorrect wiring.

## QUAL-316 | Packed slices and concatenated destinations

Dynamic offsets and lanes split between separate concatenation operands remain unsupported. Success on matching overlapping drivers does not establish general net resolution.

## QUAL-317 | Unpacked parameter slices in local constants and overrides

Constant array slice copies cover a single axis with compatible elements. No general dynamic or strided slice support claimed. Fourteen t_array_pattern_packed guard sites need review.

## QUAL-318 | Packed words in fixed unpacked arrays

Literal concatenation initializers require known sized operands, bounded to 65536 bits and 64 nesting levels. t_struct_nest_uarray and t_struct_unpacked_array still fail. The upstream packed-pattern early finish leaves 14 checks unexecuted.

## QUAL-319 | Rooted and enclosing module references

Generated memory paths in t_var_dotted2 still fail. Explicit root resolution assumes the single selected top. No four-state campaign run.

## QUAL-320 | Resolve array storage through generated hierarchy

Only a unique named loop directly under an anonymous single-loop wrapper receives the short compatibility lookup. Slang rejects the short spelling. Ambiguous aliases are not used.

## QUAL-321 | Restore scope randomization with enum targets

Evidence covers a static enum queue, the empty unsatisfiable case, singleton membership and ordinary enum method dispatch. It does not establish sampling uniformity or four-state support.

## QUAL-323 | Scoped integral class specializations and factory returns

One integral parameter with supported literals, names or a packed record. No general multi-formal binding, dependent class constants or claim of four-state qualification. The first scoped factory pass cannot certify all specialization paths.

## QUAL-324 | Resolve dependent class constants through concrete owners

Static constant getters require a single return of an owned integral parameter and no arguments. Class actual arithmetic covers addition and subtraction of supported decimal literals. This does not resolve every fallback in general parameter evaluation.

## QUAL-325 | Forward class layouts and render the dynamic integral object

Dynamic class %p support is bounded to integral and enum instance fields across the family. Mixed layouts, static fields, interfaces, arrays and nested handles are outside this extension. Late class constants follow Verilator where Slang diagnoses use before declaration. Other frontend campaigns and four-state behavior were not tested.

## QUAL-326 | Bind multiple class type ports in declaration order

Multiple type formals share the supported single-type domain. Arbitrary mixed type and value lists remain open. Verilator rejected one spelling of a base assignment that Slang accepted. Graph identity tests cover equivalent reversed named arguments separately from the portable simulation.

## QUAL-327 | Resolve bases supplied by a formal class type and inherited static slots

t_class_param_extends3 instantiates a callback but does not invoke add. Do not infer execution of the queue access from its acceptance. Use csharp_formalbase.sv to verify dynamic instance values and inherited static storage.

## QUAL-328 | Mixed and multiple integral class parameters

String, real and arbitrary aggregate class arguments remain outside this binder. Verilator 5.050 distinguishes some equivalent named vs positional specializations in csharp_mixed.sv. This standalone disagreement is separate from the original gate.

## QUAL-329 | Preserve associative aliases through class defaults, unit and package scopes

Failure to equate Store#() and Store#(bit [7:0]) on standalone Verilator is a reference disagreement. The directed alias check is a separate contract. No four-state claim.

## QUAL-330 | Executable reachability through class helper types

The native unresolved reference diagnostic in livehelper lacks a source coordinate. Static graph reachability does not establish execution of all methods.

## QUAL-331 | Qualified class specialization with caller arguments

The module parameter case t_mod_param_class_typedef7 still exits 5. The standalone Verilator named order disagreement also affects nested package applications.

## QUAL-332 | Abstract class methods with specialized signatures

Require the paired VSIM-M10-QUAL-332 reader for VFE-M10-INTERVAL-172 signatures. Old readers may generate an ordinary method body. Aggregate returns, default arguments and complete SV override type equivalence remain unqualified.

## QUAL-333 | Qualified bases in nested classes

Nested classes declaring their own template ports remain unsupported. No general access-control or visibility conformance claim.

## QUAL-334 | Nested classes extending a specialization

Applied base support excludes nested classes with their own type parameter lists. The original t_class_class_extends now reaches generation. No scheduler or deferred method correction is implied.

## QUAL-335 | Continuous constant unpacked arrays

Whole parameter drivers currently cover one fixed unpacked dimension with up to 4096 matching integral cells and 32-bit indices. Neither compile-only result demonstrates execution. Four-state remains unmeasured.

## QUAL-336 | Package method declaration order

Class-method join_none remains unsupported by build420. t_class_class_extends does not call its guard method, so any future acceptance needs an additional runtime probe.

## QUAL-337 | Detached class input handles

Immediate startup only. No mixed direct forks, delayed children, captures of mutable activation state or nested child creation. Nested enqueue without an active parent is a runtime error. t_class_class_extends by itself tests construction only. Neither unobserved stop site earns semantic credit.

## QUAL-338 | Inherited nested types and local enums

Early module type binding applies to classes containing only data and typedefs without inheritance or parameters. Verilator 5.050 rejects the direct multiple-scope declaration in the probe. The alias-equivalent variant was checked separately.

## QUAL-339 | Nested external functions and tasks

Integral inputs with matching syntax only, without defaults or lifetime changes. External class type-parameter references, specialized return types and constructors require more work. Slang rejected the nested external definitions accepted by Verilator.

## QUAL-340 | External constructor and result specialization

Qualified direct type references work for the tested specialization forms. t_class_extern2 requires unsigned defaults and applied return types. No claim for general factories, every type qualifier or cross-port behavior.

## QUAL-342 | Unsigned class keys and external factories

Single positional self-type factory signatures only. Verilator 5.050 disagrees on signed associative key order in wordkey. The upstream wide-key self_check is never invoked by t_constraint_assoc_arr_basic.

## QUAL-343 | Compilation-unit package types in modules

Only direct package classes and typedefs in compilation-unit imports preceding modules. General symbol imports, package exports and other consumers remain unverified. Verilator 5.050 disagrees on same-name local and qualified class arguments.

## QUAL-344 | Package bases and external methods

Package external methods use the existing prototype rules. Package-scoped external constraints and complete package import/export semantics remain outside this check.

## QUAL-345 | Typed allocation and extends inputs

Named base arguments, argument holes and defaulted extends clauses remain unsupported. No claim for arbitrary constructor argument expressions.

## QUAL-346 | External constructor defaults and real type arguments

External constructor defaults in this path are integer or string literals. No general constant-expression equivalence, binary32 support or real arithmetic qualification inferred.

## QUAL-348 | Mixed declaration axes in procedural foreach

Mixed-axis support tested on fixed identifiers. Nested record members, constant-function execution, multi-axis break and strings still need separate evidence. CTest 425 does not include badtypednew. Do not credit the focused check to that snapshot.

## QUAL-350 | Nested packed member foreach

This member traversal covers fixed record selectors with simple indices. Side-effecting selectors, class receiver arrays and constant functions require separate checks.

## QUAL-351 | Whole-loop breaks and string bounds

This change does not unroll loops. Source inspection in the upstream driver still detects live indices. No four-state claim.

## QUAL-352 | Constant function fixed foreach

Nonlocal array shape queries are a Verilator extension. The VFE_CONST_FOREACH fallback guard covers direct module body parameter calls with top-level foreach. Indirect and compound expressions still require review.

## QUAL-353 | String bounds and elaboration output

Single signed 32-bit elaboration display only, checked through the CLI. No general formatting claim. Only literal local string lengths and literal reassignments exercised.

## QUAL-354 | Constant nested packed record iteration

This covers whole-array constant assignment to nested records and outer packed lane patterns. It does not establish arbitrary named or replicated record patterns, dynamic member indexing or four-state constant evaluation.

## QUAL-355 | Class record matrix iteration

Nonrandom class instance records of fixed int matrices only. Static fields, aggregate copies, randomization and side-effecting row selectors remain outside this result.

## QUAL-357 | Unsigned sparse record owners

Only module maps with one int-valued associative member and two unsigned int domains. Independent empty owners, deletion, key insertion during iteration, arbitrary side-effecting subscripts, standalone inner iteration and whole-row copies are outside the verified contract. Two-state only.

## QUAL-358 | Constant string results and decimal formatting

Only %s, %0s, %d, %0d and %% in the new constant formatter, decimal operands through 64 bits. String input formals remain open. VFE_CONST_STRING rejection covers direct unresolved string parameter calls. t_string_octal replay has null counts.

## QUAL-359 | Independent sparse record member traversal

Only one int-valued sparse member, both axes unsigned int. No missing-entry warning, whole owner deletion or storage for independently created empty owners. Original coverage-expression driver needs instrumentation and is outside the 17 selected drivers.

## QUAL-360 | Fixed byte literals and integer atom signedness

Literal conversion bounded at 65,536 fixed unpacked byte elements, one dimension and 8-bit characters. Covers module declarations and simple assignments. t_string_byte expects a leading zero unlike section 5.9 and t_string. No dialect switching.

## QUAL-361 | Wide string casts in the C# consumer

Only the C# two-state path was exercised. The runtime sweep checks the selected widths and generated bytes. Four-state compatibility remains unmeasured.

## QUAL-362 | Separate literal and dynamic text widths

Packed %s zero-byte spacing remains open. Distinctions for aliases, packages, compound string expressions and multibyte source text need more verification.

## QUAL-364 | Packed fields and dynamic string formatting

Format templates still use C strings. Live zero %0s behavior is a compatibility convention. t_string_byte and conditional enum formatting remain open.

## QUAL-365 | Typed associative owner and member queries

Only single-member unsigned int indexed module record maps with int cells. No independently empty rows or deletes. Missing value warnings and explicit navigation remain pending.

## QUAL-366 | Typed sparse navigation and missing-value warnings

Explicit sparse navigation requires writable int unsigned cursors. Generic map warnings, narrow cursors and owner lifetime after deletes remain open.

## QUAL-367 | Typed map selection, enum values and format arguments

Only canonical constant label selections are folded. Dynamic and ascending enum indexing, implicit overflow diagnostics, wide enum randomization, real time conversion and nondefault timescale combinations remain unqualified. Nonintegral string-format %t reports unsupported.

## QUAL-369 | Text locators and pure sort keys

Text locators cover sequence string values and string keys for integral maps. No general string sort, arbitrary side effects in comparisons or four-state qualification.

## QUAL-370 | Local query initialization and iterator predicates

No general scalar/container initialization interleaving or arbitrary side-effecting predicate support. Only tested automatic sequence and static function examples. Four-state not run.

## QUAL-371 | Projected scalar casts and fixed-axis folds

No mixed fold operators or side effects across nested axes. Integral sequence statement locators only. t_queue_method requires additional text, class, record and map operations.

## QUAL-372 | Single evaluation of class membership subjects

Handle find uses matching class types and a signed int no-argument method with decimal set or closed interval. No general class unique, sort, or mutable-source traversal claim.

## QUAL-373 | Single evaluation of integral function membership

Only no-argument integral functions up to 32 bits against decimal alternatives covered. Calls with arguments, nonliteral ranges, wider subjects and other impure expression shapes need separate evidence. Exclude the old t_inside_impure_unsized acceptance from semantic claims.

## QUAL-374 | Text and unequal-width sequence membership

Two-state plain sequences with integral elements up to 32 bits and subjects up to 64 bits or dynamic and queue strings. No equivalence claim for unknowns, nested sequences or other domains. Original Verilator v5.050 failed the independent narrowing probe.

## QUAL-376 | Full text projection keys and integral iterator selections

No arbitrary string operations in projections. Literal text sets limited to 32 members, static bit offsets only for implicit ranges. No four-state evidence.

## QUAL-377 | Class key projection and index identity

Only integral class fields in supported projections. Two t_queue_class sites not observed. No four-state measurement.

## QUAL-378 | Nested packed record locators

Scalar leaves through 64 bits, packed paths through 32 components and matching result types. Two-state verification only.

## QUAL-379 | Typed associative results at automatic declarations

Requires a matching recognized scalar value and key type or wildcard and a populated function signature. No broad static initialization or class method return guarantee.

## QUAL-380 | Array result shape on loop entry

No broad fixed-array assignment expansion. Pure table constructors keep their existing checks. Initializers require a matching resolved module function and supported one-dimensional type.

## QUAL-381 | Automatic scalar re-entry and static locals

Static result storage, named forks, static nested block locals and broader four-state initialization remain separate issues. t_class_static_order has no identified stop sites.

## QUAL-382 | Explicit static function result identity

The distinct-site test disagrees with both Verilator and Icarus. Default lifetime, explicit return statements updating persistent storage, class and container results and static constant contexts need separate verification.

## QUAL-383 | Inventory U audit notes

Confirmed false-positive acceptance paths in Inventory U: t_alias_simple accepted at cycle 0 because NetAliasSyntax is silently skipped during C# elaboration; t_disable_empty accepted because DisableStatementSyntax is silently lowered to NullStmt. Procedural force/release, event trigger (->/->>), wait_order, assign/deassign and MinTypMaxExpressionSyntax (defaulting to 0) are likewise missing explicit lowering/diagnostics in the C# elaborator at 7c8fa269c13551145aac33fded67935dfad4c6d6.

## QUAL-384 | Force/release, MinTypMax and remaining limits

At frontend b0b3e2f6b28dfc8b19fc31625230370e108362f6 / QUAL-384, procedural force/release and MinTypMaxExpressionSyntax.Typ are lowered and assign/deassign, event trigger (->/->>), wait_order and malformed force reject honestly at elaboration. Unsupported dynamic-RHS slice/expression live forces (such as t_force_struct_partial) and four-state force/release now reject honestly at codegen rather than silently snapshotting or substituting two-state mode. NetAliasSyntax (blocking t_force_release_net and responsible for t_alias_simple's cycle-0 pass) and DisableStatementSyntax remain to be lowered in Intervals 224-225; general expression/slice live-force re-evaluation and four-state force remain open.

## QUAL-385 | Synchronous named forks/disables and open dynamic runtime limits

`DisableStatementSyntax` is now lowered to `OT::Disable` and synchronous `NamedFork`/`ForkStmt`, block-level automatic vs `static` lifetimes, dotted `block.var` resolution, and synchronous `disable <block|task>` control flow are supported. Asynchronous/delayed `fork`/`join_any`/`join_none` child lifetime cancellation, cross-process `disable`, `disable fork`, and unrolled automatic-task fork frames (the 8 retained controls in `cs501fork`) continue to reject honestly with `FORK_FRAME` / `DISABLE_TARGET` until the coroutine/`VDynScope` cancellation runtime in Interval 226. Full 308-probe `compiler_csharp_packed` execution is scheduled in `QUAL-386`.

## QUAL-386 | Priority B closure and remaining non-coroutine limits

Priority B forward signatures, named/empty/dynamic-default calls, live `NetAliasSyntax` union-find equivalence, `supply0`/`supply1` drivers, `$unit` `VpiUnit` package globals/aliases, `for` comma-type inheritance, `$isunbounded`/`[$:hi]`/`[lo:$]`/`[$:$]`, expression `->`/`<->`, IEEE 1800 §11.6.1 `ConstEval` context widths, and the full 311-probe `compiler_csharp_packed` suite are now qualified, closing the `t_alias_simple` cycle-0 false positive. Remaining open items from `cs502prib` (`-Wno-INSIDETRUE` adapter option on `t_inside_unbounded_both`, event-control `@(d iff enable)` on `t_iff`, and 4-state `1'bx` checks in 2-state mode on `t_math_arith`) plus asynchronous/delayed `fork`/`join_any`/`join_none`/`disable`/`VDynScope` coroutine runtime cancellation carry forward into Interval 226 (`QUAL-387`).

## QUAL-387 | Coroutine fork/disable closure and remaining limits

Two-state asynchronous `fork`/`join`/`join_any`/`join_none`, `disable <named_block|task>`, `disable fork`, `wait fork`, and `VDynScope` dynamic lifetimes are now supported via the opt-in C++20 coroutine runtime (`EmitOptions::enable_coroutines`). Four-state coroutine lowering (`--four-state`) remains honestly rejected with exit 4 (`unsupported statement fork_stmt`, never substituting two-state mode), and disabling sequential `always @(posedge ...)` blocks remains honestly rejected (`csharp_baddisable.sv`). In `cs503coro`, `t_disable_fork2` and `t_disable_fork3` still report `NO_FINISH` (host exit 3 after printing `*-* All Finished *-*`) because those upstream tests omit `$finish`. Priority C families, silent-drop audit fixes (`LowerEventExpr` `iff`, multi-item streaming concat, `ParseEventTriggerStatement`, `LowerStmtCore` diagnostics), and four-state operator parity carry forward into Interval 227 (`QUAL-388`).

## QUAL-388 | Inventory V remaining failure profile

Across Inventory V (`1,068` failures remaining): `640` `unsupported-failure` (CLI flags/standalone-driver contracts, including `t_timing_long` which now passes build 1 simulation `*-* All Finished *-*` before hitting build 2's `--no-timing -Wno-STMTDLY` contract), `171` `generate-failure` (down `-76` vs U, including 7 `t_force*` drivers that shifted `simulate-failure -> generate-failure` after closing unsafe snapshot/unpacked force paths), `129` `simulate-failure` (down `-16` vs U), `85` `elaborate-failure` (`+28` newly caught honest elaboration diagnostics minus `2` fixed), `24` `expectation-or-driver-failure`, `13` `driver-failure`, and `6` `native-failure` (`t_c_this`, `t_event_control_expr`, `t_math_cond_huge`, plus 3 newly exposed coroutine class emission defects: `t_clocking_iff_class`, `t_scheduling_7`, `t_timing_at_class`).

## QUAL-389 | Wave 227 open items and deferred full-suite re-runs

Wave 227 resolved the 3 coroutine class `native-failure`s (`t_scheduling_7`, `t_clocking_iff_class`, `t_timing_at_class`), deep ternary bracket exhaustion (`t_math_cond_huge`), event `iff` (`t_iff`, `t_assert_iff_clk`), `unique`/`unique0`/`priority` `if` checks (`t_uniqueif`, `t_uniqueif_else`), IEEE 1800 direct streaming (`t_stream`, `t_stream2`, `t_stream3`), wildcard/impure `inside` (`t_inside_wild`, `t_inside_impure_unsized`), and 4-state `**`/wildcard/`inside`/inline-assign parity. Unpacked `bit_q_t` queue streaming (`t_stream_bitqueue` -> `VFE_STREAM_SLICE`), negative `fails=test.vlt_all` driver behavior (`t_uniqueif_fail1..4`), full 316-probe `compiler_csharp_packed`, `velosim_reach.py`, and all remaining Inventory V failure clusters carry into Wave 228+ (tests deferred per user instruction).


## QUAL-459 | Waves 278–300 honest out-of-scope CLI/host buckets and IEEE-vs-Verilator divergences

### Out-of-scope CLI / host / PLI buckets (remain honestly rejected)
- Reporting/debug: the `--debug*` and `--dump*` options not listed under "Ignored tool-only options" below.
- Alternate backends/hosts: `--public`, `--protect-lib`, `.vlt` config files with any directive not listed below, custom C++/PLI hosts, and `compile-golden` expectations other than the two kinds described below.
- Fatal/semantic warning overrides: `-Werror-*`, `--Werror-*`, `-Wno-fatal`, `--Wno-fatal`, `-Wno-CONSTRAINTIGN`, `--Wno-CONSTRAINTIGN`.
- Verilator-internal extensions: `$c(...)` text that uses Verilator's own C++ model (see "Inline C++" below) and defining the `VERILATOR` preprocessor macro, except for drivers that compile their own DPI C sources. Those sources are already built with `-DVERILATOR`, so the SystemVerilog side must agree with them.

### DPI-C arguments (C# path)
Every IEEE 1800-2023 Annex H argument type is passed: C numbers, `chandle`, `string`, packed vectors of any width, fixed arrays with any number of dimensions, and open arrays. `--dpi-hdr` writes the matching C prototypes.
- An exported task returns `void`, as Verilator's does. IEEE gives it an `int` disable status. Imported tasks do return `int`.
- An open array accepts one dynamic dimension, which must be the outermost.
- After a context import that called an export, the nets settle before the calling `initial` block goes on (4.7 allows it). Calls from other processes, functions and class methods do not do this.
- `/*verilator sformat*/` on the last argument of a subroutine, `sformat -task -var` in a control file and `vfe-cs --format-argument task.argument` let that argument take a format and its values, as `$sformatf` does.
- An import declared in `$unit` runs in the scope `$unit`. With Verilator's product name set it runs in the scope of its caller, as in Verilator.

### Inline C++ (`$c`)
`$c`, `$c32` and the other `$c` forms work in two-state mode. After `this->`, the text may name a variable, port, task or function of the enclosing instance, and it reads, writes and calls the real object.
- Refused: any other `this->` name, `vlSymsp`, `vlSelf`, and `VL_` macros other than `VL_ASSIGN_W`. Text inside a C++ string literal is checked in the same way.

### Ignored tool-only options (C# path)
The adapter drops options that only tune, report on or debug Verilator, instead of rejecting the driver. `TOOL_FLAGS`, `TOOL_OPERANDS`, `TOOL_LEVELS` and `VLT_DIRECTIVES` in `velosim_backend.py` are the complete list. Each drop is recorded as `ignored_options` in the driver's `velosim.json`.
- An ignored option is not an implemented one. `--trace-fst` writes no FST file. Drivers that inspect such output still fail their own check.
- Options that can change simulation results are still rejected. `--converge-limit` is dropped for the designs in `SELF_WAKING` only.
- `always @* x = ~x` waits for itself, so under IEEE 1800-2023 9.2.2.2 and 9.4.2 nothing ever wakes it. Verilator repeats it until its limit and stops with an error. The adapter runs these designs (`SELF_WAKING`) to the time limit instead of comparing that error, and fails them if they print or finish.
- `--structs-packed` is ignored. It gives unpacked structures the packed layout Verilator used before 5.006, which code that is legal under IEEE 1800-2023 7.2 can't tell apart.
- `timing_off` and `timing_on` in a `.vlt` file are not ignored. The front end reads the file and drops the delays on those lines, as it does for `full_case` and `parallel_case` checks.
- A driver whose compile golden records illegal code passes only if the C# front end refuses the same source lines for the same reasons. `ILLEGAL_SOURCE` in `velosim_backend.py` pairs each front end error with Verilator's wording. An extra error, a missing one or an error that means "not supported" fails the driver.
- A compile golden that records only a Verilator limit (`%Error-UNSUPPORTED` or an internal error) is set aside when the driver writes `fails=test.vlt_all`, as upstream does for other simulators (approved by Jeff, 2026-12-23). The code is legal, so VeloSim must build it, and run it if the driver does. The driver's `velosim.json` records the golden as `verilator_limit_golden_sha256`. Many of these drivers never run a simulation, so a pass can mean only that the code builds. Drivers that write `fails=True` are still rejected.
- `VERILATOR_LIMIT` lists the plain errors with which Verilator refuses legal code. A golden with only the `UNOPTFLAT` warning is also set aside for `fails=test.vlt_all`, because that warning is about speed.
- A golden of `IMPLICITSTATIC`, `UNOPTFLAT`, `STMTDLY` or `ASSIGNDLY` warnings is compared with `vfe-cs --lint`, which finds the same faults on its own and fails like Verilator does. The other runs do not pass `--lint`. `UNOPTFLAT` looks only at continuous assignments and port connections, not at `always` blocks.
- Some drivers give their golden to Verilator alone. If the front end refuses such a source, the refusal must match that golden.
- Goldens for `NEEDTIMINGOPT` and `SYMRSVDWORD` are not matched. VeloSim needs no timing option and does not use HDL names as bare C++ names.
- When a run golden ends in `Aborting...`, the run must match that golden and exit with status 1, even though `test.vlt_all` is false here. A driver whose own golden records such a stop fails if that check never runs.

### Model reports (C# path)
`--stats` writes `<prefix>__stats.txt` and `--make json` writes `<prefix>.json`. `native/compiler/stats_report.hpp` lists every figure. A line has Verilator's name only when it counts the same thing in the generated VeloSim model. A figure of a pass that VeloSim does not have is left out, never written as zero, so drivers that look for it still fail.
- Shared figures: stored `$past` samples, `unique`/`priority` checks proven while compiling, and `#0`, constant and variable delays. The four-state backend leaves these out.
- Not reported, because they describe Verilator's own passes: `LiftExpr`, case tables and trees, `Combined CFuncs`, gate inlining, `SplitVar`, slice limits, loop unrolling, NBA schemes, `act` triggers, `Unknowns`, `Node count`, forced-select splitting and redundant conditions.
- Not produced, because they are files of Verilator's C++ back end: `*_classes.mk`, `*__pch.h`, `*___024root.h`, `*__Vclpkg__0.cpp`, constant-pool files and hierarchical block wrappers.
- `t_case_huge_noopt` only checks that a figure is absent. It passes since the report exists, which says nothing about case optimization.
- The adapter treats `--public` as `--public-flat-rw`. `t_math_real_public` also looks for a parameter in the header of Verilator's root class, so it is `not-applicable`.

### Drivers that only check Verilator's internals
`tools/M10Qualification/velosim_internals.py` lists the drivers whose only failing check is a figure of a Verilator pass, a count of its syntax tree nodes, or a C++ file or makefile that it writes, with a reason for each. The adapter sets aside only the messages listed there. The design must still build, run and match its golden, and every other check applies.
- Such a driver has the kind `not-applicable` and `driver_ok` false. It is never a pass. If its design breaks, it is a failure again.
- `summary.json` counts `passed`, `failed`, `skipped`, `not_applicable` and `intentional_difference`. They add up to 2,238.
- `t_embed1` and `t_hier_block_cmake` run Verilator's own makefiles and CMake package. `velosim_builds.py` leaves those commands out; the adapter builds and runs the design itself.
- `t_vpi_escape` compares a module name with the hashed one that only Verilator's C++ classes carry. `APPLICATION_NAMES` replaces that one expectation with the name in the source, and every other check of the application applies.

### Drivers that run in four-state mode
VeloSim runs the driver suite in two-state mode. `FOUR_STATE` in `tools/M10Qualification/velosim_backend.py` names the only seven exceptions: `t_tri_assigndly_nba`, `t_inside`, `t_math_div`, `t_math_signed5`, `t_math_signed5_timing`, `t_select_runtime_range` and `t_var_types`. Outside Verilator they check for X (for example `0/0` in 11.4.3), which two-state mode reads as 0. The adapter gives the reader `--four-state` for them and writes `"four_state": true` in `velosim.json`.
- In four-state mode a variable of a two-state type (`bit`, `byte`, `int` and structures or enumerations of them) stores 0 for X and Z (6.3.1). A packed structure with any four-state member keeps them (7.2.1).
- In four-state mode a comparison or `inside` with a real operand needs constants on both sides. Anything else is refused.

### Drivers that expect Verilator to refuse legal code
`tools/M10Qualification/velosim_differences.py` lists drivers that pass only when legal code is refused or warned about, which goes against VeloSim's rule to run legal code. The adapter builds the design normally instead. When it builds, and runs if it has a `$finish`, the kind is `intentional-difference` and `driver_ok` is false.
- Counted there now: `t_timing_unset2`, `t_timing_unset3`, `t_order_wireloop`, `t_force_readwrite_unsup`, `t_fourstate_fourstate_unsup`, `t_fourstate_fourstate_hier_unsup`, `t_disable_genfor_unsup`, `t_disable_within_task_unsup`, `t_property_s_eventually_unsup` and `t_timing_unset1`. The last two are only built: one ends while strong properties are open, which then fail (16.12.2), and the other waits for a value that nothing assigns until its own `$stop`.
- `t_property_unsup`: its assertions have no clock, which 16.16 does not allow, so VeloSim refuses them with `SVA_NO_CLOCK`. The nested property operators that Verilator refuses there run when a clock is given.
- Not listed: `t_force_complex_sel_unsup`, because IEEE 1800-2023 10.6.2 does not allow `force` on a variable bit-select.

### Drivers where Verilator departs from the standard
The same file lists more drivers. VeloSim builds and runs most of their designs, but they expect a result of Verilator's that IEEE 1800-2023 does not give or leaves open. They get the kind `intentional-difference` too.
- A design stops at its first failed check. The adapter therefore builds a copy (`past_stops` in the driver's folder) in which each `$stop` prints its line and goes on. The copy must finish and print exactly the lines in `OUTPUTS`.
- A driver with a golden file must differ from it in exactly the lines in `GOLDENS`, or in exactly the signal changes in `TRACES`.
- `t_unopt_converge_run_bad` and `t_unopt_converge_initial_run_bad` expect Verilator's iteration limit. They run to the time limit as described for `SELF_WAKING` above, and no longer count as passes.
- `t_infinite_recursion` contains illegal code: `pre_randomize` must be a void function (18.6.2). It counts only when that is the one message with which VeloSim refuses it (`REFUSALS`). The same holds for `t_config_rules`, whose configuration names two missing modules.
- Anything else is a failure. When a listed driver no longer fails, it counts as a pass.
- `REFUSALS` holds the exact message for a design that is illegal code: `t_interface_ar3`, `t_interface_modport_expr_array`, `t_constraint_global_cls_arr`, `t_randomize_inline_var_ctl_unsup_1`, `t_randsequence_svtests` and `t_property_unsup`. The refusal must also have the status of a refusal, so a crash never counts. The legal parts of these designs were built and run by hand.
- `MESSAGES` holds messages during elaboration that differ, and `TOPS` names the top module where the driver relies on a rule of Verilator's.
- `velosim_counts.py` holds the exact lines, counts and signal changes of the coverage drivers. A long waveform difference is kept as a digest.

### Messages during elaboration
`$info` and `$warning` outside procedures print their file, line, scope and text on the standard error stream of `vfe-cs` (20.11). A graph that is reused without elaboration prints nothing again.

### Coverage (C# path)
`--coverage`, `--coverage-line`, `-toggle`, `-expr`, `-user` and `-fsm` write a coverage file that Verilator's own tools can read. `velosim_coverage` does the work of `verilator_coverage`: annotate, merge, rank, report and write lcov files. Coverage control comments and the `.vlt` directives in `COVERAGE_DIRECTIVES` in `velosim_backend.py` are honored. Counts equal Verilator's except here:
- A plain `always_comb` or `always @*` counts once for each time VeloSim evaluates it. Verilator evaluates such a block a different number of times, so only zero against nonzero can be compared.
- Verilator counts some expression points in case arms that were not reached. VeloSim counts only what ran (`t_cover_fsm_two_proc_multi`).
- Verilator evaluates an operand with side effects, such as `$dist_uniform(seed, ...)`, again for its expression points. VeloSim evaluates it once (`t_cover_sys_line_expr`).
- State machines whose reset is a direct active-low signal are reported too. Verilator leaves them out.
- The expression points of a continuous assignment to a tristate net stay at 0. Its branch points count.
- `t_cover_line_expr_cc` expects `randomize()` to fail. `t_cover_fsm_sel_assign` depends on the order of two processes that race.
- `t_cover_line_cc` and `t_cover_line_cc_vlt`: Verilator counts no pass of `do ; while (0)`, which has one (12.7.5).
- `--trace-coverage` records the counters of line, expression and cover points in the waveform. `t_cover_line_trace` also expects names that Verilator makes up for its own variables, such as `get_arr__Vstatic__arr`.
- `t_cover_trace_always` expects one expression to count 3 times while the block around it counts once. VeloSim runs that block once and counts 1 for both.
- `t_fsm_register_wrapper_noinline` expects a reset that an `initial` block raises at time 0 to clock the register once more, but only in modules that Verilator did not inline. The same design inlined expects no such event, and VeloSim gives that result for both.

### Mixed blocking and nonblocking writes
In the two-state coroutine and cycle backends a blocking write keeps the bits that are already scheduled for the same variable. The four-state backend still loses the scheduled bits, as do two-state variables reached through a virtual interface.

Strings, class handles, events, class properties, records with such members, and whole dynamic arrays also wait for the NBA region in the two-state backends. The value and the destination are taken when the statement runs. These still take effect immediately:
- a bit or part select of a class property inside its own method, and an element of an array property
- an element of a queue, dynamic or associative array, which IEEE 1800-2023 6.21 does not allow as a nonblocking target
- a property assigned in a constructor
- all of the above in the four-state backend

### VPI programs (C# path)
A model built with `--vpi` describes its visible scopes, variables and parameters to `native/compiler/velosim_vpi_objects.hpp`, which implements the VPI routines. The adapter (`velosim_vpi.py`) compiles the driver's own C++ against it, with the driver's `main()` when it has one.
- The adapter asks for Verilator's product name and turns on `--unrounded-time-literals`. With the product name set, VeloSim also copies four Verilator behaviours: `vpi_get_value_array` and `vpi_put_value_array` count a descending range from its mirror image, some error messages name Verilator's internals (`vl_check_format`, `__VforceVal`), and a time unit of 10 s or 100 s reads back as 100 ms or 10 ms. Any other product name keeps the IEEE 1800-2023 behaviour.
- As in Verilator, only declarations made public can be found: by comment, by control file, or by `--public-flat-rw`, `--public-depth` or `--public-params`.
- `t_vpi_escape` is not applicable because of one check. It expects `vpiDefName` to be the shortened, hashed name that Verilator gives a long module name. VeloSim returns the name in the source.
- The four-state backend has no VPI objects. X and Z written through VPI become 0.
- Not visible: class objects, dynamic arrays, queues, associative arrays, events and interface handles.
- A whole unpacked struct has no value-change callback. A whole array has one, which reports the first element that changed.
- Forcing an element of an unpacked array through VPI is refused.
- A `tri` or wired net array whose elements are only used one at a time is seen by VPI as a vector, because the front end declares it as one to resolve its drivers.

### Custom C++ main programs (C# path)
A driver whose own C++ holds `main()` is linked against the model without the qualification host. With `--root-access` the reader also emits the names of Verilator's root class, so the program can use `rootp->t__DOT__x`, `t__DOT__x__VforceEn` and `t__DOT__x__VforceVal` for declarations made public or forceable.
- A write through such a name takes effect at the next `eval()`. VeloSim then evaluates all combinational logic again.
- Verilator's other generated classes are not there: per-module classes and `__Syms`.
- When the design forces a top-level input, VeloSim keeps the value that the program drives and shows it after `release`. A program that writes exactly the forced value again during the force goes unnoticed.
- A value written over the target of a continuous assignment stays until the assignment produces a different one.
- `--savable` adds `VerilatedSave` and `VerilatedRestore`. Only a model generated from the same source can read the file. A model with delays, suspended processes or class objects is refused when it is generated.
- A restored model has already run its `initial` blocks once in its constructor, so their output appears again. Verilator does not print it.

### UVM library (C# path)

- UVM 2017 1.0 compiles and runs, with and without the library's DPI code. It has been checked with
  the Verilator test suite's UVM programs and with a testbench that has a sequencer, a driver, a monitor
  on a virtual interface, a scoreboard, the configuration database, factory overrides and objections.
  Files that rely on macros from an earlier file need `vfe-cs --single-unit`.
- UVM 2020 3.1 compiles and runs too, with and without the DPI code, checked with the same programs and testbench.
- `python3 tools/M10Qualification/velosim_uvm.py` runs 18 checks: Verilator's hello test and seven testbenches (agent, registers,
  sequences, transaction-level ports, phases, data objects, coverage) on both libraries. These drivers aren't in the 2,238-driver
  inventory. Constraints on the fields of registers, `dist` with other constraints and `uvm_sequence_library` are covered.
- A character of a string inside a queue of an object (`h.names[0][1] = "x"`) can be read but not stored. That is refused.
- A `chandle` cannot be the index of an associative array yet, and a parameterized class cannot be declared
  inside another parameterized class. A method cannot return a fixed array of real numbers. All three are refused.
- A module parameter whose value comes from a constant of a class declared in the same module
  (`localparam int N = c::N`) is refused. Declare the class in a package.
- Common constraint shapes are drawn by code written for them. All others go to a general solver. It gives
  every solution the same probability when there are few candidate values or most of them fit. When only a few of very many
  values fit, it draws one variable after the other, and some solutions are then more likely than others.
  An element outside an array reads as zero in a constraint. A constraint that follows a null handle makes `randomize`
  return 0 with a warning.
  Not supported yet: values wider than 64 bits in a constraint, wildcards, random associative or
  multi-dimensional arrays, functions with random arguments, `disable soft`, a `default` item in `dist`, `randc`
  wider than 16 bits, and a power whose base and exponent are both random when the exponent has more than 8 bits.
- A constraint in a package class that cannot be solved yet stops the simulation when the object is
  randomized. A constraint outside a package, or one that the design itself draws, is refused at compile time.
- A default argument may use the formals before it, as `uvm_report` does. When the caller's value for such a
  formal calls a function or has side effects, the call is refused, because the value would be computed twice.
- `$size` of a dimension below the first is refused when that dimension can be resized. Select a row first.
- A queue of fixed rows of strings (`typedef string row[3:2]; typedef row list[$]`) cannot be stored
  whole in another queue. That is refused.
- Locals of a static function or task keep their values between calls (13.4.2). Two overlapping or recursive
  activations share a local only when it may be read before it is assigned, or is declared `static`; otherwise each
  activation has its own.

### IEEE 1800 vs. Verilator divergences preserved intentionally
- Time literals: IEEE 1800-2023 5.8 rounds `1.2345678us` to the time precision, and VeloSim does so by default. Verilator keeps every digit. `vfe-cs --unrounded-time-literals` does the same. The eight `t_time_vpi_*` drivers pass only with that option.
- `--timescale` and `--timescale-override` belong on both command lines, `vfe-cs` and `velosim_csharp_uhdm`: time literals become numbers in the front end. A reader option that disagrees with them stops with `VSIM_TIME_LITERAL_SCALE`.
- `t_string_byte`: a string literal shorter than the unpacked `byte` array it initializes is left-justified and zero-filled on the right (5.9); Verilator right-justifies it.
- `t_array_mda`: an out-of-range row of a two-state array reads 0 (7.4.5); Verilator reads row 0.
- `t_emit_constw`: the in-range bits of a partly out-of-range `data[i +: 8]` are kept (11.5.1); Verilator returns different ones.
- `t_param_avec`: an array assigned between `[0:7]` and `[7:0]` pairs elements left to right (7.6); Verilator pairs equal indices there.
- `t_stream_queue`: a 128-bit stream stored in a queue of 129-bit elements is left-justified and zero-filled on the right (11.4.14.3); Verilator right-justifies it. A stream over a queue, dynamic array or string has its full run-time width when it is printed, compared for equality or measured with `$bits`. Other operators read it at the width of their context, or 64 bits without one; 11.4.14 asks for a cast there.
- `t_interface_virtual_controlflow` and `t_interface_virtual_sched_act`: `always @(x)` does not run at time 0 without an event (9.4.2). Verilator prints one extra line there.
- `t_opt_expand_keep_widths`: `$monitor` prints once for a time step (21.2.3); Verilator's golden has the line twice.
- `t_constraint_global_cls_arr`: `>=` between a class handle and an integer is refused (8.4).
- `t_display_p_elab`: outside Verilator it expects `$sformatf(">%p<", Q)` of a queue to be the text `x`, a placeholder that no simulator prints.
- `t_randsequence_svtests`: outside Verilator it defines one production twice and uses productions `sub_a` and `sub_b` that do not exist. The source is refused.
- `t_param_type5`: the expected `$typename` text is Verilator's own spelling, not the one in 20.6.1.
- `t_math_shortreal`: `shortreal` has 32 bits (6.12). Verilator documents that it reads `shortreal` as `real`. `vfe-cs --shortreal-as-real` does the same, and the test adapter passes it. The default keeps 32 bits.
- `t_typename`: 6.6 and 20.6.1 leave the spelling of enum and class names to the tool; the golden has Verilator's.
- `t_to_string_emitted`: the golden prints a class that adds no property of its own as `'{derived4_a:'h0, }`. VeloSim leaves out the comma after the last member, as 21.2.1.7 shows it. The driver also counts Verilator's `to_string()` functions.
- `t_split_var_0`, `t_split_var_2_trace`: both read element 1 of an array declared `[-1:0]`. That index is out of range and gives X (7.4.5), or 0 in two-state mode; Verilator returns a neighbouring element.
- `t_param_in_func`, `t_param_in_func_noinline`: `4'(8)` of a signed constant is -8 (6.24.1), so the index is out of range; Verilator reads element 8.
- `t_select_plus.v:65`: IEEE 1800 §11.5.1 partial out-of-bounds write yields `80'h0f` (Verilator produces `80'h0e`).
- `t_queue_slice.v:131`: IEEE 1800-2023 §7.10.1 defines `int qi[$:5]` as max index `5` = **6** elements (`VsimBoundedQueue<..., 6>`), whereas Verilator truncates to size `5`.
- `t_multidriven_simple`: reads the output of combinational logic right after changing its input, with no delay in between. IEEE 1800-2023 4.7 allows either value there. By default the reader sees the old one, as in most simulators. Verilator inlines the logic and sees the new one; `velosim_csharp_uhdm --settle-reads`, which the test adapter passes, does the same for `initial` processes in the single-threaded two-state backends.
- `t_tri_struct_packed`: a child driving one struct member through an `inout` port must reach the parent. Verilator records its own failure to do so (its issue 4925) as the expected `$stop`. `VERILATOR_BUG_GOLDENS` in `velosim_backend.py` lists such drivers. They pass only when the design's own checks hold and it finishes.
- `t_tri_assigndly_nba`: two `always` blocks assign one variable, and Verilator resolves those assignments like the drivers of a net. Under §10.4.2 the last nonblocking update wins.
- `t_assert_unique_case`: `unique`, `unique0` and `priority` violations are reported once per time step, after the logic settles (12.4.2.1), so its lines come out in a different order than Verilator's.
- `t_force_release`: a released variable keeps the forced value until its next assignment (10.6.2). Verilator restores the old value, and prints the same `%Error` that the driver's empty `stop` macro hides.
- `t_assign_dff`: at cycle 5 two processes on the same clock edge race, one writing and one reading. Both orders are legal (4.7).
- Assertion counts. VeloSim counts one result for each attempt and agrees with the Questa counts written in these drivers:
  - `t_prop_followed_by` (28, Verilator 29), `t_property_accept_reject_on` (14, Verilator 28), `t_sequence_sexpr_throughout` (`count_fail5` 36, Verilator 25).
  - `t_assert_nonconsec_rep`: an antecedent such as `a[=2]` can match many times, but the attempt fails once (29, 32 and 29, as in Questa). Verilator has 34, 27 and 25.
  - `t_sequence_within`: every count equals Questa's. Verilator differs from Questa in seven. The driver itself reports `NO_FINISH`: `VERILATOR` is not defined, so its `wrap` module becomes the top and the host has no `clk` to drive.
  - `t_property_until_implication`: 8 failures by an independent evaluation of the sampled values, Verilator 7.
  - `t_assert_pre`: the pass action of a negated property runs too, giving 9 passes. Verilator leaves those out.

### Assertion control and `disable iff`
- `$assertcontrol` and its named tasks apply every control type, assertion type and directive type. Levels and scope arguments are ignored: the whole model is controlled. The pass and fail controls do not reach `s_eventually` and `until` properties. `s_eventually` takes one Boolean expression, with constant cycle delays in front of it, and no longer sequence.
- An implication whose left side never matches succeeds, and its pass action runs unless `$assertvacuousoff` is called (IEEE 1800-2023 16.14.8, 20.11). Verilator does the same, but `$assertvacuousoff` has no effect there on an implication between plain Booleans. A cover directive counts matches of the left side only.
- A true `accept_on` or `reject_on` condition decides the property whatever is inside, also `not` or an implication without a match (16.12.14). Verilator fails `accept_on (c) not p` when `c` is true.
- `disable iff` reads the current values after the nonblocking updates of a clock tick, and again whenever the logic settles (IEEE 1800-2023 16.12). `$sampled` in the condition keeps the value from before the time step. Verilator reads the condition before the nonblocking updates; `velosim_csharp_uhdm --early-disable-iff` does the same. The two differ only when the condition changes at the clock edge itself. `EARLY_DISABLE` in `velosim_backend.py` names the drivers that need the option: `t_assert_cover`, `t_assert_cover_off` and `t_sequence_intersect_varlen`.
- With several worker threads, `disable iff` is read only when the logic has settled.
- Property operators may be nested in each other (`implies`, `iff`, `not`, `and`, `or`, `nexttime`, `until`, `eventually`, `always`, `if`, implications, and sequences of constant delays and repetitions) in `assert` and `assume`. Refused inside such a nest: four-state mode, `cover`, assertion control tasks, sampled value functions with a history, a second clock, `disable iff` in the middle, local variables, `case`, `accept_on` and `reject_on`, and the sequence operators `[->`, `[=`, `throughout`, `within` and `intersect`.
- Properties that are not nested keep the older evaluation: strong operators that are still open when the simulation ends are not always reported (`s_always`, `s_nexttime`, `#=#`, `strong`), and `always p` counts once per clock tick.
- Assertions are still evaluated in the time step in which `$finish` is called.
- An assertion on a clock that the design makes (a divided or gated clock, or a variable) looks at the clock after each round of updates of a time step, and takes its values from the start of the step (IEEE 1800-2017 16.5.1, probe `lateclocks`). Its signals are copied at the start of each evaluation. Memories, and signals that a function reads, are not copied: they have their present values. With several worker threads the clock is looked at once, after all updates.
- In an action block `$sampled(x)` is the value before the clock edge, and `x` alone the value after it. Verilator prints the value before the edge for both.
- `$past`, `$rose`, `$fell`, `$stable` and `$changed` in an action block sample at the clock of the assertion (16.9.3, probe `actionblocks`). Variables declared there are static unless they are `automatic`, so an initial value applies once.

### Constructs that used to be ignored silently (C# path)
- `bind` with a list of instances reaches only those (probe `bindlist`). A name in the list is a path from the top, or from the module that holds the directive. A name without an instance is an error, VFE_BIND.
- `$global_clock` is the event of the `global clocking` in the module around it or in the nearest instance above (probe `globalclock`). Without one it is an error, VFE_GLOBAL_CLOCK, as in Verilator, unless some port carries the `(* gclk *)` attribute of formal tools. `$past_gclk`, `$rose_gclk`, `$fell_gclk`, `$stable_gclk` and `$changed_gclk` sample at the global clock. Those that look ahead (`$future_gclk` and its relatives) need an assertion on the global clock itself.
- A net of a user-defined net type (`nettype`) has the type's data type, and its resolution function gets the drivers as an array (probe `nettypes`). Verilator refuses net types. With a resolution function, these are refused with VFE_NETTYPE: output and inout ports of the type, arrays, nets in interfaces and generate blocks, and drivers that are instances, gates, delayed or partial assignments, or in generate blocks.
- `trireg` is refused, because a net cannot keep its charge. Verilator refuses it too.
- Path delays and timing checks in `specify` blocks and `$sdf_annotate` do nothing. The front end warns once for each of the three, `VFE_IGNORED`. Verilator warns for each use (SPECIFYIGN). The delayed signals of `$setuphold` and `$recrem` do work.
- Before the first clock tick `$past`, `$rose`, `$fell`, `$stable` and `$changed` see the values that variables get in their declarations (IEEE 1800-2023 16.9.3, probe `pastinitial`). Verilator starts from 0. An expression with a net, a call, or a variable that starts as X still starts from 0.
- The stochastic queue tasks (`$q_initialize`, `$q_add` and so on) are refused. They used to return 0 and do nothing.

### Forms that Verilator's `vlt` drivers use (C# path)
- Functions, tasks, variables, parameters, named blocks and interfaces through `$root` (probe `rootnames`). Before, calls were refused.
- An element of a variable with several dimensions in an instance that comes later in the source, or in another top module, is found when all instances are known (probe `lateinstance`). Before, it silently read 0. A `foreach` over several dimensions of a variable in another instance is refused.
- A macro from the command line (`+define+`, `-D`) wins over a `` `define`` in the source, with a warning (`override-macro`) if the text differs. `` `undef`` removes it, `` `undefineall`` doesn't. Verilator does the same; the standard says nothing about it.
- `"""` strings are accepted unless `--std` or `--language` names a standard before IEEE 1800-2023. Two adjacent quotes and a third have no other legal reading. A backslash before a line break inside one keeps the line break, as in Verilator.
- Directives of other tools, such as `` `suppress_faults``, `` `uselib`` and `` `protect``, are skipped. An unknown name is still an error.
- Specify parameters are local parameters of their module, at its level and in `specify` blocks (probe `specparams`). For a pair of pulse limits, `PATHPULSE$`, the value is the first. SDF annotation can't change them.
- A force may follow a net, also a forced one (probe `forcechain`). When a release and another release or read follow each other without a wait in between, forces that follow the released signal keep their value until the process waits.
- A delay in an `always_ff` is accepted, although IEEE 1800-2023 9.2.2.4 forbids it (probe `delayedges`). Verilator accepts it too.
- `--protect-ids` covers classes, methods, delays and attributes. Built-in method names, keywords, DPI names and text stay readable; member names in `%p` output are the hidden ones, as in Verilator. A design with `%m` in a text, or with `$c` code that names signals, is refused with this option.

### Covergroups (C# path)
A covergroup of a module, interface, program, package or class counts its bins (IEEE 1800-2023 clause 19). `get_inst_coverage()`, `get_coverage()`, `start()`, `stop()`, `sample()` with arguments, clocking events, `iff`, crosses, automatic, array, `with`, `wildcard`, `ignore_bins`, `illegal_bins`, `default` and transition bins with repetitions work, also in classes and generate blocks.
- An object with a covergroup is kept until the simulation ends, because `get_coverage()` adds up every instance.
- The generated classes keep a counter for a value that did not change and read the bin of a value of up to eight bits from a table, so a sample of an unchanged coverpoint or cross costs one comparison. `tests/native/csharp_covergroupcounts.sv` pins the counts.
- `$past(value, ticks, enable)` counts the ticks at which the enable is true. With a clocking event of its own, `$past`, `$rose`, `$fell`, `$stable` and `$changed` take their samples at that event (probe `sampledclocks`). Such a call is refused with VFE_SAMPLED_CLOCK when it uses a variable of the block around it or stands outside a module, interface or program.
- A cross can name a variable, which gets a coverpoint of its own that counts in the group like any other. Its bins can use `binsof`, `intersect`, `with` and `matches`. A combination that no bin of the cross holds keeps an automatic bin, unless `option.cross_retain_auto_bins` is 0.
- Not counted yet: covergroup `extends`, sampling by the start or end of a block, cross bins given by a set of values or naming one bin of an array, and coverpoints wider than 64 bits. The front end warns with `VFE_COVERGROUP_NOT_COUNTED` or `VFE_COVERPOINT_NOT_COUNTED` and the reason, and the coverage reads 0.
- `t_covergroup_trans`: `1 [->2]` needs two occurrences (19.5.2); Verilator takes one.
- `$get_coverage()` and the coverage file do not contain covergroups.

### Procedural checks, `force` and `assign`
- After `release` of a net or variable the logic that depends on it runs at once, before the next statement of the same block. The order is free (4.7). Verilator runs it when the block waits.
- A `force` or procedural `assign` follows its expression. A blocking write in the same step reaches the target before the next statement; a source changed by a continuous assignment reaches it when the logic settles.
- A real forced onto an integer is rounded (6.12.2).
- Not supported: a force of a concatenation from a variable, and a force whose expression reads a local variable or a net. These are refused.
- Messages in a combinational process are printed once for each change of the values it reads. A combinational block that triggers an event, or calls a task that does so or prints, runs once for each such change. The four-state backend still does both on each evaluation.
- Any process may `disable` a named block of an `initial` process that is waiting.
- `full_case` and `parallel_case` work as comments and in a `.vlt` file, as do `timing_off` and `timing_on`. Other directives in a `.vlt` file are refused.

- `t_timing_osc`: `a <= #d b` takes the value of `b` when the statement runs (9.4.5); the expected output takes it when the delay ends.
- `a <= #d b` in clocked blocks (tests/native/csharp_latestores.sv; Verilator 5.050 differs in each case, without a warning): the value and the place are fixed when the statement runs (9.4.5, 10.4.2). Verilator overwrites a value that still waits when the delay is longer than the time between two edges, or when a loop runs the same statement again. It also stores past the end of a small array into an element at the front, where 7.4.5 has no effect. Its model never finishes with `always @* a <= #1 b;`.
- `t_display`, `t_display_noopt`: `\r` is not an escape sequence and a backslash before a line break in a string joins the lines (5.9), and each null argument prints a space (21.2.1). The expected output differs in all three.
- `t_gen_upscope`, `t_genfor_signed`: only the order of `initial` processes in different instances differs, which 4.7 leaves open.
- `t_config_rules`: a configuration names the modules `m42alt` and `m43alt`, which the test never declares, so VeloSim refuses it (33.4.1.5). The other rules work: one source file may be compiled into several libraries.
- `t_infinite_recursion`: declares `pre_randomize` as a task; 18.6.2 makes it a void function.
- `t_unopt_converge_run_bad`, `t_unopt_converge_initial_run_bad`: expect Verilator's own iteration limit to stop code that settles by itself.

### Waveforms
- The root scope takes the name the host gives the model's constructor. An empty name, as in a generated main program, adds no scope.
- `$dumpvars` accepts depth 0 with the top module or with one instance or generate block below the calling scope. Other depths and several scopes are rejected.
- Arrays of up to 32 elements are recorded element by element. Larger ones are left out.

### High impedance in the two-state backend
`cpp_codegen_nets.inc` resolves every net that has a pull, a strength, a wired type or a driver that can release it. A net with bits that can float has a second signal, `<net>__en`, holding a one for each driven bit. `===`, `!==` and exact `case` read it; other operators see a floating bit as zero.
- As in Verilator, comparing a top-level input with a `z` literal adds a public `<port>__en` member. It starts at zero, so a host that drives the pin must set it.
- Not tracked: `z` read through a virtual interface, elements of unpacked net arrays that are also used whole or sliced, `z` stored by a procedural assignment, `casez` with a floating selector, and `%b` or `%h` output, which print a zero.
- An unpacked array of `tri`, `wand`, `wor` or similar nets is stored as a vector when its module only selects single elements. Drivers then resolve per element, and VPI and traces show one vector.
- A subroutine that an interface declares `extern`, or that a modport exports with its full prototype, runs the body given in the exporting module. `extern forkjoin` is refused.
- `force` and `release` with a variable index in the target are refused (IEEE 1800-2023 10.6.2), as in Verilator. Constant selects of a variable are accepted, which is an extension in both.
- A net that also has a delayed driver keeps the older per-item lowering.

### Timing and suspension
- Two-state models whose delays do not fit the static calendar are generated again with every process as a coroutine. Results are the same but such models run slower. Four-state models and `--no-timing` have no fallback.
- `$finish` ends its own process. Processes already resumed at that time, nonblocking updates and combinational logic still complete the step. No waiting process, forked child or later time starts. This follows Verilator. IEEE 1800-2023 does not define the order.
- A value-change process such as `always @(x)` runs once at time zero, as in Verilator. IEEE 1800-2023 9.4.2 requires a change first. This reverses the earlier divergence recorded for `t_interface_virtual_sched_nba` and `t_interface_virtual_timing`, which now pass. `t_timing_intra_assign` depends on it.
- A function may start a class task that consumes time. The task runs up to its first wait and continues as its own process. Tasks with output or reference arguments are rejected.
- With `--no-timing`, a mailbox or semaphore is accepted only when nothing in the design can wait on it.
- An element of a packed array, or of an array inside a structure, can't be selected through a virtual interface (`vif.w[1]`, `vif.k.y[3]`). That is refused.
- A nonblocking store to part of an element of a queue or dynamic array of structures with strings or handles (`q[1].v[3:0] <= x`) is refused.

### Deferred verification
All Waves 278–300 (`INTERVAL-273..295` / `QUAL-437..459`) are compile-verified only per user direction (`dotnet build -c Release --no-restore`, `build452` Clang Release, `py_compile`). Unit test suites, fuzzing, CTests, Python contracts, and the full 2,238-driver Inventory Y campaign remain deferred until requested.

## SystemC modules

`velosim_csharp_uhdm --systemc <class> <file>` writes an `sc_module` around the generated model, with
`--pins-bv`, `--pins-sc-uint`, `--pins-sc-uint-bool`, `--pins-sc-biguint` and `--pins-uint8` as in Verilator.
`native/compiler/velosim_systemc.hpp` is its runtime; it needs SystemC 2.3.1 or newer, found by the qualification
adapter through `SYSTEMC_INCLUDE` and `SYSTEMC_LIBDIR` or in `/usr`. Without the library SystemC drivers stay unsupported.

- The design starts with the simulation. Before `sc_start()` nothing runs, and `trace()` is an error.
- Unlike Verilator's module, an input change is seen while a delay is pending.
- `t_opt_slice` and `t_opt_slice_no` build, and count as not applicable: they look for a figure of Verilator's slice pass.
- `--coverage-line`, `--coverage-toggle` and `--coverage-user` work. The other coverage options are refused with `--sc`.
- Ports without a pin type stop generation with `VSIM_SYSTEMC_PORT`: strings, classes, interfaces, unpacked structures,
  queues and escaped names. `--pins-inout-enables`, FST and SAIF output, saved models and `velosim_cc --sc` are missing.
- `%m` starts with `top` whatever the module instance is called, unless the model is generated with `--vpi`.
- Tested on Linux with SystemC 2.3.4 only.

## Edges at time 0, and random numbers

- When logic makes a signal 1 at time 0, `@(posedge signal)` sees the edge, so an asynchronous reset that is high from the
  start resets its registers. IEEE 1800-2023 allows both, because the logic races with the processes that start. Verilator
  counts the edge with `-O0`, and with optimizations unless it folds the logic into the event. A register declared as 1 has
  no edge (6.8), and neither has what only copies or inverts one of these or a pin.
  XuanTie-E902 and E906 show it in `tb.x_uart_mnt.sout_flop`: its clock is `div_counter >= N ? 0 : 1`, which is 1 as soon
  as the logic has run, so the register takes `sout` at time 0. Verilator gives 1 with `-O0` and 0 with `-O3`. The reset
  clears the register in both. HummingbirdV2-E203 differs from optimized Verilator in 815 values, from
  `tb_top.u_e203_soc_top.io_pads_qspi0_cs_0_o_oval` at time 0 on, and in none from Verilator with `-O0` (2,000 cycles).
- A net driven by a constant 1 (`assign tck = 1'b1;`) has its value before the first process runs, so `@(posedge tck)` sees
  no edge. IEEE 1800-2023 would let the change from x to 1 count, in a race with the processes that start. Verilator counts
  it or not depending on what it inlines: with `-fno-inline` it gives VeloSim's result. RTLMeter's XiangShan has one such
  register, `dmiBypass.bar.bypass_reg`. It has no effect there.
- The initial blocks of one module instance draw different random numbers, and all instances of the module the same ones
  (18.14.1). Verilator draws all of them from one sequence.
- `+verilator+seed+N` changes all random numbers: those of `$urandom`, `$random`, `randomize()` and unset variables. Without
  it, each run draws the same ones. `$get_initial_random_seed` returns N, or 0 without the option.

## Event lists that don't name everything the block reads

- `always @(a) b = x;` runs when `a` changes and at no other time (IEEE 1800-2023 9.4.2). A list counts as complete, and the
  block as ordinary combinational logic, if it names every signal that the block reads before writing it. Parts with constant
  bounds that cover a vector together count as the whole vector.
- Verilator runs some of these blocks more often: `@(s.f)` also when another field of `s` changes, and `@(v[0:3] or v[5:7])`
  also when `v[4]` changes.

## The order in which functions are called

- An assignment computes its right side before it determines the target (IEEE 1800-2023 4.9.3): `m[i] = f()` stores at the
  new `i` if `f` changes `i`. Nonblocking assignments do the same.
- The standard leaves the order inside an expression open (11.3.5). VeloSim calls functions from left to right, also in
  concatenations, packed structure patterns (in the order of the members) and `$display` arguments (probe `callorder`).
  Only a concatenation made of nothing but `$random` calls draws its numbers from right to left (probe `stream`).
- Verilator differs in cases where any order is legal. It calls the functions of a queue pattern `{f(1), f(2)}` from right to
  left, calls those of `a <-> b` twice, and in `i + f()` it reads `i` after the call.

## Clocking blocks

- The clocking event marks its block. In the Observed region, after the nonblocking updates, the block takes its samples and
  then wakes the processes that wait for the block or for one of its inputs. Its outputs change after that (14.13, 14.16;
  probes `clockingsteps` and `vifclocking`). All of it happens again if the event occurs twice in one time step.
- Without timing (`--no-timing`) a drive is an ordinary nonblocking assignment, so it comes before the Observed region.
- Not supported, and refused: `input negedge` and other edge skews, class members and events as clocking inputs, and driving
  selected bits of an input or output through a virtual interface (`v.cb.p[3:0] <= 1`).
- `t_clocking_sched`, `t_clocking_sched_timing` and `t_clocking_sched_timing_forkproc`, which the campaign doesn't select,
  give other texts than Verilator for two reasons. Verilator starts with an event for each variable that a block waits for,
  in an order of its own, and these designs toggle their clock on it; the standard has no such event for a variable with an
  initial value (9.4.2), and VeloSim starts these blocks once too, in another order. And a `$strobe` that is called twice in
  one time step prints twice in VeloSim (21.2.2), once in Verilator. From the first event after time 0 on, a copy without
  the events at time 0 and without `$strobe` prints the same lines in both, apart from the order in which the processes of
  one region run.

## Constants with x and z digits

- Parameters, generate conditions, overrides and constant functions follow the rules of IEEE 1800-2023 11.4 for x and z.
  The variables of a constant function start as x, or as 0 if their type has two states. `tools/RewriteProofs/prove.py
  --four-state --constants` checks this with random expressions and functions.
- Two cases are refused with an error, not given a wrong value: a parameter that is an unpacked array and has elements with
  x or z digits (`localparam logic [7:0] P [2] = '{8'h1x, 8'h22}`), and a comparison of a real number with a value that has
  such digits (`2.5 < 4'b1x0x`).
- Only a structure whose members are all of two-state types starts as 0. In others each bit starts as x, and a two-state
  member gives 0 for x when it is read (7.2.1).
- An unsigned index that wraps around, such as `32'd0 - 1`, is far outside of the variable in a constant function, as the
  standard says. In a running model it counts as -1, so `v[i - 6 +: 8]` with an unsigned `i` of 4 gives the bits from 0 on.
  Icarus Verilog does the same.
- `%p` prints a fixed array from its lowest index, also one declared from high to low, as Verilator does. Inside a structure it starts
  with the left bound (7.4, 21.2.1.7).
- The solver for random constraints refuses products and quotients of random variables over 128 bits.
