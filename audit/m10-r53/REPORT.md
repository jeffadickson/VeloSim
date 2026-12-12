# Independent engineering and qualification audit — M10 r53

## Executive verdict

**Do not use the reported 586/1112 as a qualified conformance result.** The exact
eligible list, reported-pass identities, upstream suite revision, harness and raw
runs are unavailable on this workstation. **Zero of the original 586 passing
tests have been independently checked, all 586 remain unverified, and none can be
called a confirmed false pass from this audit.** The 526 other original cases
cannot be individually classified without their identities and logs. New probes
demonstrate compiler defects, but do not identify which original results are
affected or justify extrapolating a replacement pass rate.

The pinned implementation accepts important unsupported behavior as success:
constrained randomization does no work, delays disappear, final blocks disappear,
and four-state system-task output disappears. These are incompatible with broad
high-reliability simulation qualification. Working subsets exist; qualification
must specify and enforce their boundaries.

Production baseline: `e4122df8c6a50d3fe879f9030597b2e0cbb19f37`.
Frontend: `759c1e279951d9c545538b4042e810a1f6cb0c47`.
Initial audit branch: `7ba75bae76e9f413a0508e32c62a3ec8db418cc9`.
Audit tool checkpoint: `f689f1e` (binary and input hashes in attempt records).
All production findings refer to these pins, not Claude's evolving checkout.

## Measurement and baseline reconciliation

| Historical statement | Independent reconciliation |
|---|---|
| r20: 658 passes, 144 later called false | `658-144=514`, not 513. One-test discrepancy unresolved. |
| r20 status table | `658+213+115+66+40+15+8=1115`, three above 1112. |
| r22: 504 plus nine isolated fixes | `504+9=513`; this is an adjusted count, not an identified single-run result. |
| r22 status table plus 513 | `513+310+205+37+29+7=1101`, eleven below 1112. |
| r40 | Three reported C++ OOM flakes were retried; raw first outcomes unavailable. |
| r44 | Interrupted/hung jobs and isolated retries; no complete immutable run available. |
| r50 | Single-run 578 versus retry-adjusted 581; retain both if importing. |
| r53: 586 | `1112-586=526`; arithmetic is consistent but identities and contracts are unknown. |

Source: `docs/milestone10-completion-plan.md` at the production pin. Counts are
historical claims, not fresh audit measurements. Root-cause estimates in that
document are approximate and may overlap; they cannot assign an exclusive cause
to the 526 cases. No original suite or expected output was changed.

Missing inventory: exact Verilator Git commit and dirty-state snapshot;
`test_regress` including `.pl` oracles and custom mains; `eligible.txt`;
`run-all.ps1`, `run-one.ps1`, `classify.ps1`; original `eligible-r53.txt`;
per-test stdout/stderr, commands, generated artifacts and prior raw r20/r22 runs;
defines, include directories, tops, state/timing/assertion policies and seeds;
first outcomes and every retry. Both the documented scratch path and corresponding
current-user scratch path were absent. The audit repository contains none of
these harness files. No substitute upstream suite was called the original suite.

## Independent build and test boundary

Linux sources were exported from the exact pins into a new Linux-native root.
Clang 19.1.1, CMake 3.28.3, Ninja, libstdc++ 14 and one build worker were used.
Generated models are separately compiled with Clang 19 at C++20 `-O3`, explicit
loop/SLP vectorization and `-pthread`. The compiler/frontend build uses C++26,
`-O3 -DNDEBUG -march=native`. Enabled vectorization is not verified SIMD coverage.
No performance speedup claim is made. Windows .NET tests target .NET 10; installed
SDK selection and exact package locks are retained.

The unmodified compiler build fails at `cpp_codegen.cpp:1240`: `std::memcpy` has
no declaration. The explicit build-only adaptation `-include cstring` permits
the pinned source to build without production edits. It is a dependency/header
portability issue, not evidence that an unmodified clean build passes.

The adapted default build registers eight CTests. Seven execute and pass,
including `compiler_codegen`; `vfe_cpp_tests` is registered but its executable is
excluded from the default build. An explicit attempt to build it fails on a
recursive `JsonValue`/`std::pair` incomplete-type error in the pinned frontend
tests with this Clang/libstdc++ combination. Thus the complete CTest command is
**7 passed, 1 not run, nonzero exit**, not 8/8. The compiler test uses explicit
CHECK macros, not disabled release assertions, but predominantly checks generated
source fragments. Its success does not establish end-to-end behavior.

`VELOSIM_COVERAGE` and `VELOSIM_SANITIZERS` attach to `velosim_options`, while
`velosim_compiler`, `velosim_cc` and `vfe_cpp` do not link that interface target.
Turning on these options alone does not demonstrate compiler instrumentation.
The separate audit instrumentation script supplies global compiler/linker flags;
compiler instrumentation and generated-model instrumentation are distinct scopes.

## Demonstrated findings and priority

Each probe has an independent declared contract, fresh generation/compile/link/run
directories, exact output and exit evidence. `evidence/results.jsonl` and the CSV
mapping identify attempts. Original affected-test mapping is intentionally empty.
Generated excerpts and source references are retained in `evidence/excerpts.txt`.

| ID / priority | Evidence and impact | Smallest effective corrective action |
|---|---|---|
| F01 / P0 | `rand_one`: expected `r=1 x=1`, actual `r=1 x=0`, exit 0. Contradictory constraint also returns 1. Inherited callbacks stay 0. `rand_mode(0)` is emitted as a getter and remains 1. | Reject unsupported randomization/constraint forms now; never return solved-success without solving and checking constraints. Preserve typed rand qualifiers/constraints in lowering before adding a solver. |
| F02 / P0 | Class `$error("AUDIT_ERROR")` prints ordinary text and leaves exit 0; the equivalent module sets `_aborted` and our host exits 1. Class immediate assertions emit invalid C++ referencing outer model members. | Centralize diagnostic/failure state and source context for module/task/class paths. Make batch host observe that shared state. |
| F03 / P1 | `$finish` prints `BEFORE` then `AFTER`; `FINAL` never runs. Independent Icarus prints `BEFORE`, then `FINAL`, without `AFTER`. | Terminate the active HDL process on finish and execute registered final processes once through supported shutdown. |
| F04 / P0 | Four-state `$display` is silently discarded; both X/Z probes exit 0 with empty stdout. External-port probes independently expose `$isunknown`: one emits invalid C++ (`Lv<4>` assigned to `Lv<1>`), another returns an unknown value displayed as 0 rather than the required known 1. `Gen4::SysFuncCall` returns its first operand for every system function; `SysTaskCall` silently drops tasks other than finish/stop/fatal. | Hard-diagnose unsupported calls in every backend; implement typed dispatch and externally verify four-state values. Prevent mode switches from laundering failures. |
| F05 / P0 | `#2` reports time 0 instead of 2000 ps; initial NBA reads 1 both before and after `#1`, expected 1 then 2. Generated code stores NBA shadow but never suspends/commits at the requested deadline. | Reject procedural timing until an actual process/event scheduler implements active/inactive/NBA/timed regions. Honor or reject accepted timing CLI options. |
| F06 / P1 | Dynamic force RHS remains 0 after its source changes to 1. Icarus produces 1; net release restores 0 in both. This is already acknowledged as open in r48. | Diagnose nonconstant force RHS or register its dependencies and continuously update the forced driver. Preserve variable/net release distinction. |
| F07 / P1 | Packed signed struct-array member prints 14 for stored four-bit -2; width is correctly 4. | Trace signedness through member resolution and formatting, with the same entity/type used by reads, writes, `$bits` and method consumers. Distinguish representation from signed interpretation. |
| F08 / P1 | `$not_a_real_system_task()` disappears; generation, compile, link and execution all succeed, stdout is `PASS`, exit 0. No extension implementing it is registered. Independent Icarus rejects the missing task at execution. The unresolved-function control, in contrast, hard-fails generation. | Require an explicit supported-task dispatch or registered extension; unknown operations are errors. |
| F10 / P1 | Under an unknown condition, two identical Z arms must merge to Z. The external equality flag is 0 in VeloSim and 1 in Icarus. The same host correctly observes the separate case-equality control. In `velosim_lv.hpp:269–277`, the merge preserves identical known bits only. | Compare the complete four-state encoding of each arm. Exhaust the scalar truth table, then test mixed per-bit vectors. |
| Q01 / P0 | Missing original oracle, identities and immutable run provenance; arithmetic discrepancies and retry-adjusted historical counts. | Recover and freeze the exact suite/harness; run the checker and positive/negative controls before serial replay. Publish first outcomes and retries separately. |
| Q02 / P1 | Clean build/header failure, missing registered frontend test, frontend test portability failure, and incomplete instrumentation propagation. | Include direct standard headers; build every registered test; verify effective target instrumentation rather than option values. |

P0 means a qualification blocker or a silent-success mechanism, not a claim that
every design is wrong. `$error` is allowed to continue; immediate assertions with
default `$error` behavior need not universally terminate under IEEE semantics.
Our stricter assertion-stop probe tests an explicitly declared batch policy.
`assert_module` emits `AFTER` after setting finish/abort flags: report this as
inconsistent batch termination, not an unconditional language violation. The
class diagnostic-state inconsistency and invalid C++ are separate demonstrated
problems. `$stop` is interactive in some simulators; this audit explicitly selects
noninteractive failure and uses Icarus `vvp -N` for the corresponding reference.

The replay-equality randomization probe passes because the field never changes.
That necessary equality is **not** evidence of valid randomization or saved-state
replay. Generated methods return integer zero for state and do nothing on restore;
no solver/state correctness is inferred. Hand-derived fixed constraints avoid
probabilistic assertions. Icarus 12 does not support the needed class constraints;
unsupported reference compilation is never called a successful comparison.

Additional static risks are not promoted to demonstrated failures: compatibility
APIs such as `randSeed`, `fatalOnError`, `errorLimit` and context `assertOn` are
empty; a broad system-function no-op set includes timing checks and coverage
operations; the CLI accepts and ignores timing/X/assertion switches; cyclic
combinational and edge-settle loops have finite iteration budgets; the STB host
returns zero after its callback loop without explicitly examining model abort
state. Each needs a reachable contract test in the corresponding supported mode.
Conversely, many apparent zero/default fallbacks follow `err(...)` and the CLI
rejects `EmitResult` errors before writing output; they are recovery values, not
automatically silent miscompilations. The `missing_call` control demonstrates
that distinction for ordinary unresolved function calls.

## Actual compiler architecture and completion path

```mermaid
flowchart LR
  SV[SV plus CLI policies] --> P[Frontend parser and CST]
  P --> E[Elaborator: typed nodes and lowering]
  E --> U[In-memory UHDM-like graph]
  U --> G[Gen: two-state code generation]
  U --> G4[Gen4: separate four-state emission]
  G --> H[Generated C++ model and embedded runtime]
  G4 --> H
  H --> C[Independent C++ compile and link]
  C --> D[Batch or STB host]
  D --> O[Test-specific oracle and provenance checker]
```

Name resolution is partially consolidated: `resolve_path` is a facade over
`resolve_cls_hier`, a special array-member path and `resolve_hier`, not yet the
single element-by-element typed walk described in the plan. `base_of`, `parse_lv`,
width/sign inference, real/string detection and method resolution still take
different routes. The passing indexed-hierarchy and modport probes establish
useful bounded improvements. The signed-member mismatch shows that resolved
storage and preserved bit width do not suffice to preserve interpretation.

The immediate priority is capability enforcement and measurement, not a wholesale
rewrite. Introduce a supported-feature validation pass that emits an error for
nodes, qualifiers, task calls or CLI policies the selected backend cannot honor.
Do not publish a header after such a failure. This can stop silent acceptance
before larger architectural changes land.

Place checks before lossy frontend lowering too. In the pinned frontend,
`elaborator.cpp:10665–10675` skips a default entry when lowering an associative
pattern. A downstream validator cannot infer a default entry that has disappeared.
Preserve it or diagnose the unsupported construct at that boundary. This is a
source-inspection finding without an end-to-end probe.

Incrementally make resolution return one typed entity with storage identity,
width, signedness, real/string/class/container kind, state domain and lvalue
capability. Route read, write, width, call and `$bits` consumers through it while
retaining intentional interface aliases. Add invariants and cross-consumer tests
at each migration boundary; avoid mutating global resolver scratch state during
type queries. Once stable, use a typed lowered IR between elaboration and both
backends so unsupported nodes and coercions cannot disappear in string emission.
Do not mistake an enum of resolution cases for complete type/capability checking.

Multi-model/concurrent-host use is unqualified here: generated `_g_top`, the
global runtime instance and shared RNG are additional state boundaries to assess.
They are static architectural risks, not newly demonstrated concurrency defects.
No throughput, contention, multithreaded scheduler or target-hardware claim follows
from these single-worker batch probes.

Timing needs an end-to-end process model: frontend delay/event nodes, continuation
state, active/inactive/NBA queues, timed wakeups, combinational settling and host
deadlines must agree. STB's callback-driven deadlines cannot recreate HDL delays
already erased before code emission. Finite settle loops need explicit exhaustion
failure; a callback/runtime host must also propagate HDL failure, not merely
`gotFinish`. This audit does not claim to have exercised a live STB/CLR host.
The separately built native scheduler/IR shared libraries are not linked into
the direct compiler's generated model path; their passing ABI tests cannot
establish HDL timing conformance for this backend.

Randomization likewise needs preserved constraint IR and per-object state/callback
semantics before solver integration. Reuse evaluation should compare maintained
frontends/solvers and licensing against the actual required SystemVerilog subset;
this audit does not authorize adding a dependency or replacing the frontend.
Until qualified, report this feature as unsupported rather than successful.

After capability enforcement: (1) recover exact oracles, (2) qualify deterministic
numeric/resolution subsets, (3) add event scheduling and termination, (4) preserve
and solve randomization constraints, (5) qualify wider containers/SVA and the long
tail. Gate each capability on normal CLI-to-executable behavior, negative tests,
independent references and the unchanged suite. Source-fragment CTests remain
useful structural checks but cannot be the acceptance oracle.

## Qualification tooling and limitations

The audit tool uses .NET Process `ArgumentList`, asynchronous stream reads, SHA256
and System.Text.Json. Existing platform facilities avoid custom shell quoting,
hashing and serialization libraries. See the primary API documentation linked in
README. FsCheck supplies generation/shrinking; NUnit and Coverlet exercise the
checker. Stryker.NET mutates its acceptance predicates. No product code changed.

An independent reviewer found three acceptance holes in the first checker:
duplicate phases could replace compile/link, negative labels could inflate
positive totals, and input hashes were not anchored to manifest sources. All
three were reproduced by failing tests before correction. The host also now
returns 124 when its evaluation budget expires without completion. Final evidence
validation binds manifest, source, driver, generated-header, compiler, C++ compiler
and tool hashes to a local inventory and requires the exact phase order/verdict.
This is content integrity against accidental/corrupt evidence, **not cryptographic
attestation of trustworthy execution**; a malicious party can fabricate all local
files. Dynamic libraries, OS and compiler installation closure are not fully hashed.

The importer is deliberately **snapshot-only**: it validates 1112 unique eligible
IDs and corresponding upstream `.pl` oracles, requires exact normalized status
rows and stable file hashes, and never executes original scripts. It does not
reconstruct unknown custom drivers, variants, flags, expected diagnostics or
original run history. Exact-suite replay adapters remain blocked on those inputs;
the documented commands perform safe import and manifest-based independent replay,
not an invented substitute for upstream test-specific contracts.

First outcomes are retained separately from reviewed/fresh retries. The first
batch used the earlier checker format and is not retroactively upgraded to final
provenance claims. Some first-batch driver copies predate the external-observation
extension; each raw driver is preserved. Final compact evidence identifies the
actual binary/tool hashes used by each batch. A passing new probe never counts
as an original-suite pass, and a failing new probe never counts as an original
false pass.

Seed provenance: the early and reviewed primary batches recorded campaign label
0 but their host did not explicitly seed the runtime. The actual fixed runtime
default is `0x9e3779b97f4a7c15`; `rand_replay` explicitly calls `srandom(123)`.
These probes use deterministic constraints/arithmetic, not probabilistic outcome
assertions, and the randomizer stub never samples the RNG. The delivered host
now explicitly calls `sv_srandom(0)` before HDL construction; final supplemental
and sanitizer reruns use this corrected seed policy. Do not treat the earlier
numeric label as evidence of an effective seed override.

Coverage, mutation, fuzz, sanitizer and final execution totals are recorded in
`evidence/verification.json`. Scope matters more than a single score. Requirements
remain Draft; finite tests, fuzz smoke runs and source inspection do not prove
complete IEEE conformance or high-reliability qualification.

## Recommended first follow-up

The 29 primary and 11 supplemental probe IDs are distinct. Across them, 12
positive contracts and six expected negatives were satisfied. Twenty-one other
contracts failed and one deliberate runtime loop timed out after printing PASS.
These totals include deliberate oracle controls. None of these 40 IDs represents
an identified member of the historical suite. All 40 checker/tool tests passed.
The generated-model sanitizer repeat exercised the arithmetic control, its
deliberate mutant and constrained randomization with the same three outcomes.

Debian Verilator 5.020-1 independently printed `a=5 b=-2 bits=4` for F07.
Icarus 12.0-2build2 confirmed all five external four-state expectations. VeloSim
passed the case/casex and case-equality controls as well as numeric-context and
nested-interface controls. The AFL++ blind smoke run recorded 1,262 executions,
zero saved crashes and 19 timeout candidates. Each exceeded five seconds in
independent direct replay. Unique underlying causes remain undetermined. The
controller also overran its 60-second campaign deadline and required termination.
Neither timeout count measures prevalence in the original regression.

P2 work includes exercising settle-budget exhaustion, STB host failure propagation
and multi-model state isolation after the P0 measurement and semantics fixes.

Add a fail-closed capability validation pass, starting with constrained
randomization and procedural delays, with CLI regression tests requiring explicit
unsupported diagnostics and no usable output artifact. Recover the original
harness in parallel as a separate owner task. Do not spend another milestone
raising a marker-based pass count before these acceptance boundaries are repaired.
