# M10 compiler decisions

The VeloSim CLI and native compiler tests request checked_multidim_indices
from the C++ frontend. Older consumers retain arithmetic flattening.
A synthetic unbound FuncCall named `$vfe$checked_index` carries a sequence
of coordinate, signed low and extent triples. Two-state as_i64 and
four-state idx4 share flat_index. Each coordinate is evaluated once.
Use unsigned subtraction to check distance from the low bound before
accepting the linear address. Invalid reads and writes use the existing
mode-specific array helpers. Validate each literal axis before folding.
A bad literal cannot short-circuit the evaluation of a later function call.
The lowering assumes valid positive extents with representable total size.

Indexed assignment patterns resolve keys against the outer declaration.
A packed target sizes each element before concatenation. For fixed arrays
nonliteral elements are evaluated into a temporary before replacement.
Direct constant stores retain the existing fast path.

Register the class owner before interpreting function lifetime.
Bind an explicit static scalar inside an automatic module function
to model storage and its initialization list. Keep automatic arrays
in function or block scope, with initializer calls inside the block.
Use std::array snapshots for matching fixed bounds. Validate shape
before emission. An opposite direction requires element reordering
and remains unsupported.

Map declarations and function results share a key domain. Return
the whole map by value to retain missing-key defaults. Wildcard
presentation converts packed keys only when formatting in compatibility
mode. Stage concatenation into separate storage and splice references
before replacing the destination. An unmodeled statement effect prevents
constant evaluation. Retain the call for runtime or an explicit rejection.

The direct path is syntax → frontend elaboration → in-memory UHDM → Gen or
Gen4 → embedded C++ headers → host. Keep scalar native two-state operations on
the performance path. Benchmark them against single-threaded Verilator with the
same stimuli and outputs. Gen4 carries value and unknown planes independently.
Its goal is complete four-state semantics even where a two-state optimization
would be faster. A mode change requires an explicit new contract.

## Resolution and execution

Retain the existing resolution facade. Move the remaining hierarchical, class
and select walkers to a single typed result in stages. Track declared type,
signedness, packed and unpacked ranges, width, state domain, source location,
constantness, storage identity, indexes and read/write conversions. Member
identity must survive lowering to a slice. Test signed reads, writes, calls and
`$bits` together before removing fallback walkers. Reserve a typed process IR
for suspension points, sampled assignment operands and region transitions.

Startup termination unwinds through task and class calls to the initial-process
boundary. Host finalization executes registered final blocks once. This handles
the tested startup paths. It does not implement a general timed scheduler.
The CLI enables executable timing. The structural two-state API requires
`require_executable_timing=true` for equivalent checks.

For straight-line two-state startup, the compiler sorts statements by
precision tick and inactive iteration once. Integer delays use checked
decimal scaling. Zero delays increment the iteration. A generated switch
and deadline array resume the model through eventsPending and nextTimeSlot.
A host skipping a deadline aborts. This needs no heap or dynamic allocation.
The compiler discovers timed models before its final emission pass, so
untimed models need no pending-bit tracking. In timed models a mask per
integral NBA target records scheduled bits. At commit those bits override
the last blocking value. The slot resets pending masks on entry.

For timed force, discovery records source and target signal IDs. Emission
uses their final storage paths after NBA partitioning. Each affected
target stores its active source ID. A constant or release disconnects the
binding. During settling the model updates both the forced value and visible
storage before continuous logic runs. A released variable retains its value.
Net release reevaluates static and continuous drivers. Chained bindings and
computed expressions require further dependency analysis.

## Review of procedural-types-arrays

The separate checkout at 4f66e4499efa1643c2d183c206b5192065db5338 shares
dcb1ede2abfe2073a7b40aebc270892cf16f093c with r56. There are 172 unique
commits on its side and 122 on r56. Its tracking branch accounts for a
different comparison (161 ahead). Its index contained 15 changed files,
the worktree 41 unstaged changes and 281 untracked files. All were preserved.
The other two discovered Windows development checkouts at 914ec45 and
6922a0a were clean. Neither supplied a later M10 revision.

The old compiler emits timed process frames from managed typed RTL. It adds
fixed and dynamic storage, VPI work, packed numeric kernels and benchmarks.
There were no direct compiler changes in the old delta. A read-only trial
using `git merge-tree --write-tree --name-only 6465c04 4f66e44` found 15
conflicting paths, including public VPI, external-model interfaces, SDK pins,
lockfiles and tests. The 645-file committed delta would also omit substantial
uncommitted emitter work. Keep the old checkout intact. No wholesale merge.

I compiled the archived native scheduler and its directed test using Clang 19
with C++20, -O3, loop and SLP vectorization, and pthread. The unconfigured
run failed at the 17-memory rejection on line 206. Its current default permits
4096 memories. The original binary passed using the old CMake test environment
`VELOSIM_MAX_MEMORIES=16 VELOSIM_MAX_MEMORY_DEPTH=256 VELOSIM_MAX_SCHEDULER_STEPS=20000`.
These are scoped HDL test parameters. Evaluate a separate adapter for
`HdlScheduler` before writing a scheduler. The old header depends on runtime,
memory, task and generated-state libraries absent from the direct model.
Check two-plane preservation, sampled NBA addresses, time units, host wakeups
and rollback with real generated models before importing these dependencies.

## Randomization

Calls to the unimplemented built-ins now produce unsupported diagnostics.
Preserve rand qualifiers, callbacks, inheritance, disabled fields and constraint
ASTs before choosing a solver. Native uniform draws and bounded range sampling
should avoid solver startup. For complex fixed-width constraints evaluate the
[Z3 C++ API](https://github.com/Z3Prover/z3) behind an optional interface.
Separate satisfiability, randomized selection and distribution requirements.
Check solutions with an independent evaluator before committing fields.
No solver has been selected or linked. Later proof candidates include scalar
conditional merge, truncation/sign extension and packed-index bounds.

## HeapForge evaluation

[HeapForge](https://github.com/jeffadickson/HeapForge/tree/fdfd52f71e06c53f6a4126b0054e4e102162e7aa)
0.1.0-dev is an MIT-licensed C++17 header with stable ties, checked mutable
handles and fixed capacity. Its Rust and .NET implementations are separate.
The C++ queue is noncopyable and has an external owner domain. An adapter
would need to handle full queues explicitly and preserve handle validity
across rollback. Updates retain insertion order. HDL rescheduling that
requires fresh order must instead erase and reinsert.

The optional [trial](../tools/M10Qualification/calendar_trial.cpp) compared
one wave of 4096 wakeups. Every third ID was either cancelled or rescheduled,
leaving 3413 events. Each extraction trace matched an ordered map keyed by
deadline and original ordinal. Capacity exhaustion and stale handles were
checked. Seed 530053, Clang 19.1.1, 31 trials, median microseconds.

| Distinct starting ticks | Per-event map | HeapForge | Timestamp buckets |
|---:|---:|---:|---:|
| 1 | 1047.61 | 509.61 | 61.90 |
| 64 | 1150.32 | 698.31 | 161.80 |
| 4096 | 1224.62 | 536.31 | 1207.62 |

The heap alone occupied 229424 bytes plus separate handles. The bucket trial
uses monotonic update order and lazy cancellation. It is a synthetic analogue
of the older scheduler's timestamp map. Static deadlines and the topological
ready queue require no handle updates.
Keep the untimed two-state path independent. For both timed modes, prototype
HeapForge for sparse future deadlines and retain per-region queues for work
at the current tick. Measure a hybrid on actual traces before adoption.
No production dependency or timing capability follows from this experiment.

```bash
test -d ../HeapForge/cpp/include && test -d tools/M10Qualification || exit 2
work=$(mktemp -d /tmp/calendar.XXXXXXXX)
clang++-19 -std=c++20 -Wall -Wextra -Werror -O3 -fvectorize -fslp-vectorize \
  -I../HeapForge/cpp/include tools/M10Qualification/calendar_trial.cpp -o "$work/trial"
timeout 30 "$work/trial"
```

### Class handle storage

The emitter now routes direct assignments, method/function/task copy-out
and checked casts through class_store. Index expressions on a destination
must identify storage. A read returns a shared handle by value, which cannot
serve as the destination. Keep the scope of the actual when computing the
index and the scope of the source when resolving a constructor. Materialize
the converted handle before storing to preserve the old value on failed
casts. A later typed lvalue layer should replace this C++ string boundary.

## Explicit constructor targets

VSIM-M10-QUAL-018 separates the allocated type from the destination handle.
Both new and a simple unique Class::new use construct_class, which checks
the concrete base chain and reads each omitted literal from IoDecl.Expr.
A flat name collision fails closed. A future resolved class identity should
replace the name scan. Avoid looking up declaration defaults in caller scope.

## Interface views and ownership

VSIM-M10-QUAL-019 consumes the C++ frontend's vfe.interface_class scope
attribute and direct Class_typespecs links. Cls keeps concrete storage
inheritance separate from its interface edges. Compute transitive
membership once with a visited set. Validate signatures before integer
widths are erased to C++ types. Emit interfaces as pure virtual methods
and use public virtual bases to share a parent across a diamond.
Only the root concrete class supplies enable_shared_from_this. A view
therefore shares storage and lifetime with the concrete object, including
a this expression passed during field initialization. Re-elaborate old
graphs to obtain the new type links.

## Ordered associative traversal

VSIM-M10-QUAL-020 uses the existing std::map representation. first and
last use the endpoints. next uses upper_bound, while prev steps back
from lower_bound after checking begin. All traversals bind the container
once as a const reference. The failure path returns before writeback.
Integer cursor updates use emit_store. String variables receive the
selected key directly. VFE-M10-INDEX-001 preserves signed folded negative
indices so lookup and insertion agree with a signed cursor.

## Map comparison and identity

VSIM-M10-QUAL-021 dispatches equality on the resolved containers before
scalar coercion. The generated comparison uses std::map equality over
both keys and values, with no temporary copy. Object keys use the
declared shared_ptr type from ArrayTypespec.Index_typespec so deletion
and lookup refer to the same object and storage retains a strong reference.
Fresh C++ elaboration is required for this metadata.

## Four-state numeric output

VSIM-M10-QUAL-022 pads the A and B planes of a based literal before
ordinary expression sizing. Unsigned widening then zero-extends while
signed widening copies the high bit of each plane. The two-state words
remain separate. At the output boundary fmt_logic copies the two planes
into one owned buffer only for values containing X or Z. This avoids a
pointer to storage in a temporary generated expression. The radix
formatter examines only existing bits of a partial digit. Homogeneous
X and Z groups use lowercase. Mixed groups use uppercase, with X taking
precedence. Decimal treats all bits as one group.

## Four-state control expressions

VSIM-M10-QUAL-023 separates evaluation from value combination.
Generated calls snapshot the controlling Lv by value. Synchronous
lambdas capture references to live model storage and return values.
They never escape the call. Known controls can skip work. Unknown
controls evaluate the required operands once and reuse lv_land, lv_lor
and lv_cond. This protects the controlling value when a callback
changes its source. The two-state generator continues to use C++
logical and conditional expressions.

## Failure handling at model boundaries

The four-state compatibility generator reuses the display argument list
for diagnostics. It strips the fatal finish number and passes the source
location as raw data, preserving percent signs. $error marks the model
failed and increments the context count without setting finish.

A terminating task sets finish before throwing the generated ModelExit
type. The same signal unwinds nested calls to the constructor, eval or
final boundary in both modes. A later eval returns immediately. The
independent finalization guard permits one final call after termination.

For two-state concurrent models _record_task serializes updates to the
model flags and context error count. A bucket catches ModelExit before
signalling completion. The dispatching thread waits for every worker
before reading finish and deciding whether to evaluate the epilogue.
This avoids deadlock on either dispatch or worker termination. It does
not roll back another process that has already executed on this edge.
Single-partition models have no task mutex.

## Ordered associative storage

In two-state generated models, VsimMap keeps the fallback outside the
ordered entries. Reads use find, writes initialize missing entries from
the fallback, and a fresh replacement map protects old reads until the
assignment completes. Entry comparisons exclude the fallback.

Keep Index_typespec separate from Elem_typespec across packed reload.
For a declared integral index, Arr carries the packed width and sign.
array_key converts selectors into that domain before lookup, mutation
or a cursor search. Reuse the existing Wide operations for multiword
keys. VsimOrder calls slt or ult as appropriate. Native integral, string
and handle domains keep standard ordering. Neither change adds a
runtime solver or changes the four-state representation.

C++ frontend string foreach uses a loop-local cursor and first/next.
Do not infer a key range from the width of the stored value. When
extending typed lowering, propagate this same index description into
formal parameters and nested containers before claiming parity.

## Declaration initialization and wildcard keys

VFE-M10-INDEX-006 saves the enclosing target, lowers the initializer
as an associative pattern and restores the previous target. Static
map initialization records the declaration scope, then calls the same
emit_map_pattern as whole-map assignment. Each model gets its own
entries and fallback before procedural execution. A static block
declaration survives a second loop iteration. Explicit automatic
sequential block maps use a local C++ VsimMap, excluded from model
members. Entry evaluates a fresh pattern in block scope. Exit, break,
continue and exception unwinding destroy the local map. The generator
tracks active map scopes and rejects delays across those scopes and
nonblocking assignments to the map. Suspended processes would need
storage owned by the process frame.

Wildcard storage remains scalar. Check every upper limb before using
a wide literal as a scalar. A nonzero upper limb or a dynamic wide
expression requires a declared packed index for the current backend.

## Array reductions

Bind each hidden iterator declaration once. Keep its element and
index distinct, even if the index occurs first. A two-state indexed
reduction needs the queue or dynamic position, or the integral key
of the current map pair. Ordinary value-only reductions do not need
a position counter. The frontend currently represents the hidden
index as int. Extending this to wider or nonintegral domains requires
preserving a typed index across all ports and generated consumers.

## Simulator adapter boundary

The original v5.050 scheduler selects scenarios and runs upstream
Python bodies. The project-owned backend binds compile and execute
to fresh native models, preserving the original checking routines.
Use an independent class prefix so root discovery stays in elaboration.
Reject ambiguous roots. Keep raw verdict, invocation status and
qualification evidence distinct. Never replace the Python scenario
with the older source-only inventory for promotion.

## Hierarchical startup and same-time termination

Two-state straight-line initial processes share an ordered map keyed by
precision tick and inactive iteration. The existing instance context
resolves signals before emitting the body. Each key retains one entry
per nonempty process, in traversal order. Time zero uses the original
initial item list. The emitter records whether a peer remains when
ModelExit unwinds. The qualification host reports status 5 for a normal
finish with a ready peer. This leaves simulator termination semantics
intact and distinguishes a race from an observed assertion failure.
The guard cannot establish that every statement in the finishing process
ran or that other scheduling regions are free of races. Self-driven
binary runs consume model deadlines without synthesizing input edges.

## Internal periodic clocks

The two-state emitter now distinguishes a periodic process from
combinational work. A direct always delay and a blocking self-inversion
of the same resolved one-bit variable produce one deadline per process.
The generated eventsPending and nextTimeSlot API exposes the minimum,
in precision ticks. A host can evaluate early, repeatedly or exactly on
time. Skipping a deadline terminates with VSIM_OSCILLATOR_DEADLINE.
Coincident toggles settle through the existing combinational logic
before assertion sampling and sequential dispatch. The directed test
reads the second clock only away from its transitions. It establishes
no ordering guarantee for racy active-region reads. This subset does
not require a general process queue. Port clocks and standalone host
scheduling retain their previous contracts.

## Two-state combinational helper emission

VSIM-M10-QUAL-065 keeps the existing partition and scheduling algorithm.
Above 128 KiB of rendered item bodies, close a helper after reaching
32 KiB at a complete item boundary. The thresholds are tuning heuristics.
One very large item can exceed the target. Keep force sampling, settle
iterations and the per-partition change flag in their original scopes.
No runtime dispatch table or allocation. Four-state generation unchanged.
See verification/m10/comb-chunks.json for timings and limitations.

## Scope-qualified handles

VSIM-M10-QUAL-067 shares hierarchy_root across packed and class paths.
The static prefix returns storage and the first unconsumed path element.
Type inference and expression generation then follow the same class
member chain. Null checks occur at dereference. Scope qualification
alone does not dereference an object. Static class-qualified paths
through parameterized classes still need dedicated resolution.

## Declaring class and simulation ownership (VSIM-M10-QUAL-069)

A class name alone loses specialization and shadowing information.
The frontend uses the class declaration plus the evaluated argument
or ordered class declaration identities to cache eligible graphs.
An inherited property resolves to its declaring class. Derivations
with the same specialized base therefore share the base property.
The resolved declaration survives in UHDM Actual_group.

In cpp_codegen.cpp the model owns static scalar, handle and array
storage. A scoped thread-local pointer selects the model during
construction, evaluation, worker execution and finalization. Its
previous value is restored on exit. This avoids passing a hidden
receiver through every static call. Instance fields still belong to
objects. Method local lifetime comes from VpiAutomatic on the variable,
independent of method dispatch. The frontend capability flag protects
against older graphs that conflate those semantics.

The two-model test exercises interleaving on one thread. Concurrent
access to one model, nested callbacks and external invocations of
internal generated methods remain unqualified.

## Extern definitions and argument types (VSIM-M10-QUAL-070)

The C++ frontend stores extern syntax with its source manager, then
binds the definition to the method on the specialized class. Sharing a
previously lowered body would retain default parameter and field types.
A class-valued call in gen_cls_expr uses gen_str_expr when its formal
is a string, consistent with ordinary typed method calls. Otherwise
packing an input before the call can lose both bytes and length.

For integral templates, the key includes the declaring graph and the
value converted to the formal width and signedness. A byte formal maps
255 and -1 to the same instance. Both parameter metadata and constant
evaluation must use that width. The graph is registered before lowering
self-referential return types.

## Initial clock processes

The existing event calendar can represent a free-running scalar clock
with a single live deadline. During process registration, initial_clock
recognizes a direct forever loop or a simple block ending in that loop.
One optional blocking constant assignment stays in the startup list.
The periodic item reuses the same lexical scope, driver checks and
deadline logic as the equivalent always process. No per-tick allocation
or general coroutine transformation is needed. Decimal literal delays
may be enclosed in parentheses. The parser still requires full numeric
consumption and checks overflow.

## Delayed edge bodies

A process owns a stage index and an absolute deadline. The existing
minimum deadline calculation considers both clocks and suspended
processes. While a process is suspended its trigger tests only that
deadline. Edge history still advances, so skipped edges do not queue.
On resumption the process participates in the same active snapshot
and NBA commit as its peers. Reaching the last stage rearms the
sensitivity list. Decimal digits are converted directly to precision
ticks with half-up rounding before checking deadline overflow.

## Random field ownership

Validate the dynamic class family once before emitting a random method.
The packed class marker distinguishes old databases from genuinely empty
random lists. One engine per root subobject serves all inherited fields.
Virtual draws visit base fields first and honor per-instance field modes.
Save and restore use classic-locale streams with a temporary engine.
Unreferenced families avoid object RNG storage. Keep future constraints in
a separate typed representation with field identity, width, signedness and
source span. Candidate selection must be separate from feasibility checking.
Validate the complete candidate before publishing field writes or calling
post_randomize. No general solver dependency enters this path.

## Independent hard bounds

A complete frontend constraint block now carries typed comparisons.
The generator intersects bounds at compile time in signed 64-bit arithmetic
for fields up to 32 bits. Disabled values are checked before sampling.
The existing standard uniform distribution selects candidates, then
original comparisons check them before writeback. No SMT library is
needed for independent intervals. Mixed or opaque blocks still fail.
No inference about cross-field constraints follows from this subset.

## Weighted statements

The frontend emits ordered UHDM case items tagged VpiRandType 2 and no
selector. Ordinary case statements retain their existing path. Generate
each weight once at its own precision. Add the unsigned values at the
maximum weight width. For nonzero totals draw in [0,total) using the
existing sv_urandom_range and subtract preceding weights in source order.
This uses the existing runtime stream. See [IEEE 1800-2017 §18.16](https://rfsoc.mit.edu/6S965/_static/F24/documentation/1800-2017.pdf#page=544).
Unsupported statements now stop speculative constant function evaluation
instead of silently contributing no effect.

## Class copy construction

The source handle controls copy dispatch. For a hierarchy referenced
by a shallow copy, emit a virtual member returning a shared pointer to
the root. Each override allocates its own dynamic type with the C++ copy
constructor. The call site checks the receiver once and recovers the
static source type before assignment. This preserves nested handles and
avoids running SV constructors. Interface sources remain unsupported.

## Constructor order

Each concrete level has a constructor, synthesized with zero formals if
missing. A common positional binder handles allocation, explicit super
calls and extends arguments. Emit the direct first super call exactly
once and qualify it with the immediate base type. After it returns, run
only this class's field initializers in declaration order, then the user
body. C++ storage starts value-initialized. Shallow copy bypasses this
path. See [IEEE 1800-2017 §8.15](https://rfsoc.mit.edu/6S965/_static/F24/documentation/1800-2017.pdf#page=183).

## Generic ANSI interface ports

Resolve the actual interface definition per instance before expanding
the child ports. Preserve ordinary positional slots and route parameters
and types through the typed interface path. Direct input modport writes
are checked by declaration identity. No changes to simulator timing or
test completion are needed.

## Forwarded subroutines

Flattening interface signals loses method ownership. Frontend 050844f
carries concrete Task_funcs by formal, intersects named imports at
each view and stores the exact Task or Function reference on calls.
The existing backend node lookup consumes these references without
a runtime method search. The packed round-trip regression checks both
owners, and the execution test checks distinct parameterized effects.

## Constant class property widths

The C++ frontend uses the declared handle's Class_defn and follows
Extends in derived-first order. Fixed integral properties carry VpiSize
on the existing variable node. This avoids runtime dereferences and
keeps the constant evaluator independent of backend storage. Reject a
parameterized class layout until specialization identity is available.

## Static virtual interface arguments

The frontend retains an unrestricted definition identity and a separate
modport flag. The two-state generator uses the existing scope and signal
tables. Each concrete receiver tuple selects a body with its own read
and write set. Both emission passes reuse that binding. Interface
arguments disappear from the native signature. Ordinary arguments retain
their ordering. No runtime handle lookup is required for this subset.
The 48-call test generated 16 bodies for 16 ordered receiver pairs.

Specialization can grow with the number of distinct tuples. Do not
extend it to runtime-selected indices or mutable class fields. Those
need typed handle storage, explicit null checks and scheduler tracking
of all candidate signal dependencies.

## Finite timed edges

For an internally driven scalar clock, the generator traces delayed writes
through direct port copies. A scalar change event consumes both edge
polarities and keeps its original statement group. Before the time-zero
processes, the generated model records declaration values. An active slot
shares its pending-write snapshot with the first edge dispatch. After
commit the next pass observes NBA-driven edges. A halt with an outstanding
edge marks pending work for the qualification host.

Signed decimal output uses the digits of 2^(width-1) plus the sign column.
The ordinary and unknown-plane paths share the calculation. This also
matches the pinned v5.050 src/V3Number.cpp decimal field rule.

## Scalar suspension boundaries

Split anonymous statement lists without local storage at event controls.
A constant positive delay before the first suspension uses the startup
calendar. A process starts disarmed and samples the new signal after its
prefix or preceding continuation. Its program counter selects the only
stage allowed to consume a sample. Sampling all ready flags before
dispatch prevents one transition from releasing consecutive stages.
A chain can cross several processes in one tick. Models with waits
reserve a settling round per sequential item plus eight rounds and report
VSIM_EDGE_NONCONVERGENCE on exhaustion.

The existing detached-child queue now permits task calls and a literal
false do/while wrapper. The ordinary statement generator checks the task
body. A named event occurrence requires identity and scheduling by region.
Frontend 1f7a253 diagnoses both trigger forms while that support is absent.

## Multi-file simulation decks

The original simulator drivers pass their pinned `-f input.vc` through
tools/M10Qualification/velosim_backend.py. VeloSim now reads the actual
library controls. For a standalone deck with a unique top, use
`velosim_cc --binary --timing -F design/files.f` where files.f can contain

```text
+librescan +libext+.v+.sv
-y rtl
-v cells.v
top.sv
```

Paths in this example resolve relative to files.f. Explicit HDL defines
the root. After elaboration the CLI requests missing instance types from
the libraries in command order. A -y lookup probes only matching file
names in extension order. A -v file is indexed by parsed declarations.
The same parser, defines and include directories apply. The CLI keeps
the original top and elaborates again after each batch of discoveries.
A fixed point with unresolved dependencies fails. Directories can contain
unrelated invalid files. A selected file enters as a whole, so a duplicate
definition is rejected, even if a separate cell in that file was desired.

This uses the existing C++ VFE interface without changing any frontend
port. A future typed missing-definition result should replace matching
the exact VFE unknown-module diagnostic. Unrecognized errors remain
errors. Package imports, arbitrary escaped identifiers, config/libmap
selection, cross-file macro state and library-only tops are outside this
contract. Specify timing checks are unmodeled. Repeated elaboration can
be costly on deep hierarchies. The directed test covers two-state native
execution only. See VSIM-M10-QUAL-092 and verification/m10/library-deck.json.

## Explicit interface views

VFE-M10-MODPORT-039 and VSIM-M10-QUAL-093 separate the modport's
public label from its backing signal. At a concrete boundary the high
connection uses the backing path. A module forwarding the same view
uses the public name. This lets existing native interface aliases share
storage without requiring a second copy. A constant input range becomes
a logical shift at the concrete boundary followed by unsigned port
truncation. The offset counts from the declared right bound for both
ascending and descending vectors. Forwarded ports do not shift again.

The implementation covers direct members, nested paths and constant
input ranges on simple packed variables. Writable slices, arbitrary
expressions, indexed nested interfaces and rebinding incompatible
views are unsupported. An invalid view that is never bound may escape
validation. Tests cover two-state native execution. C# and Rust work is
tracked on [frontend #24](https://github.com/jeffadickson/velosim-frontend/issues/24).
See verification/m10/modport-alias.json for exact evidence.

## Call-local object randomization

VSIM-M10-QUAL-094 reuses the existing hard interval collector, standard
uniform integer distribution and per-object random engine. No solver
dependency is needed for independent comparisons against constants.
VFE-M10-CONSTRAINT-040 attaches a complete block to the call. The backend
resolves each field on the static receiver, checks for hiding, and copies
the dynamic class domain before intersecting with the additional bounds.
It emits a virtual method per distinct call and reachable class, cached
across repeated emitter visits. Models without inline draws get no new
randomization dispatch. Generated size grows with the product of call
sites and derived classes. Measure this before expanding to large families.

After pre_randomize the method checks feasibility and disabled fields.
It samples into temporaries and evaluates each original comparison before
publishing any field. Only success calls post_randomize. This does not
roll back user side effects of pre_randomize. The normal draw method
retains its original domains. A future coupled solver must preserve
the same boundary between candidate selection, validation and publication.

## Hard membership constraints (VSIM-M10-QUAL-095)

The C++ frontend preserves each singleton and closed range in source
order in vfe.hard_intervals.2. Simple comparisons still use version 1.
The compiler resolves field identity before intersecting the field domain,
comparisons, inherited class sets and call-local sets. Overlaps, duplicates
and adjacent intervals merge before sampling. A rank over the distinct
legal values maps to one value by subtracting preceding interval lengths
and adding the interval start. This reuses the existing C++ uniform integer
distribution and per-object generator. It needs no runtime set allocation
or solver for these independent predicates.

Disabled fields must already satisfy the constraints. The emitted model
checks each candidate against the original unmerged sets and comparisons
before writing any draw. Empty intersections fail. Unsupported predicates
must block lowering of the whole conjunction.

## Typed sequence values (VSIM-M10-QUAL-096 and 097)

C++ frontend 93ee21c retains the outer operation for an unpacked
concatenation with one operand. The distinction matters for {x}, which
can construct a single handle element, and {q}, which can splice zero
or many existing elements. The compiler uses emit_sequence_pattern to
stage both model declaration patterns and subsequent assignments. The
temporary preserves aliased reads and shared handles until publication.

positional_comparison handles resolved fixed arrays and sequences before
scalar expression emission. The fixed-array path retains declared
direction and four-state handling. Supported two-state deque and vector
operands bind once and use the four-iterator std::equal overload.
This compares lengths, order and element values without copying either
container. Shared pointers compare by identity. Incompatible domains
and four-state sequence comparisons issue an unsupported diagnostic.

## Array constraint domains (VSIM-M10-QUAL-098)

The compiler consumes frontend version 3 target nodes. Domain collection
resolves each field through the declaring scope and verifies identity in
the dynamic class. The scalar path and its fast unconstrained generator
stay in place. A separate sequence domain represents length, a scalar
length alias, all elements, constant indices, the last element and the
supported same-array relationships.

The native implementation reuses interval normalization and the existing
C++ random engine. Shape constraints are intersected before sampling any
field. A disabled array can fix a shared length. Without size constraints
an array keeps its current length. Indexed restrictions narrow element
domains. For distinct ends, the final draw skips the selected first value
in rank space. A 32-bit offset equality with an unrestricted destination
uses modulo arithmetic. Candidates are checked after storage conversion.
All enabled values are published together and only a successful draw
runs post_randomize. Side effects of pre_randomize and random engine
advancement are outside this publication guarantee.

This subset needs no SMT dependency. Continue to reject ambiguous
index aliases, unsupported relations and unbounded resize requests.
Future reduction or general dependency support must either construct
a feasible tuple directly or validate a complete solver result.

## Reduction constraints (VSIM-M10-QUAL-099)

Normalize the array operand to the left, bind the result to a scalar
of equal width or a supported constant, and reject coupled writers.
The input is a single resolved fixed dimension or an explicitly sized,
nonempty dynamic array or queue. Compute all arithmetic modulo 2^w,
where w is the element width. A free output follows the generated array.
If the array is frozen, the result follows the actual stored elements.

For an enabled array with a fixed result, sum and XOR solve the last
element from the remaining prefix. Product uses an odd prefix and five
Newton inverse iterations, sufficient for at most 32 bits. AND and OR
constrain each word before completing the last word. These constructions
produce witnesses. They can exclude other valid tuples and do not
establish uniform or statistically representative conditional sampling.
A reverse fold checks the stored candidate before publication. The
unfiltered operations are associative at fixed width. Independent
SystemVerilog checks and injected faults challenge the emitted checks.

## Existing associative keys (VSIM-M10-QUAL-100)

Associative size is a constraint on the existing key set. If a scalar
links the size of a map and a queue, the map supplies the actual count.
Preflight rejects mismatched counts across maps or frozen sequences.
Copy enabled maps with their default values and change only mapped
values, then verify each stored candidate before publishing any field.
The temporary copy costs O(n) and preserves rollback on failed draws.
The native implementation reuses VsimMap and the existing interval sampler.

In the C++ frontend, keep the resolved integral index type with its
array declaration during elaboration. Emit first and next with a scoped
cursor and a distinct validity variable. This reuses existing associative
navigation, preserves the increment edge on continue and never assumes
a dense integer range. The serialized graph includes the new loop
structure without a database format change.

## Index-dependent iterator folds (VSIM-M10-QUAL-101)

The C++ frontend preserves a projection tree as a second operand on
a distinct vfe.array.index selector. Plain reduction consumers cannot
silently discard this expression. The emitter checks supported signed
32-bit operands, uses uint32_t for modular arithmetic and interprets
the sign for comparisons. Explicit int casts sign-extend narrow signed
storage. Index-only expressions need no search.

For a value-dependent fold the solver samples a complete candidate
from the element domains, checks the fold and tries up to 1,024 times.
Recompute in reverse traversal with original indices before publication.
Disabled arrays use stored values. Search exhaustion reports a located
VSIM_CONSTRAINT_SEARCH_EXHAUSTED error. A failed search cannot prove
infeasibility. This approach reuses the discrete interval sampler and
the existing UHDM operation vocabulary. It is suitable for modest
acceptance rates. Sparse equalities require a constructive or joint
solver before relying on this path.

## Multiple iterator constraints on one candidate (VSIM-M10-QUAL-102)

Retain a vector of predicates per array. Each side carries a fold and
its signed 32-bit projection, or the right side can be a signed constant.
Evaluate every predicate on the same temporary. Validate in reverse
order over stored elements, preserving their indices. Only publish after
all fields pass. An index-only constraint or a frozen array does not
need random sampling. Exhaustion of the bounded search is a diagnostic.

For a signed int fixed array, a foreach domain [0:i*k] has a direct
uniform sampler at each index. Check the largest bound for signed
overflow before code generation. At publication independently check
each actual value against its range. Scoped loop variables cannot be
replaced by another variable with an unrelated name.

Logical AND and OR apply to conditions and retain short-circuit
evaluation. Unary negation uses modular subtraction. These changes
reuse the projection graph and the existing C++ interval sampler.

## Positive exact counts and masked aggregates (VSIM-M10-QUAL-103)

Treat a fixed array and a random scalar of equal width as one draw.
Choose the target pattern or read it from the disabled field. Reserve
the requested number of copies. Draw other elements by rank over the
complement of that pattern. A sparse partial Fisher-Yates permutation
samples without replacement when all other values must be distinct.
Shuffle the resulting array. This avoids allocating a table of 2^w
entries. Reject impossible capacity before sampling. A frozen array
instead supplies a histogram for target selection. Recount actual
candidate values and check distinctness before publication.

For unsigned masked folds, set the required bits on every word and
use the last word to witness the remaining mask bits. Preserve unmasked
bits. Reuse the projection evaluator for final verification, nonzero
counts and products that map zero to one. Mask construction can bias
the distribution of witnesses. No statistical guarantee is made.

## Symbolic selection in array constraints

The frontend records the selector, index, solve order and readback as
separate operands. The existing native interval solver supplies finite
bounds. No solver dependency is needed for one invertible equality.
For an enabled array, the sampler can write a frozen value directly to
the selected slot. For a frozen array, it must instead filter the index
domain by stored values. Reservoir sampling over feasible positions
keeps equal probability per position regardless of repeated values.
It takes linear time in the largest admissible index and constant
additional storage. Verify the candidate before publishing any field.

A replicated single-item assignment pattern carries a UHDM attribute
so that a queue constructor can initialize the correct number of
elements without reinterpreting packed replication.

## Packed type boundaries

The frontend stores an ordered range per declared packed axis on the
typespec. A flattened numerical width still controls C++ storage.
extract_range prefers ranges on variables before consulting the type,
and ts_width multiplies extents. A simulator-only check can therefore
miss a malformed public type. Read the serialized typespec independently
and compare with both Surelog and Slang. Preserve nonzero origins,
ascending axes and singleton axes even if storage is unchanged.

## Finite concurrent assertion paths

Compile a temporal composition to alternatives of sampled leaves at
relative tick offsets. Intersect keeps equal endpoints. Temporal and
requires both paths, or admits either path. Within offsets the inner
sequence inside its container. Throughout constrains every covered tick.
Named parameterless references reuse the existing declaration, with a
cycle guard. The generated runtime gives each alternative a distinct
entry and terminal step in the existing assertion thread scheduler.
The first successful alternative satisfies the consequent for that
attempt. No common intersection endpoint means no possible match.
Only fixed-end first_match is supported in this expansion. Reject
unsupported bounds or budget exhaustion. Linear sequences continue
using the existing step machine. Future work includes distinguishing
property and sequence operators in UHDM, unbounded matching, vacuity
controls and final scheduling of reactive actions.

## Scalar dist in two-state compatibility mode

The C++ frontend b3c332a exports vfe.dist.1. Each source item carries
a target, two inclusive decimal bounds and a weight, either literal
or a simple field reference. vfe.dist.each allocates weight per value.
vfe.dist.range allocates it once per range. The backend rejects
overlapping intervals, dependent weights and mixed constraint kinds.
The native draw_dist helper selects an integer rank then a uniform
value in its interval. Sample after pre_randomize and validate the
result against the evaluated table before publishing any fields.
Zero mass means an unconstrained draw only in this compatibility path.
No solver, replay or sampling work occurs in ordinary non-random models.

## Rank and receiver binding • VSIM-M10-QUAL-134

The frontend counts residual ArrayVar nodes for direct procedural
targets. Consuming a selector or pushing one element removes one axis.
Keep singleton operands until reaching a packed leaf. Re-elaborate
older source because the lost boundary cannot be inferred from a scalar.

Use Arr::Axis for the declaration and RowAccess for the storage and
outer selector of a particular expression. Capture the receiver before
lowering an index that can select the same field on another instance.
Module, class and automatic storage use sequence_value for nested
construction. Existing outer fixed storage starts at its numeric low
bound. Inner fixed rows store pattern order and translate indices from
the declared first bound with unsigned subtraction. Range checks
precede growth. A dynamic new without a copy constructs fresh storage.

Randomization shares the declared shape and the existing interval
sampler. Copy to a candidate, resize the outer domain only, sample
integral leaves, verify the length predicates and commit after sibling
checks. No extra work is emitted in models without randomization.
The next iterator must consume this same shape and visit each live
row, including rows with zero elements.

## Observing lowering and binding both iterator axes

VFE-M10-QUEUE-004 emits nested ForStmt nodes when a direct two-index
foreach resolves to a nested ArrayVar. Each cursor belongs to its loop.
The inner size receiver is a BitSelect referencing the outer cursor.
The same RowAccess used for user-written method calls now addresses
this compiler-generated receiver. A fixed inner range uses its declared
endpoints. A variable row of length zero executes no body. Re-evaluation
of length during structural mutation and nonlocal exits need separate tests.

VSIM-M10-QUAL-135 uses the frontend's SimpleTokens CST JSON serializer
on request. Fixed object-kind prefixes identify syntax nodes without
parsing raw source or matching diagnostic wording. Count initial
translation units before library discovery. Count elaborated array
chains, method receiver forms, loops and opaque blocks only after
successful elaboration. A factory can include nodes outside the
executed cone. Counts cannot establish reachability or causal links.
The C# qualification tool joins observations by driver ID with SHA-256
checks and keeps replays outside the driver output. Multiple events are
counted once per group per driver. Co-occurrence is a triage hint.

## Sized scalar constraints • VSIM-M10-QUAL-136

Use the existing frontend constant bit parser and RandDomain interval
intersection. VFE-M10-INTERVAL-004 carries the original sign and masked
payload. If both operands are signed, decode each in its own width and
compare the mathematical values. Otherwise zero extend both bit patterns.
For signed fields in unsigned comparisons, the negative segment has a
bias of 2^field_width. Split at zero before clipping the intervals.
Excluding a value can further split each segment. Use int64 for all
endpoints and ranks including 32-bit unsigned values.

Check the source operator against the candidate bit pattern separately
from interval membership. Frozen fields retain their value. Existing
pre/post dispatch and all-field commit rules remain in force. No solver
dependency or rejection sampling is needed for this comparison family.

## Scalar enum draws and binding

VFE-M10-INTERVAL-005 adds a RefObj operand whose Actual_group points to
an EnumConst in packed UHDM. The backend checks identity in the field's
own Enum_typespec and checks receiver shadowing. An equally valued label
from another type is insufficient. Reuse the existing scalar interval
intersection and uniform rank selection on the declared sparse domain.
Draw only enabled fields. A frozen enum can contain its default value
even if it is outside the member set, but must satisfy enabled constraints.
An array selection owns its index draw. It filters the reservoir against
the same declaration set before counting candidates, preserving uniform
selection among legal indices. Recheck enabled membership and predicates
before publishing candidates.
No solver dependency or change to the four-state engine.

## Call-local input operands

An explicit local:: name bypasses receiver lookup. The frontend stores
the caller IoDecl as the RHS RefObj.Actual_group of a version 6 inline
block. The ordinary field selector retains receiver lookup. The backend
checks formal ownership and direction at the call site. Pass masked
input bits as arguments to the generated virtual method, in operand order.
Cache only the method name. Repeated calls read current values.

Equal-width equality compares bit patterns. Interpret those bits in
the target field's signed domain for interval checks. Intersect each
candidate with class and inline constraints before any draw. Multiple
equalities to the same field must agree. Recheck the candidate before
publishing. This extends the existing sampler and uses the existing
UHDM declaration link without adding a solver or runtime allocation.

## Scope randomization and four-state diagnostics, December 15 UTC

The C++ elaborator marks an explicit std::randomize call with
`vfe.std.randomize.1`. Its Prefix points to the writable declaration.
Each selector in With must resolve to that same declaration. Ordinary
sequence membership retains VpiInsideOp so an independent read-only scan
can check a generated value. Name similarity never grants write access.

In cpp_codegen_scope_random.inc the scope path shares typed comparisons
and interval algebra with object randomization. It uses the runtime RNG
without class callbacks. For a dynamic set, filter and deduplicate the
source, sample the intersection and rescan the source before committing.
For foreach, draw into a copy and publish once. Zero iterations succeed
even for an impossible element predicate. An empty scalar set fails.

The four-state emitter rejects missing expression and operator lowerings
before publishing a model. A fabricated X here could hide a conditional
stop because an unknown condition does not enter the true arm. Valid
four-state values still propagate through supported operations.

## Selected draws, December 15 UTC

The three frontend writers use vfe.std.randomize.2 for a selected
destination or a member source. The inline membership and call share a
prefix. The prefix carries the root declaration and relative path, while
Tf_call_args holds terminal subscripts in order. Code generation resolves
the receiver before binding a destination. Each index must be in range
before any write. A read-only array source retains its receiver too.
The sampler and postcheck reuse the scalar interval and membership logic.
The source review covered [Verilator V3Randomize](https://github.com/verilator/verilator/blob/848d926ebd4addacacd294dc84e35d9d4ae8078c/src/V3Randomize.cpp#L177-L205)
for variable identity and [Icarus netmisc](https://github.com/steveicarus/iverilog/blob/v12_0/netmisc.cc#L584-L613)
for independent axis checks. No third-party source was imported.

## Fixed class arrays and state variables, December 15 UTC

All ports retain the ordered declaration bounds in vfe.fixed_axis.1
attributes when flattening resolved fixed arrays. The compiler checks
the product of extents against physical depth. Reads, blocking stores and
selected draws use the same checked offset for a complete class array
coordinate. Unsigned subtraction from each numeric low bound prevents
a bad column from aliasing the next row. Existing lexical array lowering
remains in use.

vfe.object.selection.1 distinguishes a receiver-relative predicate from
a scope draw. Require the complete random-field metadata on the owning
and selected classes. Exclude inheritance, possible subtypes, active
random fields, callbacks, user randomize methods and class constraints.
With no variables to change, evaluate the predicate against the existing
element. The negative membership case must return failure and preserve
the value. This matches the frozen predicate observed in Verilator 5.050
for the explicit handle case.

## Joint signed scope draws (QUAL-145)

The three elaborators retain vfe.std.joint.1 as a method with the first
target in Prefix, remaining ordered targets in Tf_call_args and ordinary
relations under With. Resolve paths by declaration and member names.
Capture caller values once and bind destination references before solving.
Different roots can reach the same field. Equal addresses add equality
in both directions. Duplicate syntactic paths are rejected earlier.

For up to eight signed 32-bit targets, each relation contributes bounds
on x minus y. Index zero denotes a fixed zero. Initialize with finite
int bounds, close via Floyd-Warshall and reject negative diagonal entries.
For integral difference constraints every integer in a closed projection
has an extension. Draw from that interval with the existing scope RNG,
fix the chosen coordinate and close again. Check the original relations
on the complete tuple before writing any destination. The generated
matrix uses at most 81 signed 64-bit entries on the stack. No new solver
dependency. Preserve the existing interval and selected-array paths.
This projection order does not establish a uniform distribution over
models. Direct upper bounds must exclude signed overflow in x + literal.

## Guarded scope draws (QUAL-146)

vfe.std.guarded.1 carries one declaration-bound scalar in Prefix, one
condition in Tf_call_args and the hard terms in With. Reuse ordinary
expression lowering. The hierarchy for a class queue selection keeps
the indexed receiver as a BitSelect over the original path. Member
resolution uses the queue element type to identify a static property.
The property belongs to the model, independent of which instance is
selected. Reject side-effecting subscripts and nonstatic member inputs.

For a read-only guard, the false branch draws across signed int. On
the true branch, intersect comparisons using 64-bit endpoints. Subtraction
inside a signed 32-bit bound truncates before sign extension. Sort and
deduplicate excluded constants at compile time. If fewer points remain
than one, fail before writing. Otherwise sample a rank from the shortened
interval and skip holes in ascending order. Check every original bound
and exclusion on the expanded value before publishing. This reuses the
existing RNG and standard library with no rejection loop.

## Object path equality and bounds (QUAL-150)

A vfe.hard_intervals.7 block retains the complete target HierPath for
a qualified scalar. The call owns the receiver. The backend compares
declaration roots and every receiver component and checks for a
shadowing field, array or parameter before applying the terminal name
to the static class. A caller module int on the right has Actual_group.
It passes through the existing virtual call's captured inputs. A bare
name without Actual_group must resolve to a nonrandom int on the
receiver. Both reuse the existing domain, frozen-state, verification
and publication checks. Reject module captures across pre_randomize
hooks since an early snapshot could become stale.

## QUAL-151, nested object publication

Use the same field preparation as a direct draw for a single independent
child. Verilator v5.050 src/V3Randomize.cpp also traverses rand class
members. VeloSim validates the concrete graph and makes the child draw
the last fallible step after parent candidate checks. Parent writes
then require only integral assignments. This preserves aliases to the
child without cloning the object or allocating a graph on each draw.
Multiple children would require a joint candidate and commit phase.

## QUAL-152, dependent candidate selection

The three writers retain an ordered selector equality and consequent
under vfe.hard_intervals.8. Earlier consumers reject the unknown tag.
Codegen binds the receiver and inputs before computing the feasible set.
When the target cannot take the pin, remove the triggering value from
the selector domain. A frozen selector is checked directly. Otherwise
sample a legal selector first, independently of declaration order. Use
the target's original domain on the false arm and recheck the implication
against both candidates before invoking the child and publishing.

## QUAL-154, caller and receiver identity

For an unbound right operand in .7 or .8, first check the receiver's
fields, arrays, methods and parameters. A caller capture requires
agreement between lexical lookup and the enclosing class field map.
Pass copied bits at invocation, never cache a value across calls.
Reject conflicting derived receiver names. Existing packed graphs
already represent the distinction. No frontend writer changed.

## QUAL-155, one candidate per object

A ConstrForeach under vfe.handle_foreach.1 represents a uniform restriction
across an existing sequence. Resolve member names in the element class.
Intersect each comparison with the declared scalar intervals and recheck
original predicates. During a draw, a std::map indexed by non-owning
object pointers holds proposed integral values. The owning sequence
remains unchanged. First occurrence order controls sampling, pointer
order only affects final independent writes. Reuse the scalar solver
against candidate storage and publish only after all children succeed.
This costs O(n log u) time and O(u) temporary rows for n slots and u
distinct handles. No general performance claim.

## Indexed child identity

The three writers normalize an identical receiver prefix, preserving a
BitSelect then RefObj in vfe.handle_slot.1. The generator validates one
slot, checks bounds and null at draw time and applies its projection to
the unique staged object. Other handles use their own class domains.
Different child indices in one call remain unsupported.

## Receiver bounds

An explicit this on the left of an object inline comparison resolves
against the receiver. The frontend leaves this reference unbound until
the solver selects the receiver class. Scalar unsigned decimal ranges
carry both endpoint widths and unsigned values. The consumer validates
these before sharing the normal interval solver. Scope randomization
continues to require its own target binding.

## Single-property activation lists

Use the ordinary method receiver including implicit this in a class.
Tf_call_args retains a receiver-relative field reference and With
carries vfe.object.field.1. Validate every possible class for hidden
fields and unsolved declarations. Use the object RNG and hooks with a
temporary domain. Activation leaves mode bits unchanged. Wider target
lists and member paths need a shared solve that stages all writes.

## Diagnostic witnesses for interval contradictions

The implicit call contract vfe.hard_intervals.9 carries a this prefix,
the equality pins' input declarations and the source line. Unlike local::
a bare input must survive lookup on each possible receiver. Reject
ambiguity. Each declared integer bound records a source and an interval.
For a rejected pin report its excluded bound and call. For disjoint
declared intervals report a conflicting pair. This handles simple integer
contradictions and does not compute a general unsatisfiable core.

## Strict order over signed int properties

Resolve both sides independently on the dynamic receiver. Normalize
each comparison to an edge from the smaller to the larger property.
The generator computes a stable topological order. At runtime intersect
frozen properties with singleton values, propagate upper bounds backward
and sample forward while updating the successor lower bounds. Recheck
every edge and publish staged values together. A cycle is infeasible.
The supported domains are contiguous, signed and integral. The sampler
is biased by topological order. No uniform tuple distribution is claimed.

## Signed state endpoints

The frontend resolves a single signed int class parameter in the declaration environment before field ordering. The generator reads ordinary int endpoints as fixed singleton domains per invocation. Only enabled random fields get sampled and committed. An impossible graph exits before emitting candidate-dependent postconditions.

## Inherited activation

A property mode lookup uses field_mode in both path and call resolution. A rand handle has a mode in its owner. The child's fields retain separate modes. Check every ancestor and possible derived parent before allowing an independent leaf draw. Parent candidates commit after the leaf succeeds. Decimal exclusions use the existing signed typed comparison path.

## Block entry and explicit activation

In two-state compatibility mode only, nested sequential blocks under initial run scalar initializers marked automatic at entry. Root startup handling remains separate. Explicit list generation resolves receiver paths to writable storage and checks all dynamic alternatives before emitting writes. Bind selected destinations before child dispatch. Suppress a duplicate draw when a child already activated the same field. Keep unselected state and persistent modes intact.

## QUAL-168 | C# ownership and consumer boundary

The source of truth for this path is a packed C# graph. The C# writer
allocates each class identity before binding bases, stores an inherited
scope with links to original fields, registers methods before their bodies
and reuses the canonical default for equal class parameter values. Runtime
sequence loops measure the receiver's current size. Replacing an open
dimension with [0:0] can hide missing iterations and invent accesses to
an empty sequence.

A filtered draw carries a reference to each captured function input. The
generator validates ownership, input direction, width and signedness.
It intersects strict bounds in signed 64-bit temporaries, propagates
receiver order constraints, verifies the candidates and only then
commits the fields. Callbacks that could invalidate this capture are
unsupported. The restriction list controls lookup. A randomize argument
list controls which fields are active. They are separate operations.

The reference comparison identified different levels of abstraction.
Slang's semantic AST reported eight randomize calls on the filtered
fixture. The Surelog 1.87 dump contained seven vpiWith occurrences.
The packed C# graph preserved seven value calls and one discarded result.
Slang 12.2.0+1130e4d42 reported ten calls on the specialization fixture
and four on class sequences, with zero errors or warnings. Surelog dumps
had 20 and eight vpiWith occurrences respectively. Raw dump counts can
include repeated views. Compare source location, receiver, resolved
symbol and reachable checks. On t_randomize_inline_var_ctl Slang rejected
six property-list uses including inherited and nested names. Preserve
that disagreement as a Verilator compatibility question. Neither a
reference dump nor a single accepted simulation establishes the standard
semantics. No third-party source was imported.

## QUAL-169 | Declaration identity and instance identity

Two objects can inherit one property declaration and still have
different storage. In the C# equality path, local:: supplies a bound
declaration through Actual_group. A bare reference leaves that edge
open for receiver-first resolution. The generator validates a bound
property against the current nonstatic class method and lexical field
map before reading the value. The solver receives a copy on each draw.
Static or unbound caller state is rejected when the required identity
cannot be established.

### QUAL-170/171

C# retains member paths, enum identity, sized operands and predicates in the packed graph. The shared consumer joins runtime aliases, solves supported order edges and checks original predicates before writes. The alignment solver enumerates feasible guard/shift pairs and masks a wide random word only for active implications. The upstream Python adapter optionally passes C# packed data directly into the reader.

### QUAL-172

Use a distinct declaration per foreach loop, including sibling names, and keep the array element selector bound to that identity. Packed fixed range draws compute feasibility once before writing. Constant slots are storage keys in the existing difference graph, with explicit unsigned type bounds and widening-only casts.

### QUAL-173

Delay class method bodies until enclosing constants and signatures exist. In a scoped equality, both path roots and declaration bindings survive serialization. The shared compiler checks function bodies, enum identity and handle activation before forming pins or read-only state predicates.

### QUAL-174

The solver projects feasible ordered support before sampling. Distinct dependent choices cannot multiply an upstream bin weight. Frozen fields and caller pins filter feasibility, then a second stage assigns dependents and publishes after verification.

### QUAL-175 | Unsigned receiver constraints

The C# packed graph keeps the caller declaration on captures and receiver-relative names for class state. The shared generator checks the tagged relation, promotes 32-bit unsigned endpoints to signed 64-bit bounds and verifies enabled and frozen candidates before commit. Positive divisor pairs are enumerated once up to the integer square root. For a zero dividend any nonzero divisor is valid. The no-inline path writes real nested class definitions included from the model header, retaining forward declarations and base-before-derived ordering. No new solver dependency.

### QUAL-176 | Diagnostic spelling

Keep driver-relative source names intact through the C# CLI. Its SourceManager already uses canonical paths for physical reads and retains the original name for source locations. Convert absolute transport paths for Windows tools. Never rewrite the simulator log for a golden comparison.

### QUAL-177 | C# scoped class identity

Populate module classes through the same inheritance walk as compilation-unit classes. Resolve unqualified names in the instance and store qualified identities in AllClasses. Preserve separate interval operations for each clause. Reuse the existing scalar, conditional and guarded foreach distribution tags. Distinguish shared mass from per-value mass.

### QUAL-178 | C# sequence constraints

The C# frontend records typed selector roles before constructing hard interval operations. Separate the sampled index from the current foreach binder. Preserve unbounded shape metadata only for known one-dimensional dynamic storage. Delay the choice of packed replication versus destination resize until the consumer sees an assignment pattern. Reject unresolved unpacked dimensions at their source. An earlier graph incorrectly represented associative arrays with singleton storage.

### QUAL-179

Declare class identities before unit typedefs, populate class fields after those typedefs. Keep map key and element types separate through serialization. A typed cursor advances through first and next, including on continue. Free scope draws stage a copy of existing entries after validating all destinations. Scalar membership uses the existing union of closed intervals.

### QUAL-180

For fixed-width integral pairs the concatenation of complete keys is injective. Store both widths, reject partial accesses, and use full-limb constants throughout. Sample only existing entries. Validate the required values by non-inserting reads before committing sibling fields.

### QUAL-181

A keyed pattern constructs fresh storage. Fixed inner rows materialize unwritten two-state siblings. Map draws use staged per-key domains and independent 32-bit modular inverses followed by validation.

### QUAL-182 | Iterator projections and activation lifetime

Bind item and item.index inside the projection, preserve condition and operand order, and recheck the fold on the staged data. Method-local declarations carry a lifetime separate from the static receiver qualifier.

### QUAL-183 | Class arrays and queue construction

Keep the unpacked range on the resolved alias until storage creation. Use the declared queue target to preserve singleton concatenations and resolve member targets with the same declaration walk as associative foreach.

### QUAL-184 | String state and seeded replay

Resolve strings and string map keys to the same StringTypespec. Preserve a bare subroutine call as TaskCall and report unresolved procedures. The C# graph now selects the existing state serialization code.

### QUAL-185 | Package container aliases and membership

Package classes and module classes share scoped registration. Save typedef dimensions at definition and consume them at the array declaration. Procedural whole-sequence inside uses a read-only scan, independently of sampling.

### QUAL-186 | Weighted choices and production argument capture

Emit weighted CaseStmt arms in source order and decline folding past unmodeled statements. Expand production inputs into fresh automatic bindings before rule execution.

### QUAL-187 | Ordered joins and production control

A dedicated production lowering pass emits existing weighted CaseStmt nodes. Stream indices advance independently. Each production that returns has a private local exit. Unsupported shapes are diagnosed.

### QUAL-188 | Null object draws

Preserve the explicit receiver in a local handle for the duration of the draw. Null returns failure before hooks or solver entry. Calls on this or super retain direct dispatch.

### QUAL-189 | Typed bounds and randomization hooks

Share SizedBound across endpoint consumers. Resolve scoped predicates before testing bare enum pins. Use virtual dispatch for validated instance hooks and retain explicit base calls.

### QUAL-190 | Independent random child chains

Validate one acyclic chain using a preparation stack and record accepted edges by field identity. Split virtual pre traversal, checked draw and post traversal so failure cannot expose partial ancestor writes or successful post hooks.

### QUAL-191 | Finite cyclic domains

Per-object per-field vectors use std::shuffle on refill and pop only after all postconditions. Use the existing interval and membership constraints. Memory is bounded to 65,536 int64_t values per participating field. No solver dependency.

### QUAL-192 | Per-instance named constraint modes

Use a declaration-order bit per named rule and emit checked interval plans by activity mask only for classes using the method. A changed bit invalidates a cyclic permutation. Setting the same value preserves it.

### QUAL-193 | Whole-sequence draws and dynamic rows

Share sequence emission between declaration constraints and scope draws. Carry the target through each selector and preserve unsigned bounds. Represent a two-dimensional dynamic member as nested ArrayVar nodes including a single typed leaf.

### QUAL-194 | Independent soft scalar preferences

Tag a single soft term separately in the packed graph. Normalize each preference in isolation, consider newest first after hard constraints, keep only nonempty intersections, and apply retained checks to enabled candidates before publication.

### QUAL-195 | Graph state and transactional array writes

Bind referenced non-rand handle properties as state with the existing storage identity map. Stage literal-length root sequences before solving scalar equalities and publish only after success.

### QUAL-196 | Class-qualified static references and implicit draws

Bind static member references in the C# writer and preserve a discarded function as a FuncCall. Use a common implicit receiver predicate throughout generation.

### QUAL-197 | Bit-counting predicates and failure guard replay

Reuse the ordinary expression graph with a whitelist at both boundaries. Exhaust the bounded domain or sparse one-hot positions and reservoir sample matching assignments without modifying storage until success.

### QUAL-198 | Process identity, stream ownership and shallow copies

Allocate one tagged process declaration per C# design. Bind its per-initial engine with a scoped runtime guard during synchronous calls. Reuse checked instance dispatch, object engine state parsing and dynamic shallow copying.

### QUAL-199 | Seed writeback and model-driven binary schedules

Route C# --binary requests through the existing VS_SELF_DRIVEN and VS_TIMING_LOOP host controls. Share one random expression emitter across task and value contexts, applying the pinned Verilator draw and writeback order.

### QUAL-200 | Scoped literal membership conjunctions

Use the sequence interval contract for scalar sets and hard comparisons, without changing the original single-range path.

### QUAL-201 | Pure method calls in constraint bounds

Preserve the method declaration and positional argument dependencies. Evaluate the emitted method after independent draws, intersect the results, then validate and commit.

### QUAL-202 | Type specialization and inherited cyclic activation

Intern specialization by declaration and class type argument. Reuse the checked interval draw and per-instance pending bag when an explicit activation selects one independent cyclic field.

### QUAL-203 | Type and width forwarding with explicit caller captures

Resolve both arguments in caller scope, bind metadata in the defining scope and retain explicit input declaration references.

### QUAL-204 | Positive lint-only contracts and empty scope draws

Accept the pinned positive lint contract only, run C# elaboration and generation and syntax-check the model without publishing an executable. A separate empty-tuple marker requires zero arguments, no prefix and no predicates.

### QUAL-205 | Validation-only instance randomization

Keep the null marker distinct from integer zero. Dispatch the validator virtually on the current instance, call the pre hook before checking derived and inherited predicates and the post hook only after success. Invalidate a small unsigned cyclic candidate bag when its live floor changes.

### QUAL-206 | Explicit array subsets and struct state reads

Reuse the selected operand list with an independent tag. Sample a sparse partial permutation only at the selected offsets. Bind a read-only snapshot of a resolved structure slice to the equality solver for one draw.

### QUAL-207 | Inherited array lengths and iteration predicates

Derive lengths from bounded integer candidates and invert the quotient for frozen storage. Sample raw dynamic elements without representing their domain as a signed 64-bit interval. Check only indices that exist. Resolve array activation at the class owning the storage.

### QUAL-208 | Seeded initialization of explicit X fills

Keep known initialization and bit conversions independent of context-local reset bits. Use a lazily allocated mt19937_64 stream, parse complete decimal seed and mode arguments and check errors before model construction.

### QUAL-209 | Class constraint declarations and external bodies

Check pure obligations across the base chain. Resolve definitions to the declaring class before lowering calls. Keep an explicit empty conjunction distinct from a prototype without a definition. Validate warning options before creating the build directory.

### QUAL-210 | Shared mode ownership and ordered neutral factors

Encode instance vs static allocation on constraint declarations. Store shared activation once per declaring class within each model, combine it with instance masks at use, and resolve static field references to model storage. Keep frozen sibling checks for single-target interval draws without mutating persistent modes. Select ordered lowering before the generic empty conjunction.

### QUAL-211 | Forked process scopes and deferred weighted branches

Register fork branch locals before binding. Immediate process frames save and restore the parent handle and RNG. A detached weighted loop retains one child seed per activation until parent suspension or termination. Read model operands at release, never from a vanished iteration frame.

### QUAL-212 | Guarded pins and live module queue state

Predeclare module classes, then populate their bodies after registration. Carry guard references and queue size reads into packed predicates. Sample a uniform rank across legal completions, re-read queue size on every draw and commit after checking the result.

### QUAL-213 | Bounded integer powers and inverse draws

Separate scalar relation dispatch and declaration checks into cpp_codegen_scalar_relations.inc. Reuse vsim_pow. Sample the direct relation without enumeration. For a frozen result, sample matching preimages uniformly and reject an empty set before committing.

### QUAL-214 | Joint sampling for small nested interval graphs

Retain ranges in the object graph and sample independent storage ranks after propagation. Fall back to exhaustive reservoir sampling for sparse small products, verify every predicate again and only then publish.

### QUAL-215 | Total solve order with conditional membership

Retain solve ordering and recursive conditionals in the packed graph. Topologically order the declared fields, put the earliest in the high bits and sample equally across feasible next values using one witness per suffix block. Recheck the complete tuple before publishing.

### QUAL-216 | Qualified struct members and shared union storage

Bind the aggregate to a layout and resolve fixed member offsets with struct_slice. Assign disjoint literal domains on a private copy, check frozen members, fill remaining writable bits and publish once. Alias views share the same bits.

### QUAL-217 | Whole-array uniqueness across inherited enum fields

Require a common per-index domain for whole-array uniqueness. Intersect it with declared enum labels. Apply the sparse Fisher-Yates sampler to ranks, then decode ranks across the legal intervals. Check uniqueness and membership on the actual candidate.

### QUAL-218 | Fixed handle array ordering and live queue bounds

Resolve each handle array reference and guarded binder before accepting a full order. For strict chains sample sorted subsets between frozen anchors. Reuse the identity-aware child projection solver for intervals. Resolve each queue loop independently. Intersect signed integer domains per selector value and weight each feasible branch by its legal population.

### QUAL-219 | Dynamic shift limits and sibling identity

Validate a shared unsigned count and both operations. Draw the lower min(width, count) bits under the active guard. Check the original predicate before committing staged candidates once per object identity. Use the common checked handle path for nested constraint_mode.

### QUAL-220 | Priorities across nested and inherited handles

Order contributing declarations in postorder. Enumerate feasible Boolean assignments and retain the highest-priority feasible pins in reverse source order. Independent unsigned int intervals remain symbolic. Bind aliases by storage identity before freezing fields, check all hard predicates and commit only successful draws.

### QUAL-221 | Fixed array recurrences and interface class construction

Keep unguarded equalities as paired selectors. Each finite chain crosses the low bound and thus fixes its two-state members to the type default. Reuse the interval solver for intersections and rollback. Share formal resolution for prototypes and definitions. Carry interface links and explicit base constructor calls into existing checked dispatch.

### QUAL-222 | Width parameters, wide cyclic draws and packed reductions

Specialize the value parameter before resolving method and field types. Use a 32-bit one-past sentinel for fixed foreach bounds. Key a bijection of the full unsigned domain once per large cycle. Stage a packed source with all its outputs and resolve frozen fields through a joint population count test.

### QUAL-223 | Virtual child draws and nested enum fields

Choose a solver for each dynamic descendant. Validate all reachable layouts, support a storage-free base and track live identity across a derived-to-base edge before recursive draws. For plain structures recurse over declared member widths and sample enum label sets separately.

### QUAL-224 | Implication gates and independent weighted tables

Resolve all singleton gates after hard domains are known. Intersect per-value weighted bins with legal intervals before sampling. Preserve positional initializer order and use the original live collection as a list of tickets. Stage independent draws before committing the bundle.

### QUAL-225 | Production exits and public flat access

C# binds break to the enclosing sequence by UHDM identity. Tail recursion uses a loop. The reader uses the existing VPI register and access paths. The adapter records function-only inlining separately from split class generation.

### QUAL-226 | Inherited modes and signed equality choices

Preserve the binary disjunction in UHDM. Form two equality rectangles, retain one copy of their common diagonal and sample by branch and integer rank. Number rule bits base first in a common object slot. Generate a bounded case table per dynamic class and include literal inline pins for each active subset.

### QUAL-227 | Joint queue sizing and retained handle arrays

Keep both axes as ArrayVar and preserve positional pattern boundaries. Sample contiguous scalar and length domains jointly after clipping to live frozen values. Stage retained handle contents by object identity and publish after every child succeeds. Added slots are null.

### QUAL-228 | Guarded predecessor constraints on fixed arrays

Keep loop-variable identity through packed transport. Expand procedural foreach by declared axis. Decompose fixed unsigned grids by the axes linked by predecessor constraints. Subtract cumulative minimum spacing, condition uniform independent residuals on all monotone edges, then validate original values before committing.

### QUAL-229 | Compiled startup fragments and width-aware random draws

Emit the executable untimed process body once as a compiled include on request. Record its digest. Replay header and startup guard sites separately. Fuse homogeneous unseeded random word or equal-bit packing into the destination while preserving least-significant-first stream consumption.

### QUAL-230 | Fixed-array reduction limit diagnostics

Check resolved single-axis extents on supported projected folds. Keep the default API diagnostic, isolate CLI presentation and disable cache hits under the explicit policy. Use the actual upstream expected-failure oracle.

### QUAL-231 | Forward-bound finite sets and wide nonzero random fields

Bind rules after declarations. Preserve references to the property and its enum labels. Fold positive non-overflowing integer bounds, reduce unsigned high-zero slices and unary OR tests to intervals, and union alternatives on one target. Sample unsigned wide values limb by limb and stage every write.

### QUAL-232 | Mixed row domains and complete iteration

Bind ordered index coefficients in the packed graph. Query each live row independently. Carry literal coordinates as cell domains, intersect support, and stage same-shape writes before commit.

### QUAL-233 | Guarded implications and conditional soft cancellation

Preserve guarded trees and split on disjoint feasible selector domains. Use staged sampling inside each region. Resolve soft cancellation against actual aliased storage and live receiver state.

### QUAL-234 | Element and record solve order

Check a graph of concrete declaration/index/member dependencies for cycles. Sample the selector before its supported array branch so the number of solutions below it does not bias mode probability.

### QUAL-235 | Sparse string tuples and aggregate arrays

Carry string axes and full component selections through the packed graph. Terminate nonzero-byte string components with NUL for prefix order. Bind fixed array views and retain record layout eligibility. Share one pending object map across enabled same-type handle sequences.

### QUAL-236 | Factored scalar predicates and signed literal provenance

Use existing expression sizing and evaluation on staged fields, partitioned by actual declaration. Exhaust small supports and sample larger ones with a bounded, diagnostic exit. Treat fully frozen contradictions as proven failures.

### QUAL-237 | Transactional retained handle projections

Bind declaration and member identity across foreach and size. Retain a prefix of existing handles, deduplicate by identity and publish staged children and container only after all checks. Reject ordered object handle comparisons.

### QUAL-238 | Arrays of records and nested containers

Project class-local unpacked record members into typed columns. Resolve name and expression paths against lexical owner, outer and inner indices. Use vfe.record_columns.1 for coherent sparse insertion and dynamic replacement. Keep each fixed owner's string dictionary separate. Draw and recheck retained rows before commit.

### QUAL-239 | Keyed scalar class export and protected conflict diagnostics

Apply deterministic keyed symbol projection during packed serialization in C#. Retain graph edges, runtime literals, class scope separators and source line numbers. The class conflict reporter recognizes the redacted-predicate marker. The adapter passes the key only during protected elaboration.

### QUAL-240 | Wildcard state and binary64 checks

Keep wildcard keys unsigned at their expression width. A typed declaration alone can supply a cursor. In check-only activation no member is active, so evaluate supported receiver constraints without recursively activating handles or redrawing containers. Reuse binary64 storage and per-object random state. Reject nonfinite proposals and keep numeric comparisons separate from bit reinterpretation.

### QUAL-241 | Ragged dynamic sizes and live signed state

The selected row is an explicit argument to vfe.array.row_size. Intersect bounds per subscript, check the actual frozen or staged row, then publish containers after the graph solve. Retain vfe.field_order.3 state by declaration and add in 32-bit unsigned arithmetic before signed extension for strict comparisons. Permit null self edges and diagnose active allocated recursion.

### QUAL-242 | Live recursive receivers and nested state windows

Bind each signed state operand by declaration and evaluate it through the current receiver. Prepare independent local signed-int graphs in declaration order, deduplicate enabled self edges by live identity and publish only after every receiver has a witness. Keep the original nonrecursive path free of traversal storage.

### QUAL-243 | Handle keys, paired logic keys and prefix and postfix updates

Use the canonical class typespec and identity-preserving storage. Pack complete known unsigned paired key axes in declaration order. Share the same lvalue node between a store and its implicit read, returning the old value for postfix updates. Keep assignment pattern ownership and result semantics distinct.

### QUAL-244 | Typed aliases and non-mutating defaults

Resolve supported key domains at typedef declaration. The variable keeps its own element typespec and wraps the same index typespec even under shadowing. Encode the missing-key value as a terminal TaggedPattern and use a zero-operand operation for Verilator-style empty replacement.

### QUAL-245 | Fixed module initializer placement

Fixed module declaration patterns carry one Expr operation. Validate each dimension before attaching the result. Preserve singleton boundaries and the declaration order of a rank-one assignment. A flattened dimension uses numerical low-first offsets. Reverse each descending axis independently for side-effect-free literal leaves. Reject unsupported shapes with VFE_UNSUPPORTED_ARRAY_INITIALIZER.

### QUAL-246 | Direction-sensitive fixed array copies

The same gen_assign path transfers rank-one variables and port values. Storage is ordered by numeric index. Copy once, then reverse the destination when the declared directions differ. This preserves source reads and size and avoids overlapping reverse_copy ranges. The same-direction path emits its existing assignment.

## QUAL-247 through QUAL-253 | Preserve binding context

Resolve array method iterators at the call. A projected value, an element and a sparse index may all differ. Carry actual interface specialization through forwarding, including modport visibility and subroutine imports. Preserve the access path of a selected component through child instance binding so that a lookup in one array cell cannot reuse another cell's storage. Check shape, parameter and method consumers together. The adapter records the Verilator range preference only on the explicit C# binary contract. It cannot rewrite the model schedule or its checks.

## QUAL-254 through QUAL-258 | Carry domains from declaration through iteration

The C# type parameter and its instantiated property must agree on shape. Retain a string index on ArrayTypespec when a formal is IoDecl. A queue of object handles and a dictionary of those same handles need different specializations. Only an actual class declaration owns its name. Resolve a default in the declaration environment and an override at the use. A copied map has independent entries while its contained class handles retain identity.

Use a declaration-bound cursor for associative traversal. A sparse distinct-index result contains real keys. A simple queue or dynamic variable uses an extent snapshot per iteration in the graph. The increment compares the new extent to the saved extent, so continue still checks for shrink. This deliberately follows the v5.050 V3Begin.cpp behavior for a UVM use case with otherwise undefined iteration results. No runtime change to all queue mutations is needed. The additional reads may cost time on pure loops. Benchmark before introducing effect analysis.

File input overlays sparse addresses. A completion marker cannot establish that a file image matches. Keep both original file comparisons and an independent overlay companion in the packed suite.

## QUAL-259 through 263 | Preserve type and call context

For an interface port slice, bind the selected instance suffixes in the caller before expanding the formal. Count actual argument nodes independently of separators. Reuse the existing typespec reference for a type-variable cast and for the element of a locator result queue. Keep the missing-key default separate from stored entries on integral map conversion. Complete selection before any destination mutation, especially when the source is also the destination.

A null literal needs identity beyond its zero payload. A cast function used in a void context still executes, while only a task can raise a failed-cast diagnostic. The runtime receives the actual failure site. The upstream adapter selects fatal assertion behavior at startup and the ordinary host keeps recoverable task diagnostics. The existing model completion path performs error accounting and unwinding.

## C# runtime axes and typed selections, QUAL-264 through QUAL-268

Treat runtime containers as storage with separate type, maximum and extent. A queue range [0:N] encodes its maximum index only. A flat queue emits bounded storage on demand. Evaluate incoming arguments even when the value is discarded. Refuse to fold nonlocal writes in constant function frames. Track a fixed row as declared left and right, with null reserved for a runtime axis. Static initializers belong on declarations. Lower a range on a queue as a sequence-producing PartSelect whose endpoints retain their signedness and owning receiver. Snapshot values before overwriting any overlapping slots.

Resolve body typedefs in the storage pass alongside prior parameters. Keep callable indexing separate. Preserve inline packed enum axes on PackedArrayTypespec and label widths on Elem_typespec. Combine those axes only for addressing and trace metadata. Never offset an already flat lane address by its outer index a second time. The next unification step is to share one dimension description between compile-time queries, dynamic query emission, row iteration, subscript normalization and method sizing, including selected rows and class members.

## QUAL-270 to QUAL-275 | Sequence ownership

A runtime row retains an outer domain and a separate inner ArrayVar. The frontend binds a typed or wildcard key before considering storage extent. A bare operation on a selected row uses the same receiver as a parenthesized invocation. Fixed rows carry declared direction. Loop cursor ownership is established by declaration identity and loop scope even when storage resides on the model. Module records with runtime members reuse the column path, without class lifetime attributes.

Allocation and replacement are distinct operations. Evaluate explicit sources against previous storage and publish the newly sized value after conversion. Represent row repeats with a count and one shaped row. Constant functions copy arguments in declaration order, use the formal's bounds for indexing and track result writes across optimized and general selector paths. A failed or partial frame cannot supply a scalar parameter. General typed return expressions and additional dimensions still need a shared constant-value representation.

## QUAL-279 | C# arrays and records

Use nominal typespec identity and validate every member at the packed reader boundary. Carry an explicit positional pattern marker to distinguish records from ordinary concatenations. Keep numeric handle formatting independent of the %p snapshot. Plan all scalar writes for a fixed pattern before publishing a graph. Traverse in declaration order and translate to low-index-first storage only at a leaf.

## QUAL-280 | Packed keys and function calls

Bind the packed declaration before generic concat lowering. Expand numeric keys in declared left-to-right order, casting each expression to one lane's width. Keep fixed unpacked calls as individual operands for the reader's existing staged copy.

## QUAL-281 | Portless array constant functions

Absence of an ANSI port list requires inspecting the function body for ports. Check the argument count before evaluating any calls. Maintain one result-written bitmap per invocation. Compare fixed, one-dimensional constant int arrays in declaration order, using element type metadata and matching signedness.

## QUAL-282 | Instance-specific int array parameters

Defer array binding until the formal's shape is known. Preserve every positional slot, including array expressions that have no scalar projection. Bind the value before consulting defaults and retain declaration order. Reuse the instance scope for hierarchical parameter lookup.

## QUAL-283 | Typed string, wide and packed record parameters

Keep variable-length text separate from constant numeric storage. Attach a string typespec to an elaborated text leaf so native comparisons are lexical. Leave ordinary source literals context-sensitive. Packed records bind only with a shared nominal layout.

## QUAL-284 | Return fixed arrays by position

Lower proven whole-array returns as assignment patterns using the existing constant interpreter and a completeness check. Require matching leaf type, sign, width and cardinality. Unsupported runtime calls get VFE_ARRAY_RETURN.

## QUAL-285 | Bind interface aliases through actual receivers

Elaborate a requested interface once per enclosing scope before consuming its type. Carry the concrete scope alongside the restricted method table. Map an array view by declaration position, then take typedefs and parameter fields from that receiver only.

## QUAL-286 | Check multidimensional override shape

Reuse the constant-pattern walker with exact extents at each depth for overrides. Check the dimension product before growing the stride, then match actuals by each axis and copy the declaration-order elements.

## QUAL-287 | Inherit interface port headers and resolve concatenation widths

Share header classification between caller binding and formal expansion. Stop inheritance at explicit directions, preserve modport restrictions and compute concatenation widths recursively without evaluating live values.

## QUAL-288 | Context-size integral masks and check delayed interface outcomes

Share the existing explicit-parameter coercion rule with numeric casts, typed casts and fixed-pattern leaves. Inspect the original expression before resizing so a fill literal and a sized bit remain distinct.

## QUAL-289 | Fixed array fields in constants and nested type aliases

Materialize the actual interface once before resolving a dependent typedef. Preserve its original identity across re-exports. Record array types keep declaration bounds and element signedness. Use declaration-order high lanes for constant projection and preserve the unpacked range in UHDM.

## QUAL-290 | Interface header nets, modport paths and generated consumers

Collect data declarations through transparent generate regions in both module elaboration and interface views. Formals reuse specialized header types and derive access direction from the selected view. Keep named views on their original storage and check enclosing interface bindings before inferring implicit wires.

## QUAL-291 | Unpacked record slices and signed storage bounds

Project storage through the existing multidimensional select lowering while retaining array ranges in the graph. Apply typed constant patterns at the assignment boundary. The native type width computation now shares array_bound with storage allocation, measures distances without signed overflow, and rejects illegal widths before multiplication.

## QUAL-292 | Context-sized packed record assignments

Use one field-to-cast conversion for packed array patterns and flat record patterns. Match explicit keys to the declared order, fill defaults only for omitted fields and keep runtime operands live under continuous assignment.

## QUAL-293 | Constant declaration defaults in unpacked records

Evaluate supported integral member defaults at the definition in the specialized scope. Index them by member identity. A variable without a declaration initializer receives the complete initial value. An explicit pattern default takes precedence over an omitted field fallback.

## QUAL-294 | Specialized interface widths through nested receivers

Unwind post-dot selections when demanding a localparam dependency. InterfaceReceiver follows lexical lookup only at the root, then traverses concrete bindings. Resolve typedefs and signal declarations in separate direct dictionaries and multiply only a known fixed extent.

## QUAL-295 | Resolve integral record pattern type keys

Share BindAtomKeys between constant evaluation and contextual record assignment. Resolve repeated types separately from explicit fields, then bind by integer atom and signedness. Replication counts expressions only. SeparatedSyntaxList.Count also counts comma tokens.

## QUAL-296 | Place constant array keys and spliced ranges

Stage a new LocalConstArray until placement succeeds. LinearIndex1D translates explicit keys and source indices separately. Occupancy disambiguates zero from missing and rejects overlap. Delay default fill until all explicit spans have been placed. Scalar selects use the usual constant coercion.

## QUAL-297 | Resolve class member types in the selected specialization

The same ClassMemberType path serves direct declarations and parameter type expressions. Cache the actual definition scope. Materialize a dependent local type only after the value parameter. Guard an early typedef-only request against re-entry and reuse it in the regular class pass.

## QUAL-298 | Canonicalize caller class arguments

Normalize integer parameter references before lookup. For a scalar logic default, key a vector specialization by state, sign and both declared bounds. Keep scalar and one-bit packed vector identities separate.

## QUAL-299 | Keep full packed record values in class specialization identity

ValueTemplate separates integer defaults from required packed record parameters. The cache includes every configuration bit. Use EmitParameter to populate specialized fields with the same width and signedness conventions as a module. Retain the strict host check for a finish that preempts another ready process.

## QUAL-300 | Bind static members to concrete class specializations

Resolve the selected class definition before binding a method or storage. Write the declaration edge on FuncCall, TaskCall or RefObj and use the resolved name for explicit specializations. Reject an absent member instead of falling through to a same-named free function.

## QUAL-301 | Select the declaring class through nested scopes

Resolve a qualified receiver using only the enclosing class body or elaborated package dictionary. Identical leaf names in different scopes keep distinct declaration edges.

## QUAL-302 | Distinguish type template declarations from executable defaults

Publish the executable class list after elaboration. Traverse existing packed edges iteratively from design and concrete classes, including parent links for static references. A default with no path remains visible in the declaration factory, outside the executable roots. Avoid a graph walk when there are no type templates.

## QUAL-303 | Required type parameters and concrete bases

Defer required class bodies. Resolve the base after binding formal types and follow concrete extends edges to detect cycles. Limit recursive class application to 64 active resolutions.

## QUAL-304 | Typed associative keys supplied as class type parameters

Use the caller source manager for override dimensions. Keep state domain, signedness, explicit ranges and direction in the specialization key. Reuse ConstBits.ResizeWithExt for typed literal indices of int-valued maps.

## QUAL-305 | Enum class identity, static map storage and inherited constants

Use the enum typespec object ID within a single elaboration. Walk Extends for class enum labels and stop at a hiding declaration. Fold simple receivers only.

## QUAL-306 | Enum order and names across class specializations

Restrict early enum queries to an enum variable without receiver effects or arguments. Preserve enum label spelling on direct endpoint name queries. Use the numeric path only for declaration endpoints up to 64 bits.

## QUAL-307 | Enum navigation inside constant functions

Retain the declared enum alongside each constant-function slot. Resolve chained methods against that declaration and use a separate string result for name.

## QUAL-308 | Runtime enum method chains and packed fields

C# emits a typed PartSelect or method result as Prefix. The shared generator reads the enum declaration and base width and evaluates each receiver and scalar step once. Lookup uses declaration order with unsigned 32-bit steps and returns an empty name for a nonmember.

## QUAL-309 | Queue and dynamic input defaults

ANSI and body ports use the same BindFormalType. Preserve singleton braces via QueueValues. Native sequence_argument shares sequence assignment staging and copies compatible actuals by value, including across queue and dynamic storage.

## QUAL-310 | Nominal literals and aggregate enum presentation

Preserve the literal Typespec through the packed graph. Use typed FmtArg metadata for enum labels and object snapshots while retaining ordinary numeric conversions. Inspect the class field declaration directly.

## QUAL-311 | Synchronous forever with a loop-local break

Reuse the loop-label stack for continue. A structural scan stops at nested loops and forks, so their breaks cannot authorize an endless outer loop. Reject delay inside this lowering with FOREVER_TIMING.

## QUAL-313 | Bind explicit scalar modport views

Keep the external member on the flattened formal and path components on its high connection. Specialization provides the element width, while the declared modport direction still controls write checks.

## QUAL-314 | Arrayed interface connections and fixed-bit clock drivers

ConnectInstancePorts now shares scalar, named, ordered and wildcard binding, then selects packed lanes by declared position. The native scheduler tracks a single timed dependency through fixed one-bit port selects, without a synthetic clock.

## QUAL-315 | Instance arrays and whole unpacked words

Keep module-array names separate from interface types. Reuse the bounded constant dimension expander. Select a whole parent element for each 1D unpacked connection by declaration position and preserve its index on writes.

## QUAL-316 | Packed slices and concatenated destinations

PackedPortRange validates constant endpoints. BindSelectedLane locates the left-to-right connection fragment and reuses SetPackedLane for reads and writes.

## QUAL-317 | Unpacked parameter slices in local constants and overrides

CopyArraySlice resolves simple and indexed ranges with widened endpoint arithmetic and copies a bounded sequence. Pattern splicing retains its separate low-to-high extension semantics.

## QUAL-318 | Packed words in fixed unpacked arrays

BindFixedInitializer consumes unpacked dimensions before interpreting a packed word. LowerExprAsStmt retains top-level element boundaries and feeds the existing whole-RHS staging path.

## QUAL-319 | Rooted and enclosing module references

Keep the lexical path in packed UHDM. The shared hierarchy_root walk distinguishes absolute and enclosing module paths before selecting any member or slice.

## QUAL-320 | Resolve array storage through generated hierarchy

Register generated scopes and iterations as children. At module level, perform stable ordering of processes and continuous assignments after child creation. ArrayChild permits unambiguous Verilator loop shorthand without duplicating physical storage.

## QUAL-321 | Restore scope randomization with enum targets

Dispatch scope draw operations by their existing graph identity before inferring receiver methods. This keeps sizing and expression emission consistent.

## QUAL-323 | Scoped integral class specializations and factory returns

Key a value template by its declaring class node. Resolve actuals in the caller and use ConstBits.Resize before interning in the declaration scope. Re-enter that same environment for method-local self types. Emit typed formals through the existing parameter serializer.

## QUAL-324 | Resolve dependent class constants through concrete owners

Evaluate a parameter expression with the caller's source manager. Follow the alias to its owner, read only that body's members, and pass a checked static getter to the existing constant function evaluator. Keep nested argument resolution bounded.

## QUAL-325 | Forward class layouts and render the dynamic integral object

Forward value formals before selecting the base. Evaluate package-qualified class actuals in the caller. Materialize simple alias bodies on demand. For an integral class family, retain a numeric handle and render the dynamic object through a virtual writer, derived fields before base fields. This is a shared consumer change exercised with C# graphs.

## QUAL-326 | Bind multiple class type ports in declaration order

Reused the existing argument resolver for ordered type lists. Defaults see an incremental declaration scope. Normalize named arguments to declaration order before building the specialization and serialize each binding as a separate parameter.

## QUAL-327 | Resolve bases supplied by a formal class type and inherited static slots

Resolve unqualified bases in the new class's formal bindings before the lexical namespace. Keep inherited static storage in the declaring class. Walk nearest ancestors first and stop when another declaration hides the member.

## QUAL-328 | Mixed and multiple integral class parameters

Convert each value actual once at its declared width. Resolve defaults using the preceding type and converted value environment. Use the same ordered record to intern the class and emit packed parameters. The existing mask bound applies to direct [W-1:0] field and method dimensions.

## QUAL-329 | Preserve associative aliases through class defaults, unit and package scopes

Resolve the element and index types together before import. Use the same canonical integral descriptor for explicit class types and declaration-site aliases. Preserve nominal class and enum identity.

## QUAL-330 | Executable reachability through class helper types

Conditional publication covers applied classes too. The factory retains all declarations. A default body creating a specialization no longer anchors an otherwise dead cycle in AllClasses.

## QUAL-331 | Qualified class specialization with caller arguments

Use a pre-resolved declaration for package-qualified vectors, keeping the same type and value conversion, interning and recursion controls used for ordinary applications.

## QUAL-332 | Abstract class methods with specialized signatures

The versioned vfe.pure_method.1 class attribute names a pure method. Preserve the specialized IO signature. Traverse the existing deduplicated base and interface graph to validate concrete implementations. Emit the prototype with = 0 rather than an executable default.

## QUAL-333 | Qualified bases in nested classes

Use the declared base's member environment and the derived enclosing class's lexical bindings. Bind and intern string types without treating their nominal handle width as arithmetic width.

## QUAL-334 | Nested classes extending a specialization

Keep the nested declaration's registry key independent of lexical lookup. Both qualified and applied base member views now walk the same declaration edges and retain the derived type environment.

## QUAL-335 | Continuous constant unpacked arrays

Resolve a constant array after checking for nearer runtime declarations. Preserve source declaration order and use the destination left bound and direction to form each BitSelect. Share the cell builder with procedural fixed patterns. Preserve delay and source metadata.

## QUAL-336 | Package method declaration order

Share the declaration and body passes for compilation units, packages and modules. Keep binding the exact method node across serialization. Preserve task-as-function diagnostics.

## QUAL-337 | Detached class input handles

Create a child list local to each immediate initial only when the design needs method forks. Each child holds its own copied handle and seed. Evaluate an optional field comparison at release. Restore the parent RNG and process using scoped guards. Destroy pending captures on termination.

## QUAL-338 | Inherited nested types and local enums

Look up qualified types through the declared base links and stop at a nearer non-type. Never borrow a lexical parent's symbols. Populate early data-only class bodies once and reuse the existing class environment in the normal pass.

## QUAL-339 | Nested external functions and tasks

Use the existing syntax printer with trivia disabled to check individual formal spellings after comparing kinds, directions and names. Treat absent and empty input lists equally. Preserve ownership of out-of-block implementations when populating methods.

## QUAL-340 | External constructor and result specialization

Keep a reusable set of out-of-block syntax definitions and a separate record of matched prototypes. Each class method owns its resolved signature. Resolve prototype types under the specialized class and elaborate body syntax with its own source manager.

## QUAL-342 | Unsigned class keys and external factories

Use a single canonical word identity for explicit, alias and default type arguments. Preserve the int or integer state domain and sign. Match an external self-application symbolically before binding the class declaration in each concrete specialization.

## QUAL-343 | Compilation-unit package types in modules

Capture import prefixes by source tree. Resolve candidate types lazily through a lexical parent outside the module table. Avoid copying synthetic or privately imported aliases. Qualified actuals consult declared package members.

## QUAL-344 | Package bases and external methods

Use a shared external-definition registry keyed by complete owner path. Resolve package members before aliases can request a specialization. Check orphan declarations after modules have forced package loading.

## QUAL-345 | Typed allocation and extends inputs

Preserve the selected constructor as a method function call with a class-linked prefix. The receiving base handle does not determine allocation. Store base inputs on each inheritance edge so they cannot shift derived formals.

## QUAL-346 | External constructor defaults and real type arguments

The prototype owns constructor input defaults. Verify repeated literals before resolving the declaration in the concrete scope. Keep real distinct from all integral specialization keys.

## QUAL-348 | Mixed declaration axes in procedural foreach

Bind sparse procedural iterator lists against the full declared shape before filtering omissions. Preserve zero-iteration bodies under a false condition for downstream validation.

## QUAL-350 | Nested packed member foreach

Store axes by TypespecMember identity while emitting the record. Walk the selected declaration and consume simple fixed indices before mapping remaining positions to loop variables. No header or graph format change.

## QUAL-351 | Whole-loop breaks and string bounds

Map each active multi-axis foreach to its innermost loop while lowering the body. Allocate the escape flag only if a break targets that loop. Initialize on entry and check after each child before any increment. Explicit nested loops own their jumps.

## QUAL-352 | Constant function fixed foreach

Constant iteration shares the statement budget, visits named dimensions only, restores shadowed indices on every exit and propagates break through the entire foreach. The rank bound is 64. Only declaration bounds are read from runtime module storage.

## QUAL-353 | String bounds and elaboration output

Buffer displays for a direct parameter evaluation. Expose completed events through UhdmDatabase.ConstantDisplays, outside packed persistence. The CLI renders them to stderr after successful elaboration.

## QUAL-354 | Constant nested packed record iteration

Bind the element typespec and array axes in the constant call scope. Fill a temporary declared-order image and commit it on success. The procedural and constant paths consult the same packed field axes and retain local selector identity.

## QUAL-355 | Class record matrix iteration

Recognize nonrandom matrix layouts separately from randomized column aliases. Resolve explicit this from class scope. Preserve the original strides and drop already selected dimensions only for loop bounds.

## QUAL-357 | Unsigned sparse record owners

The high word identifies a record and the low word its member key. Outer next seeks past the maximum low word. Copy the outer cursor for inner traversal and compare the upper word before exposing each entry. Existing ordered map first/next and packed graph operations suffice.

## QUAL-358 | Constant string results and decimal formatting

Per-call string storage carries named function results through assignments and explicit returns. Decimal formatting interprets the operand at its declared signed width.

## QUAL-359 | Independent sparse record member traversal

Save the owner in the high half of a 64-bit lower bound. Short-circuit exists before next to preserve zero. Check high words at each iteration. Retain the enclosing cursor fast path.

## QUAL-360 | Fixed byte literals and integer atom signedness

Emit declaration-order positional patterns for byte literals. The shared generator checks the matching atom typespec before falling back to signed defaults. Only C# graphs were tested.

## QUAL-361 | Wide string casts in the C# consumer

Use the existing string-to-words conversion directly at the integral cast width and mask unused high bits before fitting to the parent context. No solver or new dependency.

## QUAL-362 | Separate literal and dynamic text widths

Module text parameters preserve destination type during binding. Constant evaluation and expression lowering now share direct literal equality. Plain dynamic string assignment removes zero bytes independently from unpacked byte array handling.

## QUAL-364 | Packed fields and dynamic string formatting

Share append_string_field between display and sformatf. Preserve field size and dynamic StringTypespec through the C# graph, without changing casts to strings.

## QUAL-365 | Typed associative owner and member queries

Use a vfe.sparse_rows.1 split marker and vfe.sparse.1 query family. Seek to the next owner with upper_bound on its largest key, so UINT_MAX is safe. Read-only access never uses operator[].

## QUAL-366 | Typed sparse navigation and missing-value warnings

Stabilize a member selector before the cursor store. Reuse typed lvalue emission for successful seeks. Report VSIM_ASSOC_MISSING on sparse value reads only. Explicit defaults are outside this projection.

## QUAL-367 | Typed map selection, enum values and format arguments

Carry ConstBits alongside legacy scalar lookup. Require shared declaration identity on both conditional arms. Bind the selected element domain independently of the index type. Format typed numeric enum expressions once and preserve their numeric representation.

## QUAL-369 | Text locators and pure sort keys

The packed call keeps the value iterator separate from the map domain. The consumer collects string values or complete keys before writing the result so aliases remain readable during traversal.

## QUAL-370 | Local query initialization and iterator predicates

Carry inherited activation lifetime separately from class receiver type. Emit declaration-order patterns and locator projections through the same native routines as explicit assignments. Place static function storage at startup and automatic block storage in its C++ scope.

## QUAL-371 | Projected scalar casts and fixed-axis folds

Fixed integer fold chains with identical associative operators and identity leaf projections preserve width under regrouping. Validate rank and operator identity before flattening. Retain projected casts and bind their arguments to the iterator.

## QUAL-372 | Single evaluation of class membership subjects

Retain one method subject under VpiInsideOp. Bind a ClassVar iterator to the existing checked call path. Snapshot source handles and stage output before replacing an aliased queue.

## QUAL-373 | Single evaluation of integral function membership

Reference implementation review used [Verilator v5.050 V3Width.cpp](https://github.com/verilator/verilator/blob/848d926ebd4addacacd294dc84e35d9d4ae8078c/src/V3Width.cpp#L3498-L3614) for materialization of impure subjects before comparison, [Surelog CompileExpression.cpp](https://github.com/chipsalliance/Surelog/blob/09a23194c3b189640dc15de2a79c050b9e81923b/src/DesignCompile/CompileExpression.cpp#L3004-L3026) for traversal of every set member and [Slang OperatorExpressions.cpp](https://github.com/MikePopoloski/slang/blob/1130e4d42f799d2915b3253dfa9ff429f8cd3e14/source/ast/expressions/OperatorExpressions.cpp#L1767-L1825) for single subject evaluation and recursive membership. Surelog represents a pair of endpoints with vpiListOp. We retain both endpoints using the existing Range schema. This was source review, no new Surelog execution or graph equivalence claim.

## QUAL-374 | Text and unequal-width sequence membership

Use context to distinguish string literals from packed bit strings. Compare integral elements in the common width with sign extension only for two signed operands. Do not change candidate sampling or constrained-random key domains to accommodate membership expressions.

## QUAL-376 | Full text projection keys and integral iterator selections

Compare complete projected text keys while retaining source values. A numeric reduction receives the original string and masks the projected result at its computed width. Source review used V3Width.cpp array clauses, Surelog CompileExpression.cpp built-in methods and Slang source/ast/builtins/ArrayMethods.cpp ArrayUniqueMethod and ArrayReductionMethod at the QUAL-373 revisions.

## QUAL-377 | Class key projection and index identity

Resolve a HierPath with independent receiver and member identity. Bind the path prefix to the iterator, snapshot the source and append original handles or indices on first key insertion.

## QUAL-378 | Nested packed record locators

Compute the absolute slice from nested relative ranges. Preserve wide iterator storage and use a source snapshot to select intact values. No schema extension.

## QUAL-379 | Typed associative results at automatic declarations

Attach the associative array typespec to a scalar return variable, match element and key domains independently and preserve the declaration call into the block. Inherit default lifetime across loop scopes.

## QUAL-380 | Array result shape on loop entry

Preserve the element variable kind, fixed bounds and sequence kind through ArrayTypespec. Separate table constant construction from automatic declaration calls.

## QUAL-381 | Automatic scalar re-entry and static locals

VpiAutomatic on routine and declaration records inherited and overridden lifetime. A vfe.static_local.1 attribute identifies module routine statics even when inherited flags are absent in older graphs. Scalar automatic initialization executes at each sequential block entry.

## QUAL-382 | Explicit static function result identity

Attach vfe.static_result.1 on supported explicit static module scalar returns. Emit a model field with an alias in the function body. Keep automatic return slots independent.
