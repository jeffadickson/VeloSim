# M10 qualification procedure

For QUAL-041 through 043 use the libFuzzer commands below with
indexed_pattern_clock.sv and indexed_pattern_fuzz.cpp at seed 531041,
then checked_index_clock.sv and checked_index_fuzz.cpp at seed 531042.
Run 20,000 inputs each. Replay 01 02 03 and 11 22 33 against a premature
store and a nibble mask in separate disposable rotation headers. Replay
03 0b 07 against a column comparison mutated from < to <=. For literal_axis
change only the first lv_idx_const(4LL) to slot 3. Expect a changed
transcript. Keep the unmodified controls.

[The coordinate comparison](../verification/m10/literal-coordinates.json)
uses the ten generated models containing the checked axis temporary on
f3aa4c3. Compare Vt.h byte counts using the same input.v name and flags
on all three pairs. Compile with clang++-19 -O0 -std=c++20 -pthread
-Igen and upstream_host.cpp. Each simulation has a six-second timeout.
For t_mem_multidim use the same clock schedule with Verilator 5.020,
omitting the VeloSim-specific seed and abort fields. Build the reference
with --cc --exe --build --top t --prefix Vt --Mdir reference -j 1
-CFLAGS "-std=c++20" input.v and the adapted host. Compare the first
two lines. Preserve the reference finish message separately.

[Generation inventory](../verification/m10/generation-08e918b.csv)
uses the same 758 IDs as generation-replay.csv. For exit 0 require a
nonempty generated header. For exit 1 require no header and capture
the first stderr line. Strip stage and input locations, replace quoted
names with <name> and remove operator numbers. No runtime verdict follows.

For QUAL-039 and 040 use the array_index_clock libFuzzer commands
below with function_row_clock.sv, function_row_fuzz.cpp and seed
531040. Run 20,000 inputs. Replay bytes 02 01 03 02 82 01 in a
disposable header build with each of two changes separately. Make
the local row static or replace the counter increment with assignment
of one. The original exits zero, each mutation aborts in the oracle.
Use the same two-state screen host for counter and row tests with
two successive fresh contexts and models in one process. Compare
both transcripts to patterns.cmake.

For QUAL-034 through 038 run compiler_patterns and the frontend tests
on the pairs in [function containers](../verification/m10/function-containers.json)
and [sequence effects](../verification/m10/sequence-effects.json).
Run the screen procedures below with the listed compiler hashes.
For sanitizer checks use the generated host with Clang 19 -O1
-fsanitize=address,undefined -fno-sanitize-recover=all. Mutation checks
in disposable headers cleared the returned fallback and replaced
range insertion with one default element. Compare complete stdout.
Verilator 5.020 --binary --top t retained automatic containers across
calls. Keep this disagreement separate from pinned 5.050 source tests.

For candidate Verilator releases and the diagnostic screen see
[upstream recovery](m10-upstream.md). The historical denominator stays fixed.

Use independent sibling clones and the revisions in [verification](../verification/m10).
The tool, host, tests and contracts originate at audit d29971e. The runner
extends the pipe deadline and samples child peak RSS. Build on Linux with
CMake 3.28, Ninja, Clang 19, libstdc++ 14 and .NET 10 runtime. The Windows
SDK used here was 11.0.100. The reference tools were Icarus 12.0-2build2 and
Verilator 5.020-1. Allocate a fresh native build directory and new output on
an artifact volume. Start in the independent VeloSim checkout.

```bash
set -eu
test -d ../velosim-frontend-development/cpp
test -d tools/M10Qualification
test -d "${ARTIFACT_ROOT:?existing private artifact parent}"
root=$(mktemp -d "$ARTIFACT_ROOT/m10.XXXXXXXX")
build=$(mktemp -d /tmp/m10-build.XXXXXXXX)
cmake -S . -B "$build" -G Ninja -DCMAKE_C_COMPILER=clang-19 -DCMAKE_CXX_COMPILER=clang++-19 \
  -DCMAKE_BUILD_TYPE=Release -DVELOSIM_BUILD_COMPILER=ON -DBUILD_TESTING=ON \
  -DVELOSIM_VFE_CPP_DIR="$(realpath ../velosim-frontend-development/cpp)"
ninja -C "$build" -j4 all vfe_cpp_tests
env VELOSIM_CXX=clang++-19 ctest --test-dir "$build" -j2 --output-on-failure
q=tools/M10Qualification
dotnet test "$q/tests/Qualification.Tests.csproj" --artifacts-path "$root/build" \
  --results-directory "$root/results" --collect 'XPlat Code Coverage' --logger trx
tool="$root/build/bin/Qualification/debug/Qualification.dll"
for batch in manifest supplemental timing units mixed force replace minimal; do
  out="$root/$batch"
  dotnet "$tool" run "$q/probes/$batch.json" "$build/bin/velosim_cc" /usr/bin/clang++-19 "$out"
  dotnet "$tool" check "$out/selected.json" "$out/results.jsonl" "$out"
done
bash "$q/feedback.sh" "$build/bin/velosim_cc" "$root/benchmark"
test -d "$build"
"$build/bin/velosim_cc" --cc --top top --Mdir "$build/force_live" "$q/force_live.sv"
test -d "$build/force_live"
clang++-19 -std=c++20 -O3 -fvectorize -fslp-vectorize -pthread -I"$build/force_live" "$q/force_live.cpp" -o "$build/live"
timeout 30 "$build/live"
test ! -e "$build/mutant-force_live"
cp -r "$build/force_live" "$build/mutant-force_live"
test -d "$build/mutant-force_live"
sed -i 's/_force_from2 == 0/_force_from2 == -2/g' "$build/mutant-force_live/Vtop.h"
grep -F '_force_from2 == -2' "$build/mutant-force_live/Vtop.h"
clang++-19 -std=c++20 -O3 -fvectorize -fslp-vectorize -pthread -I"$build/mutant-force_live" "$q/force_live.cpp" -o "$build/live-mutant"
result=0
timeout 30 "$build/live-mutant" || result=$?
test "$result" = 1
timeout 120 verilator --binary --timing --top-module top --Mdir "$build/vref-min" -j 2 "$q/probes/force_min.sv"
test -d "$build/vref-min"
timeout 5 "$build/vref-min/Vtop"
test -d "$build"
"$build/bin/velosim_cc" --cc --top top --Mdir "$build/pending" "$q/pending.sv"
test -d "$build/pending"
clang++-19 -std=c++20 -O3 -fvectorize -fslp-vectorize -pthread -I"$build/pending" "$q/pending.cpp" -o "$build/pending-test"
timeout 30 "$build/pending-test"
# Mutate only a disposable generated copy. Verify the substitution happened.
test ! -e "$build/mutant"
cp -r "$build/pending" "$build/mutant"
test -d "$build/mutant"
sed -i 's/_pending2 |= /_pending2 -= /g' "$build/mutant/Vtop.h"
grep -F '_pending2 -= ' "$build/mutant/Vtop.h"
clang++-19 -std=c++20 -O3 -fvectorize -fslp-vectorize -pthread -I"$build/mutant" "$q/pending.cpp" -o "$build/mutant-test"
result=0
timeout 30 "$build/mutant-test" || result=$?
test "$result" = 1
```

Actual runs used WSL Linux-native copies of native, tests, examples,
CMakeLists.txt and frontend cpp. Windows hosted the .NET tests and WSL ran
the DLL. The C++ compiler and all test binaries stayed in the private Linux
build. Use the same commands from WSL with Linux paths for Windows-mounted
checkouts. For the original baseline only add `-DCMAKE_CXX_FLAGS=-include cstring`
and build velosim_cc separately. This adaptation is unnecessary after 6faf777.

For resume, add zero-based start and count after the new output path on
`run`. Keep prior batches and match source, driver, variant, seed, contract
and binary hashes before comparison. The checker reads the exact original
tool paths, so retain the executable per run. A successful checker exit
means consistent evidence. Read the CSV for actual simulator verdicts.
Consider both phases and the expected diagnostic. The raw checker labels
unexpected compiler rejections as contract failures. Partition explicit
VSIM_UNSUPPORTED diagnostics separately in the development report.

For probes specifying referenceStdout, pin the entire Icarus transcript
including the finish line. Missing execution yields reference-unavailable.
Differences yield reference-disagreement. Both withhold credit. The checker
recomputes these verdicts from commands and hashed logs. Legacy probes with
no referenceStdout use their own exact contract. Their reference runs are
informational and can differ for external host observations. Neither path
establishes independent provenance of a tool binary solely by its pathname.

## Exact regression dependency

Recover the Verilator Git revision, clean/dirty inventory, test_regress,
eligible.txt, raw eligible-r56.txt, feat.csv, run-one.ps1, run-all.ps1,
classify.ps1, custom mains, all first-run logs and both retries. Check raw
ID/variant matches and preserve every test-specific driver and output rule.
Use the original [import instructions](https://github.com/jeffadickson/VeloSim/blob/d29971e/audit/m10-r53/README.md#recovering-the-blocked-exact-regression)
with the development DLL and the raw r56 inputs. The normalized TSV has
one ID and status per row. The snapshot is an inventory. Implement adapters
only after reviewing the actual Perl and PowerShell contracts. The directed
host cannot substitute for these drivers.

## Interpretation

The conditional test enumerates all 64 scalar triples. The independent host
samples external outputs even when HDL display is unavailable. The benchmark
uses a noinline eval boundary and checks every rising edge against a 32-bit
rotate/XOR recurrence. Five alternating trials exclude construction and final.
The first exploratory inlined version allowed the optimizer to combine the
model with its oracle and is excluded from comparisons. The reference build
compiles Verilator runtime sources afresh. Compare execution separately from
build cost. This small instance does not predict performance on larger RTL.

## Evidence binding

[Checker results](../verification/m10/oracle-integrity.json) cover the
Windows .NET 11.0.100 SDK targeting net10.0 and the eight WSL batches
above. Replay using the dotnet test command and run/check loop. The
combined tool build includes the release inventory selector. Positive
contracts require a zero exit. Execution must use its own transcript
and the model hashed for that ID. File substitution tests use matching
digests to distinguish identity from content. These checks do not
authenticate the producer or prove a simulator executed every assertion.

## Bit counting and fixed arrays

Run the full native CTest command above. The countbits and countbits_four
model contracts drive all byte/two-control and four-symbol nibble/two-control
combinations respectively. The former includes a 129-bit extension. The
latter checks duplicate controls and known integer results. The runtime
test also checks both limb boundaries. Build tests/native/four_state_tests.cpp
with clang++-19 -std=c++20 -Inative/compiler -O1 -fsanitize=address,undefined
for a separate sanitizer run. Mutate private generated copies by changing
mask |= c to mask = c, or by replacing the X control mask 8u with 4u.
The binary CTest checks five fixed-array reductions with both call forms.
[Evidence](../verification/m10/count-reductions.json) includes scope limits.
No upstream qualification follows from the successful focused rebuild.

## Pipeline throughput

From the checkout use the existing Linux build and a fresh output path.
Run the original workload by omitting the last argument. Run the pipeline
with the following command.

```bash
test -d tools/M10Qualification && test -d "$root" && test -x "$build/bin/velosim_cc" &&
  bash tools/M10Qualification/feedback.sh "$build/bin/velosim_cc" "$root/pipeline" pipeline
```

At 8f9427e with frontend 985acc6, WSL Ubuntu 24.04 Clang 19.1.1,
C++20 -O3 -fvectorize -fslp-vectorize -pthread, one thread per simulator,
the [five pairs](../verification/m10/pipeline-throughput.csv) gave median
40.327 ms for VeloSim and 163.260 ms for Debian Verilator 5.020-1.
The two million cycles include every output check, 75% writes and forced
read/write address collisions every eighth cycle. Both produced ba6921a4.
[Cold build costs](../verification/m10/pipeline-costs.csv) include fresh
reference runtime compilation. Other workloads ran on this machine.
The 4.05x ratio is a local observation on this design only.

Changing the oracle to write-first collision ordering failed at cycle zero
with a99b4ac0 observed and c087b62f expected. LLVM 19 -O1 instrumented
driver coverage for the valid run was 42/46 lines and 14/20 branches.
The simulation sources have no measured HDL coverage. The shell harness
was syntax checked. No shell coverage was collected.

## Class handles

[Class evidence](../verification/m10/class-handles.json) covers the
compiler_binary and compiler_codegen CTests. For each listed release
case repeat the screen generation command in its own fresh directory
with --verilator-compat, then compile upstream_host.cpp with clang++-19
-std=c++20 -O1 -pthread -fsanitize=undefined,address -fno-sanitize-recover=all
-Igen -o model and run timeout 10 ./model. The sanitizer reruns used a
separate LLVM coverage compiler build. A marker is diagnostic only.
Static casts use the resolved class typespec and allow same-type and
base conversions. Array reads return copies. Stores must update indexed
storage instead. Conditional coverage is limited to assignment context.

The [copy-out follow-up](../verification/m10/class-copyout.json) uses
compiler_binary to check both the default and +badcast invocations. The
failed task cast preserves the handle and reports VSIM_CAST_FAILED. The
failed function cast returns zero. Removing queue append in an isolated
generated header breaks the first size check. The sanitizer reruns used
the preceding procedure. Class array construction with a copy initializer
and general out-of-range behavior are outside the verified subset.

## Guard verification

At the guard checkpoint the 16 Release CTests passed. A chained wrapper
then failed its output setup check. The separate three-worker generation
replay completed all 758 cases in fresh directories. There were 613
successful generations and 145 rejections, with no generation timeout.
See [per-ID groups](../verification/m10/generation-replay.csv). These are
first-diagnostic groups, not a language-support score. Both prior hangs
generated. Fifteen previously generating cases were rejected, including
four previous runtime crashes and two previous markers. The nine focused
marker cases produced byte-identical generated trees to the paired build.

The paired 46-case run retained all earlier input hashes and verdicts.
The guard build then regenerated all 46 using the recorded arguments and
matched exit status, stderr and generated files. That comparison did not
rerun simulation. Four negative checks failed against the earlier compiler
and passed in the guard build. Focused LLVM coverage over compiler_codegen
and nine generation cases measured 73.51% lines and 55.24% branches of
cpp_codegen.cpp. No new fuzz campaign or full upstream simulation rerun.

## VSIM-M10-QUAL-018

Pair with frontend dd6cb40. Repeat compiler_binary and compiler_codegen
with the release configuration above. Run the standalone constructor-sweep.sv
from verification/m10 with velosim_cc --binary --top t --Mdir NEW in a fresh
writable run directory and execute NEW/Vt under timeout 6. Expect sweep done.
This checks each byte truncated to a four-bit argument and then a fresh
default after every explicit call. Use the sanitizer command above on
t_class_new_typed. In a private generated copy replace __sv_new(0x2aULL)
with __sv_new(0ULL), recompile the host and require a stop at input.v line 25.
See [constructor evidence](../verification/m10/constructor.json).

## VSIM-M10-QUAL-019

Use frontend 2f757da. Rebuild the compiler and run compiler_codegen and
compiler_binary. The interface_dispatch output must equal 13 7 13.
Build verification/m10/interface-alias.sv with --cc --top t --Mdir gen
in a fresh directory and run the same upstream host as above. Expect
shared 255 255 after 256 state changes through a diamond. For the mutation
replace the generated override's 0x9ULL with 0x2ULL in a private copy and
recompile. The output 6 7 6 must fail the original exact-output check.

Replay t_class_imp2, t_class_new_this, t_class_hier_construction and
t_implements_collision with the pinned v5.050 inputs. For the first
three also run the sanitizer procedure above. The hierarchy test ends
with $finish after printing moo and decimal 42. It has no completion marker.
Record exact stdout separately from exit status. Keep all four outside the
unrecovered 1,112 contracts. See [interface evidence](../verification/m10/interfaces.json).

## VSIM-M10-QUAL-020

Pair with frontend 447e032 and re-elaborate the inputs. Run compiler_binary
and compiler_codegen. The assoc_step model checks exact stdout including
the -5 key, failed cursor preservation and unchanged size. For
verification/m10/assoc-sweep.sv run the same two-state --cc generation
and host procedure as the interface alias test. Expect sweep 3 after
checking strict neighbors of {-4, 0, 7} from each start in [-10,10].
Use -O0 -fsanitize=address,undefined -fno-sanitize-recover=all for the
instrumented host. In a private generated copy replace .upper_bound(
with .lower_bound(, recompile and require a stop at line 8. A separate
four-bit cursor check uses key 31 and expects status -1 and cursor 15.
See [associative evidence](../verification/m10/associative.json).

## VSIM-M10-QUAL-021

Repeat compiler_binary and compiler_codegen with the paired compiler.
Use verification/m10/map-sweep.sv with the two-state host procedure
above. Expect checked 256 pairs. The independent oracle compares masks
rather than containers. In a private generated copy replace the equality
of a0_a and a1_b with equality of their sizes. Recompile and require a
stop at line 14. The class-key identity test is map_identity.
[Evidence](../verification/m10/map-equality.json) includes the seven
focused replays and measured coverage.

## VSIM-M10-QUAL-022

Use a fresh writable working directory for each run. Set INPUT to the
absolute path of verification/m10/xz-sweep.sv and CC_MODEL to the paired
release executable. On Ubuntu 24.04 use the existing Clang 19 toolchain.

```sh
set -eu
test -d "$PWD" && test -f "$INPUT" && test -x "$CC_MODEL"
test ! -e model
iverilog -g2012 -s t -o reference "$INPUT"
vvp reference > reference.raw
sed '/[$]finish called/d' reference.raw > reference.txt
test "$(wc -l < reference.txt)" = 256
VELOSIM_CXX=clang++-19 timeout 180 "$CC_MODEL" --binary --4state --top t --Mdir model "$INPUT"
timeout 15 model/Vt > actual.txt 2> actual.err
test ! -s actual.err
cmp reference.txt actual.txt
```

The filter removes the Icarus finish notice. Every numeric line remains.
The compiler_binary test separately checks signed and unsigned widening,
X/Z padding through bit 64, partial digits, decimal and both output tasks.
The mutation changes mixed X groups to lowercase in a private runtime
copy. Compare all 256 rows again. See [output evidence](../verification/m10/xz-output.json).

Repeat the same Icarus comparison with verification/m10/xz-operators.sv
in a separate directory. The two most significant bits select operand a
and the low bits select b. The 256 rows cover all ordered pairs of
two-bit four-state values. Columns after a and b cover logical equality
and inequality, case equality and inequality, wildcard equality and
inequality, less than, bitwise AND, OR and XOR, logical AND and OR,
addition and conditional selection. This finite sweep gives no coverage
of side effects or evaluation order.

## VSIM-M10-QUAL-023

Use a fresh Linux directory per input, with CC_MODEL set to the Release
compiler and INPUT to the absolute path of lazy-operators.sv or
lazy-nested.sv under verification/m10. Also repeat with xz-operators.sv
and xz-sweep.sv. Use Bash with pipefail and fail on any command error.

```bash
set -euo pipefail
test -d "$PWD" && test -f "$INPUT" && test -x "$CC_MODEL"
test ! -e model
iverilog -g2012 -o ref "$INPUT"
timeout 10 vvp ref > raw
sed '/[$]finish called/d' raw > expected
VELOSIM_CXX=clang++-19 timeout 100 "$CC_MODEL" --binary --4state --top t --Mdir model "$INPUT"
timeout 10 model/Vt > actual 2> errors
test ! -s errors
cmp expected actual
```

For lazy-known.sv use Verilator 5.020 with
`verilator --binary -j 2 --top-module t --Mdir vref "$INPUT"`.
Run `timeout 5 vref/Vt` and omit only its Verilog $finish notice.
Compare the six lines to both --binary and --binary --4state in separate
directories. The scalar counter baseline is in compiler_binary. The
seeded sweep uses 32-bit wraparound and checks return bits and counts
independently of ambiguous arm ordering. The lazy-trap.sv negative must
not print unreachable. Its missing failure diagnostic remains open.

For the five upstream inputs named in [the report](../verification/m10/lazy-logic.json)
repeat Upstream.cs release steps on v5.050. Recompile the generated host
with Clang 19 -O0 -fprofile-instr-generate -fcoverage-mapping, capture
LLVM_PROFILE_FILE=model.profraw, then use llvm-profdata-19 merge -sparse
and llvm-cov-19 show on gen/Vt.h. Verify call and comparison counts,
including the silent successful finish of t_math_cond_short_circuit.
Generated model instrumentation measures executed C++ only.

## Startup and clocked diagnostics

For VSIM-M10-QUAL-024 and VSIM-M10-QUAL-025 use the configured Release
build with the C++ frontend. In a Linux shell with BUILD pointing to it
run the following checks.

```bash
set -eu
test -d "$BUILD"
timeout 1100 ninja -C "$BUILD" -j3 all vfe_cpp_tests
timeout 90 "$BUILD/bin/vfe_cpp_tests"
VELOSIM_CXX=clang++-19 timeout 500 ctest --test-dir "$BUILD" -j2 --output-on-failure
```

The compiler_binary test checks startup output and failure status. The
compiler_context test checks two pulses and two final calls per task.
The host and generated headers must be isolated by mode. Repeat in a
directory containing % to check diagnostic path handling. Preserve
stdout and stderr separately. To reproduce the startup counterexample
use lazy-trap.sv with --binary --4state --top t and an unused --Mdir.
Expect skipped=0, forbidden RHS and a located $fatal on line 4, exit 1.

For the mutation check compile clock-host/edge.cpp with a private copy
of edge/Vt.h beside it and -I pointing to the original generated edge
directory for runtime headers. Use clang++-19 -std=c++20 -O0
-fsanitize=address,undefined -fno-sanitize-recover=all. In separate
copies remove the finished guard, restrict the termination throw to
_in_initial, and remove recordError calls. Compare each exit and
complete stdout to the unmodified host. See [evidence](../verification/m10/diagnostics.json).

## Two-state model termination

Use the Release procedure above and repeat compiler_context alone
with the same VELOSIM_CXX. VSIM-M10-QUAL-026 extends context.cmake
with six fresh contexts at one and two threads. Check the full output,
context flags and error counts. The second process uses the worker
bucket in the observed model. Verify the generated bucket dispatch
before using the test to infer worker coverage.

For the sanitizer check copy dual-host/dual.cpp and the generated
dual-2/Vt.h into an isolated directory, then compile there with
clang++-19 -std=c++20 -O0 -pthread -fsanitize=address,undefined
-fno-sanitize-recover=all and -I pointing to dual-2. Compare exit and
complete stdout to the original dual-2/Vt. In separate copies replace
throw ModelExit{} with return or remove both eval finish guards.
The first mutation can exit zero with additional output.

For the release screen use the v5.050 generation recipe and the same
758 IDs as xz-output.json. Compare every generation status and sort
the names of models containing std::exit(1) in Vt.h before and after.
The count measures generated code exposure only.

At c1a813d compiler_binary exceeded the 240-second CTest limit twice.
To isolate functional output in the same source checkout use a new
output directory and keep all script-level process timeouts.

```bash
set -eu
test -d "$BUILD" && test -d tests/native
out=$(mktemp -d "$BUILD/standalone.XXXXXXXX")
test -d "$out"
VELOSIM_CXX=clang++-19 timeout 900 cmake -DCC_MODEL="$BUILD/bin/velosim_cc" -DOUT="$out" -P tests/native/binary.cmake
```

This is a separate measurement. It cannot overwrite either timeout.

## Associative regression replay

Use VeloSim 8ba215d with C++ frontend 9928b56. Follow the native
release setup above and use a fresh build. Run the following from
the verified build directory in WSL.

```sh
test -f CMakeCache.txt && test -d bin || exit 1
ninja -j2 all vfe_cpp_tests && ./bin/vfe_cpp_tests || exit 1
VELOSIM_CXX=clang++-19 ctest -R '^compiler_(patterns|codegen)$' --output-on-failure
VELOSIM_CXX=clang++-19 ctest -j2 --output-on-failure
```

Each patterns.cmake run creates a new model directory and checks
process status, complete stdout and stderr. The sweep covers 256
low bytes with bit 64 clear and set. For mutation replay change
the generated VsimOrder wide comparison to return x.ult(y)
unconditionally in a disposable copy of the wide model and rebuild.
The signed order row must reverse. For a separate pinned upstream
screen generate t_assoc with --cc --verilator-compat --top t in
a fresh directory and use the screen host. Do not treat a completion
marker as equivalent to the five directed contracts.
See [formatting](../verification/m10/assoc-pattern.json) and
[defaults](../verification/m10/assoc-default.json) for the prior
revisions, initial failures and limited instrumentation scopes.

## Static declaration replay

Use 5b0bc29 and acd100c with the release commands above. The additional
automatic rejection check is in the subsequent evidence commit. The
seven models and four rejection checks run in patterns.cmake. For
the independent reference use a fresh WSL directory and run
`verilator --binary --top t --Mdir ref-init -j 1 init.sv` on an
unchanged copy of assoc_init.sv. Repeat for assoc_wide.sv with a
separate output directory. Record warning exits without suppression.

For the initializer mutation replace the three generated
`_dst = std::move(_next);` operations by `(void)_next;` in a private
header copy. Recompile the screen host with the mutated include path
first. Compare all four rows. The sanitizer run on the original used
clang++-19 -std=c++20 -O1 -pthread -fsanitize=address,undefined
-fno-sanitize-recover=all. See [wildcard](../verification/m10/assoc-wildcard.json)
and [static initialization](../verification/m10/assoc-init.json).

## Reduction index qualification

Use [the reduction manifest](../verification/m10/array-index.json)
for implementation hashes, the independent arithmetic probe, comparator
results and LLVM coverage scope. The release compiler_patterns test
checks the three output rows from array_index.sv and a located rejection.
The mutation forces both position arguments to zero in a private copy of
Vt.h. The reference used Verilator 5.020 --binary --top t -j 1 and
compared the three numeric rows separately from its finish banner.

After the release setup above, run from the VeloSim checkout with the
same build and root variables in WSL. This fuzzer drives input ports on
each edge. It checks queue append and replacement of previous map values
against incremental sums, including negative keys.

```bash
set -eu
test -d "$build/bin" && test -d "$root" && test -d tests/native || exit 1
run=$(mktemp -d "$root/index-fuzz.XXXXXXXX")
"$build/bin/velosim_cc" --cc --verilator-compat --top t --Mdir "$run/gen" tests/native/array_index_clock.sv
test -d "$run/gen"
clang++-19 -O1 -std=c++20 -pthread -I"$run/gen" -fprofile-instr-generate -fcoverage-mapping \
  -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all tests/native/array_index_fuzz.cpp -o "$run/fuzzer"
LLVM_PROFILE_FILE="$run/fuzz.profraw" timeout 120 "$run/fuzzer" -seed=531032 -runs=20000 -max_len=128 -artifact_prefix="$run/"
llvm-profdata-19 merge -sparse "$run/fuzz.profraw" -o "$run/out.profdata"
llvm-cov-19 report "$run/fuzzer" -instr-profile="$run/out.profdata"
```

For performance replay use feedback.sh as above and repeat with a
fresh output path and pipeline as the third argument. Five simulator
then reference pairs are followed by five reference then simulator
pairs from the same binaries. Use the median of each group separately.

## Automatic sequential block maps

Pair VeloSim 570aca2 with frontend 843c222. See the
[automatic lifetime manifest](../verification/m10/assoc-auto.json).
Follow the release steps and run compiler_patterns to exercise the
static control, loop reentry and the delay and NBA rejection contracts.
Run the reduction fuzz commands again in a new directory, changing
array_index_clock.sv to assoc_auto_clock.sv, array_index_fuzz.cpp to
assoc_auto_fuzz.cpp and the seed to 531033. Keep the length limit
128 and 20,000 runs. At each edge the empty map must start at size
zero. The seeded map must return the current value and default before
both are overwritten. The actual release and instrumented headers
matched byte for byte for a common source filename.

For mutation replay compile assoc_auto.sv as auto.sv in the diagnostic
host setup. Mark only the generated local a1_empty_map declaration
static in a private header copy. Rebuild with that directory first on
the include path. The first column must differ on iterations two and
three. Verify the unmodified model with Clang 19 -O1 and the sanitizer
flags in the static declaration replay.

For the reference run Verilator 5.020 with --binary --top t -j 1 on
auto.sv. Preserve the original STATICVAR failure. In a separate variant
move kept into module scope as int kept[int] with no initializer. Its
only observable is size, which starts at zero either way. Use a fresh
Mdir for both simulators. Compare the three displayed rows before
the reference finish line. Keep the differing uninitialized map sizes
visible until another independent reference is available.

## Current gate — 2,238 original Python simulator drivers

VSIM-M10-QUAL-044 supersedes the 758-source diagnostic screen and the
historical 1,112 target. Use the unmodified Verilator v5.050 archive at
848d926ebd4addacacd294dc84e35d9d4ae8078c. Reproduce on Linux from
the VeloSim root with absolute paths to that extracted tree, the built
velosim_cc executable and a new run directory in UPSTREAM, CC_PATH and RUN.
Requires Python 3.12 with distro and psutil, GNU timeout, Clang 19 and
/usr/bin/verilator_bin (installed 5.020 for framework capability probes).
No Verilator simulation is substituted. Do not reuse output directories.

```bash
set -eu
q=tools/M10Qualification
test -d "$q" && test -d "$UPSTREAM/test_regress" && test -x "$CC_PATH" || exit 2
test -d "$(dirname "$RUN")" && test ! -e "$RUN" || exit 2
cp -a "$UPSTREAM" "$RUN"
test -d "$RUN/test_regress"
cp "$q"/velosim_{backend,results,contracts}.py "$q/upstream_host.cpp" "$RUN/test_regress/"
cp "$CC_PATH" "$RUN/test_regress/velosim_cc"
cd "$RUN/test_regress"
python3 velosim_backend.py
python3 velosim_contracts.py
export VERILATOR_BIN=/usr/bin/verilator_bin
ulimit -c 0
rc=0
timeout -k 15 28800 python3 -u velosim_driver.py --velosim -j 7 >../campaign.log 2>&1 || rc=$?
echo "$rc" >../exit
python3 velosim_results.py >../summary.json
exit "$rc"
```

The adapter writes a sibling driver with two insertions, scenario
registration and observation of the command status. Upstream performs
selection, scheduling, script execution, exit checks, golden comparisons
and final verdicts. Never invoke the generated sibling for other scenarios.
Each build gets a new directory. Generation, native build and simulation
limits are 30, 90 and 10 seconds with a three-second escalation.
Per-driver velosim.json includes arguments, checks, elapsed seconds and
observed statuses. Keep raw logs and JSONL outside Git. Reconcile the
CSV with the scheduler and original sources before publishing results.

A raw success is provisional. Upstream check_finished defaults to false.
The native host requires finish and checks abortion but cannot validate
all language constructs. Expected simulation failures require status 1.
Custom timing, PLI and expected compiler diagnostics remain unsupported.
The adapter translates the include directory in input.vc and lacks
library rescanning, library extension and timing-check controls. The
two-state host drives the selected module directly. The initial
08e918b campaign forced --top t. Current runs specify --prefix Vt and
require an unambiguous root. Use a compiler with VSIM_AMBIGUOUS_TOP
support. Keep Z3 and jq available on the run PATH for dependency checks. Verilator-only options do not apply to
this scenario. Report unsupported contracts, skips and missing evidence
within the fixed denominator. Four-state and performance checks are separate.

## Post-C oracle verification

Scan positive simulation logs without explicit golden contracts for
unexpected %Error: and %Fatal: lines. Preserve the raw C ledger.
The new check runs after upstream exit and log checks. Both known
conflicts were rejected on a six-driver focused run. Both expected
null errors, t_array_compare and t_assoc passed. Removing the line
check caused Contracts.test_diagnostic_before_finish to fail.
Six contracts passed, including 100 malformed inputs seeded with 2238.
Coverage.py 7.18.0 measured 134/161 lines and 52/68 branches for
velosim_backend.py and velosim_results.py. These measurements exclude
the original Python framework and the generated C++.
The new guard was verified by focused replay and a scan of all C
simulation successes. There is no fourth full campaign in these results.

## Timing host focused replay (VSIM-M10-QUAL-052)

Follow the v5.050 setup above with a fresh run directory. Copy
host_contracts.py alongside upstream_host.cpp. In test_regress after
preparation, run python3 host_contracts.py and python3 velosim_contracts.py.
Use the Gate D CSV absolute path in D_CSV and run in Bash

```bash
test -f "$D_CSV" && test -f velosim_driver.py || exit 1
mapfile -t ids < <(awk -F, '$2=="unsupported-failure" {print "t/"$1".py"}' "$D_CSV")
test "${#ids[@]}" = 306 || exit 1
python3 -u velosim_driver.py --velosim -j 6 "${ids[@]}" t/{t_class_name,t_dynarray_concat,t_inst_tree_inl0_pub1,t_EXAMPLE}.py
```

[Results](../verification/m10/timing-host.json) cover 310 drivers with
four new provisional successes. Of 69 former adapter rejections now
reaching generation, 54 fail generation and ten fail simulation.
The remaining failure is the original Python diversity check in
t_x_rand_scoped_is_random (one distinct string across five seeds).
These counts do not replace Gate D. Clock scheduling follows the pinned
driver's _make_main. This does not implement arbitrary delayed HDL,
custom PLI hosts, random initialization or four-state scheduling.
Measure Python with coverage run --branch velosim_contracts.py. For
native coverage add -fprofile-instr-generate -fcoverage-mapping to the
host test compiler command and keep each executable and profile separate.
Merged LLVM data across preprocessor variants had mismatched functions
and was discarded.

## Hierarchical delay replay (VSIM-M10-QUAL-053)

Use the v5.050 setup above with host_contracts.py copied to test_regress
and the matching compiler alongside it. Run python3 host_contracts.py
and python3 velosim_contracts.py. In the configured native build run
ctest -R '^compiler_(child_delays|codegen)$' --output-on-failure.
For the focused Python run, set E_ROWS to the absolute Gate E drivers.jsonl
path and run from a newly prepared test_regress in Bash.

```bash
test -f "$E_ROWS" && test -f velosim_driver.py || exit 2
mapfile -t ids < <(python3 - "$E_ROWS" <<'PY'
import json, pathlib, sys
for row in map(json.loads, open(sys.argv[1])):
    name = row["id"]
    script = pathlib.Path("t", name + ".py")
    err = str(row["error"])
    if (("VSIM_UNSUPPORTED" in err and "procedural delay" in err)
            or (row["driver_ok"] and "--binary" in script.read_text())
            or name in ("t_class_name", "t_dynarray_concat", "t_inst_tree_inl0_pub1", "t_EXAMPLE")):
        print(script)
PY
)
test "${#ids[@]}" = 172 || exit 2
python3 -u velosim_driver.py --velosim -j 6 "${ids[@]}"
```

The [evidence](../verification/m10/child-delays.json) includes code
coverage by function and host variant. Collect compiler profiles by
instrumenting cpp_codegen.cpp with Clang 19 at -O0 using
-fprofile-instr-generate -fcoverage-mapping. Combine compiler_codegen,
child_delays.cmake and generation of t_dynarray_concat and
t_mod_param_class_typedef7 with llvm-profdata-19. Read function counts
with llvm-cov-19 report -show-functions. These are focused metrics,
not whole-product coverage. Host exit 5 indicates a possible skipped
peer at finish and is counted as a failed run for the gate.

## Parameterized class width replay

[Results](../verification/m10/class-type-widths.json) use frontend b17dbc8
with VeloSim 6f9e614 and the original v5.050 suite. Follow the Gate E
setup in a new directory. From the prepared test_regress directory
with the original scenario adapter installed and F_CSV set to the absolute
Gate F ledger path, run in Bash

```bash
test -f "$F_CSV" && test -f velosim_driver.py || exit 2
mapfile -t ids < <(awk -F, '$1 ~ /^t_(mod_param_class_typedef|class_param_typedef|lparam_dep_iface|param_type_)/ {print "t/"$1".py"}' "$F_CSV")
test "${#ids[@]}" = 45 || exit 2
python3 -u velosim_driver.py --velosim -j 6 "${ids[@]}" t/{t_class_name,t_concat_string,t_dynarray_concat,t_inst_tree_inl0_pub1,t_EXAMPLE}.py
```

All 50 driver hashes matched F. The upstream test directory diff was
empty excluding Python caches. Seven prior simulation failures advanced
to provisional driver successes. The eighth change was a successful
native rebuild of t_concat_string. Gate F retains its Clang failure.

## Nested interface replay

[Evidence](../verification/m10/interface-type-widths.json) pairs VeloSim
a43bf86 with frontend 458f7b4. In a fresh v5.050 run prepared as above
use G_CSV pointing to the absolute Gate G ledger and run in Bash

```bash
test -f "$G_CSV" && test -f velosim_driver.py || exit 2
mapfile -t ids < <(awk -F, '$1 ~ /^t_(mod_param_class_typedef|class_param_typedef|lparam_dep_iface|param_type_|iface_param|lparam_assign_iface|paramgraph_iface|interface_generic)/ {print "t/"$1".py"}' "$G_CSV")
test "${#ids[@]}" = 106 || exit 2
python3 -u velosim_driver.py --velosim -j 6 "${ids[@]}" t/{t_class_name,t_concat_string,t_dynarray_concat,t_inst_tree_inl0_pub1,t_EXAMPLE}.py
```

All 111 hashes matched G, and the upstream test directory diff was empty
excluding Python caches. The replay gained 20 provisional successes with
no losses. This is a two-state run. No four-state result is inferred.

## Periodic self-inversion replay (VSIM-M10-QUAL-054)

[Focused evidence](../verification/m10/oscillators.json) covers the initial
two-clock rejection and corrected CLI. Build velosim_cc and
velosim_compiler_tests with CMake, then run ctest --output-on-failure
-R '^compiler_(oscillators|codegen|child_delays|countbits_four|timescale)$'
in the configured build. In a fresh prepared v5.050 test_regress
directory with H_ROWS pointing at Gate H drivers.jsonl, run in Bash

```bash
test -f "$H_ROWS" && test -f velosim_driver.py || exit 2
mapfile -t ids < <(python3 - "$H_ROWS" <<'PY'
import json,sys
for row in map(json.loads,open(sys.argv[1])):
    if "procedural delay" in str(row["error"]) or row["id"] in (
            "t_property_imply_delay","t_lparam_dep_iface7","t_class_name",
            "t_dynarray_concat","t_inst_tree_inl0_pub1","t_EXAMPLE"):
        print("t/" + row["id"] + ".py")
PY
)
test "${#ids[@]}" = 94 || exit 2
python3 -u velosim_driver.py --velosim -j 6 "${ids[@]}"
```

All driver hashes matched H. The upstream t directory diff excluding
Python caches was empty. Earlier VeloSim rejected the clock declarations
as procedural delays. The corrected model's first four output lines
matched Icarus 12.0 (iverilog -g2012 -s t -o ref clocks.sv, vvp ref).
The host checks every tick from 0 to 3000 inclusive with repeated
evaluations using seed 2238. A disposable generated header with the
second deadline increment changed from five to six failed at exit 3.
The negative host check deliberately skips a deadline.

For LLVM 19 coverage, compile cpp_codegen.cpp with -O0
-fprofile-instr-generate -fcoverage-mapping. Merge profiles from
compiler_codegen, oscillators.cmake and t_dynarray_concat generation.
Use llvm-profdata-19 merge -sparse and llvm-cov-19 report -show-functions.
Measure the generated Vapi.h separately by compiling api.cpp with
the same instrumentation. No whole-compiler coverage claim.
The DFG pair exercises the same simulation with Verilator-only optimizer
checks inactive. The out-of-bounds test does not establish --x-assign
equivalence. All gains are provisional.

## Indexed update and out-of-bounds RHS checks

VSIM-M10-QUAL-055 depends on VFE-M10-INDEX-019. Regenerate the UHDM
graph with frontend e321424. Repeated spelling or coordinates cannot
distinguish independent user calls from an implicit update read.
IndexBinding scopes the evaluated key to the direct selection, including
the returned pre/post value. For fixed integer arrays emit_store stages
the RHS once before deciding whether to commit the write. An invalid
destination still has an observable RHS. This work targets two-state
code generation. Nested receiver evaluation, inout copyback and the
four-state path have separate obligations.

Run compiler_indexed_updates via CTest. For the upstream controls use
the [focused manifest](../verification/m10/indexed-updates.json) and
append each drivers entry as t/ID.py to python3 velosim_driver.py
--velosim -j 4 in a fresh prepared v5.050 test_regress. Compare IDs to
Gate I, keeping focused runs separate.

Additional finite check in Bash 5.2.21 with RANDOM=2238 used the Counter
class from indexed_updates.cmake, 64 int elements, and one distinct
index per operation. For i from 0 through 63 initialize a[i] from
RANDOM modulo 2000 minus 1000, then select postfix increment, prefix
increment, postfix decrement or prefix decrement by RANDOM modulo 4.
After each assignment to int y, check calls equals i+1, y equals the
expected old or new integer and a[i] equals the updated value. Compile
with --binary --top t --prefix Vrand. Changing the first expected count
to two triggered fatal status 1. An incomplete += RHS returned parser
status 1. No broad fuzz campaign or Rust/C# coverage ran.

Local Verilator 5.020 stopped on warnings including SIDEEFFECT on the
original stimulus. For the metamorphic reference replace the class with
module-local calls initialized to zero and the same function, and stage
idx = next_idx() before each update. Verilator --binary -j 2 --top-module t
then ran all 64 checks. Icarus 12.0 compiled the module-function variants
but vvp reported unresolved functor references. No direct differential
pass or speed claim follows from these results.

## Assertion action storage and ordering

VSIM-M10-QUAL-056 uses the two-state compatibility host. Run CTest
with -R '^compiler_sva_actions$' after building velosim_cc. Each model
gets 100 rising edges with reset, pass, fail, pass repeated. It sees
each rising level twice. The checks cover an assertion-only clock, a
clock shared with design processes and a two-worker model. Check a
design register sampling the old failure count, an action sampling a
new design value, and an output continuously driven by an action target.
The worker control requires an actual run_bucket in the emitted model.

At 9d2d69a the standalone host failed to compile with undeclared
n_failures and n_s8_pass_count. The smaller sva-action-red.sv reproducer
also lacked both shadows. Discover action writes during the initial
emission pass. Capture property outcomes before design evaluation,
then consume new completion counts after design commit in a separate
snapshot and commit batch. Initial worker testing observed zero passes
on edge 1 because the serial epilogue had already run. Refresh that
epilogue after reactive writes. Models without actions omit the batch.

For a targeted mutation move _sva_react before eval_p0 in the generated
design header. The host rejects edge 0 with observed zero instead of
one. For additional input variation replace the periodic host inputs
with std::mt19937 seed 2238, ok = rng() % 2 followed by reset = rng() % 5
== 0. Use 900 cycles and update the expected final other count to 900.
Both design and worker checks passed. A malformed action RHS was
rejected at line 1 and --no-assert generated no reactive batch. No
general fuzz campaign ran.

This leaves clock edges created by reactive writes, full observed-region
disable semantics, sampled-value functions inside actions and competing
writers unqualified. Four-state concurrent actions remain outside this
contract.

## Gate J dependency incident and guard

Gate J ran all 2,238 original IDs but skipped 123 for a missing solver
and one for jq in addition to the clang skip. The Windows-held WSL
launcher lacked the private tools directory in PATH and the local jq
libraries in LD_LIBRARY_PATH. Compare replacement campaigns with I.
Never treat this decline in observed failures as semantic progress.
Gate K repeats the full selection in a fresh directory with the same
binary and adapter as J. Its launcher explicitly probes Z3 4.8.12 and
jq 1.7 before invoking Python. Keep K separate from first attempts.

VSIM-M10-QUAL-057 inserts a dependency check in newly generated
velosim_driver.py at the pinned scheduler's unfiltered selection point.
Regenerate in a fresh copy with python3 velosim_backend.py. Both
z3 --help and jq --version must run within five seconds with expected
output. PATH=/usr/bin:/bin python3 velosim_driver.py --velosim -j 2
on the original missing-tool environment returned 1 with both names
before creating obj_velosim. The real probes passed after restoring
the environment. This checks availability only, not solver semantics.

Run coverage run --branch --source=velosim_backend -m unittest
velosim_contracts in the prepared test_regress with distro available.
Nine tests passed. Coverage was 109/117 statements and 40/44 branches
in velosim_backend.py. A scratch mutation bypassing the missing-tool
condition failed four checks. Tests include invalid output, nonzero
exit, timeout and missing executable. No general input fuzzing ran.

## Initial waits on scalar signals

VSIM-M10-QUAL-058 covers straight-line initial processes in the
single-thread two-state executable backend. Each direct wait becomes a
guarded sequential segment. The instance owns a program counter and a
repeat counter. Sample all edge guards before dispatch, then advance
only the ready segment and use the design's normal NBA commit. This
avoids consuming a coincident transition twice. The host sees a pending
peer if normal finish cuts off a later ready process. That is an
inconclusive result. No wait polling is inserted between model deadlines.

Run compiler_initial_edges via CTest. The linked binary trace matches
Icarus 12.0 with -g2012 on the same wait.sv, ignoring Icarus's separate
finish notice at 16. The public-port oracle in the test drives 32 fresh
models with 256 samples per model using mt19937 seed 2238. The first
sample raises both clocks, and each sample is evaluated twice. Reject
a dynamic repeat, a vector change wait, an iff condition, disabled timing,
workers, an initial NBA preceding the wait and a delay after suspension.
The adapter passes explicit timing options for wrapper-driven models.
Regenerate the adapter entry point before focused driver replay.

For a mutation, replace the generated comparison ++_wait_n0 < 7ULL
with ++_wait_n0 < 6ULL in a scratch copy of the ports header. Rebuild
ports.cpp with that include directory first. The oracle rejected trial
0 sample 27. For the race control, drive two initial processes waiting
on posedge clk with $finish followed by $stop in source order through
upstream_host.cpp with VS_TIMING_LOOP and VS_SELF_DRIVEN zero,
VS_SIM_TIME 1100 and VS_MULT 1. The host returned 5. A malformed posedge
without an operand failed parsing. Four-state ports.sv still failed at
event_control and receives no credit.

This is not a general coroutine implementation. Mixed delay and edge
continuations, dynamic wait lists, named events, nested procedural
control flow and four-state edges remain open. Avoid inferring any
full-suite change from this directed evidence.

## Gate L on dd64631

The 2,238 unique ID and driver SHA256 pairs matched K. Sorting the output
of `cut -d'"' -f4,8 drivers.jsonl` before sha256sum produced the same digest
in both runs. The original t/ tree comparison was clean. L gained the five
drivers predicted by the separate edge and calendar replays with no raw
losses. See verification/m10/python2238l.json and python2238l.csv. Of 857
accepted, 798 simulated and 59 did not. None received qualification credit.
The four timeouts include t_gate_chained, which previously reached missing
statistics. Its outcome remains load sensitive. No retries added.

## Gate M on 476e3a8

All 2,238 ID and driver hash pairs matched L. The upstream t/ diff was
empty. The monitor, monitor_changes, fmonitor and strobe gains held with
no raw losses. Of 861 accepted, 802 simulated and 59 did not. There were
1,376 failures including three timeouts, one additional skip and zero
qualified results. See verification/m10/python2238m.json and python2238m.csv.

## Gate N on 8491a34 and frontend 54bbd3e

All 2,238 ID and driver hash pairs matched M. The t/ diff was clean.
The four focused fork gains held, including one compile-only acceptance.
t_reloop_local lost acceptance at the native compiler timeout. t_stream3
and t_gate_chained also timed out compiling. These three cases join
the prior three timeouts. Concurrent builds ran during this campaign,
so the 60m39s wall time is unsuitable for throughput comparisons.

Of 864 raw acceptances, 60 did not simulate. Of the other 804,
t_timing_wait1 was a confirmed false acceptance with empty output and
803 remain unverified. No qualification credit or retries. See
verification/m10/python2238n.json and python2238n.csv. The subsequent
conditional wait correction must be assessed independently.

## Conditional wait release on dbe3a04 and frontend 5434d8d

The corrected pair passed 122 C++ frontend and 11 focused simulator tests.
On 23 unchanged drivers the seven raw acceptances held, one without
simulation. In t_timing_wait1 the previously empty log now contains the
expected output. The generated model reached ten successive wait stages
at the expected times. Removing the queue write in a scratch copy left
the eighth predicate blocked until the source timeout. See
verification/m10/conditional-wait-release.json. Two previously failing
cases now fail generation with located diagnostics. No raw gains or
qualification count are inferred from this replay.

## Gate O on dbe3a04 and frontend 5434d8d

The ID and driver hash pairs for all 2,238 cases match N. Original t/
comparison clean. All 864 raw acceptances held, including 60 without
simulation. No new acceptances. t_timing_wait1 now prints its expected
line, consistent with the separate stage trace and mutation evidence in
conditional-wait-release.json. t_event_class_fire and t_timing_wait2
now fail at generation with located diagnostics. All six timeouts persist,
including the three native compilation timeouts. No qualification credit.

## Gate P

verification/m10/python2238p.{json,csv} records 865 raw successes,
1,372 failures and one skip in 2,987 seconds. Same 2,238 ID and driver
hash pairs as O, clean upstream t/ diff. Only gain was t_timing_wait2,
with output identical to t/t_timing_wait2.out. t_timing_wait1 printed
the expected line. No raw losses. t_stream3 advanced to simulation
failure. Two native timeouts remained. Separate experimental builds
shared the machine late in the run, so wall time is descriptive only.
60 successes had no simulation. Zero successes promoted to qualified.

## Gate Q

See verification/m10/python2238q.{csv,json}. All 2,238 ID/hash pairs
matched P with clean upstream source diff. 866 raw successes (60 without
simulation), 1,371 failures and one skip in 2,136 seconds. Zero promoted.
Only gain was t_reloop_local (86.700 s native, completion marker only).
t_gate_chained compiled in 33.110 s and failed the stats check. t_stream3
compiled in 24.559 s and stopped at line 101. No native timeouts or
raw losses. Both timing wait outputs reconfirmed.

## Gate R

See verification/m10/python2238r.{json,csv}. All 2,238 driver ID/hash
pairs matched Q. Clean t/ diff. 868 raw successes (60 without simulation),
1,369 failures and one skip in 1,560 seconds. Zero promoted. Only gains
were t_stream2 and t_stream3. At cycle 99 both emitted CRC c77bb9b3784ea091
and sums 0da01049b480c38a and 0000000000000000 respectively. Both timing
wait outputs reconfirmed. t_reloop_local compiled in 46.761 seconds.

## Gate S

See verification/m10/python2238s.{csv,json}. All 2,238 driver ID/hash
pairs matched R with clean upstream source diff. 868 raw successes
(60 without simulation), 1,369 failures and one skip in 1,606 seconds.
Zero promoted. t_foreach_class reached its completion marker. The
single loss t_class_param_extends3 now rejects an unresolved handle at
line 41 where R generated a null assignment in an uncalled method.
Both timing wait outputs reconfirmed.

## VSIM-M10-QUAL-069

Run compiler_static_identity via CTest in a paired build. Its live handle
chain has four exact outputs, including a write through a second derived
specialization. A generated host checks 4,096 clocked observations with
MT19937 seed 6901, across two models and two banks. An invalid reference
must fail at the declaration and produce no header. The host killed a
generated-code mutation aliasing the counters at step 3. Three separate
numeric traces agreed with Verilator 5.020. That differential reference
is independent of the v5.050 driver inventory. The focused class campaign
checks driver hashes against S. See verification/m10/static-identity.json
for command sequences, coverage and scope. Raw driver acceptance includes
no-simulation results and supplies no automatic semantic credit.

## Gate T, two-state v5.050

All 2,238 unique ID and driver hash pairs match Gate S. The upstream
source comparison was clean. The original Python drivers reported 873
successes, 1,364 failures and one skip in 1,424 seconds. Sixty successes
did not simulate. None receives automatic semantic credit. See
verification/m10/python2238t.json and python2238t.csv.

Ten gains include t_class_static and t_class_param_extends3. The latter
now reads the declaring model slot cs8_m_tw_cb_q in generated code.
All five losses report VFE_STATIC_TYPE. They span extern methods with
a string specialization, a module-local type argument in t_display_class,
and module-local integral formals in the three t_uvm_return_type drivers.
Only the string counterexample independently establishes prior narrowing.
The comparison includes no retries.

## VSIM-M10-QUAL-070

Run compiler_extern_specialization through CTest. This test failed on
the Gate T binary. Its exact expected trace catches high-byte loss and
cross-specialization aliasing. A scratch mutation truncating to the last
four characters printed tail twice. The original long string survived
in the corrected executable. The F# oracle in verification/m10/byte-identity.fsx
takes a fresh existing output directory. Compile banks.sv with velosim_cc
--binary --top t and compare its executable output with banks.expected,
normalizing line endings only. All 512 values matched on the instrumented
build. See verification/m10/extern-specialization.json for replay and scope.

## VSIM-M10-QUAL-071

The Gate T upcast header materialized a void task result. The independent
reproducer failed native compilation. In a preliminary copy-back probe,
a derived handle assigned to a base output preserved the value 37.
Verilator 5.020 rejected this upcast. The same-type control matched
37 7 9 11. No differential agreement is claimed for the upcast.

Run compiler_task_copyback via CTest. The permanent test mutates the
source object after the call and observes 42 through the destination,
checks a string and an inout counter, and checks a function output and
its separate return value. Removing the counter write-back produced
6 instead of 7. A null output and a string literal had previously
generated calls without the corresponding writes. An implicit downcast
failed late in native compilation. These three inputs now fail during
generation with locations and no header. See verification/m10/task-copyback.json.

## Gate U, two-state v5.050

All 2,238 driver ID and hash pairs matched Gate T. The upstream t tree
comparison was clean. In 1,578 seconds the original drivers reported
878 successes, 1,359 failures and one skip. Sixty successes did not
simulate. The 818 remaining successes are unverified. No retries counted.
See verification/m10/python2238u.json and python2238u.csv.

All four losses report VFE_STATIC_TYPE. Two involve trailing dependent
defaults, one real types and one virtual interfaces. The latter two
exercise declarations without reading data of the type argument.
Of the nine gains, two upcast drivers now execute. The generated
t_resize_lvalue virtual read methods are empty despite a package-scope
definition. In t_multidriven_class the child port c drives its parent
c2 with a null handle after c2 was initialized. Inspect port direction
before changing scheduling.

## VSIM-M10-QUAL-072

Run compiler_dependent_types with the matching C++ frontend. Package
extern dispatch produced status 3 and value 81. The remaining ten lines
check static counters across type aliases, nested defaults and different
interface widths. Merging two widths in the generated header changed
the final pair from 1 and 2 to 2 and 3. The negative cases reject an
unknown interface and a missing package prototype. See
verification/m10/dependent-types.json for the 157-driver comparison.

## VSIM-M10-QUAL-073

The original clock regression and the initial forever variant both run
the host against an independent integer-division oracle for 3,001 ticks
with MT19937 seed 2238. The second clock starts high and drives an
inverted output. A mutated deadline increment of six instead of five
was detected by the nextTimeSlot check. A separate two-clock program
matched four numeric trace lines from Verilator 5.020.

The 54-driver subset contained two successful controls and 52 generation
failures before and after the change. Twelve drivers no longer emitted
the generic forever statement error. Other diagnostics still block
those drivers. See verification/m10/initial-clocks.json.

## Gate V, two-state v5.050

All 2,238 ID and driver hash pairs matched U. The upstream source
comparison was clean. First run in 1,633 seconds recorded 883 raw
successes, 1,354 failures and one skip. Of the successes 60 did not
simulate, and 823 remain unverified. No retries counted. See
verification/m10/python2238v.json and python2238v.csv.

The five gains match the focused class group including t_resize_lvalue.
No raw success was lost. t_constraint_global_randmode_subobj changed
from timeout-or-kill to generate-failure in the original classifier.
Its status 9 after 33.058 seconds with a 30-second timeout and 3-second
kill grace is consistent with termination. The driver did not preserve
enough information to prove the cause. Treat it as unresolved.

## VSIM-M10-QUAL-074

compiler_delayed_edges checks 4,011 precision ticks, including repeated
eval calls with seed 7401, two successive delays, NBA visibility and
reentrant triggers. A mutated three-tick delay of two ticks failed at
tick 10. The host checks nextTimeSlot directly. Local Verilator 5.020
printed 30 and 70 for the two half-unit slow samples where VeloSim
printed 40 and 80. Count values matched. Keep the display disagreement
open. See verification/m10/delayed-edges.json.

## VSIM-M10-QUAL-075

The generated driver records the PTY termination signal before upstream
normalizes its return value. An actual SIGHUP and exit 1 both produced
numeric status 1. Only the latter can satisfy an expected failure.
SIGKILL and exit 9 were also distinguished. Keep V's ambiguous status
unchanged. Replay velosim_contracts.py beside the freshly generated
driver. All 12 tests passed. See verification/m10/wait-status.json.

### VSIM-M10-QUAL-076

The two-state strong eventually compiler passed all 33 compiler CTests
in 201.77 seconds. The independent host tracked live attempts by sample
index across 4096 ticks with mt19937 seed 7601. It detected a collapsed
action count at tick 23. Bounded syntax was rejected and three unfinished
attempts produced three diagnostics and a failing exit. The 38-driver
subset moved from 6 to 11 raw with one no-simulation and 26 failures.
The base s_eventually trace matched the golden file, the second checked
999 completions and both interface variants ran. No automatic credit.
See verification/m10/strong-eventually.json for commands and coverage.

### VSIM-M10-QUAL-077

Seven release compiler CTests passed. The independent link and CMake
compiler were byte identical. The 90-driver selection had 37 framework
successes, including two without simulation. The other 35 include six
gains vs V with identical source driver hashes. No loss or automatic
qualification credit. Removing the generated class2 method call caused
the original test to fail its val2 check at line 285. The explicit and
inherited output probes matched pinned 5.050. See class-output.json for
the mutation, coverage and reproduction commands.

### Gate W

All 2238 driver IDs and hashes matched V and the source tree comparison
was clean. 889 framework successes include 60 without simulation. Among
829 simulated successes, 22 used golden output, three were negative and
804 were other. All six focused gains survived with no losses. 1348 failed
and one skipped. No automatic qualification credit. The two constraint
generation timeouts and t_flag_runtime_timeout_bad returned status 124
with no reported signal. Three new simulation failures share t_net_delay.v,
including t_timing_nested_assignment_on_lhs whose Python driver explicitly
overrides its top filename. Preserve that contract. First run 1357 seconds.

### VSIM-M10-QUAL-078

Frontend faa768e stores a control in each packed net's Exprs and a
separate Delay reference for the driver. Rebuild from source with this
frontend. Older UHDM databases lost the controls. The two-state compiler
uses one pending value and precision deadline per stage. Arming a
leading constant delay precedes effectful siblings. Resumed bodies
remain subject to the ready-peer check.

Gate W missed a short pulse at tick 9. The independent stability-window
test now passes 5010 ticks and kills a pending-value mutation at tick 48.
The 13 pulse samples and 15 verbose net samples match the pinned reference.
Changing the first delay from 3 to 5 triggers the upstream check at line 50.
The initial 35-test compiler run preceded the array and scheduling fixes.
Ten focused compiler tests passed on the final binary. See inertial.json.

### VSIM-M10-QUAL-079

The 78 original drivers yielded 15 framework successes, 14 with simulation
and one without. Two gains exercised t_net_delay.v. The adapter withdrew
t_trace_string_fst_sc and the compile-only t_trace_scstruct because
both request SystemC. The C++ wrapper has no SystemC kernel. Timescale
fallbacks now reach the compiler. All 13 adapter contracts passed, with
131/139 backend lines and 58/62 branches covered. The pre-fix contract
test failed and disabling the host guard reproduced that failure.
See host-contract.json. No qualification credit assigned.

### Gate X

All 2238 IDs and driver hashes matched W and the upstream source
comparison was clean. The first run took 1323 seconds. Of 884 framework
successes, 826 ran simulations and 58 did not. 1353 failed and one
skipped. Both t_net_delay.v gains held. All seven losses explicitly
requested -sc or --sc. Five previously ran under the wrong host and
t_trace_sc_empty and t_trace_scstruct were compile-only. None receive
credit. The two unpacked delay cases reported VFE_UNSUPPORTED_NET_DELAY
at line 9. Three timeout statuses were 124 with no reported signal.
No automatic qualification credit. See verification/m10/python2238x.json.

## VSIM-M10-QUAL-080

Use frontend a6c0e243ab39a59a0df24aa71dfbeb5d2f3fa24b. From the configured
Linux build run cmake --build . -j 3 --target velosim_compiler_tests velosim_cc
then ctest -j 3 -R '^compiler_' --timeout 300 --output-on-failure.
All 36 compiler tests passed in 182.84 seconds. The previous blanket
rejection test failed when successful calls became possible. Its replacement
requires emitted draws, native negative checks and execution of the original
one-bit case. Contradictory inline statement constraints previously reached
simulation. Both statement and expression forms must now fail before emission.

In the 171-driver group, framework successes rose from 19 to 24 without
losses. Two hangs became explicit unsupported constraints. No retries or
automatic semantic credit. See verification/m10/object-random.json for
commands, five gains, failure counts, hashes, seeded tests and intermediate
differential and mutation checks. LLVM coverage for cpp_codegen_random.inc
was 102/108 lines and 98/130 branches on the directed test. Generated model
coverage was not measured.

## Gate Y

All 2238 v5.050 IDs and hashes matched X and pinned driver files. Empty
source diff. The five object-random.json gains simulated successfully,
t_srandom_class_dep only compiled, no losses. 890 framework successes
include 59 without simulation and 831 with simulation. 1347 failures,
one skip. Both constraint parser timeouts became explicit generation
failures, as did the earlier t_randomize_local_paramed simulation failure.
t_flag_runtime_timeout_bad still returned 124. No automatic credit.
See verification/m10/python2238y.csv and python2238y.json.

## VSIM-M10-QUAL-081

Frontend 724e743, Ubuntu Clang 19, 36/36 compiler CTests passed.
Seed 861 exercised 512 draws and all four legal x values. Forcing
success on infeasibility stopped the test at line 31. The focused
171-driver run gained t_constraint (25 successes, 146 failures).
t_randomize_null_object now reaches a null dereference at line 26.
The paired Verilator 5.050 probe omitted the overflow case following
a width diagnostic. Both tools agreed on infeasibility and field values,
but Verilator executed post_randomize after failure. Retain the VeloSim
behavior per [IEEE 1800-2017 §18.6.3](https://fpga.mit.edu/6205/_static/F25/documentation/1800-2017.pdf#page=531).
See verification/m10/intervals.json for coverage, commands and traces.
No generated-model coverage or exhaustive statistical claim.

## VSIM-M10-QUAL-082

Use frontend 0cea6c7 and compiler_object_random. The original driver group
rose from 24/171 successes on Y to 26/171 with t_constraint and t_randcase.
Five randsequence failures now give explicit generation errors. The
null-object test now fails at simulation. No losses or automatic credit.
The weighted probe caught a forced-zero selection. Verilator 5.050 warned
on side-effecting weights, so the reference comparison used the unchanged
t_randcase source. Both ran to completion. A separate exhaustive sweep
checked 256 pairs of four-bit fields and 256 weight pairs, including zeros.
Commands, seeds, coverage and limitations are in verification/m10/weighted-choice.json.

## VSIM-M10-QUAL-083

Using frontend 0cea6c7, 36/36 compiler CTests passed in 173.78 seconds.
The selected 36 original Python drivers had 23 framework successes
compared with 20 on Y, including the expected null-copy negative.
The new dynamic copy case failed before the fix and with a sliced-type
mutation. VeloSim and Verilator 5.050 both printed copy checked after
the fix. An unrelated class assignment was rejected before header
generation. LLVM 19 covered 2246/8122 cpp_codegen.cpp lines and
1629/8838 branches on the focused instrumentation run. See
verification/m10/dynamic-copy.json for scope and commands.

## Gate Z

All 2238 IDs and SHA256s matched Y and pinned driver files. Empty
source diff. 892 framework successes include 834 with simulation and
58 without. 1345 failures and one skip, zero automatic credit. All three
focused gains reproduced. The sole loss t_timing_func_fork is compile-only.
It now rejects fork_stmt after the constant evaluator stopped skipping
runtime statements. Five randsequence failures report source locations.
t_randomize_null_object reaches the null diagnostic at line 26.
t_flag_runtime_timeout_bad still returned 124. See verification/m10/python2238z.json
and python2238z.csv.

## VSIM-M10-QUAL-084

Frontend 6ea7046 and Clang 19. The 128 selected original drivers matched
Z by ID and hash. Framework successes rose from 83 to 85, including
two without simulation in both builds. Gains were t_class_extends_arg
and t_class_super_new. No losses. The initial compiler run passed 35/36.
The remaining test asserted C++ default member syntax. Its replacement
requires the literal assignment in the class initialization routine and
passed separately. The generated executable also checks initializer
order across three levels. A wrong base argument mutation stopped at
line 27. Verilator 5.050 and VeloSim both reported four calls. A signed
256-input sweep checked derived values and side effects. See
verification/m10/constructors.json for commands, coverage and limitations.

## VSIM-M10-QUAL-085

Frontend b8c0a0a and compiler source 0a04d93. All 36 compiler tests
passed in 208.64 seconds. The 100-driver group had 49 framework successes
versus 33 on Z, with one without simulation each. No losses. Two gains
were constructor cases and 14 were generic interfaces.

For each generic gain we inserted a forced failure at entry to delayed
startup slot 1 in a separate generated header, then rebuilt the original
host with its recorded timing flags. Four failed as expected. Ten still
printed completion and exited zero because the upstream design finished
before its delayed checks. Do not count these ten as semantic evidence.
Slot entry alone also cannot certify a check. See
verification/m10/generic-interfaces.json for all IDs, mutation commands,
coverage and negative probes. The independent forwarded.sv probe waits
for child checks and verifies returned data. Both tools passed it.

## Delayed-reader companion for VSIM-M10-QUAL-085

tests/native/interface_readers.sv requires three distinct acknowledgements
before finishing. It combines task-driven data, forwarded parameters, an
input modport, array elements, reordered named connections and mixed
typed and generic formals. Perturbing each input separately stopped at
the intended child assertion. Verilator 5.050 rejected the reordered
named list. Both tools printed readers 113 3719 79 with declaration-order
named connections. The extended compiler_dependent_types test passed
separately. See verification/m10/interface-readers.json. This companion
does not retroactively validate any upstream driver.

## Gate AA

All 2238 driver IDs and hashes matched Z and the pinned files. The
source comparison was clean. Framework successes rose to 908, including
850 with simulation and 58 without. All 16 focused gains reproduced
with no losses. Ten generic gains still lack evidence that delayed
checks executed. Their IDs are explicitly withheld in python2238aa.json.
There were 1329 failures and one skip. t_flag_runtime_timeout_bad
returned 124. No automatic semantic credit.

## VSIM-M10-QUAL-086 — interface calls

With frontend 050844fb88e100783cb9777bf6e18b08c79eace9, the 100 original
drivers matched AA by ID and hash. Framework successes rose from 49 to
53, including one without simulation. Both task cases detected deletion
of setup in disposable models. Both function cases missed a forced stop
after the delay. Withhold both alongside the ten prior misses. No losses.
The new parent test matched pinned Verilator 5.050 at 12 and 25 and
caught a wrong receiver. Compiler CTest passed 36/36 and frontend tests
138/138. LLVM frontend tests covered 73.13% of elaborator.cpp lines and
53.29% of branches. See verification/m10/interface-calls.json for scope,
commands and provenance. No inference to four-state behavior.

## Gate AB — forwarded calls

All 2,238 v5.050 driver IDs and hashes matched AA and the pinned source
tree was unchanged. First run completed in 1,253 seconds with exit 10.
915 framework successes include 857 simulated and 58 without simulation.
1,322 failed and one skipped. The same t_flag_runtime_timeout_bad ended
with simulation status 124. No losses or new signals. Seven generation
failures became simulated successes, including all four focused gains,
t_interface2, t_interface2_noinl and t_multidriven_iface. Withhold the
12 missed delayed checks listed in verification/m10/python2238ab.json.
All other simulated successes also require semantic review. No automatic
qualification. See the companion CSV for all driver outcomes.

## VSIM-M10-QUAL-087 — constant class property widths

With frontend a6040209567b9d7ca15eaa027a19c98df7da06c1, compiler CTest
passed 36/36 and frontend tests passed 140/140. Frontend LLVM 19
elaborator.cpp coverage measured 73.34% lines and 53.65% branches.
The directed null-handle test changed from 0 0 0 to 35 13 71. Verilator
5.050 and VeloSim matched the expected values for all 32 mirrored
ascending and descending range pairs (FsCheck 3.6.0 seed 9401).
The frontend test caught a one-bit width error. Restoring the zero
override triggered the upstream stop at line 35. The 137-driver replay
matched AB IDs and hashes, with 71 framework successes including three
without simulation. One gain, no losses. See verification/m10/
class-widths.json for exact commands, scope, and mutation results.

## Gate AC — declared class property widths

All 2,238 original driver IDs and hashes matched AB and the test source
diff was empty. First run exit 10 in 1,269 seconds. Framework successes
rose to 916 including 858 simulated and 58 without simulation. 1,321
failed and one skipped. Only t_interface_generic_submod_param changed
classification, from simulation failure to simulated success. No losses
or new signals. t_flag_runtime_timeout_bad again exited 124. Withhold
the 12 missed delayed checks. No automatic qualification. See
verification/m10/python2238ac.json and the companion CSV.

## VSIM-M10-QUAL-088 — virtual interface inputs

Frontend 236df26feea065c51a9cbcf58821a9decca64307 passed 141/141 and
compiler CTest passed 36/36. LLVM 19 frontend tests measured 73.35%
line and 53.66% branch coverage of elaborator.cpp. Directed and
dependent-types profiles measured 36.54% line and 23.24% branch coverage
of cpp_codegen.cpp, including 48/49 lines and 48/62 branches of
bind_interface_inputs excluding its diagnostic lambda. Six negatives
were rejected. Redirecting the second write caused a stop at line 20.

The directed test matched Verilator 5.050 at 17 and 19. FsCheck 3.6.0
seed 9501 produced 48 calls covering 16 receiver tuples. VeloSim and
Verilator with -O0 matched the sequential store oracle on every row.
Default Verilator 5.050 repeated the initial values on all rows. The
reduced single-process case writes 7 through a handle before displaying
the same instance. Default generated C++ prints a literal 1. VeloSim
and the unoptimized reference print 7. Preserve the discrepancy for
review. No gate credit from differential checks. The 123-driver replay
showed zero additional successes and no losses. See
verification/m10/virtual-inputs.json for both reference modes and the
clocked cases.

## Gate AD — virtual input binding

All 2,238 pinned driver IDs and hashes matched AC, with an empty test
source diff. First run exit 10 in 1,366 seconds. The 916 framework
successes include 858 simulated and 58 without simulation. 1,321 failed
and one skipped. No gains or losses. t_interface_array3 advanced to
simulation but exited 5 because finish preempted ready peers. The same
t_flag_runtime_timeout_bad exited 124. No new signals. Withhold the
12 missed checks in verification/m10/python2238ad.json. No automatic
qualification. The companion CSV records each outcome.

## VSIM-M10-QUAL-089 and 090 — finite edges and decimal fields

Frontend 236df26 unchanged. Compiler tests passed 36/36. The focused
121-driver replay matched AD IDs and hashes, rising from 23 to 28
framework successes without losses. Only three gains detected deletion
of seq0. Withhold the two weak checks listed in finite-edges.json in
addition to AD's 12. The completion-marker negative exited 5.

The 64-tick-pair sweep (FsCheck 3.6.0 seed 9601) matched Icarus 12.0 and
the sequential oracle on every row. Moving commit before dispatch broke
the directed test at line 22. Verilator 5.050 matched the edge-only case
but invoked the added @(clk) block at time zero without a transition.
The extended test requires three actual changes. Icarus and VeloSim
observed them at ticks 1, 2 and 3. See verification/m10/finite-edges.json
for the disagreement, reproduction blocks and scopes.

LLVM 19 clock calendar coverage of cpp_codegen.cpp was 24.66% of lines
and 16.28% of branches. The classifier measured 44/47 lines and 34/52
branches excluding lambdas. The isolated decimal test exercised 128
width/sign pairs including known values and all-X and all-Z fields.
Runtime header coverage was 3.56% of lines and 50.79% of instrumented
branches. decimal_columns measured 4/4 lines and 3/4 branches.

## Gate AE — internally driven edges

All 2,238 pinned IDs and hashes matched AD with an empty test source
diff. First run exit 10 in 1,381 seconds. The 921 framework successes
include 863 simulated and 58 without simulation. 1,316 failed and one
skipped. All five focused gains reproduced with no losses or new signals.
t_flag_runtime_timeout_bad again exited 124 and t_opt_expand_keep_widths
reached its monitor mismatch. Withhold 13 missed delayed checks and
t_math_cv_bitop for surviving process deletion. No automatic qualification.
See verification/m10/python2238ae.json and the companion CSV.

## VSIM-M10-QUAL-091 — scalar suspensions and fork children

Frontend 1f7a253f12783b83d9202806eae3c6ff3d39b766 passed 142/142 and
compiler CTest passed 36/36. LLVM 19 initial_edges.cmake profiles cover
26.82% of cpp_codegen.cpp lines and 17.40% of branches. The wait splitter
covered 75/76 lines and 54/80 branches excluding its lambda. Frontend
tests covered 73.40% of elaborator.cpp lines and 53.72% of branches.

The combined directed test matched Verilator 5.050 at observed 1 7.
A stale baseline and a deleted fork task each caused the expected stop.
The 32-transition exchange matched Icarus 12.0. The existing seeded
host exercised 8192 samples with repeated evaluation. Seven negative
cases emitted no headers. The discarded-trigger reproducer changed from
successful execution to a source-located elaboration failure.

All 148 focused IDs and hashes matched AE with no upstream changes.
Framework successes rose from 27 to 30 with no losses. Mutating each
new success broke execution. No full-gate inference. Reproduction blocks,
coverage scopes and the 32 rejected trigger cases are recorded in
verification/m10/armed-waits.json.

## Three-port secondary checks (VSIM-M10-QUAL-105)

Keep the 2,238 original simulator drivers as the gate. Frontend commit
2575509 adds scripts/svtests/README.md, the pinned runner plugin, six
SystemVerilog designs, a libUHDM reader and a Slang semantic comparison.
The native matrix has 1,028 source fixtures across three ports. It is
separate from simulation and excludes generated external cores.
The initial baseline uses frontend 7e152d3. Distinguish the producer
revision from the harness revision. Record crashes, missing dependencies,
skips, rejected negatives and diagnostic reasons separately.

The corrected C++ frontend was linked to the unchanged backend at
01d170d. From the repository root in Bash with CC pointing at that
velosim_cc and WORK an existing Linux scratch directory, run

```bash
set -eu
test -d verification/m10 && test -d "${WORK:?}" && test -x "${CC:?}" || exit 1
dest=$(mktemp -d "$WORK/axes.XXXXXXXX")
test -d "$dest" || exit 1
timeout 200 "$CC" --binary --top t --Mdir "$dest" --verilator-compat verification/m10/packed_axes.sv
timeout 10 "$dest/Vt" >"$dest/log"
grep -Fx 'packed axes 256' "$dest/log"
```

See verification/m10/packed-axes.json for exact development commands
and coverage scope. No four-state evidence or full-suite gain is inferred.

## Busy-host execution (VSIM-M10-QUAL-107)

For future campaigns copy the current adapter alongside a fresh copy
of the pinned suite before starting the scheduler. Historical timeouts
in older command transcripts document earlier runs. The current
generation, native compilation and simulation wall limits are 300,
900 and 120 seconds. Dependency probes have 60 seconds. Each event
records timeout_seconds. GNU timeout retains the three-second kill
grace. None of these changes modifies simulated time, completion,
expected exit status, expected output or the 2,238-driver denominator.

Run from the prepared test_regress directory after dependency checks.
Use a new campaign directory, keep the exit code and reconcile even
on failure. The longer outer deadline allows for a busy host.

```bash
test -d ../test_regress && test -f velosim_driver.py && test -x ./velosim_cc || exit 1
test ! -e ../campaign.log || exit 1
rc=0
timeout -k 15 86400 python3 -u velosim_driver.py --velosim -j 3 >../campaign.log 2>&1 || rc=$?
printf '%s\n' "$rc" >../exit
```

For the six local native CMake fixtures updated with the adapter,
allow 1,200 seconds per binary build and at least 120 per execution.
The compiler_binary CTest ceiling is 7,200 seconds. No upstream tests
were edited. The active AM run retains its original deadlines.
Re-executions use separate directories and cannot replace failures.
The two packed112replay native timeouts both passed isolated wall115
replay in 143 seconds. Native times of 62.836 and 74.065 seconds were
below the previous 90-second limit, so the evidence cannot separate
the effect of the deadline from changes in host load.

## VSIM-M10-QUAL-108

See verification/m10/chapter18.json for tool hashes and exact checks.
Use scalar_identity.sv here and scripts/svtests/sequence_actions.sv
in the frontend. Expect scalar identity 10 and sequence actions 10.
Run the original chapter 18.17 decks with top named top and execute
Vtop. Initial launches of Vt failed in the harness. Four corrected
runs gave matching numerical output and two exercised conditional
stops. No result establishes random distribution or general UVM parity.

## Gate AN and focused process outlining

AN used 01d170d, 7e152d3 and the 8227c06 adapter against v5.050.
All 2,238 hashes matched AM. In 76m57s there were 956 framework
successes (898 simulated, 58 without simulation), 1,281 failures and
one skip. Of 82 gains, 80 recovered from timeout or kill. Two came
from the array selector group. See verification/m10/gate-an.json.
No retry substitutions. Retain all historical semantic withholds.

For VSIM-M10-QUAL-109 use a fresh upstream tree as for AN, with
the current adapter, host and compiler. In test_regress run
`python3 velosim_backend.py`, then run
`python3 velosim_contracts.py` with the contracts file present.
Supply the byId keys in verification/m10/outline.json as t/ID.py
arguments to `python3 -u velosim_driver.py --velosim -j 2`.
Each record holds upstream SHA256, AN classification, focused
classification and simulation count. This Clang 19 instrumented
compiler run with frontend 12eb503 gave 44 simulated successes in
86 drivers. All 12 prior successes held. Thirty new no-inline
drivers and two model-driven binary drivers ran successfully.
All 42 remaining failures retained. Inspecting the t_interface1_noinl
binary via nm -C found three distinct process symbols (t and c1).
This is process outlining within a flattened model. It gives no
evidence of separate module compilation or four-state support.

The two new adapter checks failed before the change. All 17 contracts
passed afterward. Coverage.py recorded 139/147 backend statements
and four partial branches out of 68 branch destinations (94% combined).
The native compiler checks passed and the frontend baseline passed
157/157. LLVM 19 unit plus focused profiles gave cpp_codegen.cpp
66.53% lines and 49.56% branches. No main.cpp coverage or new fuzz
or mutation score established. Focused successes do not change AN.

## Specialized interface aliases and finite sequence contract

Frontend a685d4e adds specialized aliases and packed reload checks.
With VeloSim 969eb8a and the frontend just before its additional
header guard, 24/24 original t_lparam_assign_iface drivers passed
in 5m21s including 21 new simulations. See interface-alias.json.
Two earlier attempts omitted the native host source. A subsequent
complete setup passed 23/24 before array formal indexing was fixed.
No full-gate substitution. Issue 40 tracks C# and Rust binding.

The release build with 12eb503 passed compiler_codegen and
compiler_nested_sequences but failed compiler_object_random on
a stale expectation that a finite randsequence must be rejected.
The exact stimulus now runs and must exit 1 at $stop. A recursive
production must fail generation with VFE_UNSUPPORTED_RANDSEQUENCE.
The complete corrected script passed with the same release binary
using cmake -DCC_MODEL=<absolute-compiler> -DOUT=<fresh-root>
-P tests/native/object_random.cmake. Trace VSIM-M10-QUAL-108.
No change to upstream drivers.

## VSIM-M10-QUAL-110

Clang 19, C++20, -O0 -fsanitize=address,undefined
-fprofile-instr-generate -fcoverage-mapping on tests/native/readmem_tests.cpp
with -Inative/compiler passed comment and address checks, 11 malformed
cases and 256 truncation samples using mt19937 seed 126. Changing the
binary digit limit to 15 produced exit 2. llvm-cov-19 on this single
fixture measured sv_readmem 95.12% lines and 76.32% branches. Test file
100% lines and 60% branches. No whole-compiler coverage claim.

Same driver recipe as outline.json with readmem.json keys and compiler
built on 3d633dc plus memory changes with the pre-header-guard interface
frontend. Six of 16 drivers passed, five gains versus AN. Five unrelated
randsequence cases still failed generation. All three malformed inputs
produced byte-identical golden diagnostics but the non-Verilator scenario
expects exit zero. The model returned 1, so all remain failures. Do not
weaken the exit check. Associative serialization and four-state output
also failed. This loader is for two-state data only. No retries credited.

## VSIM-M10-QUAL-111

Frontend a685d4e and VeloSim 9465273 plus finite path changes.
The 46-driver run (same recipe as outline.json, use sequence-paths.json)
preserved all 11 framework successes and added six simulations. The
gains cover named sequence references, fixed-end first_match, two
intersect cases and two property sequences. One of 17 successes
did not simulate. All 29 failures remain, including unbounded composition,
missing clock handling, wrong totals and unsupported assertion controls.
In t_sequence_sexpr_throughout at line 95 the computed 36 agrees with
the source comment for Questa, while the mandatory golden value is 25.
Keep this as a failure. No independent Questa execution.

Run cmake -DCC_MODEL=<absolute-compiler> -DOUT=<fresh-root>
-P tests/native/sequence_paths.cmake. The positive run matched once
with zero failures, both changed-data and disjoint-endpoint mutations
built, reached $stop and exited 1. The Clang 19 LLVM profiles across
these tests and the 46 drivers gave cpp_codegen_sequences.inc 100%
lines and 81.76% branches, cpp_codegen.cpp 43.46% lines and 28.63%
branches. The generated runtime was not instrumented. No new fuzzing.
Strictly two-state. Expression and temporal support remain partial.

## VSIM-M10-QUAL-112 and dependent aliases

Frontend 036f979 and backend 731b9ad ran 146 original interface and
parameter drivers before the power change. See dependent-aliases.json.
58 simulated successes, six without simulation, 82 failures. Eleven
new simulations beyond earlier focused groups. Overlap between focused
runs precludes adding their raw counts.

Prior wide power generation returned zero unconditionally. With
the fix, compile integral_power.sv and integral_power.cpp together
using velosim_cc --cc --exe --build -O3 --top t --Mdir <fresh>.
The public-port model passed all 65,536 pairs of byte bases and
exponents, including comparison against independent repeated
multiplication with four 32-bit limbs and an extra high exponent bit.
Clang 19 C++20 with ASan and UBSan passed on a separate instrumented
host build. Replacing the product update with a disabled branch
failed at base zero, exponent zero. LLVM line/branch coverage was
90%/80.77% host, 72.09%/72.86% generated Vt.h. Compiler generation
profiles from this fixture and seven original drivers measured
gen_power 100% lines and branches and cpp_codegen.cpp 30.50%/19.85%.
No new fuzz campaign.

Of seven original t_math_pow drivers, four passed including a new
t_math_pow5 simulation. One required a Verilator implementation symbol
after simulation, one failed a simulated check and one requires a
custom host. See integral-power.json. Four-state power remains outside
this result.

## AN follow-up, two-state expression and case contracts

Use frontend a7a937a for ordered ranges. The older frontend lost the
upper bound on dynamic and long intervals, expanded descending ones
backwards and widened small constants. All three ports now serialize
Left_expr and Right_expr. Reload tests check both sized endpoints.
C++ tests 161/161, Rust cargo test --locked --offline --test uhdm_tests
48/48, C# dotnet run --project tests/Vfe.Tests -c Release 96/96.
Clang 19 instrumented frontend tests measured 75.65% lines and 54.60%
branches of elaborator.cpp. No new Rust or managed coverage measurement.
StrictDoc exported both updated requirements files.

Use --binary --top t on the frontend scripts/svtests/ordered_case.sv
and require only "ordered" and exit zero. Observed that result including
dynamic signed bounds, descending range, selector side effect and wildcard.
case145run at 300/900/120 seconds and two workers passed 4 of 8 original
drivers including both time_print and timescale_default. The call-count
driver still requires Verilator statistics. Case X and original case still
stop and compilation-unit timescales still mismatch. Combined case profiles
measured 36.17% lines and 23.97% branches of cpp_codegen.cpp. Four-state
case inside and wide constant wildcards are outside this evidence.

Prior focused groups on ded51cd used the same driver contracts.
procedural-conditions.json recorded 32 framework successes of 137,
including ten without simulation. constant-selects.json covers the two
constant select regressions exposed by retaining procedural conditions.
display-arithmetic.json recorded ten simulated successes of thirteen
including wide shift counts, negative powers and typed patterns.
Enum formatting, huge enum casts and mixed time units still fail in
that run. compiler_display_patterns and compiler_integral_power contracts
passed directly with the instrumented compiler. Display plus partial
driver profiles measured 29.84% lines and 18.77% branches of cpp_codegen.cpp.
No new mutation score. Earlier aggregate-types.json preserves the focused
77-driver comparison. Each file records individual results against AN.
These groups overlap. None changes the 2,238-driver checkpoint.

## Checked enum casts and numeric fields

With frontend a7a937a, the expanded display_patterns.sv failed at
line 8 with 1c38207. It caught unconditional success on a nonmember.
The new compiler passed the same program with exact output, checking
no write on failure, successful task and function casts, sign-aware
zero padding, explicit hexadecimal width and adjacent arguments.
Replacing the first generated failed-cast return with success and
recompiling using clang++-19 -std=c++20 -O0 -pthread Vt__main.cpp
killed that mutation at the same line, exit 1. LLVM profiles for
the directed build and early cast group covered 27.95% of codegen
lines and 18.44% of branches. No runtime coverage percentage measured.

dynamic-enum.json records the focused 19 drivers using two workers,
12 framework successes and seven failures. Four additional simulated
successes over preceding groups on the same inventory are castdyn_enum,
enum_huge_methods, display_concat2 and display_recurse. display_merge
now matches golden text but lacks optimizer statistics and still fails.
Explicit checked casts to class handles retain their earlier policy.
Enum element lvalues, widths above 64 and four-state semantics require
separate qualification.

## String parameter qualification and AO input pair

VeloSim a53ae81 and frontend fc53a36. Clang 19 CMake Release using
-O3 and native target for the frontend. For rel149 the updated
elaborator.cpp and test_main.cpp were compiled separately with -std=c++26
-O3 -DNDEBUG -march=native -fvectorize -fslp-vectorize. Replaced only
elaborator.cpp.o in a copy of the cast146 frontend static library using
ar rcs and checked ar p against the new object. Relinked unchanged CMake
main object with libvelosim_compiler.a and that archive. C++ frontend
162/162. Eight focused drivers produced four simulated successes in
string-functions.json. Replacing FOOBAR0123 with FOOBAR9999 in a private
negative fixture based on t_const_string_func stopped at line 18, exit 1.
Instrumented C++ frontend unit tests alone covered 76.10% of
elaborator.cpp lines and 54.91% of branches. Other ports pending issue 42.
The replay of 1,056 generation invocations included two missing dynamic
inputs, gate_tree and unicode, generated by the actual Python drivers.
This was a generation screen only.

The original compiler_codegen non-compatibility integration with the
locally available RISCue design failed at test.sv line 1856 on both
a7a937a and fc53a36. Its inactive image-loading branch reached an
unsupported system task at emission. With frontend 3ec77bb this unit
passed and a directed parameter mutation from empty to image.hex
restored the readmem call in the compatibility header. VFE-M10-PROC-PRED-002
passed the C++ frontend 162 tests, Rust UHDM 48 and C# 96.
guard150 unit profile measured 76.10% lines and 54.99% branches for
elaborator.cpp. No new managed or Rust coverage. AO remains on fc53a36.

## Independent replay for original v5.050 Python drivers

Install velosim_compare.py, velosim_reach.py, velosim_companions.py and
velosim_contracts.py beside the original adapter in a fresh prepared
test_regress working directory. Use Ubuntu with clang++-19 and matching
llvm-profdata-19 and llvm-cov-19. From that directory run the following
with existing baseline and current campaign paths, a text file containing
one original driver ID per line and fresh external output paths. For
reach observations use the current campaign as working directory and
load the scripts via absolute paths from a separate tools checkout.

    python3 -m unittest velosim_contracts
    python3 velosim_compare.py "$baseline" "$current"
    python3 velosim_companions.py "$new_probe_output"
    python3 "$tools/velosim_reach.py" "$new_reach_output" "$ids"

The comparison reclassified all 2,238 AM and AN ledgers, reproducing
823 to 898 simulated successes, 75 gains and no losses. Both ledgers
remain unchanged. The adapter and helpers passed 22/22 unit tests in
the prepared Linux directory. Running all tests in the Windows sources
alone failed on missing upstream inputs. The five isolated Windows
Reachability and Comparison tests with coverage.py 7.17.0 measured
144/209 statements and 71/98 branches across the three helpers. This
excludes Linux process execution. Reproduce using python -m coverage
run --branch -m unittest velosim_contracts.Reachability
velosim_contracts.Comparison. Negative tests corrupt the hash, drop
and duplicate drivers and change the summary or compiler. The guard
parser uses seed 2238 for 100 indentation variants.

Reach replay builds another executable at -O0 with LLVM instrumentation.
A nonzero line count establishes only that the generated line ran.
Missing logs, unsupported replay shapes, changed headers and absent
source mappings cannot grant a pass. The schedule comes from the
recorded native event. Relative memory files and scratch paths must
be staged inside the independent run. A first diagnostic run omitted
those resources and three memory replays failed. A corrected diagnostic
replay is recorded separately. Both remain outside the gate.

### AO candidate probes

The candidate set contains the union of simulated successes new to
AN from the focused groups. The headers in ao-probes.json were regenerated
with an instrumented compiler on the AO sources using recorded generation
arguments. The coverage host used the recorded flags for each schedule.
All 75 instrumented runs matched their focused output after correcting
fixture staging. Of 668 generated stop sites, 639 enclosing conditions
had positive line counts. The exceptions were inspected in lines.log.

* interface_nest_noinl had four unexecuted arms. Distinct modnum inputs
  select opposite arms in two instances. Each source check runs.
* math_signed3 had two default arms. Both preceding comparisons ran
  once each at header lines 563 and 574.
* math_vgen had 23 inner enable checks with zero hits. All 28 outer
  comparisons ran. Some early checks occur before the enable, so this
  test alone cannot establish the correctness of those expressions.

The remaining 29 headers had no recognized stop guards. These include
golden output, conditional finish, error tasks and SVA. In four isolated
copies of t_sequence_ref.v, independently negating the consequent on
lines 25, 28, 31 and 32 produced the matching assert0 through assert3
failures and exit 1. Used the AO compiler with --cc --verilator-compat
--threads 1 --timing and the original upstream_host.cpp schedule at -O3.
The port default driver prints matching defaults, open and override values.
The plain interface and gen12 drivers require the expected count or
hierarchical value to reach finish.

Time-zero finish can precede child output. In isolated companion sources
only, delaying finish and observing the generated instances yielded all
seven expected sets of bits. Five declarations unused by the original
tests yielded widths 16, 16, 16, 2 and 2. Initial helper execution expected
Vt instead of the automatically named Vtop or Vtb. Explicit --prefix Vt
fixed the diagnostic harness. All 12 companion matches are separate
observations, never additional driver successes.

## Default build and frontend tests

VSIM-M10-QUAL-118, frontend 3ec77bb. Ubuntu, Clang 19.1.1 with
Ninja Release, VELOSIM_BUILD_COMPILER=ON, VELOSIM_BUILD_UHDM=OFF
and VELOSIM_VFE_CPP_DIR set to the frontend cpp directory. A fresh
default build at 10dd221 left vfe_cpp_tests unbuilt because the
subdirectory was excluded from ALL. CTest passed 49 of 50 with one
not run. Explicitly building that target then passed 162 checks.

With the dependency present, ninja -n lists the frontend test link
when testing is enabled. With BUILD_TESTING=OFF a separate configure
and dry run listed the compiler and no test target. A second fresh
default cmake --build build -j 1 executed all 59 build steps, including
the frontend test link. The registered vfe_cpp_tests smoke check passed.
The public-port model harness now allows 1,200 seconds for builds and
120 seconds for host execution, matching other busy-host checks.
No oracle changed. Both CMake configurations exercised. CMake script
line and branch coverage are unmeasured.

## Real array elements after AO

VSIM-M10-QUAL-119. AO passed t_real_out_of_bounds with integer pattern
formatting for a zero value. A private nonzero control failed at line
19 of display_patterns.sv on the old emitter. The corrected backend
with frontend 3ec77bb passed the exact transcript, signed integer
conversion, fractional arithmetic, pattern and out-of-range checks,
then the extended fixture with a real scan. Changing 1.25 to 1.5 with
the original sum oracle failed at line 19. compiler_codegen passed.

Ubuntu Clang 19, instrumented codegen at -O0 with -fprofile-instr-generate
-fcoverage-mapping. Run cmake -DCC_MODEL=<compiler> -DOUT=<scratch>
-P tests/native/display_patterns.cmake. Run the eight IDs recorded in
real-elements.json through the v5.050 adapter with -j 2 in a fresh tree.
All eight simulated successfully. The generated %p argument now uses
real_bits. LLVM coverage of cpp_codegen.cpp across compiler_codegen,
both positive fixtures and the eight drivers was 65.42% lines and
48.25% branches. No new fuzz or random campaign for this correction.
This focused check does not revise AO.

## AO full gate, December 15 UTC

Ubuntu-24.04, v5.050, original simulator and simulator_st drivers.
Stage the three adapter files from tools/M10Qualification and the
Release compiler in a fresh test_regress. Run python3 velosim_backend.py
then timeout -k 15 86400 python3 -u velosim_driver.py --velosim -j 3.
Exit 10 after 82m34s. Run python3 velosim_results.py >../summary.json
once and python3 velosim_compare.py ../../python2238an ../../python2238ao
from the staged comparator directory. gate-ao.json records the comparison,
build pair, hashes, limits and supplemental probes. No phase signal or
status 124/137 recorded. Other infrastructure causes and flakiness have
not been ruled out. No retries used.

All 104 ao-probes.json headers matched AO by SHA256. The four additional
matches had exact output and all 21 generated guard conditions executed.
In isolated t_class_param_extends2 controls, changing the expected 32
to 31 failed at line 36. Changing the explicit width from 8 to 17 failed
at line 37. Updating the corresponding expectation to 17 passed.
Withhold t_real_out_of_bounds under QUAL-119 despite its output match.
Retain the 13 delayed-check exclusions and t_math_cv_bitop. No general
semantic qualification is inferred from framework success.

Separately, ctest --test-dir build --output-on-failure -j 1 in build158
passed 50/50 in 1030.61 seconds before the real array change.

## VSIM-M10-QUAL-120

Stage velosim_diagnostics.py with the other qualification Python
modules in a separate prepared v5.050 test_regress tree. In Ubuntu
the coverage virtual environment needed PYTHONPATH=/usr/lib/python3/dist-packages
for distro. Run coverage run --branch velosim_contracts.py and
coverage run --branch -a velosim_diagnostics.py ../../python2238ao
with stdout from the latter saved as ao-generation.json. Run
coverage report -m velosim_diagnostics.py. All 24 contracts passed,
including 100 seeded (162) variations of source positions and checks
for absent failure events and cross-driver log attribution. The indexer
covered 40/40 statements and 14/14 branches. Inverting the path check
in a private copy failed DiagnosticTests.test_evidence. Coverage is
limited to the indexer. The ledger digest binds the index to AO,
but the original event logs themselves were not hashed at launch.

## VSIM-M10-QUAL-121

A soft constraint at opaque.sv:1:22 previously reported only its call
at line 2. The new RAND_OPAQUE error names both locations. All four
reason checks passed in cmake -DCC_MODEL=<compiler> -DOUT=<scratch>
-P tests/native/object_random.cmake, including rejection of inherited
duplicate names. Replay the 49 AO class-solver IDs from ao-generation.json
through the same original Python adapter with -j 2. With frontend 3ec77bb,
all 49 still failed generation. First declarations were 42 opaque, six
array shapes and one typed domain. See rand-declarations.json. The
instrumented Clang 19 build with these two checks covered 96.02% lines
and 83.51% branches in cpp_codegen_random.inc. No new fuzz or mutation
campaign for diagnostic wording.

## VSIM-M10-QUAL-122

At 4aadeb3 both 66-bit original drivers failed with RAND_ARRAY_SHAPE.
An intermediate backend passed the unpacked driver's checks but printed
Unpacked: 0. The queue also needed typed replication. With instance-aware
display and wide replication both now print the three hex elements 0, 1, 2.
Separate LLVM instrumented replays matched both full logs and reached all
eight generated guard conditions once each.

Use frontend 3ec77bb and the same object_random.cmake command as QUAL-121.
The full directed harness passed. The new wide_draw fixture compares
128 paired draws at seed 8137, checks all 130 and 66 bit positions for
activity, checks full-pattern replication, verifies frozen high bits,
and checks failure without publication on incompatible equalities.
Two generated-model mutations compiled with clang++-19 -std=c++20 -O0
-march=native Vt__main.cpp -pthread both exited 1. Limiting the 130-bit
loop to one limb stopped at line 32. Removing both frozen equality checks
stopped at line 36. This is a finite stream check, no distribution proof
or new input fuzz campaign.

Replay the IDs in wide-random.json through the v5.050 Python adapter -j 2
in two fresh directories. Of 49 previously failing drivers two simulated
successfully and 47 still failed generation. All 33 previously successful
randomize, constraint, display_p and queue prefix drivers passed.
No full-gate credit. LLVM coverage across object_random and the 49-driver
group with instrumented Clang 19 codegen was 99.05% lines / 69.80%
branches for cpp_codegen_sequence_random.inc, 96.09% / 83.86% for
cpp_codegen_random.inc and 48.34% / 34.55% for cpp_codegen.cpp.

## VSIM-M10-QUAL-123

The native draw_dist primitive reuses the object mt19937_64 engine and
uniform_int_distribution. Weighted integer ranks avoid floating-point
loss and enumerating every value. Inputs are disjoint and validated at
each draw for variable weights. The no_mass status deliberately leaves
the all-zero policy to the eventual caller. This is runtime-only evidence.

Ubuntu Clang 19 Release in dist168, configure as QUAL-118. Run
cmake --build build --target velosim_dist_tests velosim_readmem_tests -j 1
and ctest --test-dir build -R '^compiler_(dist|readmem)$' --output-on-failure.
Both passed. Also compiled src/tests/native/dist_tests.cpp with clang++-19
-std=c++20 -O0 -Isrc/native/compiler -fsanitize=undefined
-fno-sanitize-recover=all -fprofile-instr-generate -fcoverage-mapping.
The executable passed. LLVM 19 measured all executable lines and 32/32
branch outcomes for draw_dist and its mass lambda. The entire runtime
header measured only 1.59% line coverage in this isolated executable.

Seed 2238, 60,000 draws per operator with paired replay, 4,096 variable
weight switches and ten invalid or no-mass controls. Replacing the mass
multiplier with 1 failed the overflow control (exit 1). Replacing it with
span failed the frequency control (exit 3). No fuzzer run. No upstream
credit until typed constraints reach this primitive and simulation passes.

## VSIM-M10-RED-001 and VSIM-M10-RED-002

See [reducer protocol](m10-shrinking.md). The C# .NET 10 qualification
CLI reuses the existing phase runner. The unchanged release builds for
the differential check are AO a53ae81 with fc53a36 and AP 080201d
with 3ec77bb. StrictDoc exported the three draft RED requirements.
An initial example containing a delay inside repeat failed generation.
The tool withheld output. Replaced that unrelated delay in the example.

Windows SDK 11.0.101 targeting net10.0 and Ubuntu SDK 10.0.402 each
passed 16/16 reducer tests in Release. Windows Coverlet measured 84/84
lines and 71/72 branches for ShrinkPlan, 7/7 and 16/16 for the signature
matcher. Overall Shrink.cs was 91/151 lines and 87/144 branches including
the CLI orchestration, which ran separately without instrumentation.
Command dispatcher coverage was not measured. Nine malformed inputs,
wrong sites, timeout, nonzero control, duplicate error and witness
ordering were challenged. No general SV source fuzzer was run.

The original width search wasted attempts after finding the threshold.
CsCheck 5.0.1 found 10 after four shrinks, replay seed 8c_CJe-3JBH1.
Hedgehog 2.0.4 also failed with recheck seed
4_909890239041531886_8297133714809534343_1-2. The corrected test runs
512 CsCheck samples from 0N0XIzNsQ0O2 on one thread, a Hedgehog property
with a library-generated seed, and all 1,024 threshold values exhaustively.
The exhaustive pass covers all inputs to this property. Native AOT was
not tested. The existing command host uses reflection-based JSON and
the test-only engines run under .NET.

[Compact evidence](../verification/m10/shrink.json) records ten fresh
builds per example. Each ran baseline twice, one candidate, and final
twice on each compiler. Both historical stops and both control witnesses
were stable. The real sample ran before the scalar-search optimization,
the packet after it. Neither example has a numeric knob. Both used the
same matcher subsequently extracted into ShrinkOracle.cs for mutation
testing. Files preserve Linux LF line endings in the recorded hashes.

* [Real](../verification/m10/reduced-real.sv) shrank from 376 to 205 bytes.
* [Packet](../verification/m10/reduced-packet.sv) shrank from 691 to
  429 bytes. Removed 16 background draws and the channel constraint.
  Retained randomization, the magnitude check and the line 25 failure.

RED-003 is open. The tool requires annotated inputs and a working
control build. The examples share one historical arithmetic defect.
There is no general guarantee of satisfiability, globally minimal SV,
or identical root cause. No retry or gate credit.

Stryker.NET 5.0.0 on Ubuntu, one worker, scoped to ShrinkOracle.cs
via shrink-tests/stryker-config.json. The initial line-span filter
selected no usable mutants. After extracting the matcher unchanged,
the test suite detected 22/22 tested mutants. One redundant block was
filtered. Across the rest of the project 922 mutants were filtered
and 213 encountered instrumentation compile errors. The result covers
only failure matching. Windows reran 16/16 after extraction.

## VSIM-M10-QUAL-124

VeloSim 080201d with frontend 3ec77bb rejected the focused model at
RAND_OPAQUE. The new backend uses the tested runtime from c8a665d and
frontend b3c332a. Ubuntu 24.04 Clang 19, -std=c++26 -march=native -O0
-fprofile-instr-generate -fcoverage-mapping on elaborator.cpp, main.cpp
and cpp_codegen.cpp, linking the unchanged 3ec77bb frontend archive.
Generated models used the usual two-state --verilator-compat driver.

The new distribution section of tests/native/object_random.cmake ran
in isolation with its original simulate and reject helpers. The full
object suite was not rerun on this pair. Seed 2238, two streams of
8,000 draws checked unequal range lengths, randomized and frozen values,
weight changes, state conservation and all-zero compatibility. All four
unsupported input checks and the negative runtime weight case passed.
Changing the generated runtime multiplier from per-range to per-value
caused exit 1 at line 25 of dist.sv. The four-state compiler rejected
the example at generation without a header. No four-state credit.

t_constraint_dist_weight now runs through the original driver. Separate
LLVM 19 replay using velosim_reach.py confirmed identical output and
nonzero counts for all 16 guards. See scalar-dist.json for source hashes,
the focused inventories and guard counts. The new frontend passed
163/163 C++ tests and 4,096 seeded parser/graph fuzz cases. Cross-port
parity is open under issue 43. No new backend fuzz campaign.

Of the 49 original solver rejections, 3 simulated and 46 still failed
generation. All 25 previously successful constraint and randomize prefix
drivers simulated successfully. LLVM 19 across these two groups and
focused distribution contracts covered 90.02% lines and 75.43% branches
in cpp_codegen_random.inc, 98.64% lines and 67.70% branches in
cpp_codegen_sequence_random.inc.

## VSIM-M10-QUAL-125

With frontend 6b1a22e, same Clang 19 instrumentation and focused
CMake distribution harness as QUAL-124, both prior and new distribution
contracts passed. Before the change the dist171 compiler rejected both
classes with RAND_OPAQUE. The new fixture checks 4000 paired draws
(seeds 8137 and 2238), frequency bounds, independent element activity,
negative endpoints, a live upper bound changed between draws, frozen
elements and stream conservation. Three new compile rejection controls
passed. Changing the generated per-range mass multiplier to per-value
failed at line 30. The frontend report records 164 C++ checks and
the corrected 4096-case fuzz harness. Both StrictDoc exports succeeded.

Run the 74 original v5.050 drivers listed in range-dist.json using the
standard adapter with -j 2. Against AP all 27 previous simulated successes
remained and two additional drivers simulated successfully. 45 failed
generation. Separate velosim_reach.py runs matched the output and reached
19/19 range and 16/16 weight guard conditions. LLVM coverage across
the focused CMake distribution contracts, direct model and original
drivers was 91.06% lines and 77.09% branches in cpp_codegen_random.inc,
98.64% lines and 67.70% branches in cpp_codegen_sequence_random.inc.
No additional full-gate credit until a clean campaign completes.

## Positive random weights (VSIM-M10-QUAL-126)

Clang 19 Ubuntu coverage build with 6b1a22e frontend. To reproduce,
run ctest -R compiler_object_random --output-on-failure in a configured
build. The focused distribution section from object_random.cmake
passed its four simulations and nine negative cases. The joint case
failed at generation with RAND_DOMAIN on 5b3136d. Seed 22117 exercises
2,000 draws with four elements each and checks conditional frequencies
for weights 1 and 100, frozen array rejection and RNG preservation.
Changing draw_dist to use _items instead of _weighted in a disposable
generated header hit $stop at line 23, exit 1. No new fuzz run.
llvm-cov-19 report for the focused section measured cpp_codegen_random.inc
449/567 lines and 367/576 branches, cpp_codegen_sequence_random.inc
87/735 lines and 85/1000 branches. Generated simulation coverage is
separate. StrictDoc HTML export included QUAL-126.

The first local staging omitted Z3 from PATH (4 successes and 70
infrastructure skips). Preserve it without credit. A separate staging
with Z3 in PATH used the 74 IDs in joint-dist.json via the v5.050
Python driver with --velosim -j 2. No full gate totals derive from it.

## Conditional scalar distributions (VSIM-M10-QUAL-127)

Clang 19 O0 instrumented build with 3b5aa50. Run ctest -R
compiler_object_random --output-on-failure in a configured build.
Focused distribution section passed five simulations and eleven
negative tests. Seed 82411 exercises 4,000 calls, both conditional
frequencies and RNG preservation on frozen inputs. Inverting the
_next_f_mode condition in both generated weights produced $stop
at conditional.sv line 21, exit 1. llvm-cov-19 measured 80.76%
lines and 64.56% branches in cpp_codegen_random.inc, 11.84%
and 8.50% in cpp_codegen_sequence_random.inc. StrictDoc export
passed. Frontend unit and fuzz results are in M10-qualification.md
of the paired repository.

AR reported RAND_OPAQUE at line 17 of t_randomize_dist_conditional.
The focused v5.050 run (--velosim -j 2, IDs in conditional-dist.json)
retained 30 and added this driver with 43 remaining generation failures.
The instrumented replay matched output with 1,000 randomization checks
and two ratio checks. Observed 367/501 and 372/499 favored outcomes.
This is a finite check for identical ordered singleton support, positive
constant weights and a one-bit rand selector. It does not cover
implications or differing support.

## Guarded foreach distributions (VSIM-M10-QUAL-128)

AS rejected all three constraints in t_constraint_dist_foreach_if
as opaque. With ae3910a the original v5.050 driver passed in a
74-driver focused run (--velosim -j 2, IDs in guarded-dist.json).
32 successes, 42 generation failures, no losses. Separate replay
matched output and hit all nine guards, 100/400/1 for each form.

Clang 19 O0 coverage build passed six simulations and 13 negative
cases from the distribution section of compiler_object_random.
Use ctest -R compiler_object_random --output-on-failure for the
complete group. Seed 2167 exercises all four guard combinations
over 1,024 calls and frozen values. Removing the second antecedent
from the generated model triggered $stop at guards.sv line 24,
exit 1. llvm-cov-19 measured cpp_codegen_random.inc at 81.30% lines,
65.29% branches and cpp_codegen_sequence_random.inc at 11.84% and
8.50%. StrictDoc HTML export passed. See frontend M10-qualification.md
for fuzz scope. Only stable one-bit antecedents and literal tables
are supported in this two-state path.

## Decimal timing (VSIM-M10-QUAL-129)

AT failed the new 1.25ns case at generation. With frontend ae3910a,
the Clang 19 O0 instrumented backend passed timescale, delayed_edges,
oscillators, inertial and child_delays CMake scripts. Reproduce with
ctest -R 'compiler_(timescale|delayed_edges|oscillators|inertial|child_delays)'
--output-on-failure in a configured build. Includes 64 generated cases
(seed 8021) with integer ps reference, overflow, sentinel and wrong
control-flow cases. Mutating half-up to half-down failed at 1.25ns
(expected 13 ticks). llvm-cov-19 for these scripts measured 27.05%
lines and 18.34% branches across cpp_codegen.cpp, 36/36 lines and
27/34 branches in literal_ticks. No new fuzz campaign. StrictDoc
HTML export passed. Expressions, min/typ/max and mixed time scopes
are outside this change.

Replay the IDs in literal-delays.json through v5.050 --velosim -j 2.
The AT cohort is every compile log containing procedural delay.
t_stream5 passed with six guard sites observed once each in a
separate replay, with matching output. No full gate credit inferred.

## Static timed task calls (VSIM-M10-QUAL-130)

Run ctest -R compiler_fork_join --output-on-failure in a configured
build. The new overlapping task test failed on AU at the task delays
and delayed fork child block. With eeea16c the fork_join.cmake script
passed including recursive and parameterized negative cases and the
seed 2238 barriers. Moving the last branch deadline from tick 8000 to
7100 in an isolated header caused the trace oracle to reject join 7
instead of 8. Clang 19 O0 llvm-cov-19 for this group measured
cpp_codegen.cpp at 22.10% lines and 13.97% branches. StrictDoc export
passed. Frontend fuzz scope is recorded in M10-qualification.md.

Replay the 72 IDs in timed-tasks.json via v5.050 --velosim -j 2.
Backend alone added t_timing_fork_taskcall and t_timing_finish3.
Macro delay preservation added t_timing_delay_callstack. Four passes
including retained t_stream5, 68 generation failures. Twelve stop
guards observed across all three gains with matching transcripts.
The detached task at tick 1000 never printed after finish and final
at 123. Expansion rejects recursion, nesting beyond 128 and more than
4096 expansions per startup process. This is static scheduling without
activation storage, not a general runtime task frame.

## One-shot local storage (VSIM-M10-QUAL-131)

On AV the new child_delays.cmake trace failed generation on the
local delay and two edge waits. The instrumented Clang 19 backend
with eeea16c passed child_delays, relative_wait, conditional_wait
and fork_join. Reproduce with ctest --output-on-failure -R
'compiler_(child_delays|relative_wait|conditional_wait|fork_join)'.
Seed 719 verifies 24 concurrent sibling scopes. A stack map across
a delay remains rejected. Duplicating the generated automatic
initializer changed the call count from one to two and the trace
oracle rejected it. No new fuzz campaign. StrictDoc HTML export passed.

llvm-cov-19 for the final child_delays script measured cpp_codegen.cpp
27.48% lines and 17.59% branches. persistent_startup_block reached
9/9 lines and 11/14 branches. emit_scalar_init reached 13/19 and 5/12.
The 72-driver v5.050 --velosim -j 2 cohort in startup-locals.json
retained four successes and gained t_interface_typedef with 67
generation failures. Separate replay matched output and observed
both width and data checks in the 10-bit and 20-bit instances.

## Indexed sequences (VSIM-M10-QUAL-132)

AW rejected indexed.sv. Reproduce via ctest -R nested_sequences
--output-on-failure. Clang 19 instrumented backend and frontend
0d37e85 passed nested_sequences.cmake including two bounded queue
negatives and seed 519 (78 writes over 12 ragged rows). Disabling
inner append in a disposable generated header caused $stop at line
31 before adding the seeded sweep. llvm-cov-19 measured cpp_codegen.cpp
28.95% lines and 18.96% branches in the final script. StrictDoc HTML
export passed. Frontend fuzz scope is recorded in M10-qualification.md.

Select AW vlt_compile.log files matching unresolved method or nested
sequence. The 71 IDs in queue-rows.json ran with --velosim -j 2.
70 generation failures remain. t_queue reached line 35 after resolving
rows, exposing copy-out checked against a fixed depth of zero. Using
live size and supporting append exposed incorrect $increment at line
54. The string sequence formatter had also fallen through to scalar
zero at line 164. After corrections the original driver succeeded.
All 101 generated guard sites executed once in a separate replay with
matching output. A generated site count does not prove source coverage.

## VSIM-M10-QUAL-133 • fixed and associative queue rows

Pair with dbfcb01. In Ubuntu clang++-19 instrumented O0 outer199 run
cmake -DCC_MODEL="$PWD/velosim_cc" -DOUT="$PWD/fork" -DEXT= -P
"$src/tests/native/nested_sequences.cmake" with LLVM_PROFILE_FILE set
to check-%p.profraw. Positive and rejection cases passed including
missing keys, signed keys, side effects, bounds, truncation, and map
display. llvm-cov-19 cpp_codegen.cpp 30.77% lines and 20.35% branches.
In a separate generated outer model replace _row->push_front with
_row->push_back, rebuild Vt__main.cpp with clang++-19 -std=c++20
-O0 -pthread. Mutant stopped at outer.sv line 12, exit 1.
StrictDoc HTML export passed. Two-state only. Indexed scalar stores
in these outer domains and bounded rows remain unsupported.

Repeat the 71-driver selection above with the IDs in outer-queues.json
and python3 -u velosim_driver.py --velosim -j 2 followed by the t/*.py
paths. Compare against AX. Two successes, 68 generation failures and
one driver failure (t_select_bound4 missing statistics). t_queue_array
gained, t_queue retained. Separate velosim_reach.py replay in outer199run
observed all nine generated guards with identical output. No additional
full gate or semantic qualification credit.

## VSIM-M10-QUAL-134 • shape202

Use frontend 07b454c. Prior build198 rejected the class field and
dynamic allocation in scope.sv. The first backend prototype still
failed on singleton assignments with dbfcb01. Ubuntu clang++-19 O0
instrumented shape202 passed nested_sequences.cmake, including 32
same-seed draws (2238), frozen rejection, cross-instance indexing,
negative and descending bounds and rejection of opaque inner constraints.
Compile the generated scope model after replacing _next_f_data = f_data
with _next_f_data.clear() using clang++-19 -O0 -std=c++20 -pthread
Vt__main.cpp -o altered. The separate probe stopped on line 23 (exit 1).
StrictDoc export passed. See shape-owners.json for llvm-cov-19 on the
scope probe and CMake script, source hashes and driver outcomes.

Select AX vlt_compile.log files matching the extended regular expression
`nested sequence|class randomization|unresolved method size|array pattern|sequence comparison`.
Use the recorded 70 IDs with python3 -u velosim_driver.py --velosim -j 1
and their original t/*.py paths. 3 successes, 67 generation failures.
Separate velosim_reach.py replay on each success matched output.
t_queue_array was already observed in outer199run. The two additional
successes are focused results only. No semantic qualification credit.

## VSIM-M10-QUAL-135 • structural grouping

Run from a verified repository root in Ubuntu with .NET 10 and the
compiler built with the paired frontend. Use a trusted copy of a
completed adapter workspace and its original reconciled ledger.
Keep the staged source tree identical, including generated inputs.

```bash
set -eu
test -d tools/M10Qualification/tool
test -d "$stage/test_regress"
test -f "$stage/drivers.jsonl"
test -x "$compiler"
test -d "$scratch"
test ! -e "$scratch/observations"
dotnet build tools/M10Qualification/tool -c Release
dotnet tools/M10Qualification/tool/bin/Release/net10.0/Qualification.dll \
  lowering "$stage/drivers.jsonl" "$stage/test_regress" \
  "$compiler" "$scratch/observations"
```

profiles.jsonl retains each original verdict and separate observed
commands. groups.json counts unique drivers per feature and gives
up to three examples per outcome. The tool uses 300 seconds per
generation. It does not run generated executables. Use original
driver runs for all verdicts. Compare output hashes before inferring
that an observation represents the original compiler.

The AX observation in prof205 linked the new instrumented main.o to
build195 Release libvelosim_compiler.a and vfe_cpp_build/libvfe_cpp.a
(b3259d6 and frontend 0d37e85). Replay of 2,031 generation events
on 2,030 drivers gave zero exit status changes. Compare each successful
event's original argv[8]/Vt.h to replay Command[8]/Vt.h with SHA-256.
All 1,410 were identical. A second profile run using the joint grouping
code reproduced every driver ID, feature count and verdict. The bounded
lowering-ax.json omits most unrelated syntax categories. Ten unreadable
input invocations and 208 drivers without a generation event remain
separate. Parse succeeded for 1,991 IDs, 29 reported parse errors and
1,881 reached an elaborated graph. Stages count distinct drivers.

### Verification

In Ubuntu clang++-19 O0 instrumented nested_sequences.cmake passed
with 3b0e37a. A separate module with j=77 stopped at line 7 on
07b454c. The same executable test passed after binding both indices.
The expanded case checks three live visits, untouched j, ordered
fixed cells and the class result 135. Disabling row lengths in a
generated copy stopped at iterator.sv line 22. The paired original
21-driver runs iter204old and iter204run used --velosim -j 1 with the
IDs in iterator-owners.json. Both gave seven successes and fourteen
failures. t_constraint_dyn_queue_basic lost the unresolved j symptom
but still rejects the random field shape.

llvm-cov-19 using the augmented 440b05b compiler and 3b0e37a frontend
with the first AX ledger replay and directed tests measured main.cpp
77.78% lines and 55.67% branches, lowering_profile.hpp 100% and 83.33%.
.NET SDK 10.0.402 dotnet test tests -c Release --collect:"XPlat Code Coverage"
passed 64/64 in a staged M10Qualification directory. Coverlet reported
Lowering 95.23% lines and 98% branches, Groups 90.9% and 92.85%,
Run 65.3% and 47.82%. The live replays ran outside Coverlet. Native
AOT was not measured. See frontend M10-qualification.md for 169/169
and the array fuzz campaign. C# and Rust frontend issues 50 and 51
remain open.

Stryker.NET 5.2 started on a separate Windows copy of Lowering.cs
with the 63-test revision before joint grouping. This is partial
scope. No score for the final revision is claimed.

### Mutation follow-up

The Windows Stryker run used one worker, the repository configuration
with its mutate filter changed to **/Lowering.cs and the earlier
63-test snapshot. 88 killed, 21 survived, 33 uncovered, 2 compile
errors and 8 ignored on that file. Score 61.97%. Survivors exposed
missing assertions on a one-count feature, conflicting stage evidence,
exact argument preservation, example selection and the qualified flag.
Added checks for those behaviors. The post-change Ubuntu .NET run
passed 64/64. Coverlet Lowering 100% lines and branches, Groups 90.9%
and 92.85%, Run 65.3% and 47.82%. Live process paths still need
stronger unit coverage. No post-change mutation score is claimed.

## VSIM-M10-QUAL-136 • sized scalar constraints

The 3b0e37a frontend rejected both sized calls at lines 73 and 83 in
t_randomize_prepost_with_baseref. Pair the new backend with 2fcafb7.
Ubuntu clang++-19 instrumented O0 typed208 passed sized_constraints.cmake
using cmake -DCC_MODEL="$PWD/velosim_cc" -DOUT="$PWD/fork" -DEXT= -P
"$src/tests/native/sized_constraints.cmake". Checks cover 16 frozen
field patterns times six relations, a 32-bit unsigned endpoint, signed
extension, literal truncation, unsatisfiable intersection, dynamic hooks
and 128 seeded draws across two disjoint ranges. In an isolated generated
copy change (-1LL, -1LL)(_rng) to (0LL, 0LL)(_rng) and rebuild with
clang++-19 -std=c++20 -O0 -pthread Vt__main.cpp -o altered. It stopped
at sized.sv line 19 (exit 1). StrictDoc export passed.

The 41 IDs in sized-constraints.json comprise the 33 AX logs containing
VFE_UNSUPPORTED_INLINE_CONSTRAINT plus eight passing object controls.
Run python3 -u velosim_driver.py --velosim -j 1 with those t/*.py paths.
9 successes and 32 generation failures. No lost control successes.
Separate velosim_reach.py replay of t_randomize_prepost_with_baseref
matched output and executed all 15 generated guard sites. No additional
full-gate credit. llvm-cov-19 over the probe, directed test and drivers
reported 63.44% lines and 44.20% branches for cpp_codegen_random.inc,
25.03% and 13.84% for cpp_codegen_sequence_random.inc.

## VSIM-M10-QUAL-137 / WaveForge

See [capture and comparison instructions](waveforge.md) and
[measured evidence](../verification/m10/waveforge.json). Eight Release
CTests passed. Both generated hosts passed WaveForge's original 11-event
consumer test. The new 13-event four-state example agreed with Icarus.
The consumer rejected 32 damaged metadata captures. An unknown-to-pass
mutant exposed precision loss in CMake numeric comparison. Exact decimal
word comparison detected it on rerun. No additional compatibility-gate
passes are claimed.

## VSIM-M10-QUAL-138 / Verilator to WaveForge

The [compatibility check](waveforge.md#verify-the-same-macros-with-verilator)
compares decoded events with the two-state run and checks four-state
behavior separately. Both Verilator versions passed 13 event comparisons
and WaveForge's original 11-event test. See the [evidence](../verification/m10/waveforge-verilator.json)
for the 5.050 checkpoint batch, coverage scope and negative controls.
The change affects instrumentation only and carries zero driver credit.

## VSIM-M10-QUAL-139 / scalar enum randomization

On frontend 2fcafb7, t_randomize_prepost.v:85 stopped at inline lowering.
Without the inline call a reduced inherited enum probe still failed with
unsupported field r. Updating only the elaborator exposed the same backend
failure. A shadow probe then found a wrong draw of 1 for an outer A when
the receiver declared localparam int A=2. The compiler now rejects that
binding. The native enum test covers six rejection cases, a contradiction,
frozen values, mixed signed and unsigned fields, and 128 seeded draws.
Changing the generated singleton draw from -7 to 20 triggered line 31.
The first implementation also admitted 0 and 2 as active indices for a
two-bit enum with only 1 and 3 declared. The selection regression stopped
at line 21. After sharing the enum domain across both samplers it passed
64 draws, readback and a frozen default-zero check.

[Focused evidence](../verification/m10/enum-constraints.json) pairs
frontend a5c2365 with backend source hashes. Both StrictDoc exports passed.
With a prepared build, run CTest with -R '^compiler_(enum|sized)_constraints$'.
For driver replay use separate fresh copies of the pinned v5.050 adapter
and the ordered IDs in each group. Verify driver hashes before comparing.
Record full vlt_compile.log diagnostics since the driver error may include
only the first of several. Guard reach is a separate diagnostic replay.
No focused results are added to the 2,238-driver gate.

## VSIM-M10-QUAL-140 / explicit caller inputs

[Measured results](../verification/m10/caller-constraints.json) pair
8074347 with the source hashes. Both StrictDoc exports passed. The
upstream test failed twice at elaboration on build214 and at the same
two sites with the new frontend linked to the old generator. With both
changes each generated check ran 20 times. Verilator 5.050 with Z3 4.8.12
also completed the unchanged SV source. Only the VeloSim guard sites
were instrumented.

Run CTest with -R '^compiler_(caller|enum|sized)_constraints$' after a
paired build. The caller test exhausts 256 byte inputs against inherited
bounds 3 through 200, checks signed captures, disabled fields and
conflicting pins, then checks a valid solve on the same object. Four
invalid calls must fail with a location and no generated header.
Replacing the captured x candidate with zero triggered line 28.
For driver replay select the 41 IDs in enum-constraints.json groups[0].
Use a fresh v5.050 adapter with --velosim -j 1 and compare all ID hashes.
Keep the separate reach replay and reference run outside the gate.

## VSIM-M10-QUAL-141 and 142, December 15 UTC

Pair the compiler with frontend 02f4422. See
[scope evidence](../verification/m10/scope-constraints.json) for hashes,
commands, all 41 outcomes, reference runs and guard counters. Run CTest
with `-R 'compiler_(scope_constraints|caller_constraints|enum_constraints|sized_constraints|countbits_four|waveforge)|four_state_truth_table'`
on a configured build. For focused driver replay use the IDs in
enum-constraints.json groups[0].drivers with the v5.050 adapter.

All 11 controls survived and five more simulations succeeded. The five
also reached finish under Verilator 5.050 with Z3 4.8.12. Verilator
reported UNSATCONSTR on lines 15 and 21 of t_randomize_inside_cond.
The VeloSim counters show both expected paths ran once. Five multiline
queue conditions needed direct line inspection. Unmatched automatic
counts remain null. No claim of matching RNG streams or diagnostics.

The directed test killed two generated-model mutations, missing queue
publication and success for an empty set. An unsupported four-state call
previously exited 0 with x still zero despite requiring x equal to two.
It now fails generation with a location and no header. Coverage on the
new emitter was 93.75% lines and 63.44% branches across 76 profiles.
These are focused observations only.

## VSIM-M10-QUAL-143, December 15 UTC

[Selected draws](../verification/m10/selected-constraints.json) use frontend
52321fd. Reuse the 41 IDs and adapter from QUAL-141. The new success
t_constraint_inside_typedef_array matched the instrumented replay. Each
of eight guards ran 20 times. The unchanged Verilator 5.050 sources
for this case and two remaining drivers reached finish under Verilator.
The directed mutation replaced a selected index with zero. A neighboring
sentinel caught it. The portable graph tests and coverage for each port
are recorded in frontend M10-qualification.md. Only C++ simulated.

## VSIM-M10-QUAL-144, December 15 UTC

[Member selection evidence](../verification/m10/member-constraints.json)
uses frontend aa8af25. Run compiler_scope_constraints and
compiler_indexed_updates. Replay the same 41 IDs as QUAL-143.
t_randomize_arraysel_membersel had eleven result guards and eleven
multiline call checks, each reached five times. The generated-model
mutations deliberately accepted invalid columns or unsatisfied object
predicates. Both stopped. A separate six-coordinate lexical array probe
matched Icarus 12.0. Icarus rejected the constrained grid syntax.
Verilator 5.050 reached finish on the unchanged upstream example.

## VSIM-M10-QUAL-145, December 15 UTC

[Joint scope evidence](../verification/m10/joint-constraints.json)
pairs this change with frontend a7fbbe7. Reuse the QUAL-141 inventory
and adapter, two workers, then velosim_reach.py on the gain. All 41
driver hashes matched QUAL-144. 19 simulated and 22 failed generation.
All six result guards and five multiline entries ran once with matching
output. Verilator 5.050 also reached finish on t_std_randomize_with.
No focused or replay result adds full-gate credit.

Run ctest --test-dir "$build" -R compiler_scope_constraints --output-on-failure
after checking the paired build directory exists. joint.sv enumerates
witnesses for 42 domains and compares 336 solver outcomes. Repeat
the test with address-equality edges removed from the generated header,
then separately omit the second destination store. Rebuild each Vt__main.cpp
with clang++-19 -std=c++20 -O0 -pthread and the original include directory.
The mutants stopped at lines 29 and 22. See the JSON for coverage by
file and frontend M10-qualification.md for graph tests. Both StrictDoc
documents exported with 0.33.1.

## VSIM-M10-QUAL-146, December 15 UTC

[Guarded scope evidence](../verification/m10/guarded-constraints.json)
uses the QUAL-141 driver group. 20 simulated and 21 failed generation.
All 41 hashes matched QUAL-145. For t_std_randomize_static_member the
automatic replay count of 21 at line 175 refers to method entries.
Use llvm-cov-19 show ./probe -instr-profile=run.profdata --show-branches=count
in its replay directory after checking it exists. Line 185 records 40 true
and 2 false. All 42 calls published. The 20 result checks passed.
Verilator 5.050 with Z3 4.8.12 reached finish on the same upstream source
using --binary --timing -j 1 --top-module t and an isolated --Mdir.

Run the QUAL-145 CTest command. The guard fixture executes 128 calls
via two queue entries, 392 scalar calls with independent enumeration,
and signed wrap at INT_MIN. Repeat the QUAL-145 mutation procedure on
guard/Vt.h. Changing the static condition from >1 to >-1 stops at line
18. Removing rank expansion for the excluded value 1 stops at line 50.
Both StrictDoc exports passed. See the frontend qualification document
for packed reload checks and scoped coverage.

## VSIM-M10-QUAL-147, December 15 UTC

[Selection replay](../verification/m10/selection-replay.json) supersedes
automatic guard counts for the four focused gains only. Preserve prior
raw results. All 43 stop-site conditions were observed and all four
output hashes matched. The indexed static case now measures 42 calls
at line 183 instead of 21 method entries at 175. LLVM branch counts
confirm 40 active and two inactive calls. This diagnostic recognizes
the current emitter shape, cannot establish predicate correctness and
does not award credit.

From a verified clean v5.050 test_regress directory with the VeloSim
adapter and qualification scripts installed, run coverage run --branch
-m unittest velosim_contracts. In the completed QUAL-146 campaign's
test_regress directory run coverage run --append --branch with the
same absolute COVERAGE_FILE and path to that velosim_reach.py, a fresh
external output directory and a file containing the four replay IDs,
one per line. Use coverage json for velosim_reach.py. The isolated
Coverage.py 7.18.0 environment also needs the driver dependencies.
An initial unpopulated directory lacked driver fixtures and the venv
needed Ubuntu's distro module. With both restored 25/25 tests passed.
Line coverage was 101/108 and branches 48/54. Seed 2238 exercises
100 multiline layouts and 100 malformed endings. Both mutants failed
the new test, one selecting the closing line and one terminating at
an inner lambda. StrictDoc 0.33.1 export succeeded.

## VSIM-M10-QUAL-148, December 15 UTC

[Object probes](../verification/m10/object-paths.json) are independent
directed tests, outside the 2238. For each define in the report,
use a verified copy of object-paths.sv in an isolated scratch directory.
With the working and parent directories checked, give each build a
fresh Mdir and check the build status before running its Vt under a
60 second timeout. Require exit 0 and the line object path checked.

    velosim_cc --binary --top t --verilator-compat --Mdir sim-CASE +define+CASE object-paths.sv
    verilator --binary --timing -j 1 --top-module t --Mdir ref-CASE +define+CASE object-paths.sv

The initial probe used logical negation of a 32-bit randomize result.
Verilator rejected that version with WIDTHTRUNC. The checked-in probes
compare the result to zero explicitly. Both tools reran the same
corrected source without diagnostic suppression. Verilator passed 7/7,
VeloSim 2/7. For successful VeloSim cases, rebuild Vt__main.cpp with
clang++-19 -std=c++20 -O0 -pthread -fprofile-instr-generate -fcoverage-mapping,
compare stdout and use llvm-profdata-19 merge and llvm-cov-19 report
on Vt.h. Both guard pairs ran eight times. Mutating the lower-bound
oracle to reject every nonnegative child and requiring 12 instead of 11
both stopped. Omitting the case also exited 1. Fixed directed probes
only. No random distribution or solver completeness claim.

## VSIM-M10-QUAL-149 and BD, December 15 UTC

[BD comparison](../verification/m10/gate-bd.json) and
[six instrumented gains](../verification/m10/gate-bd-replay.json).
Use the QUAL-147 commands with the six changed IDs and BD test_regress.
The queue test's failure message contains a repeated invocation that
must not remove its enclosing guard from the stack. Before correction
the reduced diagnostic test reported no enclosing guard. Disabling
the diagnostic handling in a scratch copy reproduced the failure.
After correction coverage 7.18.0 reported 105/112 lines and 52/58
branches on velosim_reach.py across 26 passing contract tests and the
six instrumented replays. Seed 2238. All 34 stop guards had positive
counts and the replay outputs matched. Replaying the four QUAL-147
drivers also reproduced their earlier JSONL byte-for-byte. No driver
or qualification credit for these replays. StrictDoc 0.33.1 exported
both documents.

## VSIM-M10-QUAL-150, December 15 UTC

[Receiver evidence](../verification/m10/receiver-inputs.json).
Repeat QUAL-148 on the same seven defines. Run compiler_caller_constraints
on a paired build. For the paths.sv fixture, Verilator 5.050 --binary
--timing -j 1 --top-module t and Z3 4.8.12 reached finish including
expected unsatisfiable cases. During fixture development an inverted
final success check was corrected, and integer status checks made
explicit after Verilator width warnings. No diagnostic suppression.
The permanent fixture uses 45 different caller and receiver values,
a sentinel sibling and two frozen draws. Two isolated generated-header
mutations replaced the caller with receiver state or replaced receiver
state with zero. The fixture caught them at lines 22 and 27. Run the
QUAL-145 mutation procedure on paths/Vt.h. StrictDoc 0.33.1 exported
both requirements documents.

## QUAL-151, one independent rand child

See [active-child.json](../verification/m10/active-child.json). With the
QUAL-150 frontend run `ctest --test-dir build -R compiler_caller_constraints --output-on-failure`
from a checkout containing the paired build, or in an isolated test directory
run `cmake -DCC_MODEL="$PWD/velosim_cc" -DOUT="$PWD" -P caller_constraints.cmake`
using the copied native test. The latter succeeded. Run the recorded
Verilator command from its generated leaf.sv directory. Verilator 5.050
stopped at line 33. A diagnostic variant showed enabled x still 55 after
successful inline parent selection. We require x==17 as written.
Removing the child call and moving the parent write above the child
call in separate generated headers were both caught. LLVM 19 measured
70.37% lines and 51.52% branches of cpp_codegen_random.inc, 25.07% and
15.02% of cpp_codegen_sequence_random.inc in the focused generator run.
No new frontend changes or independent four-state result.

## QUAL-152, candidate-dependent member predicates

[guarded-members.json](../verification/m10/guarded-members.json) pairs
the tested sources with frontend 56698d6. Replay the QUAL-151 native
test using the same CMake invocation. Run the recorded Verilator 5.050
command from the generated guarded.sv directory. The initial reference
fixture triggered width warnings. Explicit rand_mode bits, comparisons
and integer truth values resolved them. Both tools passed the corrected
fixture, including the expected unsatisfiable outcomes. The oracle checks
3 selectors × 5 old values × 6 requests × 4 mode combinations, both
arms over 128 more draws, and two state guards. Five negative builds
rejected invalid or unsupported inputs. Generated header mutations that
used the previous selector, substituted receiver input and always pinned
the target stopped at lines 25, 30 and 25 respectively.

The original 41 Python drivers were replayed with the previous adapter
and two workers. For the gain use velosim_reach.py from test_regress
with a fresh external destination and an ID file containing
t_randomize_member_select. From its probe directory, use
`llvm-cov-19 show probe -instr-profile=run.profdata -show-branches=count`.
The receiver and caller pin expressions were selected 33/120 and 40/120
times. The six diagnostic guards each executed 120 times. Output matched.
Focused compiler coverage of cpp_codegen_random.inc reached 72.56% lines
and 53.09% branches. The paired frontend log records separate coverage.

## QUAL-153, BE full regression

[BE ledger](../verification/m10/gate-be.json) and [replay](../verification/m10/gate-be-replay.json)
record 2,238 matched IDs and source hashes. The BD current record equals
the BE baseline. The pinned v5.050 driver run took 49m28s, with zero
retry credit. Framework successes include 1,034 simulations and 58
without simulation. Of the simulated successes, 36 used golden output,
three had negative contracts and 995 had other contracts. The remaining
1,145 failures and one skip remain in the denominator. None was promoted
to semantic qualification. Infrastructure and flakiness counts remain
unknown. Use the QUAL-152 reach invocation on the two changed IDs
with the BE test_regress directory. All eight and 22 guards respectively
ran 20 and five times each. Both output digests matched.

## QUAL-154, method caller inputs

See [caller-fields.json](../verification/m10/caller-fields.json).
Repeat the QUAL-151 CMake command with the updated caller_constraints
test. Run the reference command in the generated fields.sv directory.
Both tools passed 36 request values on separate callers, receiver
shadowing, conditional draws and two frozen checks. The previous
compiler failed at lines 13 and 19. Four new rejection checks passed.
Substituting zero for the caller input and using the caller's value
for the receiver in generated code stopped at lines 36 and 37.
LLVM 19 measured 73.23% lines and 53.71% branches of cpp_codegen_random.inc
in the focused generator run. Both original driver guards ran once
and replay output matched. Run this from the checkout with CC_MODEL
set to the compiler path and run set to a fresh existing directory
on a Linux filesystem. The byte actions compare both objects against
an independent integer state machine. Observed fuzz length limit was
32 bytes at 8192 executions.

```sh
test -d tests/native && test -d "$run" && test -x "$CC_MODEL" || exit 1
test ! -e "$run/clock" && test ! -e "$run/seeds" || exit 1
"$CC_MODEL" --cc --verilator-compat --top t --Mdir "$run/clock" tests/native/caller_field_clock.sv || exit 1
test -d "$run/clock" || exit 1
clang++-19 -std=c++20 -O1 -pthread -I"$run/clock" -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all tests/native/caller_field_fuzz.cpp -o "$run/fuzz" || exit 1
mkdir "$run/seeds" && test -d "$run/seeds" || exit 1
echo 001f0000000100000000021f0000000301000000 | xxd -r -p > "$run/seeds/modes"
echo 04ffffffff071100000001ffffffff | xxd -r -p > "$run/seeds/own"
timeout 480 "$run/fuzz" -seed=2238 -runs=8192 -max_len=160 -rss_limit_mb=0 "$run/seeds"
```

## QUAL-155, arrays and queues of handles

[Evidence](../verification/m10/handle-foreach.json) pairs the new compiler
with frontend 7ca4e82. In the existing test directory containing copies of
handle_constraints.cmake, handle_foreach.sv, handle_transaction.sv and
velosim_cc run `cmake -DCC_MODEL="$PWD/velosim_cc" -DOUT="$PWD/cases" -P handle_constraints.cmake`.
Four model runs and six rejection tests passed. The new CTest is
compiler_handle_constraints. Mutating the generated header to visit
duplicate handles again stopped at line 61, and binding the proposed
val directly to live storage stopped at line 46. Compiler coverage in
the focused work measured 38.62% lines / 26.86% branches in cpp_codegen.cpp,
74.09% / 53.93% in cpp_codegen_random.inc and 25.07% / 15.50% in
cpp_codegen_sequence_random.inc. See the paired frontend log for
three separate writer scopes and token fuzzing.

From a prepared native fixture directory use
`verilator --binary --timing -j 1 --top-module t --Mdir ref handle_foreach.sv`
and run the resulting Vt. Repeat with distinct fresh model directories
for no define, +define+DIRECT and +define+DRAW, each with and without
+define+QUEUE. The separate six-way run used the same source with LF
endings and the generator before deterministic check ordering. All
six passed both tools. The final native run combined DIRECT and DRAW.
For handle_transaction.sv omit STREAM_CHECK on Verilator. The reference
run used lines through the repeated draw followed by the final display
and finish, before adding the conditional stream check. On both container
types Verilator 5.050 returned failure but modified the parent and first
element. A display inserted after the failed call exposed stamp=42 and
a.val=37. Require the original values 71 and 7. No reference waiver.

## QUAL-156, selected child differential

[Results and commands](../verification/m10/selected-handles.json) pair
with [the fixture](../verification/m10/selected-handles.sv). Copy the
fixture as isolate.sv into a fresh Linux directory with LF endings.
Use the recorded commands with each CASE and a fresh MODEL directory,
then execute the model on successful compilation. Use +define+DISTINCT
and/or +define+MOVABLE only with SIMPLE_CHILD for the reference controls.
All six primary cases ran against both compilers. PARENT_ONLY passed
both. The other five were rejected during VeloSim elaboration. All five
reported successful draws in Verilator while the frozen sibling changed
from 4 to 133. SIMPLE_CHILD also returned 194 for a required value of
35. With three distinct objects the selected value became 35 but the
sibling tag was 9, outside its declared 1 through 7 range. Retain the
explicit checks. Random sample values themselves are observations.
The original unmodified upstream source passed Verilator with assertions
enabled. The driver is still blocked in VeloSim.

## QUAL-157 selected handles

With frontend 3ef36ab the six selected-handles.sv variants each completed
eight draws. Both generated mutants stopped. The omission produced 47
instead of 35 and the uniform predicate conflicted with a frozen sibling.
Replay the handle_constraints CTest and the selected-handles.json commands.
See selected-solves.json for coverage, hashes, original drivers and reach.
The prior pair 1ef1366 / 7ca4e82 passed Release 57/57 in 649.87 s.

## QUAL-158 and QUAL-159

BF matched all 2238 driver hashes against BE, with no retry credit. See
gate-bf.json and gate-bf-replay.json. The new simulation t_std_randomize_with
reached all 11 checks and reproduced its output. No lost simulations.

For QUAL-159 run compiler_handle_constraints. The receiver_bounds fixture
performs 32 cycles of a lower endpoint, an unsatisfiable draw and an upper
endpoint. The original three calls were rejected by f4e3b84. Making 200
exclusive or retaining the old x killed the generated mutants at lines 30
and 25. See receiver-bounds.json for the separate 41-driver comparison.

## QUAL-160 explicit activation list

Run compiler_handle_constraints with explicit_field.sv. Each of 32
iterations checks non-rand selection, an empty interval, activation
despite rand_mode(0), mode preservation, and an ordinary subsequent
draw. An external call checks the same rule. Four negative models
reject foreign comparisons, const and static fields and unsolved class
constraints before header emission. Two generated mutants, writing
the wrong field and leaking a mode override, stopped at lines 10 and
15. See explicit-field.json for hashes, coverage and guard counts.

## QUAL-161 input pin diagnostics

Run compiler_handle_constraints. input_capture.sv checks valid pins,
two different excluded inputs and disjoint declarations, including
atomicity and warning order. The standalone shadow check requires
RAND_CAPTURE_SHADOW and no emitted header. See input-capture.json
for 41 matched driver hashes, 27 successes, 13 generation failures
and one driver mismatch. The ordinary and nowarn .out files matched
byte for byte. For the nowarn custom option, compared generated headers
and the four host defines before replaying the first instrumented probe
with +verilator+wno+unsatconstr+1. Line 388 ran once in both variants.
The failure branch at 399 was not taken. No retry or full gate credit.

## QUAL-162 protection options

Run velosim_contracts in a prepared upstream tree with the driver and
its dependencies. The original adapter failed 30 negative subcases.
All 27 tests now pass. Removing --protect-ids detection killed the
mutant. Coverage.py measured 144/153 lines and 72/76 branches in the
adapter. The fresh 41-driver comparison retained all 27 successes.
The protected request now produces no compilation events. This makes
the unsupported option explicit. See protection-adapter.json.

## QUAL-163 strict field order

Run compiler_handle_constraints and compiler_object_random. The latter
used to require rejection of the single-field activation which QUAL-160
implements. Release build251 failed this check (56/57) and build253
encountered the same failure. The updated test executes that call,
checks the value and retained mode, and rejects a soft constraint.
The interval fixture also checks three exact new diagnostics before
the unchanged completion message. Both updated cases ran successfully
in the focused script. Full Release revalidation is pending.

The new signed order fixture passed VeloSim and Verilator 5.050 with
100 endpoint pairs and 32 cycles of feasible and infeasible draws.
The tools differ on warnings for infeasible orders. See field-order.json
for commands, measured coverage, mutations and the 41-driver comparison.

## QUAL-164 changing state and specialized limits

Pair with frontend bd2da30. The previous generator rejected state_bounds.sv at cap. VeloSim and Verilator 5.050 now both passed the 15-floor feasibility sweep, 32 repeated draws for each of three specializations and the frozen conflict. Two generated model mutants using a stale floor or the wrong specialization stopped at lines 19 and 18 respectively. Run compiler_handle_constraints and see verification/m10/state-bounds.json for scope, hashes, LLVM coverage, differential flags and 41 original driver outcomes. All 23 generated guards in the new success were reached with matching output. StrictDoc 0.33.1 exported both documents.

## QUAL-165 inherited activation

Use frontend 58cce48. The original t_randomize_rand_mode_constr driver failed inline elaboration, then exposed both the inherited child restriction and misresolved queries. All 31 generated guards were reached in replay with matching output. VeloSim and Verilator 5.050 ran the same upstream design to completion, with warning differences. Verilator hit V3Scope.cpp line 88 on the separate inherited_modes.sv fixture, even after correcting my initial nonunique expected result. No reference credit for this directed fixture. VeloSim passed the corrected 14-input sweep, the mixed exclusion script case and six negative probes. Forcing the child permanently enabled or disabled stopped at lines 45 and 54. See verification/m10/inherited-modes.json for flags, hash comparison, line and branch coverage, seeded fuzz and per-driver results. Run compiler_handle_constraints, compiler_caller_constraints and compiler_object_random to repeat the native groups.

## QUAL-166 and QUAL-167 block lifetime and field lists

Frontend 58cce48. t_randomize_inline_var_ctl first rejected seven calls. After list lowering, a loop-local initializer dereferenced a handle before construction. The independent automatic_entry.sv reproduced a null at line 15 in an untaken branch. Both it and the upstream source passed in VeloSim and Verilator 5.050 after the block-entry fix. The extra field_list.sv case disagrees on a disabled nested target. Keep this open. VeloSim passed the activation, block and nested probes plus four fail-closed cases. Stale initializer and omitted child mutants stopped at lines 24 and 60 respectively. All 34 guards in the new driver success were reached with matching output. See verification/m10/field-list.json. Rerun compiler_object_random and compiler_handle_constraints.

## QUAL-168 | C# source through packed UHDM into VeloSim

Use frontend 6818a5b2a47411f8629f085fb43ee18aa4535137. Build the
Release CLI using its M10-qualification.md. The shared compiler links
the native VFE library for the graph reader. Only C# reads SystemVerilog
in this qualification path. No changes were made to either other
frontend. The C# route is opt-in for CTest and does not replace the
default source compiler or the Python driver gate.

### Run the C# integration test

On Linux or WSL, set VFE_ROOT to the frontend checkout, CLI to the
absolute Linux path of vfe-cs.dll and BUILD to a fresh native build
directory. Set DOTNET=dotnet.exe for an existing Windows .NET 11
installation under WSL. Native Linux .NET 11 can use the default.
Run in the VeloSim checkout.

```bash
set -eu
test -d tests/native && test -d native/compiler && test -d "$VFE_ROOT/cpp" || exit 2
test -d "$(dirname "$CLI")" && test -f "$CLI" || exit 2
test -d "$(dirname "$BUILD")" && test ! -e "$BUILD" || exit 2
cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=clang++-19 -DVELOSIM_BUILD_COMPILER=ON \
  -DVELOSIM_BUILD_UHDM=OFF -DVELOSIM_VFE_CPP_DIR="$VFE_ROOT/cpp" \
  -DVELOSIM_CSHARP_CLI="$CLI" -DVELOSIM_CSHARP_DOTNET="${DOTNET:-dotnet}"
test -d "$BUILD"
cmake --build "$BUILD" --target velosim_csharp_uhdm -j 3
ctest --test-dir "$BUILD" -V -R '^compiler_csharp_packed$' --no-tests=error
```

Keep -V and -R as separate arguments. A combined -VR in a target-only
build selected all 58 entries. The C# test passed, 57 unrelated entries
failed or could not run because their executables were absent. The
correctly filtered run passed 1/1. This is not a full CTest result.

The directed oracle sweeps 100 pairs in [-5,4] and requires exactly
28 feasible ordered draws and 72 infeasible draws with both old values
retained. A separate bare stop must exit 1 without the following display.
A marker followed by quiescence must exit 3. Every case also exercises
refusal to overwrite an existing model. A truncated 17-byte graph was
rejected with code 6 and no output file.

### Replay a standalone upstream source

Use the file and SHA-256 in verification/m10/csharp-packed.json from
Verilator 848d926ebd4addacacd294dc84e35d9d4ae8078c. Run the managed
command on the .NET host with native paths. Under WSL, use wslpath -w
for the DLL, input and graph paths when using dotnet.exe. Input paths
are embedded in the graph and diagnostics, so output hashes are specific
to a replay location. Set SOURCE to an unmodified .v file, CASE to a new
directory and BUILD to the completed build above.

```bash
set -eu
test -d "$BUILD/bin" && test -d native/compiler && test -d tests/native || exit 2
test -d "$(dirname "$CLI")" && test -d "$(dirname "$SOURCE")" || exit 2
test -d "$(dirname "$CASE")" && test ! -e "$CASE" || exit 2
mkdir "$CASE"
test -d "$CASE"
managed_path() {
  case "${DOTNET:-dotnet}" in
    *.exe) wslpath -w "$1" ;;
    *) printf '%s\n' "$1" ;;
  esac
}
timeout 180 "${DOTNET:-dotnet}" "$(managed_path "$CLI")" --no-skip-identical \
  --uhdm "$(managed_path "$CASE/input.uhdm")" "$(managed_path "$SOURCE")"
timeout 180 "$BUILD/bin/velosim_csharp_uhdm" "$CASE/input.uhdm" "$CASE/Vt.h"
clang++-19 -std=c++20 -O3 -fvectorize -fslp-vectorize -pthread \
  -I"$CASE" -Inative/compiler tests/native/csharp_host.cpp -o "$CASE/Vt"
timeout 120 "$CASE/Vt" >"$CASE/out" 2>&1
grep -F '*-* All Finished *-*' "$CASE/out"
clang++-19 -std=c++20 -O1 -fprofile-instr-generate -fcoverage-mapping -pthread \
  -I"$CASE" -Inative/compiler tests/native/csharp_host.cpp -o "$CASE/traced"
LLVM_PROFILE_FILE="$CASE/t.profraw" timeout 120 "$CASE/traced" >"$CASE/t.out" 2>&1
cmp "$CASE/out" "$CASE/t.out"
llvm-profdata-19 merge -sparse "$CASE/t.profraw" -o "$CASE/t.dat"
llvm-cov-19 show "$CASE/traced" -instr-profile="$CASE/t.dat" "$CASE/Vt.h" >"$CASE/show"
awk -F'|' '/ if \(/ {n=$2} /Verilog .stop/ {g++;if(n+0>0) h++;t+=n} END {print g,h,t}' "$CASE/show"
```

The last three counts describe generated stop sites, nearest preceding
conditional lines executed, and their total visits. This is a local
control-flow check for these fixtures. It cannot discover a missing
guard by itself or establish the full original driver contract. Inspect
source checks, preserved calls and expected output separately. In the
filtered test, changing the first generated x commit to zero triggered
the original range failure at line 84 with exit 1.

The C# CsCheck property detected an inverted caller filter in an
isolated copy. PCG stream 1, seed 266005, 256 cases, one worker, nine
shrinks and replay seed dtXveqGbjIm1 gave (1, 2, False). Stryker.NET
5.2.0 ran separately with the ClassConstraintTests filter and
`--mutate '**/UhdmElaborator.Classes.cs{411..412}'`. It classified 4,598
mutants as compile errors and filtered 15,864. None executed and no
Stryker score is available. Neither manual mutation counts as a
Stryker result. Coverlet and LLVM scope and values are in
verification/m10/csharp-packed.json.

## QUAL-169 | Instance identity for local:: equality

Use the QUAL-168 C# build and separate -V -R CTest arguments with
frontend 39bd23e. The same compiler_csharp_packed test now includes
csharp_caller.sv. Release verified the four expected outcomes in 24 s.
The input has two distinct instances sharing a base field declaration.
Twelve iterations compare a moving caller value to fixed receiver state
and a caller-only property. An infeasible final draw must preserve the
previous solution. Removing the first local:: in a temporary copy
triggered the line 23 stop. A static-method mutation made the writer
reject explicit captures and the native reader independently rejected
the earlier packed static graph.

To replay the extra coverage, substitute tests/native/csharp_caller.sv
as SOURCE in the QUAL-168 standalone commands and match CALLER_OK
instead of the upstream completion marker. The eight generated condition
lines executed 74 times in total. Slang 12.2.0+1130e4d42 accepted the
original fixture with zero warnings and errors. That is a semantic
front-end comparison only. To reproduce the mutation without editing the
fixture, remove the qualifier from the RHS at line 22 of a scratch copy.
Require exit 1 at the next line. Use separate fresh output directories.

The 18-source-ID replay compared the 11 accepted graphs to QUAL-168
byte for byte. Regenerating all nine distinct models also produced
byte-identical headers. These comparisons provide no new simulation or
Python driver credit. See csharp-caller.json for exact scope and limits.

## QUAL-170 | Joint signed constraints over nested objects

Run QUAL-168 with the new graph probe. The CTest now also compiles
csharp_graph_oracle.cpp against the emitted Vt.h. It enumerates 343
triples for each of 4,096 seeded graphs (inputs 271001, draws 271002),
checking feasibility, candidate legality and preservation after failure.
1,193 feasible and 2,903 infeasible matched. Reversing the strict edge
postcondition in an isolated generated header failed trial 21. This
finite oracle checks the supported integer algebra, not distribution
quality or full SystemVerilog compliance.

### C# through the original Python drivers

In a fresh Linux extraction of the pinned Verilator git archive,
set VS to the absolute VeloSim checkout, SUITE to the extraction root,
BUILD and CLI as in QUAL-168. Use dotnet.exe under WSL. Ensure z3
and jq are on PATH. This uses the existing driver adapter. It accepts
self-contained inputs with the pinned input.vc defaults, passes include
and macro arguments and uses the original host. Library autoload,
custom flags, timing-check semantics and compilation goldens are
outside this diagnostic route. It gives no full-gate qualification.

```bash
set -eu
test -d "$VS/tools/M10Qualification" && test -d "$VS/native/compiler" || exit 2
test -d "$BUILD/bin" && test -d "$(dirname "$CLI")" || exit 2
test -d "$SUITE/test_regress/t" && test ! -e "$SUITE/test_regress/obj_velosim" || exit 2
cd "$SUITE/test_regress"
cp "$VS/tools/M10Qualification"/{velosim_backend.py,upstream_host.cpp} .
python3 velosim_backend.py
export VELOSIM_CSHARP_DOTNET="${DOTNET:-dotnet}" VELOSIM_CSHARP_CLI="$CLI"
export VELOSIM_CSHARP_READER="$BUILD/bin/velosim_csharp_uhdm"
export VELOSIM_CSHARP_RUNTIME="$VS/native/compiler"
timeout -k 10 3600 python3 -u velosim_driver.py --velosim -j 2 \
  t/t_constraint_global_nested_member.py t/t_constraint_global_random.py
```

Both drivers passed. All four stages returned zero for each driver.
Independent instrumented standalone runs reached all 19 generated
stop guards. Changing all class methods to virtual had caused a null
dereference at line 68 of the nested-member input. The generated
method now follows its declaration and inherited C++ virtuality.
Nine earlier standalone executions were repeated with identical output.

## QUAL-171 | Packed alignment and enum guards

Rebuild and run the QUAL-168 CTest and QUAL-170 driver workflow, adding t_constraint_shift_width to both nested drivers. Release passed 1/1 CTest in 30.05 s, including alignment shifts 0..15, high bits, frozen address, rollback and an inactive guard. All three upstream drivers passed in 12 s. A separate traced shift simulation visited all eight guards. Forcing _align=true in the emitted directed test failed at csharp_alignment.sv line 31, exit 1. Clang 19 instrumented reader replay on the two alignment sources measured 95.69% line and 57.05% branch coverage on cpp_codegen_alignment.inc. No new Stryker score. See verification/m10/csharp-alignment.json. Scope is unsigned 32..64 bit addresses, literal or small unsigned shift with all values below width, optional enum guard and independent pins. No general modulo, uniformity, four-state or full gate claim.

## QUAL-172 | Fixed array and member scope draws

Use QUAL-168 and QUAL-170 with the QUAL-171 drivers plus t_constraint_foreach_classref and t_std_randomize. Release CTest passed 1/1 in 38.11 s including wide singleton values, a descending nonzero range, iterator isolation, rollback, signed selected state and distinct caller/member values. Original Python drivers passed 5/5 in 19 s. All 13 distinct accepted sources completed standalone. A separate traced run of t_std_randomize visited all 28 generated stop guards, ten of them ten times each. Forcing the selected destination to element zero failed at csharp_tuple.sv line 28 with exit 1. Clang 19 instrumented reader coverage on fixed_scope was 89.34% lines and 58.91% branches, on scope_random 41.31% and 21.67%. See verification/m10/csharp-tuple.json. This covers one fixed dimension with same-width unsigned decimal bounds and representable upper endpoint, scalar free draws, signed-int and unsigned <=31-bit difference relations, fixed constant tuple indices and value-preserving size casts. No four-state, general SMT, distribution or full gate claim.

## QUAL-173 | Scoped predicates and queue initialization

Repeat QUAL-172 plus t_randomize_method_with_scoping. Six original drivers passed in 25 s. The release packed CTest passed 1/1 in 58.72 s including impure getter rejection at line 13 with exit 4. Regenerating the previous 13 standalone models produced identical headers. In a separate traced run all 17 inline draws and 13 stop guards were visited and the queue initialized twice. Substituting the receiver for the caller in the directed arithmetic expression failed at line 42. Clang 19 coverage over scoped_equality.inc was 100% lines and 58.14% branches for instrumented graph replay. Direct property getters are treated as projections in this compatibility subset, limited to a single return with no overriding method. No claim of general IEEE function-in-constraint semantics or four-state qualification. See verification/m10/csharp-scoped.json.

## QUAL-174 | Ordered distributions and dependent predicates

Run QUAL-173 plus t_randomize. Seven focused upstream drivers passed in 32 s, six of the seven originally failing. Release CTest passed 1/1 in 57.32 s. Thirteen prior headers reproduced identically. Tracing t_randomize recorded four ordinary calls, including both calls in the assertion, and one inline call. The directed case checks 16,384 draws at seed 275001, first-variable mass 1:1:2, flag and permutation consistency, contradictory caller pins and frozen fields. Changing aggregate weights to per-value weights failed at line 39. Clang 19 generator line/branch coverage was 95.69%/61.58% for ordered_dist before the final empty-bin guard. Scope is one ordered signed-int pair with up to 256 choices per axis, dependent bit and upper-bound predicates, one fixed int vector and complete unique group. Adjacent explicit soft cancellation only. Statistical smoke check, no general distribution or four-state claim.

## QUAL-175 | Unsigned state bounds and class emission

Use QUAL-168 and QUAL-170 with the 18 focusedDrivers IDs in verification/m10/csharp-unsigned.json. From a fresh pinned test_regress with the adapter installed and C# environment set as above, use python3 -u velosim_driver.py --velosim -j 2 with t/<id>.py for each ID in order. No filters or retries. Clang 19 Release, two-state, one simulation thread. Run ctest --test-dir build -V -R '^compiler_csharp_packed$' --no-tests=error. Passed 1/1 in 114.37 s including csharp_unsigned.sv, three live class includes, stop, quiescence and impure getter rejection. A bad prefix returned 4. Reusing a class prefix with a different output header returned 5, no new header and all seven parts and old header unchanged by SHA256.

The upstream run returned 10 in 112 s with 16 passes and two failures. All seven previous C# rejections now pass their Python drivers. Of the other eleven, t_constraint_unsat disagreed at golden line 4 (ten warnings contained absolute Windows paths) and t_constraint_unsat_protect_ids rejected unsupported identifier protection before elaboration. The nowarn golden matched, and QUAL-176 verifies flag behavior independently. All 16 unique sources elaborated. No full-gate credit.

For t_randomize_method_with both Baz fragments are compiled through Vt.h. The no-inline option disables process inlining and uses clang -fno-inline. Of 20 divisor results, 2 appeared five times, 3 seven and 5 eight. All 20 sibling draws were in [0,29]. An earlier instrumented standalone run visited 17 stop guards 93 times. The directed square-divisor check detected changing i*i<=_n to i*i<_n at line 28, exit 1. Clang line/branch coverage for cpp_codegen_unsigned_bounds.inc was 91.82%/55.79% across both probes before class splitting. Reader, split path, adapter and four-state coverage unmeasured. Two generated override warnings remain. This handles unsigned int inequalities, restricted 32-bit captures and one receiver dividend per target. General coupled arithmetic remains open.

## QUAL-176 | C# diagnostic source identity

Correction to QUAL-175 after inspecting the raw log and generated model. All ten default warnings were emitted with the expected predicates and line numbers. Converting the relative top filename to an absolute Windows UNC path broke the first comparison at line 4. SourceManager already separates physical file identity from the display name. The C# path in tools/M10Qualification/velosim_backend.py now preserves the driver's relative spelling. There is no log filtering, golden modification or change to either solver or frontend.

Repeat QUAL-175 with the updated adapter in a fresh directory and the same C# frontend and reader. First the separate three unsat drivers passed 2/3. The fresh 18-driver run passed 17 with one unsupported in 72 s, exit 10. The protected driver stopped before elaboration. Both ordinary and nowarn logs matched the upstream files byte for byte. In the prepared test_regress directory, run the same obj_velosim/t_constraint_unsat/build0/Vt binary without arguments, with +verilator+wno+unsatconstr+10 and with +verilator+wno+unsatconstr+1 followed by +verilator+wno+unsatconstr+0. Each matches t/t_constraint_unsat.out. With only +verilator+wno+unsatconstr+1 the output matches t/t_constraint_unsat_nowarn.out.

Place velosim_contracts.py beside the adapter, velosim_results.py and pinned input.vc. Run coverage run --branch --source=velosim_backend -m unittest velosim_contracts.Contracts.test_csharp_source_spelling velosim_contracts.Contracts.test_protection_requires_a_protected_backend followed by coverage report. Two tests passed. Coverage.py 7.18.0 measured 109/186 statements and 39/92 branches on the adapter for these tests only. The conditional expression is a single measured statement. Both alternatives exercised with mocked transport, relative route also live. Restoring the QUAL-175 adapter in an isolated fixture failed all 35 relative cases including 32 randomized names with seed 277001. No new frontend or generator coverage. See verification/m10/csharp-diagnostics.json.

## QUAL-177 | Module-local classes and weighted distributions

Use the QUAL-170 C# adapter route in a fresh pinned extraction at each revision. Select all gate IDs containing rand or constr (including constructor neighbors), sorted ordinally. Use python3 -u velosim_driver.py --velosim -j 2 followed by the 165 t/<id>.py paths in verification/m10/csharp-distributions.json. Single-thread two-state Clang 19 Release, unchanged reader as QUAL-175. The baseline took 149 s and passed 31. The revised run took 181 s and passed 40 with nine gains and zero losses, including both nested object rand_mode drivers. Both runs returned 10. All IDs and hashes agreed. Full 2,238 gate unrun. No retries credited.

The 125 remaining driver failures stopped at C# elaboration (77), generation (23), unsupported adapter contracts (19), simulation (4) and driver checks (2). These counts describe the first observed failure. The previous module class omission hid later unsupported constructs. t_randomize_prepost_super passed previously with zero classes. Now both class declarations and both super calls are generated. The original source only finishes and does not exercise those callbacks. Do not count this as runtime verification. The new packed CTest passed 1/1 in 61.39 s. See VFE-M10-INTERVAL-025 for coverage and mutation evidence. No four-state or distribution-wide statistical claim.

## QUAL-178 | Constraint projections on one-dimensional sequences

Repeat QUAL-177 in fresh directories, same driver IDs, SHA256s and two-state Clang 19 Release reader. See verification/m10/csharp-sequences.json. An intermediate run reported 49/165 in 191 s but t_constraint_assoc_arr_others was invalid. Generated storage for enum and packed keys was a one-element std::array. Never credit this outcome. After the correction the frontend rejects all three declarations with VFE_UNSUPPORTED_ARRAY_SHAPE at source lines 15, 38 and 59.

Rebuild the Release CLI and run the QUAL-168 compiler_csharp_packed target (1/1, 71.11 s). The csharp_sequence.sv test checks replicated queue contents before randomization, constrained results afterward, 128 independent checksum calculations, symbolic selects and failed-length preservation. In a separate earlier generated header, flipping bit zero at the checksum commit hit $stop at line 38, exit 1. No Stryker score.

To replay, copy velosim_reach.py and velosim_contracts.py from tools/M10Qualification alongside the adapter in test_regress. Use a fresh absolute destination outside the campaign for each invocation and a file containing one gained ID per line. Run python3 velosim_reach.py DESTINATION IDS. The replay uses the same schedule and runtime includes with Clang 19 -O0 and LLVM source instrumentation. It refuses missing or ambiguous runtime transport and labels split builds separately. Run coverage run --branch --source=velosim_reach -m unittest velosim_contracts.Reachability.test_replay velosim_contracts.Reachability.test_guards velosim_contracts.Reachability.test_multiline_draw velosim_contracts.Reachability.test_multiline_diagnostic followed by coverage run --append --branch --source=velosim_reach velosim_reach.py DESTINATION IDS in a new output location. These four tests passed. Reachability records generated guard lines, not source equivalence or every branch.

Final corrected run passed 48/165 in 191 s, exit 10. Eight gains and no losses relative to QUAL-177, 17 gains against the initial 31. The 117 failures stopped at elaboration (70), generation (22), unsupported contracts (19), simulation (4) or driver checks (2). No retries or qualifications. Across all 17 gains the separate instrumented builds reproduced all 17 release outputs byte for byte and visited 143 of 143 detected guard sites. Coverage.py 7.18.0 on velosim_reach.py across the four test methods and replays measured 115/122 statements and 60/66 branches. See verification/m10/csharp-sequences.json for hashes, status and line counts.

## QUAL-179 | Typed associative arrays and membership sets

Repeat QUAL-168 packed CTest with tests/native/csharp_associative.sv and the QUAL-177/178 fresh filtered driver workflow. SDK 11.0.101 C# Release, Ubuntu 24.04 under WSL, clang++-19. Build velosim_csharp_uhdm and run ctest -V -R '^compiler_csharp_packed$' --no-tests=error in the configured build. Passed 1/1 in 88.97 s. The new probe verifies key counts, negative signed enum ordering, existing string-key draws, traversal with continue, missing reads and rollback on an impossible size. Compiling a separate model with the signed enum map key changed to uint64_t triggered $stop at csharp_associative.sv:37, exit 1. See INTERVAL-027 for unit, property and mutation checks. No native coverage measurement or four-state credit. Static singleton fallback is unacceptable even when a driver reaches its completion marker.

## QUAL-180 | Wide map selections and constrained entries

Follow QUAL-168 packed CTest and QUAL-177/178 original driver steps. C# SDK 11.0.101 Release and clang++-19 under WSL Ubuntu 24.04. Packed CTest passed 1/1 in 148.24 s. csharp_widemap.sv checks keys differing above bit 63 and both axes of a 194-bit pair. A missing string key makes the first solve fail without insertion or mutation of either sibling map. A subsequent feasible solve updates all values. The original t_constraint_assoc_arr_wide passed and a separate probe reached 12/12 stop guards with matching output.

For native coverage, rebuild the cpp_codegen.cpp translation unit from the configured reader with the same include paths, defines, C++26 and -march=native, substituting -O0 -fprofile-instr-generate -fcoverage-mapping for -O3. Link the instrumented object before the existing compiler archive and run the two packed fixtures csharp_associative and csharp_widemap under distinct LLVM_PROFILE_FILE paths. Both emitted headers compared byte-identical with release. llvm-profdata-19 merge -sparse and llvm-cov-19 report measured line/branch percentages of 31.07/18.66 in cpp_codegen.cpp, 22.67/13.53 in cpp_codegen_sequence_random.inc and 23.74/10.83 in cpp_codegen_fixed_scope.inc. The three files combined measured 30.33/18.01. No simulation runtime or four-state coverage inferred.

## QUAL-181 | Keyed assignment patterns and map entry relations

Repeat QUAL-168/177/178 and QUAL-180. SDK 11.0.101 Release under WSL Ubuntu 24.04, clang++-19. Packed CTest passed 1/1 in 152.97 s. New csharp_entries.sv checks pattern replacement, string tuple identity, a missing fixed sibling, modular arithmetic and variation over 64 draws. A separate six-driver associative selection passed 6/6 in 47 s. The solver samples one full-width operand and derives the other modulo 2^32, then verifies both. Coupled systems and extra restrictions on equation operands are outside this implementation.

Original t_constraint_assoc_arr_basic replay reached 22/24 generated guard sites. Each of the first three loops visited three keys. Source lines 175 and 176 are in the last object's self_check method, which the upstream module never calls. In a disposable copy of the emitted header only, invoke that instance's m_self_check after each of its two _randomize calls. Rebuild with the original host command. Both checks ran twice with exit 0. Changing the copied 79-bit-key comparison's expected value from 65 to 64 then triggered line 175 and exit 1. No upstream source or recorded first run was modified.

Following QUAL-180's LLVM procedure on csharp_entries.sv and the basic driver source, both independently emitted headers matched Release byte for byte. Line/branch percentages were 30.55/18.71 for cpp_codegen.cpp, 27.18/15.64 for cpp_codegen_sequence_random.inc, 17.28/10.04 for cpp_codegen_random.inc, combined 28.46/17.04. Scope differs from QUAL-180. No four-state coverage.

## QUAL-182 | Projected reductions and class method lifetime

Repeat QUAL-168/177/178 with C# SDK 11.0.101 Release and WSL Ubuntu 24.04 clang++-19. The shared reader already implements projections and method-local containers. The C# emitter now supplies the expected nodes and lifetime bits. No reader change here. CTest compiler_csharp_packed passed 1/1 in 222.81 s. csharp_iterator.sv independently computes alternating sums, scaled bounds, weighted sums, half-array comparisons and masked reductions over 64 draws. It also checks a false index-only constraint, unchanged state on failure, implicit automatic locals and a static counter.

Focused before/after results were 2/3 and 3/3. The first t_constraint_array_sum_with simulation failed at line 60 on a stale local map. Replays of t_constraint_array_index, t_constraint_array_index_simple and t_constraint_array_sum_with from the clean comparison reproduced output and reached all 13, 24 and 13 generated guards respectively. A bounded candidate search can still exhaust. This is not an UNSAT proof. No native coverage run on this C#-only change, no four-state credit.

An additional gain in the 165-driver comparison was t_randomize_rand_mode. In the preceding run it stopped at line 79. The generated model stored one_ne10 and two_ne10 across task invocations. With per-activation locals both flags are reset for each verification call. Its independent replay reached 19/19 guards with matching output.

## QUAL-183 | Class handle arrays and queue construction

Repeat QUAL-168 and QUAL-177/178, C# Release SDK 11.0.101, WSL Ubuntu 24.04 clang++-19. Initial focused build passed six t_randomize_complex drivers, but the directed check stopped at line 32 after changing the queue through a member. Resolving the assignment target through class environments corrected the failure. The packed CTest passed 1/1 in 293.64 s including HANDLE_OK on the checkout build. It also checks writes to separate array slots and inline randomization on the last slot. No native code changes or new native coverage. Fixed one-dimensional compilation-unit class aliases only. No four-state or full-suite credit.

## QUAL-184 | String random state and bare procedure calls

Repeat QUAL-168 and QUAL-177/178 on C# SDK 11.0.101 Release with WSL Ubuntu 24.04 clang++-19. Fixing string storage alone gave 2/3 on t_randstate_func, t_randstate_obj and t_randomize_srandom. Restoring the missing hash initializer gave 3/3. CTest compiler_csharp_packed passed 1/1 in 159.21 s. The directed test checks 32 two-draw replays, motion, interleaved objects, method-local restore and exact invocation counts. Corrupt input terminated with exit 1 and VSIM_INVALID_RANDOM_STATE.

The original drivers omit the VERILATOR-only equality guard. Separately repeat the QUAL-168 CLI, reader and csharp_host.cpp compile path on each unchanged t_randstate source with -D VERILATOR passed to vfe-cs. Both ran to completion with three emitted stop sites each. Those extra probes earn no driver credit. Engine serialization is toolchain-specific. No native code change, native coverage rerun, four-state or full-suite claim.

## QUAL-185 | Package collection aliases and membership

QUAL-168 and QUAL-177/178 procedure, SDK 11.0.101 Release and WSL Ubuntu 24.04 clang++-19. The C# graph now supplies the existing read-only sequence scanner and scope sampler with typed package members. CTest compiler_csharp_packed passed 1/1 in 188.91 s. The directed probe checks empty-source refusal, unchanged destination, 24 rounds on queue, dynamic and fixed sources, singleton initialization and replacement. Independent literal checks complement direct membership expressions. Two of four focused original drivers passed in the preview. t_randomize_std_static and t_std_randomize_static_member still need scoped static methods and storage. No reader changes or native coverage run, no four-state or full-suite credit.

## QUAL-186 | Runtime weighted statements and production arguments

QUAL-168 and QUAL-177/178 procedure, SDK 11.0.101 Release and WSL Ubuntu 24.04 clang++-19. The first preview passed t_randsequence_func, but t_randcase failed with a generated constant zero in place of randfunc(). The corrected preview passed both. CTest compiler_csharp_packed passed 1/1 in 147.75 s. The new directed case checks 33 evaluations including an all-zero choice, forced and empty arms, a function-local choice, default and explicit arguments, capture before modifying caller storage and repeated production calls. No new native coverage run or four-state credit.

## QUAL-187 | Finite production dispatch and interleaving

QUAL-168 and QUAL-177/178 procedure, SDK 11.0.101 Release, WSL Ubuntu 24.04 clang++-19. CTest compiler_csharp_packed passed 1/1 in 146.65 s. The directed probe runs 256 pairs of two-by-two joins, checking both endpoint biases and every observed order against the six legal shuffles. It requires contiguous and mixed results where appropriate, checks a default-first case, single zero weight, selected post-action and local return. This finite check does not establish distribution equivalence. Original t_randsequence_svtests still has unsupported break statements and duplicate productions under the active preprocessing contract. No change to upstream definitions. No native coverage rerun on this C#-only change or four-state credit.

## QUAL-188 | Null receiver semantics

The previous C# reader aborted on the null draw at line 26 of t_randomize_null_object and line 15 of the directed reproduction. Follow the null-result contract exercised by that test and the pinned reference's V3Randomize.cpp wrapRandomizeCallWithNullGuard. Hold the result of evaluating the receiver while the draw runs. Check the handle before entering any ordinary or inline draw. No change to the C# frontend or other ports.

Repeat QUAL-168/177/178, unchanged SDK 11.0.101 Release frontend 05ceafc. Build the C# reader with CMake and Ninja on WSL Ubuntu 24.04, clang++-19, -DCMAKE_CXX_FLAGS_RELEASE="-O3 -DNDEBUG -fvectorize -fslp-vectorize" and existing -march=native. Existing compiler warnings included an unused local in the system function path. The packed CTest passed 1/1 in 146.91 s, including NULL_DRAW_OK and a separate exit 1 with a diagnostic at csharp_nullmethod.sv line 12. The positive case verifies null, non-null, alias and hook behavior, including inline constraints and a discarded result. Substituting return 1 for the generated null result in an isolated model triggered the line 15 stop.

Coverage used LLVM 19.1.1. Recompile cpp_codegen.cpp with its CMake includes, macros and -std=c++26 -DNDEBUG -march=native -O0 -fprofile-instr-generate -fcoverage-mapping and link to the C# reader object and matching vfe_cpp static archive with the same instrumentation flags. Run the reader separately on the two directed graphs and all 94 build0/source.uhdm files from cs288full with fresh outputs and LLVM_PROFILE_FILE=%m.profraw. The 94 produced 76 successful generations and 18 diagnostic exits. Merge with llvm-profdata-19 merge -sparse and use llvm-cov-19 report and show --show-branches=count. For cpp_codegen.cpp only, lines 53.66%, branches 39.22%, functions 71.11%. The explicit receiver branch emitted 715 times. No measured coverage of the generated executables themselves or four-state paths. The compiler input SHA-256 was f5ee9e5a70b29dfbb2c23f190c252a67b6f89ffa7243c10b98ef01373b344576.

## QUAL-189 | Typed bounds and randomization hooks

QUAL-168, QUAL-177/178 and unchanged QUAL-188 reader, SDK 11.0.101 Release, WSL Ubuntu 24.04 clang++-19. Before virtual dispatch the inherited pre count was 0 instead of 111 at line 79. Rejected cs290full at 75/165 after it lost t_randomize_method_with_scoping and failed csharp_scoped.sv line 37 and one unit test. Restoring lookup precedence before EnumPins produced a new clean cs290corrected at 76/165 with no losses versus QUAL-188. Separate replays reached 33/33 guards. CTest compiler_csharp_packed passed 1/1 in 177.10 s including trace 1234, based literals, enum inclusion/exclusion and unrelated enum rejection at line 10 with no generated header. The rejection still uses a generic inline constraint diagnostic. No native coverage rerun or four-state credit.

## QUAL-190 | Nested independent random object chains

QUAL-168 and QUAL-177/178 procedure with INTERVAL-036 unchanged. The prior reader rejected csharp_nested.sv line 50 and both original nested drivers with RAND_CHILD_GRAPH. A single outgoing random handle per object permits deferred commits from leaf to root. Use validated virtual instance callbacks and guard null and disabled edges. The pinned V3Randomize.cpp child traversal also skips null handles. This does not undo pre-callback side effects or RNG advancement. Joint sibling solves, polymorphic children and mutations of the graph by hooks are outside the demonstrated scope.

WSL Ubuntu 24.04 clang++-19, Release -O3 -DNDEBUG -fvectorize -fslp-vectorize, CMake Ninja target velosim_csharp_uhdm -j 3. CTest compiler_csharp_packed passed 1/1 in 194.49 s. Tests exercise frozen-leaf failure, unchanged ancestors, hook ordering, disabled and null edges, explicit inline parent constraint and identity. Siblings and recursion were rejected with exit 4 at lines 17 and 18 and no generated header. Deleting the emitted leaf post callback in a separate copy failed with exit 1 at line 28.

LLVM 19.1.1 coverage on cpp_codegen_random.inc was 93.55% lines and 70.25% branches. Rebuild cpp_codegen.cpp with -O0 -g0 -march=native -DNDEBUG and the three QUAL-188 VFE definitions plus -fprofile-instr-generate -fcoverage-mapping. Link that object with the compatible packed reader object and libvfe_cpp.a. Feed the two directed graphs and 97 nonempty cs290corrected build0/source.uhdm files (80 accepted, 17 rejected), merge profiles with llvm-profdata-19 merge -sparse and run llvm-cov-19 report on the include file. Generated simulation coverage was not measured. No new .NET or four-state campaign.

## QUAL-191 | Ordered enum constraints and finite cyclic draws

QUAL-168, QUAL-177/178 and QUAL-190 build and replay procedure. CTest compiler_csharp_packed passed 1/1 in 175.40 s. Check all six legal disjoint slot values, three 60-bit labels with matching low bits and two allowed enum labels each cycle over 32 rounds, interleaving draws with frozen-field failures. The separate oversized and inline cyclic probes returned exit 4 with RAND_CYCLE_SIZE and RAND_CYCLE_STATE at line 8 and no output. The original wide and enum drivers separately reached all 20 guard sites. The range driver still needs constraint_mode.

Use std::shuffle over the legal interval union on refill, then pop only on a successful commit. Reject cyclic replay, srandom, dynamic activation, inline restrictions, excessive domains and coupled solves. The unsigned scalar path accepts up to 32 bits, bounded to 65,536 candidates. Enum storage uses the interval solver through 62 bits, with the same cardinality cap. This is a finite qualification of permutations and membership. It does not measure statistical uniformity.

LLVM 19.1.1 line/branch percentages were cpp_codegen.cpp 53.69/39.34, cpp_codegen_random.inc 93.69/70.76 and cpp_codegen_sequence_random.inc 96.90/65.93. QUAL-190 instrumentation used the 97 nonempty cs291full graphs (81 accepted, 16 rejected) and three directed graphs. Deleting the generated slot pop_back caused the duplicate guard to fail at line 30. Generated simulation coverage was not measured.

## QUAL-192 | Per-instance named constraint modes

QUAL-168, QUAL-177/178 and QUAL-190 procedure with INTERVAL-037 unchanged. The previous reader could not resolve constraint_mode from a constructor or a cyclic class. The new generator resolves named declarations to per-instance mask bits and specializes up to sixteen checked plans. Generate these only for referenced mode users. Limit this path to concrete non-inherited classes with at most four named interval constraints and no inline draws. A cyclic class using modes needs a single rule and single random field. Clear its permutation only on a real transition. Static and aggregate constraint modes remain unsupported.

The first CTest oracle looked for warnings on stderr. Capturing streams separately showed both source predicates on stdout with MODE_OK and empty stderr. The corrected oracle requires the complete ordered warning text and success marker. An intermediate execution passed the new probes but rebuilding the shared CLI locked Vfe.dll during a later stop test (exit 82). Rebuilt archived frontend 8718009 in a separate artifacts directory and configured VELOSIM_CSHARP_CLI to that immutable copy. The original driver campaign was complete before the lock. CTest compiler_csharp_packed passed 1/1 in 166.21 s. The directed test distinguishes two objects, exercises both getter spellings, a constructor setter, conflicting rules, frozen-field failure, idempotent setters and cyclic domain transitions. A setter used as a value is rejected with exit 4 at line 10 and no header. Original modes and cyclic drivers reached all 34 guard sites on separate replays.

LLVM 19.1.1 coverage as in QUAL-190 with 97 nonempty cs291full graphs (83 accepted and 14 rejected) and two directed sources. Line/branch percentages were cpp_codegen.cpp 53.72/39.32 and cpp_codegen_random.inc 93.46/70.24. Removing the generated permutation clear failed on line 49. Generated simulation coverage and four-state behavior were not measured.

## QUAL-193 | Scope foreach draws and dynamic rows

QUAL-168 and QUAL-177/178, unchanged QUAL-192 reader. Set VELOSIM_CSHARP_CLI to a run-specific copy of the built Release CLI before CTest or driver launch. CTest compiler_csharp_packed passed 1/1 in 169.46 s. The probes check an empty array, unsatisfiable nonempty draw with no writes, 224 element visits, high unsigned bounds, unequal dynamic row lengths, out-of-bounds selection failure and unchanged neighbors. Both original drivers reached all 20 guard sites including loops with 4, 3 and 3 visits. No new native coverage or four-state campaign.

## QUAL-194 | Independent soft scalar preferences

QUAL-168, QUAL-177/178 and QUAL-190 procedure with an isolated Release CLI. CTest compiler_csharp_packed passed 1/1 in 168.54 s. The directed test requires the compatible older range after a rejected intermediate pin, an independent field, inline hard override, frozen compatible state and failed hard constraint without partial writes. Forcing the rejected pin 14 as the candidate failed at line 16.

LLVM 19.1.1 generator line/branch coverage was 93.30/70.28 for cpp_codegen_random.inc and 96.90/65.93 for cpp_codegen_sequence_random.inc. Feed 100 nonempty cs294full build0 graphs (86 accepted, 14 rejected), both soft preview graphs and the directed graph. Generated model coverage and four-state behavior were not measured.

## QUAL-195 | Graph state and transactional sequence publication

QUAL-168, QUAL-177/178 and QUAL-190 procedure with unchanged INTERVAL-039 isolated CLI. Previously both state and global_subobj stopped at RAND_OBJECT_GRAPH. Bind referenced root child int members as state using the same address table as active leaves. Stage independent length-constrained sequences until scalar solving succeeds. Reject dependencies on a scalar candidate before emission.

CTest compiler_csharp_packed passed 1/1 in 185.69 s. The positive case covers aliases, an unused null handle, negative state, frozen arrays and graph failure after staging. The coupled length probe requires exit 4 with RAND_OBJECT_GRAPH at line 10 and no header. Moving array publication before graph solving in the emitted header failed at line 28. Separate replays reached 28/28 guards across both drivers.

LLVM 19.1.1 generator coverage as QUAL-190 with 100 nonempty cs294full graphs (88 accepted and 12 rejected) plus the directed positive graph. Line/branch percentages were 98.68/64.77 for cpp_codegen_graph_random.inc and 91.96/69.16 for cpp_codegen_random.inc. No generated simulation coverage or four-state run.

## QUAL-196 | Class built-in probes and static method dispatch

QUAL-168, QUAL-177/178 and QUAL-190 procedure with isolated INTERVAL-040 CLI. The previous generator probed a built-in as a user function in class and string tests. A fix limited to string probes still failed. Use one predicate for sizing, lookup, string testing and emission. In the C# writer a preview that bound a discarded function through Task still lost the binding after serialization. Using a FuncCall preserves identity. Direct static members only.

CTest compiler_csharp_packed passed 1/1 in 192.32 s. The new probe checks two class owners with identical field names, a discarded static call, an implicit constructor draw and a frozen conflicting value. Replacing the emitted constructor draw with 1ULL triggered line 17. LLVM 19.1.1 generator coverage (line/branch) for cpp_codegen.cpp was 54.57/39.82 on the directed positive and 102 nonempty cs296full graphs (91 accepted, 11 rejected). Generated model coverage and four-state behavior were not measured.

## QUAL-197 | Bounded bit predicates and failure guards

QUAL-168, QUAL-177/178 and QUAL-190 procedure with isolated INTERVAL-041 CLI. First verify C# predicates alone against the prior generator (RAND_DOMAIN). The new generator revalidates declaration identity, unsigned bit fields and the expression whitelist, enumerates dense assignments up to 16 bits or mandatory one-hot positions through bit 63, and uses reservoir sampling. This uses constant extra space and checks frozen fields before evaluation. Re-evaluating the same expression after selection is a consistency check. The directed four-bit oracle sums individual bits independently. No performance or statistical distribution qualification.

CTest compiler_csharp_packed passed 1/1 in 201.03 s. Exhaust all 16 frozen four-bit patterns and check incompatible and compatible frozen logarithm outputs with no partial writes. Truncating the 64-position search to 63 triggered line 33. A 17-bit dense request is rejected at line 9 with exit 4 and no header. LLVM 19.1.1 generator line/branch coverage for cpp_codegen_random.inc was 93.50/70.33 on 102 cs297full nonempty graphs (93 accepted, 9 rejected), the two new driver graphs and both directed graphs. Generated model coverage and four-state behavior were not measured.

The first replay had no stop sites for sysfunc. Its original output included All tests passed and no failure lines. Extend the existing Python observer to count guards around emitted fatal diagnostics and explicit FAIL displays. With a fresh pinned test_regress archive copy velosim_*.py and upstream_host.cpp, run python3 velosim_backend.py and run velosim_contracts.py under branch coverage with distro available. Standalone copies without the upstream files or distro failed setup. With the complete environment the new test alone failed on the old observer, then 29/29 passed. Replay both IDs using the updated observer against the original artifacts. Together these covered 115/122 lines and 60/66 branches of velosim_reach.py. All 15 countones sites were reached. Five fatal guards and five value checks in sysfunc ran 20 times each with matching output. Guard hits alone never earn a pass.

## QUAL-198 | Process handle and stream identity

QUAL-168, QUAL-177/178 and QUAL-190 procedure with isolated INTERVAL-042 CLI. Three previously unresolved process::self calls now refer to actual per-initial handles. A tagged process uses the same engine as synchronous calls, including random object construction. A scoped binding restores the previous engine on return or unwind. Objects in designs without an explicit process type continue on the established seed source. Random streams are implementation-specific.

CTest compiler_csharp_packed passed 1/1 in 234.63 s. Two immediate initial blocks check distinct identities, handle aliasing, state restoration, ordinary and reversed-range draws, seeding, independent copied storage and constructor count. The final block checks the saved identities. A timed self call requires exit 4 and no header. Accessing self outside an active initial requires exit 1 with the source diagnostic. Removing the seeded draw reset triggered line 31 followed by the final guard on line 40. The first directed draft without a finish returned 3 as required by the host. The permanent test finishes after both blocks report in.

LLVM 19.1.1 generator line/branch coverage on 104 nonempty cs298full graphs (95 accepted, 9 rejected), the three preview graphs and three directed graphs was 56.99/41.79 for cpp_codegen.cpp and 93.17/70.35 for cpp_codegen_random.inc. Instrumenting the positive emitted model with the same LLVM flags yielded 50.72/38.30 for Vt.h and 3.14/5.65 for the full runtime header on this probe only. No four-state or general scheduler claim.

## QUAL-199 | Seed side effects and binary schedules

QUAL-168, QUAL-177/178 and QUAL-190 procedure with the unchanged INTERVAL-042 CLI. The prior adapter rejected --binary in v_flags2. Reuse the existing model-driven host with VS_SELF_DRIVEN=1 and VS_TIMING_LOOP=1 in both supported channels. Conflicting schedules, repeated switches, malformed library operands, SystemC and custom PLI remain rejected. A separate randcase fork preview moved from an adapter rejection to unsupported fork generation. This is still a failure.

The first schedule-only preview exposed unsupported discarded $random calls. Share the same emitter across expression and statement forms. Following include/verilated.cpp at the pinned revision, the first draw after reseeding updates the $random variable and the second is the result. $urandom returns the first and leaves the argument alone. This matches operation order with VeloSim's engine, without guaranteeing the same numeric stream as Verilator.

CTest compiler_csharp_packed passed 1/1 in 210.81 s. A process seeded independently supplies the expected first three draws. Check both retained and discarded forms. Removing writeback failed line 17. Literal input to $random gives exit 4 at line 5 and no header. In the QUAL-197 Python environment the new contract failed on the prior adapter, then all 30 passed. Branch coverage on velosim_backend.py was 92/100 with 180/196 lines. LLVM 19.1.1 generator line/branch coverage was 55.26/40.65 for cpp_codegen.cpp over 104 nonempty cs298full graphs (96 accepted and 8 rejected), four preview inputs and two directed inputs. Generated simulation coverage and four-state behavior were not measured.

## QUAL-200 | Scoped literal set intersections

QUAL-168, QUAL-177/178 and QUAL-190 procedure with the unchanged QUAL-199 reader and isolated INTERVAL-043 Release CLI. The previous C# writer rejected the mixed membership and comparison in t_randomize_inside_cond. Reuse the interval sampler without relaxing its typed bounds. The compiler_csharp_packed CTest passed 1/1 in 222.31 s, including contradiction with unchanged storage, 32 draws from intersecting sets with a hole, and a singleton. See INTERVAL-043 for mutation and coverage results. No native source changes or additional native coverage measurement. Four-state operation and arbitrary expression endpoints remain unqualified.

## QUAL-201 | Pure constraint method calls

QUAL-168, QUAL-177/178 and QUAL-190 procedure with INTERVAL-044. Both original function drivers failed elaboration before this change. Retain method identity and argument order through the graph. Bind independent inputs first, evaluate the generated method on candidates or current state, intersect inclusive bounds and recheck each relation before publication. An unsigned endpoint through 31 bits also applies to signed 32-bit fields if the upper bound still spans the full positive limit. Negative candidates cannot be in this unsigned range. Single-level projections only. Combined dynamic domains and cyclic dependencies fail closed.

compiler_csharp_packed passed 1/1 in 227.54 s including a destination declared first, 32 repeated draws, a disabled target conflict and a mutual dependency rejected at line 11 with exit 4 and no header. Substituting the old field for the candidate in the generated project call failed line 25. See INTERVAL-044 for C# results. LLVM 19.1.1 generator line/branch percentages on 109 nonempty cs301full graphs (103 accepted and 6 rejected), two preview graphs and two directed graphs were 56.04/41.07 for cpp_codegen.cpp, 93.26/70.08 for cpp_codegen_random.inc and 96.90/65.93 for cpp_codegen_sequence_random.inc. No emitted simulation coverage or four-state qualification.

## QUAL-202 | Parameterized base classes and independent cyclic activation

QUAL-168, QUAL-177/178 and QUAL-190 procedure with INTERVAL-045. Initial reader configuration reached the CLI existence check before the isolated CLI build completed. Verified the immutable input hashes, configured after CLI completion and ran compiler_csharp_packed (1/1 in 232.50 s). In the initial type preview one driver passed and two reached RAND_CYCLE_STATE. The fourth driver t_randomize_class_inherit_size_foreach still needs dependent size and index equations.

For one independent integral field reuse the existing cyclic sampler and the same pending bag. Activation temporarily selects the requested field while checking dynamic classes for shadowing, hooks and joint domains. csharp_typebase.sv interleaves explicit and whole-object draws over eight complete cycles, checking a sibling, inherited state and disabled persistent mode. Removing the explicit pop failed at line 41.

Two original driver contracts have weak oracles. t_randc_extends calls a task whose failure branch is empty and t_randomize_method_param only constructs the derived instance. For supplemental verification, after construction in a separate generated header call the emitted body 65,536 times. Abort inside each formerly empty failure branch and on repeat of the 16-bit cyclic member using a 65,536-entry bitmap. Compile the copy with the C# test host under clang++-19 -O3 -fvectorize -fslp-vectorize. Both preview copies completed a full permutation. No changes to original drivers or additional pass credit.

LLVM 19.1.1 line/branch percentages on 111 nonempty cs302full graphs (105 accepted and 6 rejected), three preview inputs and two directed inputs were 56.08/41.14 for cpp_codegen.cpp and 93.33/70.03 for cpp_codegen_random.inc. No new generated simulation coverage or four-state evidence. See INTERVAL-045 for C# verification.

## QUAL-203 | Method-local specializations

QUAL-168, QUAL-177/178 and QUAL-190 procedure, unchanged QUAL-202 reader and isolated INTERVAL-046 Release CLI. Type resolution alone moved t_randomize_local_paramed from class rejection to two missing caller bindings. Preserve the input declaration in vfe.hard_intervals.6. compiler_csharp_packed passed 1/1 in 253.13 s. The upstream case uses the default width, so csharp_forwarded.sv also checks 3-bit and 13-bit overrides with reversed named forwarding, negative signed data and same-named receiver members remaining untouched. See INTERVAL-046 for mutation and coverage. No native changes, additional native coverage or four-state qualification.

## QUAL-204 | Positive lint and empty standard scope

QUAL-168, QUAL-177/178 and QUAL-190 procedure with INTERVAL-047. The adapter originally refused both lint drivers. Check driver.py's positive lint contract, including both disabled host components, no requested make and the exact flags. Require C# elaboration, model generation and clang++-19 -fsyntax-only of a translation unit including Vt.h. No executable or simulated verdict. Unsupported diagnostics, conflicting modes, PLI and other custom hosts remain rejected. A first contract fixture lacked comparison modules and the original t/ directory. Repeat with the full pinned test_regress tree and all QUAL-197 contract helpers. The old adapter then failed exactly test_csharp_positive_lint and the corrected adapter passed 31/31 (189/205 lines, 98/106 branches).

Direct simulation initially found an unresolved call in the empty case. See the standard scope wrapper in pinned src/V3Randomize.cpp, which initializes success and then visits each argument. Only an explicit empty tuple without a with clause can use the unique empty assignment without consuming randomness. The packed CTest passed 1/1 in 238.43 s. Changing the generated return to zero tripped line 14. Replacing vfe.std.fixed.1 by the same-length vfe.std.empty.1 in a disposable copy of the t_std_randomize graph reported RAND_SCOPE at all eight sites, exit 4, no header.

For each positive lint model run the C# test host separately as in QUAL-168 with its build0 include path. Check SHA-256 of the generated header and the completion output. Repeat at -O0 with LLVM line instrumentation as in QUAL-178 to confirm execution of the failure guard. These supplemental simulations add no credit. See verification/m10/csharp-lint.json for their hashes and guard lines.

LLVM 19.1.1 generator line/branch percentages on 115 nonempty cs304full graphs (109 accepted, 6 rejected), both lint models and two directed inputs were 56.15/41.17 for cpp_codegen.cpp and 93.35/64.48 for cpp_codegen_scope_random.inc. See INTERVAL-047 for writer results. No full model or four-state coverage claim.

## QUAL-205 | Validation-only instance calls

QUAL-168, QUAL-177/178 and QUAL-190 procedure with isolated INTERVAL-048 Release CLI. The first native preview rejected the original longint fields at t_randomize_null.v line 67. Accept matching integral widths, retain signed comparisons and keep state checks separate from the ordinary sampler. csharp_statecheck.sv checks virtual dispatch, signed bounds, pre/post counts, eight complete cyclic sets interleaved with validation failures and a changed lower bound. Numeric zero in csharp_badcheck.sv exited 4 at 9:9 with RAND_ACTIVATION and no header. Removing the success callback tripped line 33. compiler_csharp_packed passed 1/1 in 248.57 s.

LLVM 19.1.1 generator line/branch percentages on 117 nonempty cs305full graphs, t_randomize_null and both directed graphs were 56.15/41.20 in cpp_codegen.cpp, 93.49/69.87 in cpp_codegen_random.inc and 96.90/66.10 in cpp_codegen_sequence_random.inc. The separate reach replay matched output and hit all 50 guards. No claim for general validation of containers, mixed signedness, arbitrary live bounds or four-state simulation.

## QUAL-206 | Array subsets and structure member reads

QUAL-168, QUAL-177/178 and QUAL-190 procedure with isolated INTERVAL-049 Release CLI. A unique subset previously stopped at elaboration. The reader now checks declared bounds before mapping selected indices to physical offsets. A sparse partial Fisher-Yates permutation uses space proportional to the list. The original struct selection failed with RAND_OBJECT_GRAPH. Resolve its field slice and bind a read-only cell per solve. The expanded directed tests cover a sparse nonzero-based subset with four legal values, an independent 32-bit subset, oversubscription, repeated positions and a signed field between two unmodified neighbors. The invalid index exited 4 with RAND_DOMAIN at call 10:9 and rule 4:3, no header. compiler_csharp_packed passed 1/1 in 250.96 s.

Zeroing selected values and reading the member at offset zero tripped csharp_uniqslots.sv line 28 and csharp_memberread.sv line 15 respectively. LLVM 19.1.1 generator line/branch percentages on 117 nonempty cs305full graphs, both preview and three directed graphs were 56.15/41.17 in cpp_codegen.cpp, 89.63/66.44 in cpp_codegen_random.inc, 96.98/65.95 in cpp_codegen_sequence_random.inc and 98.78/64.16 in cpp_codegen_graph_random.inc. No coverage claim for generated simulations beyond separate guard replay.

## QUAL-207 | Inherited sequences

QUAL-168, QUAL-177/178 and QUAL-190 procedure with isolated INTERVAL-050 Release CLI. The three original elaboration failures became RAND_ARRAY_SHAPE for p_d and RAND_DOMAIN for the queue. The first passing preview still failed an inherited words.rand_mode(0) at 37:5 in the expanded directed source. Resolve the declaration by array identity. csharp_quotient.sv now checks four sizes including empty, full-width entropy, the index guard, inverse bounds for a frozen array, invalid frozen data and a queue progression. A disjoint numerator in csharp_badquotient.sv failed closed with exit 4 at 11:8 and no header. compiler_csharp_packed passed 1/1 in 277.76 s.

Masking raw draws to 32 bits tripped csharp_quotient.sv line 33. LLVM 19.1.1 generator line/branch percentages on 118 nonempty cs306full graphs, one preview and two directed graphs were 56.41/41.52 in cpp_codegen.cpp, 92.55/68.87 in cpp_codegen_random.inc and 95.12/63.95 in cpp_codegen_sequence_random.inc. The separate replay matched output and reached all five guards with 5, 5, 5, 5 and 15 hits. No general nested array solve or four-state claim.

## QUAL-208 | Reset policy for explicit X fills

QUAL-168, QUAL-177/178 and QUAL-190 procedure. The production C# emitter is unchanged, so this run reused the isolated INTERVAL-050 CLI. The previous upstream executions with reset mode 2 and seeds 1 through 5 produced five all-zero lines. The reset policy now operates on logic declaration fills through 64 bits in two-state compatibility mode. Known and bit-valued initializers retain their conversions. Seed zero selects a fresh positive seed available from randSeed(). Procedural and object random streams remain separate. No bit-for-bit reference RNG claim.

compiler_csharp_packed passed 1/1 in 316.77 s. The directed case exercises default, forced-zero, forced-one and replayed random modes across a 72-bit observation. Seven malformed arguments in the isolated host exited 1 with VSIM_RESET_ARGUMENT and no model output. Five are in the permanent CTest. The C++ oracle interleaves contexts, checks widths 1 through 64 for seeds 1, 17, 42 and INT_MAX against an independently stepped standard engine, reseeds and replays the seed chosen for zero. Replacing resetBits(64) with zero failed mode 1 seed 1 in the CMake checker.

LLVM 19.1.1 line/branch percentages for cpp_codegen.cpp were 56.06/41.13 on 119 nonempty cs307full graphs, one preview and one directed input. Runtime header percentages measured separately with the model and context oracle were 7.25/24.30 and 3.11/82.35. A combined report had mismatched function data and was excluded. No whole-host coverage claim.

## QUAL-209 | Constraint contracts and external definitions

Follow QUAL-168 and QUAL-177/178 with INTERVAL-052 Release CLI and clang++-19. Missing prototype support, misplaced class definitions and an unrecognized warning preference originally blocked the four drivers. The adapter now records -Wno-CONSTRAINTIGN on the C# route. That route has no such warning. Unsupported constraint bodies still fail elaboration, including t_constraint_dist and t_constraint_nested_class. Invalid options fail before build directory creation. All 32 adapter contracts passed. Python coverage measured 193/210 lines and 102/110 branches of velosim_backend.py.

compiler_csharp_packed passed 1/1 in 349.84 s. csharp_pure.sv checks dispatch through a virtual handle with solutions 17 and 103. csharp_badpure.sv failed at 7:13 with CLASS_VIRTUAL_NEW, exit 4 and no header. Substituting the first increment for the second in csharp_externals.sv tripped line 34. LLVM 19.1.1 generator line/branch percentages on 120 nonempty cs309full graphs, four previews and three directed inputs were 56.15/41.22 in cpp_codegen.cpp and 93.28/69.76 in cpp_codegen_random.inc. The original pure driver only constructs an object. The srandom class dependency driver requests compilation alone. Check their separate instrumented replays in verification/m10/csharp-prototypes.json.

## QUAL-210 | Shared activation and empty ordered factors

Use QUAL-168, QUAL-177/178 and INTERVAL-053 with clang++-19. The initial preview still lacked the declaring type in static field access. After retaining it, both mode drivers and the QUAL-209 regression passed the instrumented preview. csharp_ordered.sv now includes a neutral factor alongside the 16,384-sample distribution check. csharp_sharedmode.sv checks contradictory pins, conflict diagnostics, mode isolation, construction after disable, partial draws with a frozen sibling and no update after failure. csharp_badshared.sv was rejected at 11:5 with RAND_CONSTRAINT_MODE, exit 4 and no header. Removing the shared mask from the generated _rules result tripped the first contradiction at line 21.

Supplemental two-model check from the repository root under Linux. Generate Vt.h from csharp_sharedmode.sv as in compiler_csharp_packed. Set probe to that directory and use a fresh output name. Both live models retained independent activation and data. The helper intentionally checks generated field names. Expected final line TWO_MODELS_OK.

```sh
test -d tests/native && test -d native/compiler && test -d "$probe" && test -f "$probe/Vt.h" &&
test ! -e "$probe/models" &&
clang++-19 -std=c++20 -O3 -fvectorize -fslp-vectorize -pthread -Inative/compiler -I"$probe" tests/native/csharp_sharedmode_models.cpp -o "$probe/models" &&
timeout 60 "$probe/models"
```

LLVM 19.1.1 generator line/branch percentages on 124 nonempty cs310full graphs, three previews and two directed inputs were 56.22/41.36 in cpp_codegen.cpp and 93.44/69.77 in cpp_codegen_random.inc. No coverage measurement on the two-model host. compiler_csharp_packed passed 1/1 in 366.26 s. Separate instrumented replays matched output and reached 84/84 generated guards (9 static constraint, 72 static field, 3 ordered). The ordered test restores a lost baseline pass.

## QUAL-211 | Process handles and weighted fork branches

Use QUAL-168 and QUAL-177/178 with the same INTERVAL-053 Release CLI. INTERVAL-054 adds C# graph tests only. The initial forked process failed at line 27. Enabling the frame alone still left both p and d unbound. Collecting branch declarations resolved those references. The new csharp_forkstate.sv checks sibling and parent identities, child reseeding, identical object draws and restoration of the parent after two seed draws. Removing the parent restoration tripped VSIM_PROCESS_CONTEXT at line 39. The deferred probe queues 64 activations then changes a weight, checks for no early effect and checks every increment after suspension. csharp_badfork.sv is rejected at 6:7 with FORK_FRAME, exit 4 and no header. General loop-local lifetime extension remains unsupported.

LLVM 19.1.1 generator line/branch percentages on 125 nonempty cs311full graphs, two previews and three directed graphs were 57.31/41.91 in cpp_codegen.cpp. Separate guard replays for t_process_rand_state_fork and t_randcase_fork matched output and reached 4/4 guards exactly once. The weighted upstream check alone is statistical, so the directed deferred probe uses deterministic zero weights. compiler_csharp_packed passed 1/1 in 339.54 s.

## QUAL-212 | Guarded draws over live state

Use QUAL-168 and QUAL-177/178 with INTERVAL-055 Release CLI. The initial scalar preview reached RAND_DOMAIN and the queue still failed elaboration. Resolve the parser's member access shape after registration of module variables. Partition by zero, one or two selector bits, count completions of each partition, sample one rank from the total and verify the resulting equality before committing. At most four partitions with at most 2^32 completions each fit a 64-bit counter.

csharp_guardedpin.sv draws 9,216 samples with seed 313001 across eight unconstrained and one pinned outcome, each expected 1,024 times (acceptance 800 through 1,250). It checks frozen unsatisfiability, changes to ordinary state, queue push and deletion, then disabled output. Seed 313002 checks nonempty queue freedom in 128 draws. Replacing the eight-completion mass with one tripped line 28. csharp_badpin.sv fails at 4:24 with RAND_GUARDED_PIN, exit 4 and no header. LLVM 19.1.1 generator line/branch percentages on 125 nonempty cs312full graphs, two previews and two directed graphs were 93.55/69.37 in cpp_codegen_random.inc. compiler_csharp_packed passed 1/1 in 313.94 s. Separate instrumented replays matched stdout and reached 8/8 guards in t_constraint_cond and t_randomize_module_var.

## QUAL-213 | Integer powers in a bounded domain

Follow QUAL-168 and QUAL-177/178 with INTERVAL-056 Release CLI. Scalar relation selection and named-field identity checks now live in cpp_codegen_scalar_relations.inc. Reuse vsim_pow for the 32-bit integer operation then truncate. Directly sample the exponent for an active result. Only the inverse case with a disabled output and enabled input scans the range, with reservoir sampling among matching inputs. Limit the range to 65,536 representable integer values. No new solver dependency.

csharp_powers.sv uses repeated multiplication for exponents -3 through 10 and seed 314001 to check the four preimages of zero in a four-bit result for exponents 0 through 7. It checks both singleton and impossible inverse sets. Changing the emitted signed exponent flag to unsigned tripped line 25. The invalid 2-bit exponent range in csharp_badpower.sv failed at 5:3 with RAND_BOUNDED_POWER, exit 4 and no header. Icarus Verilog 12.0 independently checked the 22 arithmetic reference values. This reference tests arithmetic only. From the repository root with a fresh output name in a checked scratch directory, run

```sh
test -d tests/native && test -d "$scratch" && test ! -e "$scratch/oracle" &&
iverilog -g2012 -s t -o "$scratch/oracle" tests/native/csharp_power_reference.sv &&
timeout 60 vvp "$scratch/oracle"
```

LLVM 19.1.1 generator line/branch percentages on 127 nonempty cs313full graphs, three previews and two directed inputs were 93.29/69.78 in cpp_codegen_random.inc and 94.57/58.02 in cpp_codegen_scalar_relations.inc. Different file scopes preclude a coverage trend comparison.

compiler_csharp_packed passed 1/1 in 320.27 s. Separate instrumented replay of t_randomize_pow2 reached all six failure guards with 20, 30, 20, 20, 30 and 30 evaluations and matching output.

## QUAL-214 | Nested intervals and small joint distributions

Follow QUAL-168 and QUAL-177/178 with INTERVAL-057 Release CLI. The original nested driver checks successful randomization and prints the fields. Separately check the printed inequalities and the new directed csharp_mixedgraph.sv. Before the signed decoder change, the packed graph with a negative interval failed at line 23 with RAND_OBJECT_GRAPH and no header.

For two variables with three equally likely pairs, choosing a successor first produced 3063, 1541 and 1540 hits across 6144 draws with seed 315001. Joint sampling gave 2076, 2052 and 2016. The counts come from a separate traced copy of the pair experiment. The permanent test checks each bin in [1750,2350], a single feasible three-level chain, failed-draw rollback and negative bounds. Disabling joint sampling in the generated header tripped line 40. The graph oracle compared 4096 instances (1193 feasible, 2903 infeasible) against exhaustive search. This finite sample is not a distribution proof.

Rejection sampling uses at most eight independent uniform ranks. If none is legal, reservoir sampling over every legal rank prevents spurious failure. Aliased fields contribute once. The threshold of 4096 bounds fallback cost. Larger products keep the prior constructive algorithm with no uniformity guarantee. LLVM 19.1.1 generator coverage in cpp_codegen_graph_random.inc was 98.89% line / 64.16% branch on 128 nonempty cs314full graphs, one nested preview and one directed case.

compiler_csharp_packed passed 1/1 in 334.17 s. Instrumented replay of t_constraint_global_nested reached its only failure guard once. A separate check on the original vlt_sim.log required exactly one printed value per path, y in [1,5], val in [1,10], x in [5,15] and y < val < x. Observed y=3, val=7 and x=10.

## QUAL-215 | Ordered scalar domains

Follow QUAL-168 and QUAL-177/178 with INTERVAL-058 Release CLI. Require a unique topological order across all fields. Scan the remaining suffix for a witness for each candidate. Give each feasible candidate one ticket regardless of how many completions it has. The finite search uses at most 16 combined bits, with constant generated scratch space and a complete check before publication. Cycles, incomparable stages, non-bit fields and indexed solve targets require separate support.

csharp_chain.sv checks equal first-stage probabilities with one, two and four legal continuations (6144 draws, seed 316001), a three-variable order with four legal triples (4096 draws, seed 316002), and frozen fields. Replacing the first-witness break with continue weighted the choices by suffix count and tripped line 37. csharp_chain_oracle.cpp enumerates 64 initial triples times 8 enable masks against the four legal solutions (seed 316003, 200 feasible and 312 infeasible). csharp_badchain.sv rejects a cyclic order at 13:10 with RAND_SOLVE_CHAIN, exit 4 and no header. LLVM 19.1.1 generator coverage in cpp_codegen_scalar_relations.inc was 94.07% line / 60.18% branch on 128 nonempty cs314full graphs, two development previews and two directed cases.

compiler_csharp_packed passed 1/1 in 357.65 s. Instrumented replay of t_constraint_solve_before reached all 13 guards with matching output. The three conditional arms were exercised 6, 1 and 13 times. No supplemental pass credit.

## QUAL-216 | Struct and union storage

Follow QUAL-168 and QUAL-177/178 with INTERVAL-059 Release CLI. The member solver shares the existing struct_slice offset calculation. A 72-bit unpacked struct exercises cross-word storage and an immutable member. One backing value for the packed union preserves all aliases. Constrain the interior nibble of a 16-bit word and check free bits both above and below it. Draw only uncovered writable spans, deduplicate explicit sets and validate before committing.

csharp_members.sv ran 4096 draws, seeds 317001 and 317002. Replacing the second possible key with the first in the model header tripped line 46. An unsatisfied frozen member must preserve two other fields. csharp_badmembers.sv rejects overlapping views at 5:29 with RAND_MEMBER_DOMAIN, exit 4 and no header. This is an unsupported intersection, not a proof of unsatisfiability. LLVM 19.1.1 generator coverage in cpp_codegen_scalar_relations.inc was 93.84% line / 61.74% branch on 129 nonempty cs315full graphs, three previews and two directed inputs.

compiler_csharp_packed passed 1/1 in 414.54 s. Separate matching replays of t_constraint_struct and t_randomize_union reached all 13 guards ten times each. The independent check below found 10 distinct values in each of six sections and all 60 output rows consistent.

The original union driver prints values rather than comparing every alias. For a supplemental check set `log` to its vlt_sim.log in a verified run directory and run the following. It requires ten rows per section, binary widths, agreement across views and variation. This is a finite consistency check.

```sh
test -d "$(dirname "$log")" && test -f "$log" &&
awk '/^--- Test /{t++; next} /^(SimpleUnion|StructInUnion|UnionInUnion) /{
  gsub(/,/,""); n[t]++;
  if(t<=2){v=$4; good=("x"$4=="x"$6 && length(v)==32)}
  else if(t<=4){v=$8;good=("x"$4 $6=="x"$8 && length(v)==12)}
  else if(t==5){v=$4;good=("x"$4=="x"$6 $8 && length(v)==12)}
  else {v=$4;good=("x"$4=="x"$6 && "x"$4=="x"$8 && length(v)==12)}
  if(!good || v !~ /^[01]+$/){print "bad",NR;bad++}
  if(!seen[t,v]++)diff[t]++
} END{for(i=1;i<=6;i++){print i,n[i],diff[i];if(n[i]!=10 || diff[i]<2)bad++}if(bad || t!=6)exit 1}' "$log"
```

## QUAL-217 | Whole-array uniqueness

Follow QUAL-168 and QUAL-177/178 with INTERVAL-060 Release CLI. The upstream driver checks only the derived pair for distinctness and does not verify legal enum encodings. The directed test csharp_wholeunique.sv uses sparse labels 0, 2, 9 and 15. The base and derived declarations admit different pairs. Seed 318001 drives 4096 draws. Require each ordering between 1750 and 2350 times. A separate three-element array has only two legal labels and must retain its prior contents on failure.

Substituting the rank for its enum value tripped line 31. csharp_badunique.sv tests a satisfiable case with unequal per-index bounds. It must report unsupported (RAND_DOMAIN at 10:10 identifying rule 4:3, exit 4, no header), never unsatisfiable. LLVM 19.1.1 generator coverage in cpp_codegen_sequence_random.inc and cpp_codegen_random.inc was 96.92/65.93 and 93.41/69.33 percent line/branch respectively on 130 nonempty cs316full graphs, one inherited preview and two directed inputs.

compiler_csharp_packed passed 1/1 in 345.10 s. Separate instrumented replay reached the sole guard in t_constraint_unq_arr_derived 100 times with matching output.

## QUAL-218 | Fixed handle arrays and state queues

Follow QUAL-168 and QUAL-177/178 with INTERVAL-061 Release CLI. Bind explicit and foreach predecessor comparisons to the same strict order. An enabled range accepts repeated identities, while a strict order on repeated identities is infeasible. For order, split at frozen anchors and draw a sorted sample without replacement in each gap using Floyd's algorithm. Check all identities and strict comparisons before publishing. Reuse the existing child projection solver for the interval case.

csharp_objectarray.sv checks all four possible triples across 4096 draws (seed 319001) with hit counts required in [820,1228]. It also checks a frozen middle field, failure rollback, an impossible alias and a legal alias. Removing the duplicate identity check tripped line 50. A partial chain in csharp_badobjectarray.sv rejected with RAND_DOMAIN at 13:9 identifying rule 7:3, exit 4, no header.

The queue case csharp_queuebounds.sv has one legal value in the true branch and three in the false branch. Seed 320001, 4096 draws, require 810 to 1240 true. Also check vacuous loops, state edits, disabled selector, rollback and queue preservation. Skipping the first index tripped line 30. csharp_badqueuebounds.sv must reject longint queue with RAND_QUEUE_BOUNDS at 3:11, exit 4 and no header. LLVM 19.1.1 generator coverage in cpp_codegen_sequence_random.inc, cpp_codegen_scalar_relations.inc and cpp_codegen_random.inc was 96.92/66.00, 94.09/61.54 and 93.70/68.67 percent line/branch respectively on 132 nonempty cs317full graphs, two previews and five directed inputs. Generated simulator branch coverage unmeasured.

compiler_csharp_packed passed 1/1 in 369.14 s. Separate instrumented replays reached six of six guards on t_constraint_cls_arr_member and ten of ten on t_constraint_foreach with matching output.

## QUAL-219 | Guarded shift bounds and sibling identity

Follow QUAL-168 and QUAL-177/178 with INTERVAL-062 Release CLI. The original global mode driver only checks values if randomization succeeds. Require success directly in csharp_shiftlimit.sv, including sibling aliases and null handles. Require rollback across siblings if the last field is frozen outside its domain. Check named mode reads and writes, seed replay, and zero, 63, 64 and 65 as shift counts. Count bit 63 for 4096 samples at size 64 (seed 321001, require 1800 to 2300). Replacing a uniform masked draw with the mask itself tripped line 28. Reject a 65-bit target in csharp_badshiftlimit.sv at 10:9 with RAND_SHIFT_LIMIT, exit 4 and no header.

LLVM 19.1.1 instrumented generator coverage line/branch percentages for cpp_codegen.cpp, cpp_codegen_scalar_relations.inc and cpp_codegen_random.inc were 57.39/42.05, 72.64/50.09 and 88.38/65.59. Inputs were 133 nonempty cs318full graphs, both previews and two directed inputs. No generated model branch measurement.

compiler_csharp_packed passed 1/1 in 366.03 s. The initial replay skipped the seeded driver. In a separate copy of test_regress with the updated M10Qualification Python helpers, run velosim_contracts.py. Then from the original test_regress run that copy of velosim_reach.py with a fresh external directory and a text file listing both IDs, one per line. The new replay test failed before the fix. All 32 contract tests passed afterward. Combined Coverage.py reach module counts were 122/129 lines and 64/70 branches. Both real replays matched their outputs. t_constraint_global_randmode_subobj reached all four guards, including the two conditional checks. t_randomize_shift_distribution reached all eleven with the original +verilator+seed+1. This replay adds no pass credit.

## QUAL-220 | Nested object priority

Follow QUAL-168 and QUAL-177/178 with INTERVAL-063 Release CLI. Both original tests passed in preview before a stronger directed alias check failed. A child reached through the last sibling could override the enclosing object's preference. Assign one postorder rank per declaration and keep source order within each rank. csharp_objectpins.sv verifies alias and frozen leaf behavior, conflicting defaults, guarded propagation and rollback. Changing the solver to visit defaults in forward order tripped line 34. csharp_badobjectpins.sv must reject a guarded uint consequent at 9:35 with RAND_OBJECT_PINS, exit 4 and no header.

csharp_pins_oracle.cpp enumerates all 128 possible tuples per trial and maximizes the preference bit vector. Across 8192 trials (mt19937_64 input seed 322002 and draw seed 322003) it found 4202 feasible and 3990 infeasible cases with agreement on satisfiability, optimal preference rank and no prior storage writes. This checks a finite subset of the emitted solver. It does not cover path resolution or distribution. LLVM 19.1.1 generator line/branch percentages for cpp_codegen.cpp, cpp_codegen_graph_random.inc and cpp_codegen_random.inc were 57.39/42.12, 98.57/65.25 and 93.42/68.17. Inputs were 135 nonempty cs319full graphs, two previews and two directed inputs.

compiler_csharp_packed passed 1/1 in 390.90 s and reproduced both oracle counts. Separate instrumented replays reached all six guards 20 times in t_randomize_derived_this and all six 10 times in t_randomize_soft_cross_object with matching outputs.

## QUAL-221 | Nested predecessor constraints and interface construction

Follow QUAL-168 and QUAL-177/178 with INTERVAL-064 Release CLI. Keep the signed parameter constraint and fixed-array equalities in one staged child draw. The unguarded recurrence reaches an invalid subscript for each stride chain. The int or bit default then fixes each member by induction. csharp_previous.sv checks strides one and two, a disabled array and rollback of all three fields. Changing the computed rank offset from zero to one tripped line 30. csharp_badprevious.sv rejects a logic element at 9:9 identifying the rule at 3:3 with RAND_DOMAIN, exit 4 and no header.

In a separate reference probe an int, bit [7:0] and logic [7:0] array of length five were read at a live int index of -1. Verilator 5.050 (vUNKNOWN-built20261214) returned zero for all three. Icarus 12.0 returned unknown bits for all three. This disagreement is recorded separately from driver outcomes. The implementation here only accepts int and bit and makes no four-state claim.

The interface probe csharp_contractclass.sv checks base constructor argument forwarding, shared identity and inherited dispatch. Changing the implementation's input to shortint in csharp_badcontractclass.sv rejects at 15:1 with an incompatible Writable::write signature, exit 4 and no header. LLVM 19.1.1 generator line/branch percentages for cpp_codegen.cpp, cpp_codegen_sequence_random.inc and cpp_codegen_random.inc were 58.12/43.18, 96.77/65.68 and 93.47/68.50. Inputs were 137 nonempty cs320full graphs, two previews and four directed inputs. No generated model branch measurement.

compiler_csharp_packed passed 1/1 in 379.66 s. Separate instrumented replays reached 8/8 guards with matching outputs.

## QUAL-222 | Wide cyclic domains and packed reductions

Follow QUAL-168 and QUAL-177/178 with the INTERVAL-065 Release CLI. The original csharp_badcycle.sv now must reach its deliberate stop at 8 after successful randomization. The unsupported large restricted domain has its own negative, csharp_largecycle.sv at 8:9 (RAND_CYCLE_SIZE). Keep the smaller shuffle path. For full unsigned 17–32-bit domains, each translation, right xor-shift, odd multiplication and final mask-width XOR permutes the domain. The ten slots hold the cursor and nine fresh random keys. The cursor advances after verification. This does not sample every possible permutation. csharp_widecycle.sv checks two complete 131072-element cycles and a 4096-draw high-bit smoke check at width 32. Changing the multiplier to even in a disposable model tripped line 23.

The original t_constraint_redops checks XOR only. csharp_reductions.sv checks all three outputs by counting individual bits, frozen source and reverse constraints, impossible two-bit interior parity, rollback and iteration order across zero. Inverting the generated parity tripped line 19. csharp_badfold.sv rejects two different sources at 11:9 with RAND_REDUCTION. Both generator negatives returned 4 with no header. The original driver first exposed an unsigned descending loop exit after reduction support landed. The generated model reported a null pointer in Release and timed out at 60 s under sanitizers. After the sentinel change, clang++-19 -std=c++20 -O1 -g1 -fsanitize=address,undefined -fno-omit-frame-pointer with csharp_host.cpp on its isolated header exited 0 with the finish marker. No full-suite sanitizer claim.

LLVM 19.1.1 generator line/branch percentages for cpp_codegen.cpp, cpp_codegen_scalar_relations.inc and cpp_codegen_random.inc were 58.15/43.17, 92.55/60.88 and 93.65/68.51 on 141 nonempty cs322full graphs, two previews and four directed inputs. Generated model branch coverage unmeasured.

Separate instrumented replays reached 55/55 guards with matching outputs. compiler_csharp_packed passed 1/1 in 409.78 s.

## QUAL-223 | Dispatch through a base and nested enum domains

Follow QUAL-168 and QUAL-177/178 with INTERVAL-066 Release CLI. The original global mode failure covered three paths. A storage-free base blocked graph traversal, preparing a field mode sent a sibling graph to the interval solver and a polymorphic child was rejected even with a null default. An additional local test then exposed missing inclusive comparisons in graph intersections. csharp_dispatch.sv checks scalar and joint dynamic receivers, a frozen child, null and rollback. Changing the inclusive upper endpoint from five to six tripped line 35. csharp_baddispatch.sv rejects an inherited random field at 16:9 with RAND_OBJECT_GRAPH, exit 4 and no header.

csharp_family.sv distinguishes repeated types from repeated object identities. csharp_childcycle.sv checks RAND_CHILD_CYCLE on the handle declaration at line 6, exit 1. The original unsupported direct recursive declaration and sibling probes remain negative. csharp_structvalue.sv checks two sparse enum slices in a wide aggregate, ordinary state and field mode across 1024 draws and 10 frozen calls. Changing a declared code from two to one tripped line 20. The upstream t_randomize_method also exercises these paths with implicit class construction and aliases.

LLVM 19.1.1 generator line/branch percentages were 58.11/43.09 for cpp_codegen.cpp, 92.50/61.19 for cpp_codegen_scalar_relations.inc, 92.87/68.15 for cpp_codegen_random.inc and 98.33/65.56 for cpp_codegen_graph_random.inc. Inputs were 143 nonempty cs323full graphs, two previews and five directed inputs. Generated model branch coverage unmeasured.

Separate instrumented replays reached 38/38 guards with matching outputs. compiler_csharp_packed passed 1/1 in 434.14 s.

## QUAL-224 | Weighted implication trees and live sources

Follow QUAL-168 and QUAL-177/178 with INTERVAL-067 Release CLI. Collect hard singleton guards before selecting active literal weights. Preserve false branches as unconstrained when no implication fires. Reuse the runtime integer-mass sampler. Read collection members on each draw and treat each element as one ticket. In the single scalar path clip literal per-value bins to the feasible intervals. Reject partly clipped shared ranges because their relative mass may need fractional scaling.

csharp_distguard.sv checks stale values, rule order, a false chained implication, frozen contradiction and 4096 draws at seed 332001. Equalizing the two weights tripped line 32. csharp_disttables.sv checks declaration order, live updates, zero-mass exclusion and clipped endpoints over 4096 draws at seeds 333001 and 333002. Widening the clipped lower endpoint tripped line 33. These are finite distribution checks. csharp_badgate.sv rejects an unresolved guard at 10:9 with RAND_DIST_GUARD naming the rule at 5:3. csharp_badtable.sv rejects a short pattern at 3:7 with RAND_ARRAY_INIT. Both returned 4 with no header.

LLVM 19.1.1 generator line/branch percentages were 58.22/43.21 for cpp_codegen.cpp, 92.59/61.13 for cpp_codegen_scalar_relations.inc, 92.95/67.86 for cpp_codegen_random.inc and 96.67/65.47 for cpp_codegen_sequence_random.inc on 143 nonempty cs324full graphs, two previews and four directed inputs. Generated model branch coverage unmeasured.

compiler_csharp_packed passed 1/1 in 435.02 s. Separate instrumented replays reached 36/36 guards with matching outputs.

## QUAL-225 | Sequence exits, function calls and flat public access

Use QUAL-168 and QUAL-177/178 with INTERVAL-068 Release CLI. csharp_tailseq.sv separates production return, whole-sequence break inside repeat, and 10,000 tail calls. Replace generated goto exits by break and the nested repeat fails at line 20. csharp_vpi_host.cpp writes 256 byte values by flat VPI name and reads the dependent always_comb result in csharp_publicflat.sv. The adapter maps -fno-inline-funcs to native -fno-inline on separate SV functions. Replay requires matching emission policy and flags. Existing split process requests remain separate.

In a fresh pinned test_regress copy tools/M10Qualification/velosim_*.py, run python3 velosim_backend.py and then coverage run --branch --source=velosim_backend,velosim_reach velosim_contracts.py. The first coverage environment lacked distro. With PYTHONPATH=/usr/lib/python3/dist-packages, 33/33 passed. coverage json gave backend 208/225 lines and 115/122 branches, reach 108/134 lines and 62/74 branches. LLVM 19.1.1 generator coverage on 145 nonempty cs325full graphs, two previews and two directed graphs measured cpp_codegen.cpp 58.39/43.46 and csharp_uhdm.cpp 51.67/39.58 percent line/branch. Model branch coverage unmeasured. The alternate source branch of t_randsequence_svtests still declares duplicate productions. No VERILATOR macro substitution.

compiler_csharp_packed passed 1/1 in 448.69 s. Separate instrumented replays reached 8/8 guards with matching outputs.

## QUAL-226 | Inherited constraint activation and equality alternatives

Use QUAL-168 and QUAL-177/178 with INTERVAL-069 Release CLI. One mask belongs to the entire dynamic object, with stable base offsets. A child has its own mask. Sample the two equality rectangles by branch and integer rank. An inclusive maximum rank handles even 2^64 tuples. Keep only the first copy of the diagonal. Check the original relations and enabled or frozen domains before publication.

csharp_equalchoice.sv checks 6,000 draws at seed 340001 and exercises aliasing, negative pins, disabled fields, contradictory masks and child rollback. Counting the diagonal twice tripped line 32. csharp_badchoice.sv rejects unrelated equality pairs with RAND_DOMAIN naming axes at 4:3. In an independent scratch directory compile tests/native/csharp_equal_oracle.cpp with clang++-19 -std=c++20 -O2 -fsanitize=undefined,address -fno-sanitize-recover=all -fprofile-instr-generate -fcoverage-mapping and the native/compiler include path. Seed 340002. Exhaustively enumerate expected tuples for interval triples in [-2,2]. Each of 2,913 feasible sets matched the observed support of 2,048 draws. All 462 empty triples rejected. Also ran 4,096 full-width draws and malformed range checks. No sanitizer finding. This finite test cannot establish global uniformity.

LLVM 19.1.1 measured 32/32 lines and 28/28 branches of draw_equal_choice itself, excluding helper lambdas. The entire runtime header measured 2.02% lines in this isolated oracle. Generator line/branch coverage on 147 nonempty cs326full graphs, one preview and two directed probes was 58.45/43.48 for cpp_codegen.cpp, 93.17/68.12 for cpp_codegen_random.inc and 96.67/65.47 for cpp_codegen_sequence_random.inc. Model branch coverage unmeasured.

compiler_csharp_packed passed 1/1 in 466.82 s. A separate instrumented replay reached 21/21 guards with matching output.

## QUAL-227 | Queue dimensions, coupled lengths and handle growth

Use QUAL-168 and QUAL-177/178 with INTERVAL-070 Release CLI. Clip the allowable queue sizes and scalar interval to the live domains before drawing a pair. With two contiguous intervals and a single monotone comparison the clipped rectangle is at least half feasible. Reject illegal points and check the original strictness again before committing. Retain handle identity on growth and stage copies of each distinct child's scalar and sequence values, including aliases. Repeated null slots remain null. Failure rolls back candidate data. RNG advancement on failure is outside the storage rollback contract.

csharp_queuegrowth.sv checks 6,000 pairs at seed 345001, frozen operands, retained aliases and child rollback. Changing staged length from five to four caused a stop at line 54. csharp_ragged.sv checks rows of lengths two, one and zero at seed 345002. csharp_badgrowth.sv rejects open-ended growth at 10:9 with exit 4 and no header. LLVM 19.1.1 generator line/branch percentages on 147 nonempty cs326full graphs and four additional inputs were 58.66/43.63 for cpp_codegen.cpp, 88.55/65.05 for cpp_codegen_random.inc and 97.88/65.94 for cpp_codegen_sequence_random.inc. Model branch coverage unmeasured.

compiler_csharp_packed passed 1/1 in 485.87 s. Separate instrumented replay of t_randomize_queue_size reached 21/21 guards with matching output.

## QUAL-228 | Fixed grids with guarded predecessor constraints

Use QUAL-168 and QUAL-177/178 with INTERVAL-071 Release CLI. For each coupled axis subtract index times the minimum spacing. Paths from the first and to the last cell give every residual the same legal interval. Sample independently within that interval and reject out-of-order edges. A total ordering consistent with the edges has probability at least 1/24 for components of at most four cells. Generate the audit independently in original coordinates before committing. Packed overflow can break monotonicity, so reject possible wrapping additions.

t_constraint_unpacked_array discards randomize return values. A supplemental generated copy replaced every discarded call with an abort on failure and a count on success. All 440 succeeded, with 44 valid coordinates. No driver edits or additional pass credit. csharp_grid.sv requires 128 successful draws at seed 350001 with all 12 coordinates checked per draw, then verifies a frozen conflict. A preview missing the second slice's first-axis edge and an isolated deletion of the corresponding comparison both stopped at line 31. csharp_badgrid.sv rejects potential wrap at 29:5 with exit 4 and no header. LLVM 19.1.1 generator coverage on 148 nonempty cs327full graphs and three grid inputs measured 58.75/43.69 percent line/branch for cpp_codegen.cpp, 91.63/67.12 for cpp_codegen_random.inc and 94.97/62.25 for cpp_codegen_sequence_random.inc. Generated model branch coverage unmeasured.

compiler_csharp_packed passed 1/1 in 519.8 s. Instrumented replay of t_constraint_unpacked_array reached 8/8 guards with matching output. Counts were 10, 10, 18, 18, 16, 16, 16 and 16.

## QUAL-229 | Compiled startup code and truncation of random concatenations

Use QUAL-168 and QUAL-177/178 with unchanged INTERVAL-071 CLI. The old t_sys_random_concat simulated but failed its source glob. For default C# host builds the packed reader now writes the actual untimed initial body using --split-initial BASENAME DIRECTORY, included between initial settling and the next settle. Existing files block generation. Delayed schedules stay in the header. The adapter records the fragment digest. Replay checks the include, digest and compiler arguments and reports guard sites by file.

For homogeneous unseeded $random words and identical constant bit extractions the final store consumes the least-significant operand first, also drawing discarded words. Only destination bits are packed. The six assignment lines in an isolated comparison of the same t_sys_random_concat graph dropped from 2,029 to 594 bytes. This is source size only. csharp_stream.sv checks 256 seeds against sequential calls, widths 7, 64 and 75 and bit 17 zero-extended after concatenation. Clang 19 Release with -fsanitize=address,undefined -fno-sanitize-recover=all passed. Changing continue to break on discarded words stopped the probe at line 20.

Run velosim_contracts.py in a fresh pinned test_regress with the adapter installed, as in QUAL-177. Two new or extended checks failed against the previous adapter and all 34 passed afterward. coverage.py measured line/branch counts of 215/233 and 120/128 for velosim_backend.py, 131/161 and 77/94 for velosim_reach.py. LLVM 19.1.1 on 149 nonempty cs328full graphs, stream probes and two preview drivers measured 58.68/43.65 percent for cpp_codegen.cpp and 62.34/45.71 for csharp_uhdm.cpp. Generated model branch coverage unmeasured.

compiler_csharp_packed passed 1/1 in 542.9 s. Separate instrumented replay of t_sys_random_concat reached 6/6 guards in the compiled startup fragment with matching output.

## QUAL-230 | Negative compilation against a golden diagnostic

Use QUAL-168 and QUAL-177/178 with INTERVAL-072 CLI. The pinned reference in V3Randomize.cpp checks fixed array element count for projected reductions and uses a strict greater-than limit. The adapter previously refused all expected compile errors. This supported path requires both fails=True and a golden filename, and exactly the explicit size limit option. The pinned Python driver owns golden comparison. A first preview failed on CRLF. With LF the unchanged driver accepted the method caret, source, extent 32 and limit 16 at 16:22. Independently compare the actual log to the pinned .out after only the driver's Exiting due to normalization. Require status 1, no signal, no graph and no executable. No simulation credit.

The new contract test failed before the adapter change. All 35 passed after it with coverage.py counts of 224/242 lines and 124/132 branches on velosim_backend.py. csharp_limits.cmake checks an unrestricted cached graph, an exact limit, three malformed limits and an ordinary sum. INTERVAL-072 records the generated property campaign, mutation and managed coverage.

compiler_csharp_packed passed 1/1 in 528.1 s. cs331full observed the expected fatal diagnostic and a matching normalized log. Hashes in verification/m10/csharp-reduction-limit.json.

## QUAL-231 | Independent packed sets and nonzero wide fields

Use QUAL-168 and QUAL-177/178 with INTERVAL-073 CLI. The old reader refused the new graph at constraint A. Resolve enum label identity against its actual typespec and use interval intersection for positive finite alternatives. Above 62 bits the scalar path only accepts supports with a finite low upper bound. Above 64 bits use a separate nonzero draw for independent unsigned vectors. Fill each limb, normalize the top word and retry only zero. Frozen fields must satisfy the same predicate.

All 25 calls in the original source succeeded in the preview. csharp_packedset.sv checks 512 draws at 358001 for coverage of all 131 bit positions in both states, sparse enum and union support, packed reduction, frozen conflict and rollback. Limiting draws to one limb stopped at line 45. The original probe passed ASan and UBSan with clang++-19 -O3 -fvectorize -fslp-vectorize -fsanitize=address,undefined -fno-sanitize-recover=all. csharp_badpackedset.sv rejects a wider inequality at 27:9 with RAND_DOMAIN and no header. LLVM 19.1.1 generator coverage on 150 nonempty cs330full graphs and three extra inputs measured 58.70/43.71 percent line/branch on cpp_codegen.cpp, 93.26/67.76 on cpp_codegen_random.inc and 97.72/65.92 on cpp_codegen_sequence_random.inc. Model branch coverage unmeasured.

compiler_csharp_packed passed 1/1 in 513.05 s. Separate instrumented replay reached 5/5 guards 25 times each with matching output.

## QUAL-232 | Mixed queue and dynamic row constraints

Use QUAL-168 and QUAL-177/178 with INTERVAL-074 CLI. Preserve each current row length, intersect positive point sets with signed bounds, check coordinates before access, and stage every write. The first scratch model printed the expected marker but csharp_rowdomain.sv stopped on line 42. Its runtime axes used zero minus one for a static end, so both loops decremented from zero after the first visit. Runtime axes now always advance. No credit for that preview.

csharp_rowdomain.sv seed 360001 checks 4, 3 and 4 visits with empty and singleton rows, a non-leading fixed coordinate, intersecting signed restrictions, and a missing-cell failure with sibling rollback. Removing the row coefficient from both generated sample and validation stopped at line 39. The intact probe passed clang++-19 -O3 -fvectorize -fslp-vectorize -fsanitize=address,undefined -fno-sanitize-recover=all. csharp_badrowdomain.sv rejects joint resizing at 11:10 with exit 4 and no header. LLVM 19.1.1 generator coverage over all 151 nonempty cs332full graphs plus these two and the mixed upstream graph measured line/branch percentages of 59.14/44.14 on cpp_codegen.cpp, 93.09/67.49 on cpp_codegen_random.inc and 97.80/66.04 on cpp_codegen_sequence_random.inc. Generated model branch coverage unmeasured.

compiler_csharp_packed passed 1/1 in 511.49 s with pinned333b. Separate instrumented replay reached all 15 guards with matching output. The four loops checked 8, 12, 14 and 8 elements over two draws and each of the 11 other guards ran twice.

## QUAL-233 | Guarded constraint sets and state pins

Use QUAL-168 and QUAL-177/178 with INTERVAL-075. The initial graph rejected implications, state-dependent cancellation and mixed inline literal and enum pins. A preview failed because sized pin values did not reach the same unsigned constant representation. The final graph preserves the enum label and sized unsigned literal. Split live antecedents into disjoint regions and validate original restrictions on staged candidates. Shuffle region order without replacement. Exhaust preferred or vacuous regions before a conflicting frozen value can relax a single guarded preference. The independent pin solver cancels earlier soft predicates by storage identity under the current nonrandom selector.

csharp_guardtree.sv seeds 363001, 364001 and 364002 test child preference cancellation with and without a hard replacement, both conditional arms, alternate feasible regions, soft priority, forced relaxation and rollback. Removing std::erase_if(_pins.soft,...) stopped the probe at line 60. The intact probe passed clang++-19 -O3 -fvectorize -fslp-vectorize -fsanitize=address,undefined -fno-sanitize-recover=all. csharp_badguardtree.sv rejects a cyclic companion at 2:1 with RAND_GUARD_TREE and no header. LLVM 19.1.1 generator coverage over 152 nonempty cs333full graphs plus these two and the upstream implication graph measured line/branch percentages of 59.14/44.13 on cpp_codegen.cpp, 93.33/67.17 on cpp_codegen_random.inc, 97.80/65.98 on cpp_codegen_sequence_random.inc and 97.11/63.68 on cpp_codegen_graph_random.inc. Generated model branch coverage unmeasured.

The preliminary cs334full passed 154/165 in 525 s but compiler_csharp_packed failed after 221.16 s compiling the independent pin oracle. Restore the four-argument bind contract using the prior bit or full-word maximum as the default while supplying explicit maxima for narrower words. The unchanged pin oracle passed 4,202 feasible and 3,990 infeasible cases. Reran the generator coverage, mutant and sanitizer checks with the correction. The independent build334b passed compiler_csharp_packed 1/1 in 518.48 s. Fresh cs334bfull retained the same 154 passing IDs. The separate implication replay reached 35/35 guards with matching output, 34 ten times each and the array guard 40 times.

## QUAL-234 | Element and record solve order

Use QUAL-168 and QUAL-177/178 with INTERVAL-076. Expand static and foreach dependencies by declaration, index and member. Check acyclicity before emission. For the supported selector-dependent constraint choose a feasible selector uniformly before drawing from the selected array support. Independent unconstrained fields need no distribution change. Reject cyclic edges with RAND_ELEMENT_CYCLE at 11:10 in csharp_badelementorder.sv without a header.

csharp_elementorder.sv seed 368001 requires 4,096 successful draws, 16,384 array visits, all four combinations of packed and unpacked bits, 850 to 1,200 hits per mode and 32 draws with frozen data. Forcing the one-in-four selector equality branch off stopped at line 54. The original passed clang++-19 -O3 -fvectorize -fslp-vectorize -fsanitize=address,undefined -fno-sanitize-recover=all. LLVM 19.1.1 generator line/branch coverage on 153 nonempty cs334bfull graphs plus both probes and the new upstream graph measured 59.55/44.53 percent on cpp_codegen.cpp, 93.76/66.71 on cpp_codegen_random.inc, 97.74/66.05 on cpp_codegen_sequence_random.inc and 97.11/63.53 on cpp_codegen_graph_random.inc. Generated model branches unmeasured.

Release build335 and pinned335 passed compiler_csharp_packed 1/1 in 540.67 s. The separate t_randomize_solve_before_foreach replay matched output and reached all five guards 20, 24, 20, 100 and 20 times. See verification/m10/csharp-element-order.json.

## QUAL-235 | String tuple and aggregate array draws

Use QUAL-168 and QUAL-177/178 with INTERVAL-077. Separate the seven aggregate forms when diagnosing t_randomize_array. Keep original drivers intact. A preliminary fixed struct default put the literal in the low member alone. csharp_shapes.sv checks both members before randomization, six packed values, four fixed record elements, four ragged record cells per draw, retained nulls and an alias across two handle arrays. An early directed probe incorrectly used flat indices on a multidimensional word. The corrected probe assigns to a flat 192-bit word before inspecting each limb. Seeds 382001 and 382002.

csharp_tuples.sv uses 372001 and checks traversal order, cardinality and variation of all six leaves across sixteen draws. Removing the component separators from generated key expressions stopped at line 18. Both probes passed clang++-19 -O3 -fvectorize -fslp-vectorize -fsanitize=address,undefined -fno-sanitize-recover=all. LLVM 19.1.1 generator line/branch percentages over 154 nonempty cs335full graphs plus these probes and t_randomize_array measured cpp_codegen.cpp 59.37/44.37, cpp_codegen_random.inc 93.49/66.73, cpp_codegen_sequence_random.inc 97.77/66.01 and cpp_codegen_graph_random.inc 97.11/63.53. Generated model branch coverage unmeasured.

Release build336 and pinned336 passed compiler_csharp_packed 1/1 in 536.18 s. The separate t_randomize_array replay matched output and reached all 18 guards for a total of 348 visits, including 22 visits across the eleven three-dimensional keys in two rounds. See verification/m10/csharp-aggregate-arrays.json.

## QUAL-236 | Factored scalar arithmetic and signed exponents

Use QUAL-168 and QUAL-177/178 with INTERVAL-078. Existing interval, packed and weighted solvers stay separate. For supported pure integral hard predicates, identify connected variables and intersect necessary constants, slices and ordered bounds. A required nonzero AND factor containing a common unsigned 32-bit shift distance can exclude shifts of 32 or more when all participating shifts zero-fill and the other factor is a word XOR. Retain original conditions and verify them on staged values. Reject fully frozen contradictions first. A preview exhausted search on a frozen value in a larger component. csharp_words.sv now checks that failure without publication alongside an overlapping mask conflict and an impossible small square. Exhaust candidate products through 4,096 using reservoir selection. Larger products use up to 65,536 proposals per component followed by an explicit RAND_WORD_SEARCH error at the invocation site available during preparation. An exact sampler over arbitrary coupled domains remains open.

Seed 386001 exercises 1,024 draws including both signed roots and nested powers. Changing the generated empty-reservoir result to success failed at line 54. Intact csharp_words.sv passed clang++-19 -O3 -fvectorize -fslp-vectorize -fsanitize=address,undefined -fno-sanitize-recover=all. LLVM 19.1.1 line/branch coverage over 155 nonempty cs336full graphs, the upstream operator graph, words and wordbudget measured cpp_codegen.cpp 59.70/44.60, cpp_codegen_random.inc 93.49/66.76, cpp_codegen_sequence_random.inc 97.77/66.01 and cpp_codegen_scalar_relations.inc 93.86/64.13 percent. Generated model branches unmeasured.

### Upstream arithmetic counterexample

The constraint in t_constraint_operators.v explicitly casts the quotient to int. The line 105 guard omits the cast. For x = -1385740287 and unsigned b = 2563441868, the signed left quotient is -1, the unsigned right quotient is 2 and an unsigned context changes the left quotient to 2. Icarus 12.0 independently reported signed=-1 unsigned_rhs=2 cast_ne=1 uncast_eq=1. Reproduce with iverilog -g2012 -s t -o cast.vvp tests/native/csharp_wordcast.sv and vvp cast.vvp from the repository root with a fresh output. The permanent reproducer prints CAST_OK. Do not add an implicit unsigned constraint or change upstream sources.

In an isolated copy of generated Vt.h, immediately before the class randomize call, seed the instance engine with each unsigned integer 1 through 256. Also run once without overriding the engine. Log the signed x and unsigned b from the instance immediately after the call. Independent integer recomputation found zero violations of the cast inequality and seven matches of the uncast equality. Exactly these seven runs stopped at 105, the default and seeds 76, 116, 125, 177, 193 and 217. No additional driver credit.

Release build337 and pinned337 passed compiler_csharp_packed 1/1 in 538.6 s. The original arithmetic driver moved from elaboration failure to simulation failure at line 105. The standalone cast check also compiled with zero errors and warnings in Slang 12.2.0+1130e4d42. That tool rejects the unparenthesized consecutive unary operators of the upstream source at lines 52 and 116. See verification/m10/csharp-word-predicates.json.

## QUAL-237 | Retained handle sequence members

Use QUAL-168 and QUAL-177/178 with INTERVAL-079. Stage the target length and project the constraints over the retained objects. No new class objects can be inferred from new array slots. A frozen contradiction or null in the retained prefix fails the entire draw. A null outside the retained prefix is irrelevant. Preserve alias identity across the commit.

csharp_retained.sv seed 391001 checks 128 successful calls with 384 member visits, two failed draws before truncation, alias preservation and failed growth. Allowing nulls to pass during projection triggered the line 25 stop. Intact code passed clang++-19 -O3 -fvectorize -fslp-vectorize -fsanitize=address,undefined -fno-sanitize-recover=all. Reject csharp_badretained.sv at 16:9 with CLASS_HANDLE_ORDER and no header. LLVM 19.1.1 generator line/branch percentages on 155 nonempty cs336full graphs plus the original handle case and both probes measured cpp_codegen.cpp 59.50/44.52, cpp_codegen_random.inc 93.51/66.71, cpp_codegen_sequence_random.inc 97.77/66.01 and cpp_codegen_graph_random.inc 97.11/63.53. Generated model branches unmeasured.

Slang 12.2.0+1130e4d42 checked each SystemVerilog source separately using its default options. It accepted the positive probe and rejected the unmodified t_constraint_global_cls_arr.v at 32:26 for Foo >= int. The corresponding VeloSim diagnostic begins at 32:11. Slang separately rejects t_randsequence_svtests.v at 173 for the duplicate production add and the two unresolved symbols sub_a and sub_b. These upstream drivers remain failures. The report records source and executable SHA-256 values. No Slang comparison counts as a simulation.

Release build338 and pinned338 passed compiler_csharp_packed 1/1 in 554.08 s. See verification/m10/csharp-retained-handles.json for phase results and independent comparisons.

## QUAL-238 | Projected records with nested containers

INTERVAL-080 binds record columns for class-local bit/int members through 32 bits, including fixed, dynamic, queue and typed associative storage. A sparse write materializes default siblings without overwriting them. Apply membership domains to live cells, validate after sampling and retain non-rand state. Empty rows impose no element obligations. The bounded fixed-owner string map projection supports up to 64 separate dictionaries. Arbitrary aggregate construction and object identity are outside this projection.

Follow QUAL-168, QUAL-177/178 with the same first-run 165 IDs and 300/900 second phase budgets. csharp_columns.sv failed elaboration on pinned338. The new probe uses seeds 401001 and 401002 across 128 draws with six dynamic cells and seven mixed cells checked per draw. It also checks empty versus populated inconsistent domains, rollback, queue patterns, sparse sibling creation, absent keys and independent row maps. Slang 12.2.0+1130e4d42 accepted the probe and original source with no errors or warnings. The generated probe passed clang++-19 -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fprofile-instr-generate -fcoverage-mapping. Omitting sibling insertion from a disposable header stopped at line 44. LLVM 19.1.1 line/branch percentages were 74.28/54.84 for this generated Vt.h. For the instrumented reader, use a separate header per input over 157 nonempty cs338full graphs and the two new graphs. 158 generated and the invalid ordered handle comparison returned 4. cpp_codegen.cpp measured 60.01/45.04 and cpp_codegen_sequence_random.inc 97.80/66.57. The initial coverage harness reused a destination and the stale-output guard correctly refused 157 replacements. These measurements use fresh outputs.

The original t_constraint_struct_complex replay matched output with 122 visits across 38 of 40 guards. The allocation at line 199 is inside the foreach at 198 on an initially empty dynamic array. Lines 320 and 321 therefore have zero original visits. In a disposable copy of generated Vt.h with SHA-256 3a65575326d3f41b78e197c62747a43182e4c9a37123c147590241ec3550f799, duplicate allocation lines 1197–1200 after line 1190. Rebuild via the same upstream_host.cpp and four host defines, adding LLVM profiling at -O0. The output matched and the two checks ran nine and three times respectively. A preliminary mutation using the old offsets landed in an uncalled print routine and survived. In the populated copy, insert f_s_dyn_arr_arr[0][0]=0 or f_s_dyn_arr_a[0]=0 separately at the start of the second m_self_test (after line 1592). Both mutants exited 1 at the corresponding source lines 320 and 321. The upstream header hash was unchanged. Supplemental executions earn no extra passes.

Release build339 and pinned339 passed compiler_csharp_packed 1/1 in 544.64 s. See verification/m10/csharp-record-columns.json for phase results and independent comparisons.

## QUAL-239 | Protected identifiers and conflict reporting

The original protected driver was unsupported in cs339full. The new adapter test failed before the change. Forward only the complete keyed pair from the pinned C# channel via the worker's scoped environment. Restore it on success or failure. Keep the existing rejection for partial options, other channels and protected libraries. C# INTERVAL-081 applies the projection at packed serialization. Generated warnings still come from the solver's actual conflicting locations. The reader omits raw predicate text on the explicit redaction marker. Ordinary warnings still include it.

Use the same two-state 165 IDs as QUAL-178, flags and isolation as QUAL-238. For adapter checks, in a fresh pinned test_regress install velosim_backend.py and velosim_results.py per QUAL-168. Run PYTHONPATH="$PWD" python3 -B "$tools/velosim_contracts.py" from there with the campaign-specific VELOSIM_CSHARP_* variables unset and tools pointing to tools/M10Qualification. Omitting PYTHONPATH prevented two driver imports. Leaking campaign overrides into fixture defaults broke eight stub assumptions. With the prescribed isolated environment all 36 passed, also under Coverage.py 7.17.0 run --timid --branch (243/262 statements and 134/144 branches of velosim_backend.py).

The protected driver's original log and upstream golden shared SHA-256 43530c9435278c5002f962add77921eb73b31c4bd895854685e03b8ccdd5c82a. The replay reached its sole failure guard once. Inspection of the deserialized graph found 148 nodes with one nonempty source identifier PSTByA and five redacted predicate sites. The ten warning locations were lines 11 and 12 twice each, 16 four times, 26 and 27 once each. The fixture key was absent from the event ledger and checked logs. The generated header and split startup fragment contained none of the inspected user class, constraint or method names. Caller-selected filenames still identify the test. Literal program messages are deliberately preserved. Treat identifiers as obfuscated, without any guarantee of secrecy.

Replay upstream_host.cpp on a separate copy with clang++-19 -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fprofile-instr-generate -fcoverage-mapping and the four recorded host defines. No sanitizer finding. The quiet plusarg removed just the ten lines. Appending the enabling plusarg restored the exact output. Altering only the projected warning symbol produced ten mismatches despite normal exit. LLVM 19.1.1 measured 60.26/35.96 percent line/branch on generated Vt.h and 93.49/66.70 on cpp_codegen_random.inc in the separate reader replay over 158 nonempty cs339full graphs and two protected probes. One invalid handle ordering returned 4 as expected.

### Seven unresolved contracts

Run the exact sources separately through Slang 12.2.0+1130e4d42 and the same pinned CLI and reader, then clang++-19 -std=c++20 -fsyntax-only with csharp_host.cpp where generated. See supplementalChecks in the JSON for actual exit codes. These probes never earn driver credit.

| Driver | Evidence and disposition |
| --- | --- |
| t_constraint_global_cls_arr | Raw Foo handle ordered against an integer at 32. Slang and VeloSim reject it. See QUAL-237. |
| t_constraint_operators | Stops at 105 on this draw. The source checks an uncast quotient against a differently typed constraint. See QUAL-236 and the independent cast probe. Keep the seed. |
| t_randsequence_svtests | The non-VERILATOR path duplicates add and refers to undeclared sub_a and sub_b. Slang rejects it too. |
| t_randomize_inline_var_ctl_unsup_1 | Slang rejects a non-property expression. Reader returns RAND_ACTIVATION. |
| t_randomize_inline_var_ctl_unsup_2 | Slang accepted. Managed elaboration, generation and C++ syntax passed. The generated code invokes the static factory and selected activation. |
| t_randomize_method_types_unsup | Slang accepted. C# rejects mixed nested dynamic sizes and state-dependent bounds at 20 and 25. |
| t_randomize_null_unsup | Slang accepted. C# rejects wildcard associative storage at 24. Null feasibility over the complete set remains unqualified. |

The last four drivers pass fails=test.vlt_all together with Verilator-specific error goldens. In the VeloSim scenario vlt_all is false. Keep those contracts unresolved. Do not manufacture a successful compile with an error log, skip the golden, or impersonate Verilator.

Release build340 and pinned340 passed compiler_csharp_packed 1/1 in 549.91 s. See verification/m10/csharp-protected-identifiers.json for phase results and independent comparisons.

## QUAL-240 | Wildcard storage and two false positives in real arithmetic

### Correction to historical counts

At QUAL-239 the original drivers **t_math_real_random** and **t_randomize_real** both reported success while checking the wrong program. The former stored each real sum as one bit and compared seven extracted bits with zero. The latter assigned a one-bit draw to a real member and evaluated both 1000 × 0.4 thresholds as 1000 × 0. Exclude both from semantic credit at that revision. The raw result remains 158/165 with at most 156 after these two exclusions. Both drivers were in the original 48 passes. Neither contributes to the 110 recoveries among the original 117 failures. Previous campaign logs remain historical driver outcomes. No claim that all other results have been independently proved.

I matched the two driver IDs, their hashes and recorded elapsed seconds to the retained models for all 62 reports from QUAL-178 through QUAL-239. Each pair had the same seven one-bit comparisons against zero, the same one-bit random member and the same two zero multipliers. The evidence records the 124 invalid pass outcomes by run. Match corresponding generated files in obj_velosim using the paired velosim.json driver_sha256 and seconds fields. Search Vt.h and the split startup fragment for a one-bit sum mask compared with zero, uint8_t f_m_real and the product of 0x3e8ULL and 0x0ULL. For the baseline, this lowers the upper bound from 48 to 46. Reproducing the driver status alone would have missed both defects.

A directed illegal wildcard key m.a[1.5] first exposed the fabricated index. The companion variable case also failed because a real declaration lost its type. With INTERVAL-082 both are rejected with WILDCARD_KEY. Variable strings fail the same way. Slang 12.2.0+1130e4d42 independently rejected those operand kinds and first() on [*]. A 96-bit nonzero high limb is legal in Slang but unsupported in this map storage, so the reader rejects it. Normal two-state keys use the expression's unsigned bits with no sign extension. Leading zero limbs in wide literals may be dropped only after checking all higher words. See [IEEE 1800-2017 section 7.8.1](https://fpga.mit.edu/6205/_static/F23/documentation/1800-2017.pdf#page=156).

### Check-only activation

The existing check_only marker and receiver dispatch suffice. Under [sections 18.5.9 and 18.11.1](https://rfsoc.mit.edu/6S965/_static/F24/documentation/1800-2017.pdf#page=537), only active object members extend a solve. Calling randomize(null) activates none. Leave stored handles and integer containers alone and evaluate supported receiver constraints after its pre callback. Do not recurse into child constraints or hooks. The directed test checks an allocated child that fails its own check and an initially null child. Clearing the map, checking a child recursively and skipping the receiver predicate in isolated generated copies stopped at lines 44, 49 and 41. The signed byte sweep exercised all 256 keys, high words, collisions, reads, deletion and membership. General array constraints in check-only calls and wildcard draws remain unsupported.

The unmodified source t_randomize_null_unsup.v now completes C# elaboration, packed generation and native compilation. Instrumentation recorded one invocation of each of the six check-only methods. The standalone host then exits 3 with VSIM_MISSING_FINISH because the source has no finish task. Its original driver only asks for lint and still supplies a Verilator-specific error golden. This probe earns no driver credit.

### Independent binary64 checks

Real types and numeric operations reuse the existing packed binary64 runtime. The unconstrained class path draws finite binary64 encodings from its seeded mt19937_64 engine. It resamples exponent 2047 and includes subnormals and signed zeros. This is a distribution over representations, with no claim of uniform numeric spacing or constrained real support. Slang's default mode rejected rand real in both the new test and the upstream driver. Both passed with --std 1800-2023. A separate constrained real probe t_constraint_unsup.v was rejected at line 9. That vlt-only source is outside this group.

Use the original sources under pinned test_regress/t and pass each to the C# CLI with --no-skip-identical --uhdm and a fresh graph name. Run velosim_csharp_uhdm graph.uhdm Vt.h in a fresh directory for each. For a sanitizer replay compile tests/native/csharp_host.cpp with clang++-19 -std=c++20 -O1 -pthread -fsanitize=address,undefined -fno-sanitize-recover=all -fprofile-instr-generate -fcoverage-mapping, including the model directory and native/compiler. For the clocked real sum use tools/M10Qualification/upstream_host.cpp with VS_TIMING_LOOP=0, VS_SELF_DRIVEN=0, VS_SIM_TIME=1100ULL and VS_MULT=1ULL. Use a unique LLVM_PROFILE_FILE for each execution. No sanitizer finding in the reported checks.

For t_math_real_random, all seven comparison sites executed once. Print the stored sums just before those comparisons as 16 lowercase hexadecimal digits in source order. Independently run dotnet fsi --exec tools/M10Qualification/RealSums.fsx from the VeloSim root. Its exact integer input model and binary64 arithmetic reproduced all seven words, including the 96-bit and 128-bit paths. Flipping the low bit of each stored sum individually in a disposable model stopped at each corresponding source line 63 through 69.

For t_randomize_real, the negative-count guard executed once and the bit-count guard 64 times. Printing the accepted encodings, one lowercase 16-digit hex word per line with LF, yielded 1,000 samples. Independently initialize std::mt19937_64 with 0x9e3779b97f4a7c15ULL, seed a second engine with the first result and discard values whose bit_cast<double> fails std::isfinite. All 1,000 words matched this replay. There were 516 negative values and 469 to 527 set bits per column. Clearing bit zero or the sign bit on publication independently triggered the original errors. Removing nonfinite filtering survived the initial 4,096-sample directed test. The first nonfinite proposal on seed 406003 was draw 6,482. The permanent 8,192-sample test kills that mutant at line 21 and checks reseeding.

Separate scratch copies of the actual cs341cfull headers instrumented only for hexadecimal capture, compiled under the original -O3 host configuration, reproduced the seven sums and 1,000 words byte for byte.

### Build and scope

Repeat QUAL-168 and QUAL-177/178 in fresh output trees with INTERVAL-082. Keep the same two-state flags, 165 IDs, two workers, extended phase timeouts and no retry credit. In an initial build the wildcard storage check stopped at line 44 because the 64-bit index had been folded to a 32-bit constant. A broader expression change broke the fixed-slot identity check. The first 165-driver preview lost t_std_randomize (157/165) and CTest rejected csharp_tuple. Restricting expression preservation to associative maps and unresolved class paths restored both. The second preview passed 158/165 and CTest but retained the two real-valued false positives. Neither preview receives qualification credit.

With the real corrections, pinned341c and build341c passed compiler_csharp_packed 1/1 in 569.97 s. Original cs341cfull reported 158/165 in 504 s with zero new driver passes or losses since QUAL-239. Both real drivers now execute genuine checks. The seven unresolved contracts at QUAL-239 remain open. The full 2,238 gate and four-state mode were not run.

Coverlet and CsCheck details are recorded in INTERVAL-082. With LLVM 19.1.1, line/branch coverage over the 159 nonempty campaign graphs and nine supplemental graphs was 60.7/45.81% on cpp_codegen.cpp and 93.47/66.53% on cpp_codegen_random.inc. Generated Vt.h measurements from separate sanitizer runs were 60.26/41.86 for wildcard state, 84.54/43.33 for the standalone null case, 57.07/45.56 for binary64, 62.07/46.77 for t_randomize_real and 80.97/71.30 for t_math_real_random. FSI and CLI coverage were not measured. The native build retained existing warnings for anonymous types and an unused local. See verification/m10/csharp-wildcard-state.json for exclusions, provenance, counts and seeds.

## QUAL-241 | Ragged dynamic sizes and live signed state

At QUAL-240 the exact t_randomize_method_types_unsup.v failed elaboration at 20 (indexed size) and 25 (state plus offset). This slice preserves a row-specific length domain and a typed, declaration-bound receiver expression in the C# graph. Signed addition wraps at int width before the strict comparison. Dynamic rows and typed maps share the existing sequence sampler. A selected missing dynamic row reads as empty. A minimum length above zero rules that case out. No new row is inserted in a frozen array. The graph solver sees a numeric state endpoint and publishes scalar values only after the independent container proposals have been checked.

Use the QUAL-168, QUAL-177 and QUAL-178 instructions with fresh pinned342, build342 and cs342full directories, SDK 11.0.101 and clang++-19 Release (-O3 -DNDEBUG -fvectorize -fslp-vectorize). Run the velosim_csharp_uhdm target with -j 2 and ctest -V -R '^compiler_csharp_packed$'. Keep the v5.050 rand|constr selection, original drivers, -j 2 and a 3600 s campaign timeout. No other frontend or four-state qualification. Replays below do not affect the gate.

* csharp_rowstate.sv uses seed 407001, a typed string map and queue, a signed cross-object order, null recursive storage, frozen rows, inline intersections and signed overflow. Rejecting a conflicting state bound leaves both existing elements and outer lengths intact. csharp_rowsize.sv exercises absent and contradictory rows separately. csharp_rowrecursion.sv checks a strict lower bound and requires a runtime source-located RAND_GRAPH_RECURSION on the second draw. An active, allocated recursive child is unsupported.
* Slang 12.2.0 accepted all three sources with --std 1800-2023 --top t. The instrumented C# reader and Release reader emitted identical csharp_rowstate headers. Compile csharp_host.cpp against each generated Vt.h and native/compiler using clang++-19 -std=c++20 -pthread -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fprofile-instr-generate -fcoverage-mapping. Exits were 0, 0 and the expected 1 with no sanitizer report. Substitute an open inner bound, open outer bound or queue inner axis separately in disposable rowsize inputs. Each returned reader status 4 with no header.
* Build the same way with tests/native/csharp_rowstate_oracle.cpp instead of the host. It instantiates the generated receiver and checks 17,920 combinations of state, frozen value, outer count, row length and activation. Seeds 407002 through 424921 produced 5,040 expected successes and 12,880 expected failures. The full CTest started before adding this oracle. A separate focused CMake run with the final rowstate, rowsize and rowrecursion branches also ran the oracle under -O3.
* In separate generated copies, deleting the offset, resizing row 0 in place of row 1 and publishing rows before graph success stopped at 58, 43 and 59. Limiting the premature publication to receivers containing the extra map key let SV initialization finish but the oracle caught it at seed 407004. No upstream file was changed.

### Independent observations on original sources

The exact method_types source now compiles. Running it under the strict host returns 3 because its compile-only source has no $finish. In a separate generated copy, print res, dynarr.size(), dynarr[1].size(), i, st, foo.x and y immediately after each res assignment. Both calls returned 1. Observed shapes were (10,6) and (3,7). Both signed comparisons held on each call. The original driver requests fails=test.vlt_all (false) plus an error golden demanding a CONSTRAINTIGN warning on the row and an unsupported recursive declaration error. It remains an unresolved driver. The supplemental execution earns no pass.

t_constraint_global_nested prints its values but only tests randomize success. With the same flags compile tools/M10Qualification/csharp_nested_oracle.cpp against that driver's build0 directory, its parent (split initialization) and native/compiler. The normal run printed y=3, x=10 and v=7. At seed 407003 a separate 16,384 draws covered all 281 feasible tuples by direct enumeration, with no illegal tuple. Deleting the edge y<v in a disposable generated header went undetected by the startup test. The oracle rejected draw 3 (y=1,x=12,v=1). These are finite checks, without a distribution claim.

For t_randomize_complex_associative_arrays replay the cs342full header with csharp_host.cpp and the parent directory on the include path. The original passed. In separate disposable headers force either inline randomizer's final field write to zero, then independently force either return to false. The value corruptions stopped at 48 and 54 and the false returns stopped at 45 and 51. Both receiver paths and both return checks are live.

Coverage in verification/m10/csharp-row-state.json records the line and branch percentages separately. Merge each profile with llvm-profdata-19 merge -sparse and inspect with llvm-cov-19 report. Build a separate reader with -O0 -fprofile-instr-generate -fcoverage-mapping and replay all nonempty campaign graphs, the three new probes, original method_types and the three malformed shapes. C# verification is in INTERVAL-083. The typed-map replay, mutation results and oracle comparisons supplement the unmodified driver contracts.

## QUAL-242 | Live recursive receivers and nested signed bounds

The previous C# writer rejected csharp_livestate.sv at line 7. It accepted csharp_aliasstate.sv but the reader rejected the nested state endpoint at 6:22. INTERVAL-084 carries each signed offset and state declaration. The graph consumer resolves the receiver path before reading the state, wraps addition or subtraction at int width and widens before strict bound adjustments.

For classes containing signed ints and self-typed rand handles with local predicates, queue enabled children in declaration order and key pending graphs by object identity. A repeated edge cannot cause an extra draw. Stage all scalar proposals before publishing any field. Inline rules apply to the explicit receiver. Mixed recursive containers, mutual recursion, hooks and constraints crossing recursive edges are outside this traversal. The existing rowrecursion negative now includes a queue to exercise the unsupported mixed case. The scalar-only case has a separate positive test. No general distribution or four-state claim.

Use QUAL-241 with fresh pinned343, build343 and cs343full outputs, SDK 11.0.101 and Ubuntu clang++-19 19.1.1 Release. The staged reader and Release reader emitted byte-identical headers on the three executable probes. Slang 12.2.0 accepted all four SV sources with --std 1800-2023 --top t. As in QUAL-241, compile the strict host and oracle with ASan, UBSan and LLVM instrumentation. The alias and recursive probes exited 0, mixed recursion reported RAND_GRAPH_RECURSION and exited 1, and csharp_crosslink failed generation at 6:24 with RAND_OBJECT_GRAPH (4, no header).

The live oracle used seeds 408002 through 440769. It computed transitive closure for every three-identity arrangement of two ordered links per identity (null or one of three objects), crossed with all eight value activation masks. All 32,768 checks agreed, including 8,608 successful draws and 24,160 rejections. Successful cases consumed the same random stream as one separate draw per reachable identity. The fixture explicitly breaks reference cycles after the test. This checks finite graph semantics, not automatic reclamation of cyclic ownership.

In disposable headers, publishing before the last receiver, applying inline predicates to children and ignoring a disabled first edge stopped at lines 30, 25 and 37 respectively. Reading a child limit from the parent stopped at aliasstate line 25. Consuming one extra RNG word on an already visited object survived the SV test but failed the oracle at seed 408010, shape 1, frozen mask 0.

### Independent checks of original register drivers

Build tools/M10Qualification/csharp_register_oracle.cpp as in QUAL-241 using the respective original cs343full driver build0, its parent and native/compiler as include directories. The original initial blocks run in the generated model constructors. The oracle then checks additional instances.

* t_constraint_global_randMode checks success but misses the equality postcondition. At seed 408005 the oracle checked 4,096 combinations of unequal starting values and activation, including 3,072 successes and 1,024 conflicts. Deleting the graph equality let the original startup finish but failed trial 0 with both fields frozen.
* t_constraint_global_randmode_subobj (compile with -DREGISTER_PAIR) only checks preserved data when a draw succeeds. Seed 408004 exercised 2,048 successful draws across both field roles and eight configured widths. Forcing every register draw to fail before commit let startup finish but the oracle rejected draw 0. No false positive was observed in the unmodified models.

See verification/m10/csharp-live-receivers.json for separate line and branch coverage. Replay nonempty focused graphs plus the four directed graphs with the instrumented reader. The directed replays, mutations and oracle runs add no driver credit.

## C# campaign snapshot

VSIM-M10-CS-SNAPSHOT-001. Use the original QUAL-044 selection and Linux dependencies. The standalone C# adapter remains diagnostic. It does not implement every input.vc default, library autoload, timing check or driver contract. Preserve every original driver, including skips, rejected contracts and upstream scripts that invoke other tools directly. A Python success without corresponding execution evidence cannot count as a C# simulation. Driver verdicts alone never establish semantic qualification.

In a fresh test_regress extraction of v5.050 at 848d926ebd4addacacd294dc84e35d9d4ae8078c, set Q to tools/M10Qualification, CLI_DIR to the Windows Release vfe-cs.dll directory, BIN to the Linux reader directory and RUNTIME to native/compiler. Use absolute Linux paths, including /mnt paths for Windows locations. On WSL with dotnet.exe, clang++-19, Z3 and jq available, run the following from that extraction. The output directory is its parent. Keep the installation and SDK versions with each report.

```bash
set -eu
test -d t && test -f driver.py && test -d .. || exit 2
for d in "$Q" "$CLI_DIR" "$BIN" "$RUNTIME"; do test -d "$d" || exit 2; done
for p in csharp velosim_driver.py obj_velosim ../baseline.json ../summary.json ../campaign.log ../drivers.jsonl ../drivers.csv ../exit; do
    test ! -e "$p" || exit 2
done
cp "$Q"/{velosim_backend.py,velosim_results.py,velosim_compare.py,velosim_contracts.py,upstream_host.cpp} .
mkdir csharp
test -d csharp
mkdir csharp/{cli,runtime}
test -d csharp/cli && test -d csharp/runtime || exit 2
cp "$CLI_DIR"/{Vfe.dll,RailwayForge.dll,vfe-cs.dll,vfe-cs.deps.json,vfe-cs.runtimeconfig.json} csharp/cli/
cp "$BIN/velosim_csharp_uhdm" csharp/reader
cp "$RUNTIME"/{velosim_lv.hpp,velosim_verilated.hpp,velosim_vpi_decls.h,velosim_solver.hpp} csharp/runtime/
python3 velosim_backend.py
export VERILATOR_BIN=/usr/bin/verilator_bin
export VELOSIM_CSHARP_DOTNET=dotnet.exe VELOSIM_CSHARP_CLI="$PWD/csharp/cli/vfe-cs.dll"
export VELOSIM_CSHARP_READER="$PWD/csharp/reader" VELOSIM_CSHARP_RUNTIME="$PWD/csharp/runtime"
ulimit -c 0
python3 -c 'import json,os,velosim_results as v; from pathlib import Path; r=Path.cwd(); assert len(v.inventory())==2238; print(json.dumps(v.campaign_hashes(r,v.campaign_backend(r,os.environ)),sort_keys=True))' >../baseline.json
rc=0
timeout -k 15 28800 python3 -u velosim_driver.py --velosim -j 2 >../campaign.log 2>&1 </dev/null || rc=$?
echo "$rc" >../exit
python3 velosim_results.py >../summary.json
python3 -c 'import json,velosim_compare as v; from pathlib import Path; r=Path(".."); rows,s=v.load_run(r,v.inventory()); assert s["backend"]=="csharp" and s["hashes"]==json.loads((r/"baseline.json").read_text()); print(len(rows),"rows validated")'
exit "$rc"
```

Before exporting the C# variables in a separate prepared test_regress, run python3 -m coverage run --branch --source=velosim_results,velosim_compare velosim_contracts.py and python3 -m coverage json. CPython 3.12.3 and coverage.py 7.18.0 reported 37 passing contracts, including random malformed rows (seed 2238) and altered snapshot files. Line/branch counts were 74/90 and 40/48 for velosim_results.py and 49/64 and 24/32 for velosim_compare.py. The new snapshot test failed before implementation. Removing the VPI declarations from the manifest killed that mutant. The existing native comparison test still passes. No other frontend campaign was launched.

The isolated transport check ran t_constraint_global_randMode, t_randomize_complex_associative_arrays and t_constraint_array_limit with the full Python adapter. All three passed in 9 seconds, including the expected negative diagnostic. Running the full reconciler on this partial set correctly returned 1 for 2,235 missing rows. Results do not replace any full-run row. See verification/m10/csharp-snapshot.json for the initial hashes and evidence.

### C# inventory A | VSIM-M10-CS-SNAPSHOT-001

The snapshot above completed on 2026-12-16 at 17:19:18 UTC. On 72a2eff and 14d6074 the unmodified simulator scenarios accepted 760 drivers, failed 1,477 and skipped t_array_pattern_enum. The driver returned 10 after 3,269 seconds. All 2,238 IDs and driver digests, ledger classifications, totals and campaign inputs reconciled. No retries. Of 998 drivers that reached simulation, 715 were accepted with the C# CLI and reader in their event sequences. Of these, 698 lacked a simulation file golden, 14 had a positive file golden and 3 exercised negative simulation. Another 42 compiled only, 2 linted and 1 checked a compile diagnostic. No semantic qualification follows from those counts. No four-state run.

The prior native BH run had 1,039 accepted simulations. The intersection was 611, with 104 unique to C# and 428 unique to BH. Of those 428, 171 hit unsupported contracts, 86 failed elaboration, 79 failed generation, 82 failed simulation and 10 failed expectation or driver checks. This is a cross-backend difference. The C# rand|constr subset matched cs343full on all 165 IDs, hashes, verdicts and status vectors. It accounts for 98 of the 104 new simulated successes. Extrapolating from this subset would overstate overall compatibility.

See verification/m10/csharp-inventory-a.json for the summary, input hashes, ledger fingerprints and transitions. In csharp-inventory-a.tsv, phase_status lists ordered process exit codes. An empty list means no process event. first_signal is a triage label, not an inferred language defect. It uses the adapter refusal, first VFE code, first generator diagnostic after graph statistics, or runtime symptom. BH_kind records the earlier classification. For comparison in the prepared C# test_regress with both ledgers present, run the following in Bash.

```bash
test -d "$BH/test_regress" && test -d "$CURRENT/test_regress" || exit 2
cd "$CURRENT/test_regress" || exit 2
python3 -B velosim_compare.py "$BH" "$CURRENT"
```

The C# adapter reports 640 unsupported contracts, including 439 generic standalone refusals from the option and input checks. Split these into specific flags, custom hosts, diagnostics and runtime obligations before considering any support. Of 164 frontend failures, 68 first report a class template, 23 an interface type and 19 an array shape. Of 379 generator failures, 65 start with hierarchical lookup and 55 with member access. Investigate resolved declaration identity and type specialization across these boundaries. The 244 simulator failures include 119 stops and 110 printed value mismatches. Inspect generated assignments and compare against independent state before assigning cause. Six native builds and 44 driver or expectation checks also failed.

### QUAL-243 | Typed associative keys and update expressions

The original t_assoc_compare and t_assoc2 rejected class and nested logic keys on 72a2eff. Both reached and passed simulation after binding those types. However, t_assoc2 still printed imap[0] = 601 instead of distinct entries 60 and 61. Its Python contract has no output golden. Both indexes in the generated C++ were literal zero. A new state check stopped at line 27. The C# writer now lowers expression updates with the same lvalue identity used for standalone stores. The directed model prints TYPED_MAP_OK and the unmodified driver now also prints entries 10, 11, 60 and 61 with values 100, 101, 600 and 601. The class comparison checks distinct handles with identical fields and deletion. No reader changes.

Run compiler_csharp_packed and the QUAL-242 commands with a fresh Vfe.Cli Release build and the existing two-state reader. For the map group select all eight original t_assoc*.py simulator IDs from inventory A. Record each invocation separately. Five still fail in elaboration and one fails native compilation. Do not add focused results to the inventory baseline. In an additional index-expression sample the initial launch used an unfinished reader build, yielding 11 statuses of 127, two elaboration failures and five unsupported contracts. The independent replay with the verified reader is diagnostic only. See verification/m10/csharp-typed-maps.json for the exact cohorts, status vectors, mutation seed, coverage and limitations.

### QUAL-244 | Typed aliases and non-mutating defaults

Run the QUAL-243 eight-driver map cohort with the updated managed writer. The original t_assoc now exercises the block alias, key cursors, default string value, replacement and deletion. t_assoc2 and t_assoc_compare still run. Four elaboration failures and one native failure remain. These rows do not replace the full inventory. See verification/m10/csharp-map-defaults.json for status vectors and the minimized differential.

Run csharp_mapalias.sv through the C# CLI, the two-state reader, and the strict csharp_host.cpp as in compiler_csharp_packed. Before this change the CLI returned VFE_UNSUPPORTED_MAP_PATTERN. The new model prints MAP_ALIAS_OK. Removing its fallback stores stops at line 10. The C# route treats lookup as read-only and empty replacement as clearing entries and default.

Reference discrepancy on the same directed source with Verilator 5.050 --binary -j 1 --top-module t and a fresh --Mdir. The initial cursor check triggered two width diagnostics. The final source checks exact status and cursor separately. The reference builds but stops at line 10. The minimized case reads one absent index with an explicit default. Both models read the default. VeloSim reports zero entries and exists=0, Verilator reports one entry and exists=1. In the reference output the generated read uses mutable at(), whose overload in verilated_types.h inserts on a miss. Retain the independent no-insertion check. Slang 12.2.0 accepts the minimized case and rejects the empty associative pattern in the larger test. Treat that spelling as a compatibility extension. The separate QUAL-243 typedmap probe passed on Verilator 5.050.

### QUAL-245 | Initialized fixed module arrays

t_array_index_increment progressed from line 63 to line 84 after INTERVAL-085. In generated C++ the 24-cell array started at zero despite an explicit nested initializer. The C# ArrayVar had no Expr. A new mixed-direction model stopped at line 10. After INTERVAL-087, the C# simulation, ASan plus UBSan build and independent Verilator 5.050 --binary -j 1 --top-module t simulation printed FIXED_INIT_OK. Slang 12.2.0 accepted the source. Check both the increment and value, including nonzero lower bounds.

With the QUAL-244 toolchain and a fresh C# CLI, select the 19 original drivers listed in verification/m10/csharp-fixed-init.json on the pinned upstream extraction, using python3 -u velosim_driver.py --velosim -j 2 and their t/<id>.py paths. This is a sample of 11 declarations selected by source spelling and eight associative controls. Six passed and 13 failed. Relative to inventory A this includes three previous map improvements and two additional initialized-array improvements. Keep these results separate from the full diagnostic. t_array_rev gets past both initializer checks but stops on reversed array assignment at line 33.

### QUAL-246 | Direction-sensitive copies and ports

Inventory B is frozen before this change. t_array_rev failed at line 33 because both assignment and input port connection copied physical slots verbatim. In disposable generated code, reversing the local copy alone moved the failure to line 40. Reversing only the port still failed at 33. Reversing both reached finish. The original driver and source were unchanged.

For the C# two-state route, build velosim_csharp_uhdm per QUAL-245 with the current generator. Run the poscopy probe via compiler_csharp_packed. The model covers offset bounds, both transfer directions, same-direction shifted bounds, port propagation across a delay and persistence of copied values. Slang 12.2.0 elaborated the source. Verilator 5.050 --binary -j 1 --top-module t and VeloSim printed POSITIONAL_COPY_OK. LLVM coverage on the clang++-19 sanitized model records 512 executions of each of the three loop copies. Removing the procedural reversal stops at line 15. Removing the port reversal stops at 19.

The 43-driver focused selection is the union of QUAL-245 and all t_array IDs from inventory A. Use their original Python drivers with two workers. No other frontend port was run. Shared code generation is affected. This change does not establish behavior for flattened multidimensional copies, incompatible element types or NBA scheduling. See verification/m10/csharp-positional-copy.json for the tested scope.

## QUAL-247 | Projected array methods on the C# route

The frozen fc97e77 and build347 pair stopped on the first directed sort check. With INTERVAL-088 the reader can use its existing call-owned iterator binding. String iterators now retain their category. The last-index path stores only a position, avoiding a conversion of the string to uint64_t. The sparse-map probe distinguishes positions from actual keys 3, 17 and 25. No changes to the randomization solver or to four-state mode.

Slang accepted csharp_projection.sv. Verilator 5.050 --binary -j 1 --top-module t and the two-state C# graph with the instrumented reader both printed PROJECTION_OK. The emitted model passed Clang 19 ASan and UBSan with 53.76% line and 51.28% branch coverage of Vt.h. LLVM coverage for cpp_codegen.cpp was 66.50% lines and 51.77% branches over 196 C# graphs from cs345full, cs347arrays and the three new probes, including 12 generation rejections. The direct t_array_method and t_dynarray_method simulations each emitted the expected completion marker. See verification/m10/csharp-method-projection.json for original driver outcomes. This focused evidence is separate from both frozen full inventories.

## QUAL-248 | Generic interfaces

The generic formal was expanded as an ordinary scalar. The C# writer now binds the caller before expansion and carries exact method targets. The existing shared reader executed the new graph unchanged. The directed test drives two specializations through a relay. Both the truncated 5-bit response and the 11-bit response must match after the delayed worker calls. Slang accepted it. Verilator 5.050 and the C# route printed GENERIC_OK. Clang 19 ASan and UBSan passed on the emitted model, with Vt.h line and branch coverage of 80.22% and 53.12%.

The original 20 t_interface_generic* drivers went from zero accepted in inventory A to 18 simulated successes, one missing array binding and one incorrect submodule parameter. Twelve accepted sources have a top-level finish before a delayed child check. Treat their completion markers as weak evidence. Keep the original contracts intact. The independent directed probe checks after the writes. See verification/m10/csharp-generic-interfaces.json for exact IDs and hashes.

## QUAL-249 | Complete array positions and typed import controls

Before the shape correction csharp_ifshape.sv failed to bind the generic actual. Slang accepted the source. Verilator 5.050 and the array iteration printed SHAPE_OK. Clang 19 ASan and UBSan passed on that generated Vt.h with 83.33% lines and 58.93% branches. The final iteration passed all eleven selected packed probes with build348. The explicit typed import regression was exposed by replaying the 55 accepted interface simulations in inventory A. The specialized parameter test had generated a zero from pkg::A + $bits(b.x). The final C# graph passed its original value check of 35. See verification/m10/csharp-interface-shapes.json for the combined source cohort. No retries folded into the inventory.

## Frozen C# inventory B | cs2238b346

The v5.050 simulator and simulator_st suite ran once from 17:42:08 to 18:47:32 UTC on 16 December. The snapshot uses frontend fc97e77 and VeloSim 2bb037b, before QUAL-246 through the interface work. Two workers, .NET 11 Release, Clang 19 two-state, eight-hour outer timeout. The driver exited 10 with 768 accepted, 1,469 failed and one unchanged skip. All 2,238 IDs and Python driver hashes matched A. The 14 frozen component hashes matched the launch manifest. No forced status or timeout/kill status. Zero formal qualification credit.

Of 724 accepted simulations, 707 lacked a file golden, 14 checked one and three were negative simulations. Both C# CLI and reader events were present for all 724. The other 44 acceptances comprise 41 compile-only, two lint and one compile diagnostic. Ten new simulations, one lost simulation and one lost compile-only contract give eight more accepted drivers than A. The two losses were a rejected enum initializer in t_param_array and the local-parameter typedef extent in t_param_array9. Preserve both results even after later corrections. All 165 rand|constr IDs, hashes, verdicts and event status vectors matched cs345full and cs348full. The latter passed 158 including 154 simulations in 752 seconds. No change to 110/117 recovery. Full compiler_csharp_packed CTest on the later QUAL-247 pair passed in 980.56 seconds.

See verification/m10/csharp-inventory-b.json and csharp-inventory-b.tsv. The matrix records the first observed diagnostic. Its 640 adapter refusals and 237 simulation failures are distinct pools. A stop, timeout, or unsupported contract alone does not prove a semantic defect. No retry or focused result is added to B.

## QUAL-250 | Hierarchical arrays

The reader previously failed on left_bank.mem and right_bank.inner.mem. After INTERVAL-091 both arrays are resolved in the graph. Slang accepted csharp_hierarray.sv. Verilator 5.050 and the C# route printed HIER_ARRAY_OK. The emitted model passed Clang 19 ASan and UBSan with Vt.h coverage of 88.89% lines and 63.64% branches. Twelve selected CMake packed probes passed. cs352hier accepted 29 of 32 original simulator drivers in 68 seconds, five more than cs351interfaces on the same IDs. The remaining cases need nested interface member forwarding, cross-module selection of an interface array, and a standalone adapter contract. See verification/m10/csharp-hierarchical-arrays.json. The twelve early-finish risks in the generic group remain.

## QUAL-251 | Enum initializer recovery

The original t_param_array driver checks only one pinout_static_const cell. The separate csharp_labels.sv probe checks six. Slang accepted the probe. Verilator 5.050 and the C# route printed LABELS_OK. Clang 19 ASan and UBSan passed on the generated model with 49.45% lines and 38.64% branches in Vt.h. All thirteen selected packed probes passed. In cs353enum the 19 original drivers had four simulated successes, 14 failures and the existing skip. The previous simulation loss t_param_array recovered. The earlier compile-only acceptance of t_param_array9 is still unverified and remains a failure. See verification/m10/csharp-enum-initializers.json.

## QUAL-252 | Nested interfaces

Slang accepted csharp_nestedif.sv. Verilator 5.050 and VeloSim produced NESTED_IF_OK after both selected cells were checked. Clang 19 ASan and UBSan passed on the emitted model with Vt.h coverage of 77.10% lines and 55.36% branches. Fourteen selected CMake packed probes passed. cs354views accepted 86 of 99 upstream drivers in 252 seconds. All 55 accepted simulations in the inventory A control subset remained accepted. The range driver still lacked adapter support in this run. See verification/m10/csharp-nested-interfaces.json. This pair is newer than the separately frozen inventory C.

## QUAL-253 | Range contract and guard execution

The original t_iface_array_multidim_ranges driver intentionally uses ascending and negative subscripts. Its exact --binary -Wno-ASCRANGE request was refused by the C# adapter. ASCRANGE is a Verilator lint category with no equivalent C# switch. Record range_policy=verilator-only-preference on elaboration. No diagnostic filter, warning switch, expected output or existing simulation option is changed. Only the exact option pair is recognized. The new positive contract failed before this change. Duplicate flags, a misspelling, an unknown flag, tracing and the preference without a binary request are negative controls.

In a fresh v5.050 test_regress tree copy tools/M10Qualification/velosim_*.py and upstream_host.cpp. Run python3 velosim_backend.py then python3 -m coverage run --branch --source=velosim_backend,velosim_contracts velosim_contracts.py and python3 -m coverage json. Linux CPython with coverage.py 7.18.0 and system distro module passed all 38 contracts. Measured backend lines 248/267 and branches 138/148, contract lines 653/653 and branches 97/98. Reversing the binary condition in an isolated copy killed the positive test. Initial standalone Windows checks lacked upstream fixtures. The initial isolated Linux environment lacked distro. Only the corrected pinned Linux tree is counted.

cs355ranges ran all 32 selected original drivers on the C# two-state route with three workers in 74 seconds. All executed and were accepted. Verilator 5.050 independently finished the range source with the requested option. For reachability, run velosim_reach.py from that test_regress directory against the reported IDs with a fresh output directory outside the campaign. It recompiles the saved generated models with LLVM 19 at O0 and compares the replay logs with the driver originals. This diagnostic is separate from the first-run count.

All 32 replay logs matched. Of 95 identified generated guard sites, 75 ran and 20 had zero hits. The 12 time-zero finish cases reached none of their delayed guards. The other 20 reached every identified guard, including all 21 in the range case. This measures emitted sites only. Missing checks and untested values can still escape. Do not convert replay matches or first-run acceptance into semantic qualification. See verification/m10/csharp-range-contract.json for driver hashes, header hashes, line pairs and per-site counts.

### Delayed companion reproduction for QUAL-253

These separate sources exercise checks which never ran under the original drivers. Keep the upstream and campaign files read-only. From a fresh WSL directory with the same C# environment as cs355ranges, set src to the pinned test_regress tree with upstream_host.cpp, cc to native/compiler, cli to the Windows path of the pinned354 DLL and reader to the build348 executable. Save the replay.zeroReach IDs from csharp-range-contract.json as a newline-separated file named ids. Invoke the following in Bash. The source hash and outcome for each variant are in csharp-delayed-companions.json.

```bash
set -eu
test -d "$PWD" && test -d "$src/t" && test -d "$cc" || exit 1
test -f ids && test -x "$reader" && test -f "$(wslpath -u "$cli")" || exit 1
export src cc cli reader
test ! -e probe.sh
cat >probe.sh <<'EOF'
set -eu
t=$1
for variant in delayed mutant;do
  dir=$t-$variant;test ! -d "$dir";mkdir "$dir";test -d "$dir"
  (cd "$dir"
  test -d "$src/t"; test -d "$cc"
  awk -v mode="$variant" 'mode=="mutant" && !changed && /!= [0-9]/ {changed=sub(/!= /,"== ")} mode=="mutant" && /checkd\(d.v, 13\)/ {sub(/d.v, 13/,"d.v, 12")} /All Finished/{print "    #2;"} {print}' "$src/t/$t.v" > probe.v
  grep -q '#2;' probe.v
  timeout -k 3 300 dotnet.exe "$cli" --no-skip-identical --uhdm "$(wslpath -w "$PWD/model.uhdm")" probe.v >elab.log 2>&1
  timeout -k 3 300 "$reader" model.uhdm Vt.h >gen.log 2>&1
  timeout -k 3 900 clang++-19 -std=c++20 -O0 -pthread -I. -I"$cc" -DVS_TIMING_LOOP=1 -DVS_SELF_DRIVEN=0 -DVS_SIM_TIME=1100ULL -DVS_MULT=1ULL "$src/upstream_host.cpp" -o Vt >build.log 2>&1
  rc=0;timeout -k 3 60 ./Vt >sim.log 2>&1 ||rc=$?;echo "$rc" >status
  echo "$dir $rc $(tail -2 sim.log|tr '\n' ' ')")
done
EOF
xargs -P 3 -n 1 bash probe.sh <ids
```

The deadline host finished 12 delayed models and rejected all 12 altered expectations at the original check. To reproduce the clock-host control, use a second fresh directory. Set VS_TIMING_LOOP=0 and replace the awk program with the following.

```awk
/#1;/ && mode=="mutant" {print;print "    if (1) $stop;";next} /All Finished/{print "    #2;"} {print}
```

The clock host returned NO_FINISH (3) for all 24 runs including the forced stops. It advances on clock edges and these sources have no top clock. This result cannot establish check execution. Neither experiment modifies an original contract or earns additional passing drivers.

## QUAL-254 | Wildcard map literals and declaration lifetime

cs356final accepted four of eight original t_assoc drivers in 17 seconds with three workers. All four ran, including the recovered t_assoc_wildcard. Four elaborations failed. No retries. The independent instrumented replays matched and reached all 95 identified generated guards including 12 in t_assoc_wildcard. No claim about missing checks. The new csharp_wildkeys.sv directed test passed on the two-state C# path including Clang 19 ASan/UBSan, Vt.h lines 50.39% and branches 40.48%. Slang 12.2.0+1130e4d42 accepted the source. Verilator 5.050 stopped at line 9. Its generated model selects the non-const VlAssocArray::at which inserts a default on read. The local oracle requires size and membership to remain unchanged. Keep this disagreement visible. Twelve selected csharp_packed probes passed including the original wildcard cursor rejection. The exact selection was wildkeys wildstate badwild wildsweep associative widemap entries iterator mapalias typedmap aliasstate projection.

## QUAL-255 | Static associative tables indexed by enumerators

The old frontend rejected the declaration. After frontend changes the earlier reader still rejected the static initializer at csharp_enummap.sv line 5. The corrected reader puts literal tables before scalar initialization and excludes them from per-instance initialization. Slang 12.2.0+1130e4d42 accepted the source. Verilator 5.050 and the C# two-state model both printed ENUM_MAP_OK including the cross-object read. The VeloSim model passed Clang 19 ASan and UBSan with Vt.h coverage of 62.24% lines and 38.00% branches. A separate O0 instrumented graph read measured 26.16% lines and 15.39% branches of cpp_codegen.cpp. cs357final ran the original eight associative drivers with three workers in 19 seconds. Five simulated and were accepted. Three failed elaboration. No retries. The packed CTest campaign on this pair was started separately. All five replay logs matched and all 97 identified guard sites executed, including both checks in t_assoc_enum.

## QUAL-256 | Record projections, sparse indices and wide reductions

The earlier QUAL-255 packed CTest passed 1/1 in 866.22 seconds. The new C# graph exposed two reader failures in cs358before. Iterator field selects need their Actual_group bound before sizing. Inside with a function result needs a single evaluation. The old sparse unique_index loop addressed integer offsets, potentially inserting missing keys. Deduplicate by the complete mapped value and retain the first stored key. The unprojected wide reductions use the existing modular Wide operators.

Slang 12.2.0+1130e4d42 accepted both probes. Verilator 5.050 and instrumented C# models printed RECORD_MAP_OK and WIDE_MAP_OPS_OK. Clang 19 ASan and UBSan passed. Generated Vt.h lines and branches were 60.81% and 52.88% for the record probe and 57.46% and 52.24% for the 130-bit probe. The O0 reader measured 33.80% lines and 21.04% branches of cpp_codegen.cpp across those probes and the two driver graphs before comment cleanup. cs358final used the Release reader with three workers for 35 seconds. Seven of eight drivers simulated successfully. Only t_assoc_ref_type still failed. Replays matched with 246/246 identified guards reached including 101 in t_assoc_method and 48 in t_assoc_wildcard_method. No retry or semantic qualification credit.

## QUAL-257 | Class handles in typed associative arrays

t_assoc_ref_type was the remaining failure in cs358final. The C# graph now separates queue and string map type arguments, carries the input domain on IoDecl and binds constant string keys. Constructor calls copy compatible maps or materialize keyed patterns in caller scope. The new probe tests alias identity after mutation, null for a missing handle, explicit and default class arguments and independent map copies.

Slang 12.2.0+1130e4d42 accepted csharp_handlemap.sv. Verilator 5.050 and the Release reader with a Clang 19 ASan and UBSan model printed HANDLE_MAP_OK. LLVM coverage measured 69.96% lines and 38.89% branches in the generated Vt.h. The O0 generator measured 27.21% lines and 16.74% branches in cpp_codegen.cpp from the driver and directed probe before final frontend refinements. cs359final ran all eight t_assoc* drivers in 51 seconds at three workers, with eight successful simulations and matching separate replays. All 250 identified guards were reached, including four in t_assoc_ref_type. This is focused two-state evidence only.

## QUAL-258 | Sequence deletion and sparse address preservation

cs359typed reproduced two different contract failures. t_foreach_delete visited two of three elements after queue deletion. t_sys_readmem_assoc printed its completion marker but failed the file oracle. Clearing the table discarded address 300 and the writer added a redundant @0. The writer now uses an unsigned successor and the loader updates only addresses present. Bounded sparse output produces VSIM_UNSUPPORTED at 8:30 in csharp_badoverlay.sv with exit 4 and no header. Negative probes verify a diagnostic before output. Sparse address range conversion and partial updates after malformed file input remain outside this evidence.

cs360typed ran 17 original drivers in 92 seconds, three workers, all accepted with simulation. Both upstream files matched byte for byte. Ten separate instrumentation replays matched with all 271 identified guards reached. CMake ran seven focused packed probes and separately all three new cases including the negative. These subsets do not constitute a new complete CTest run. Slang 12.2.0+1130e4d42 accepted both positive companions. Verilator 5.050 and Clang 19 ASan and UBSan models from the instrumented O0 C# reader printed SHRINK_OK and SPARSE_OVERLAY_OK. The two overlay files were identical. Before correction the overlay stopped at line 14. LLVM measured cpp_codegen.cpp at 25.89% lines and 15.97% branches on those two probes. The generated Vt.h measured 69.90% and 49.02% for shrink, 71.95% and 48.15% for overlay. No full-gate additions or retries.

### QUAL-258 | Randomization cross-check

cs360full completed all 165 rand|constr drivers in 471 seconds with three workers. The framework accepted 158 including 154 simulated and rejected seven. All accepted IDs and the 165 sorted ID, driver SHA-256 and ordered phase/status vectors matched cs359full and cs348full byte for byte. See verification/m10/csharp-sparse-overlay.json. No recovery change from 110/117. VeloSim 2e2ec16 uses frontend d6f9337. The isolated full packed suite for this pair started at 20:07:28 UTC and is pending. Prior QUAL-257 CTest passed 1/1 in 1087.02 seconds.

## Frozen inventory C | Independent comparison after QUAL-258

cs2238c353 completed in 4462 driver seconds at two workers. Verilator v5.050 revision 848d926ebd4addacacd294dc84e35d9d4ae8078c, C# ea0883ba8e4321a1210d2f43cbd18f5fcaca6630 and VeloSim 3b4e0abc21dc4f033e29d68aa4c14486fc6bbdbb. This is QUAL-251, predating the focused improvements above. All 2238 driver IDs and hashes matched B. No retries. Framework acceptance rose from 768 to 800. Of these 757 had accepted simulations and 43 had no simulation. There were 1437 failed contracts and one upstream skip, t_array_pattern_enum. Zero semantic qualifications. Flakiness and total confirmed semantic failures are unmeasured.

Thirty-five simulations were gained and two lost. One compile-only acceptance was lost. Separate cs360loss confirmed all three losses at QUAL-258. Check the two selectOut range bindings and the two-argument ShiftIf.update before adding features. The 165 rand|constr driver statuses and verdicts matched QUAL-257 and QUAL-258. The historical tally remains 110/117.

See verification/m10/csharp-inventory-c.json and csharp-inventory-c.tsv for the full matrix, comparison and frozen build hashes. Do not add the later focused recoveries to these totals.

The comparison command in m10-next-session.md used velosim_compare.py with -B from the frozen test_regress directory. Reconciliation rechecked both ledgers and immutable inputs. 1029 drivers attempted simulation. 740 accepted simulations lacked a file golden, 14 had one and 3 were expected-negative. 755 accepted drivers simulated once and two simulated five and six times respectively under their own contracts. All 757 used C# CLI and reader events. The remaining 43 were 40 compilation-only, two positive lint and one compile diagnostic. No forced records, negative statuses or 124/137 statuses were observed. This does not establish that all remaining failures are semantic. The 640 unsupported driver contracts are a separate workstream. The TSV first_signal column extracts a diagnostic token or falls back to phase classification. It is a triage aid.

## QUAL-259 | Interface call positional arity

The previous QUAL-258 complete packed CTest passed 1/1 in 727.30 s with the frozen input hashes checked. The new caller passes the PAIR_OK oracle under Verilator 5.050 and ASan and UBSan on Clang 19. Slang 12.2.0+1130e4d42 accepted it. Two generated methods take two inputs each. LLVM measured the generated header at 52.53% lines and 30.77% branches. The packed CMake selection paircall, generic and nestedif passed.

cs361calls ran the 20 generic interface drivers plus t_interface_update on a fresh v5.050 copy with three workers in 52 s. All 21 were accepted. t_interface_update recovered the lost compile-only contract. Its generated calls bind two operands but the driver executes no simulation. Twenty simulation replays matched, with 20 of 40 identified guards reached. The same twelve early finishes remain unqualified as at QUAL-253. Do not count focused results toward the inventory.

## QUAL-260 | Interface array port slices

cs362slices ran 28 original v5.050 drivers in 68 seconds with three workers. 26 were accepted including 25 simulated. The three inventory C losses were all recovered, including the compile-only t_interface_update. The additional t_mod_interface_array5 simulation reached all 18 identified guards. The two recovered slice simulations contain no stop sites. Across all 25 accepted simulation contracts, 19 replays matched and reached all 97 identified guard sites. Two lacked guards and four used split classes outside replay support. No retry or gate credit. t_mod_interface_array6 and its noinl driver still fail. Slang 12.2.0+1130e4d42 also rejected reversed explicit ranges starting at line 53 on the non-verilator source path. Do not add a macro to bypass them.

Both independent write-through probes passed under Clang 19 ASan and UBSan and on the Release packed path with four controls. LLVM lines and branches on generated headers measured 80.71% and 51.04% for portslice and 80.65% and 54.41% for rowslice. Slang accepted both. Verilator 5.050 reported an internal V3Param error for the generic port. A separate companion changing only peer(interface p to peer(link_if p printed PORT_SLICE_OK. This reference limitation does not change either original contract.

## QUAL-261 | Typed casts and associative index conversions

cs363casts ran 20 original v5.050 contracts with three workers in 72 seconds. 14 accepted including 13 simulations. Replays matched all 13 and reached 307/307 identified guard sites including all six t_cast_types checks on the active source branch. All eight t_assoc drivers accepted. Still open are t_cast_class, t_cast_string, t_castdyn, t_castdyn_run_bad, t_typename and t_typename_min. No retries or gate credit.

Both new positives failed native compilation before the change. A second negative signed-to-string probe stopped at the length check before removing extension bytes. After correction Clang 19 ASan and UBSan printed CAST_DOMAINS_OK and INDEX_COPY_OK. The four-case Release pack included a handle-map control and a required exit 4 without output at csharp_baddomain.sv line 8 column 10. LLVM lines and branches on cpp_codegen.cpp across these three new probes were 30.02% and 18.52%. The two instrumented model headers measured 46.41% and 36.11%, then 52.85% and 42.65%.

Verilator 5.050 also printed INDEX_COPY_OK. Slang 12.2.0+1130e4d42 rejected both directions and the original at line 109. Treat the equal-width key conversion as a two-state compatibility decision. Slang accepted the initial cast companion while Verilator rejected several deliberately incompatible dynamic casts. The faster rejection is limited to side-effect-free direct reads. Complex expressions, all class relationships, DPI and four-state behavior remain unqualified.

## QUAL-262 | Queue results of integral array locators

The prior cast checkpoint cs363full repeated 158/165 accepted drivers in 625 seconds. All 165 IDs, hashes, phase statuses and verdicts matched cs359full. The same seven contracts remain open. No retried credit.

Before correction the new locator probe stopped at its first size check. The compiler discarded module sequence initializers, formatted a scalar instead of a queue and returned zero for $typename. Assignment cleared the receiver before scanning it on self-assignment. The shared scan now computes the extremum first. Type naming here covers the supported direct integral locator types, not arbitrary queries. Clang 19 ASan and UBSan passed LOCATOR_RESULTS_OK. LLVM measured 52.22% lines and 47.80% branches on the model header. The reader plus three preview cases measured 35.24% and 22.16% on cpp_codegen.cpp. The Release packed subset passed locator, widemapops, iterator, castdomains, handlemap and typedmap.

cs364queues ran 37 original v5.050 drivers in 114 seconds with three workers. 19 simulations accepted and 18 failed. Relative to C the gains were five previously recovered t_assoc cases, t_queue_init and t_typename_min. No losses in this selection. 18 output matches reached 398/400 identified guard sites including all 18 and six respectively on the two new passes. The other two sites are in an empty foreach in t_queue_class. t_queue_void_ops lacks stop sites. No gate credit.

Verilator 5.050 returned 9 for the signed minimum over -4 and 9. The C# path checks -4. Changing both the input and expectation to positive 4 in a separate control passed Verilator. Its earlier multi-argument format experiment terminated with SIGILL, so the committed probe checks each pattern separately. No original test was changed.

## QUAL-263 | Null handles and discarded dynamic casts

The prior QUAL-261 full compiler_csharp_packed CTest finished 1/1 in 1296.54 seconds with input hashes checked. cs365casts ran 24 original v5.050 drivers in 65 seconds with three workers. 18 accepted including 14 successful simulations, three expected runtime failures and one compile-only case. The 14 successful simulations replayed with matching output and 178/178 identified guards. This includes all four in t_cast_class and 17 in t_castdyn. t_castdyn_run_bad failed at the required task call on line 36 with exit 1 and a byte-identical golden log. Its discarded function on line 35 did not emit an error. The reporter takes the actual failed operation, current time, file, line and scope. It never consults the driver or expected file. No retries or gate credit.

Before correction csharp_nullcast could not bind static or dynamic null conversions. A literal-only trial still reported a task error on the discarded call in t_castdyn. After correction the five-probe Release pack passed including locator, castdomains and handlemap controls. Under Clang 19 ASan and UBSan the positive printed NULL_CAST_OK and the standalone negative retained its destination and printed TASK_RETAINED with one VSIM_CAST_FAILED and exit 1. Using the upstream host with the identical negative model stopped at line 15 in top.t, exit 1, before the later display. LLVM lines and branches measured 50.68% and 34.85% on the positive model, 55.74% and 41.67% on the recoverable negative. On the fatal replay upstream_host.cpp measured 71.88% and 28.57%, velosim_verilated.hpp 2.39% and 2.56%. cpp_codegen.cpp measured 25.19% and 15.31% across the directed pair and three preview drivers.

The independent host fixture lacked gotError. Corrected it and checked startup refusal on invalid options and assertion policy on every trace. In a fresh directory with upstream_host.cpp and host_contracts.py run python3 -B host_contracts.py Host.test_schedules Host.test_invalid_options_prevent_startup -v. Both passed with eight schedule traces and one invalid startup. The unrelated non-C# test was outside scope. Open failures are t_cast_string, t_class_compare, t_class_null_struct, t_class_trigger_null, t_randomize_null_unsup and t_sys_file_null.

## Inventory D • C# QUAL-260 frozen pair • 2026-12-16 UTC

The original 2,238 v5.050 drivers at 848d926ebd4addacacd294dc84e35d9d4ae8078c completed on c7939acf7c9ec8794a2d7abdbfdd3abfd46af20c / 1084cc627110e25119ccdee8be2e4264e1068438. Release, Windows .NET 11.0.101 CLI, WSL Ubuntu-24.04 clang++-19 reader, two-state single-thread model, three concurrent drivers. Framework exit 10 in 57m26s. No retries, forced verdicts or recorded timeout/kill statuses. See verification/m10/csharp-inventory-d.{json,tsv} for 816 framework acceptances (772 with simulation), 1,421 failures and one upstream skip. These verdicts do not establish independent semantic qualification.

From the D test_regress directory, python3 -B velosim_compare.py ../../cs2238c353 ../../cs2238d362 matched all IDs and driver hashes against C. Net +16 framework, +15 simulation. The one lost simulation t_enum_value_assign now fails VFE_UNRESOLVED_ENUM_VALUE on VAL0, VAL1 and VAL01. Check the order of typedef resolution relative to module localparams before giving this test any credit. The new diagnostic must remain for truly unresolved values. All 165 rand|constr IDs, hashes, phase status vectors and verdicts matched cs363full and cs365full. 158 accepted including 154 with simulation, 110 of the 117 historical failures recovered. Seven remain open as detailed under QUAL-239. Independent build365 ctest -V -R '^compiler_csharp_packed$' passed 1/1 in 1066.05s with its input checksum manifest unchanged.

## QUAL-264 | Inclusive queue bounds and observable arguments

The preserved bounded-queue-probe.sv passed on pinned Verilator 5.050 and failed before C# qualification on lines 5 and 6. In the extended C# probe the first storage fix alone stopped on line 19. Generated push_back(0x63) had lost the call updating the counter. After the constant frame correction the probe printed BOUNDED_BEHAVIOR_OK under Clang 19 ASan and UBSan. LLVM coverage measured 58.69% lines and 45.05% branches on Vt.h and 23.66% and 13.66% on cpp_codegen.cpp for this probe. The six Release checks bounded, queuebounds, badqueuebounds, locator, iterator and castdomains passed including the expected rejection. Storage only emits the bounded wrapper for designs using it. Queue maximum N is not a fixed initial length.

Reference disagreement retained. On the extended probe Verilator 5.050 stopped at line 33. Instrumenting the insert showed size 3 and first two values 3 and 8 for maximum index 1. The pinned verilated_types.h insert path lacks a trim. Keep the size 2 check. The focused original cs366queues campaign ran 40 drivers with three workers in 75 seconds. 21 accepted with simulation and 19 failed. All 19 former cs364queues successes remained accepted and t_queue_bounded advanced from elaboration failure to acceptance. No retries or gate credit. Across the 21 replays 456 of 458 identified guards were reached, including 13/13 in t_queue_bounded. Two in t_queue_class remained unobserved and t_queue_void_ops had no identified stops.

## QUAL-265 | Declaration order for dependent enum constants

The previous CLI rejected the new directed source at Low, Both and Packed. The final source explicitly widens DEFAULT_VALUE before adding, resolving a reference width warning. Run Verilator 5.050 --binary --top-module t on csharp_enumdependency.sv. Both it and the packed C# model printed ENUM_DEPENDENCY_OK. Clang 19 ASan and UBSan reported no finding. LLVM coverage of the generated model was 43.82% lines and 25.00% branches. The six Release checks enumdependency, bounded, castdomains, associative, typedmap and locator passed using the unchanged QUAL-264 native reader.

cs367enums compared 44 original drivers to inventory D with identical IDs and hashes. 30 accepted including 27 simulations, 14 failed in 91 seconds with three workers. t_enum_value_assign regained acceptance with all four guards reached. No other acceptance changed. The replay found 271/271 guards with matching output on 23 models and no identified stop sites in four more. No retries or gate credit. t_enum now gets past declaration and fails at line 95 on a packed array of enum elements.

## QUAL-266 | Packed arrays of enum elements

QUAL-264 CTest completed 1/1 in 797.45s with hashes checked. QUAL-265 reached t_enum:95 after fixing dependent labels. The new two-direction probe stopped on line 8 with that producer and still stopped there with the packed wrapper alone. The native reader subtracted 2 from an already flat offset of 0. Include element axes from the enum base in the model's packed ranges.

Verilator 5.050 --binary --top-module t first treated ASCRANGE as fatal. A separate reference run with -Wno-fatal retained the ascending-range warning and printed PACKED_ENUM_OK. No driver flags changed. C# packed output matched under Clang 19 ASan and UBSan. LLVM measured 53.51% lines and 35.42% branches on the generated model, 17.56% and 9.98% on cpp_codegen.cpp for this probe. Release checks enumlanes, enumdependency and typedmap passed. cs368lanes ran nine original drivers in 18s, five accepted simulations and four failures. t_enum now reached 33/33 guards and t_enum_value_assign retained all four. No losses against D. Replays reached 41/41 identified guards with matching output on four cases. t_enum_base had no identified stops. No retries or gate credit.

## QUAL-267 | Live queue bounds and value slices

The QUAL-266 packed CTest passed 1/1 in 827.86s with matching input hashes. The initial slice probe failed generation on variable bounds. The first storage patch exposed a missing singleton sequence in t_queue_slice_assign at 46, then a dropped initializer in t_queue_slice at 91. The extended directed test stopped at line 49 until the static queue initializer was preserved. Six Release checks slices, bounded, enumlanes, locator, queuebounds and badqueuebounds passed. Clang 19 ASan and UBSan completed with QUEUE_SLICES_OK. LLVM coverage of Vt.h was 61.43% lines and 43.97% branches. Reader cpp_codegen.cpp measured 29.47% and 18.16% over the intermediate and final probes and three previews.

From a fresh directory holding the final probe Vt.h, with repo pointing at VeloSim, run clang++-19 -std=c++20 -O0 -I. -I"$repo/native/compiler" -fsanitize=address,undefined -fno-sanitize-recover=all -fprofile-instr-generate -fcoverage-mapping "$repo/verification/m10/queue-intervals.cpp" -o matrix and then LLVM_PROFILE_FILE=matrix.profraw ./matrix. The separate index-membership oracle matched all 2,601 reads and 26,010 stores, including signed extremes. LLVM matrix source 78.95% lines and 93.33% branches. In an isolated generated header replacing low > high with low >= high failed for size 1 and INT64_MIN..INT64_MAX.

Reference disagreements remain visible. Verilator 5.050 required constant bounds for the low() probe. A variant moving that call out of the range stopped on the empty result check for src[8:$] because verilated_types.h:744 clips a too-large left bound to the final element. Separately the unmodified t_queue_slice source passed under Verilator 5.050 --binary --top-module t. Its generated VlQueue has capacity 6 but cross-capacity assignment resizes to capacity minus one at verilated_types.h:607. The original line 131 expects five entries after assigning nine to [$:5]. VeloSim keeps six under the same inclusive bound used for pushes. Keep the driver failure and the directed size checks.

cs369slices ran 40 original drivers in 105 seconds with three workers. 26 simulations accepted and 14 failed. Against D eight gained acceptance and none lost it. New since QUAL-266 were t_queue_back, t_queue_slice_assign and t_queue_var_slice. Replays observed 523/525 identified guards with matching output in 24 models. Two unobserved guards in t_queue_class. No identified guards in t_queue_void_ops or t_queue_var_slice. Manually checked the latter's output for successive pairs (0,1), (1,2), (2,3) and completion. All eight guards in t_queue_back and all 22 in t_queue_slice_assign were reached. No retries or gate credit.

## QUAL-268 | Dynamic outer axes and declared row direction

The QUAL-267 producer rejected rows.sv at lines 3, 4, 7 and the foreach. The corrected CLI and unchanged QUAL-267 native reader printed SEQUENCE_ROWS_OK, matching Verilator 5.050 --binary --top-module t on the same source. Clang 19 ASan and UBSan reported no findings. LLVM measured 63.13% lines and 44.00% branches in Vt.h. Seven Release checks liverows, slices, bounded, enumlanes, queuebounds, badqueuebounds and typedmap passed. The original t_queue now reaches an incorrect empty-queue $right on line 53. Preserve the failure. cs370rows ran 25 drivers in 103s with three workers. 16 simulations accepted and nine drivers failed. Six gained acceptance over D, none lost it. New since QUAL-267 was t_dynarray_unpacked. Replays reached 428/428 identified guards on 15 models with matching output, including 6/6 for t_dynarray_unpacked. t_queue_var_slice has no identified guard. No retries or gate credit.

cs369full at the previous pair 062f8e4bd77b405c0862d2e58949cdc1f5cb82d8 / d000ee89310fd397efe6dfca04e925e9f6508bd4 finished in 477 seconds with exit 10. Across all 165 rand|constr drivers the sorted [id, driver_sha256, [[phase,status],...]] rows and sorted accepted IDs matched cs365full and D. SHA-256 of the compact jq -sc projection with LF was c50ce8ff342f1551e7ad66a1f999b596f6cd9d717f49a18d4d42bf02b67b592c. Accepted ID lines hashed to 8880ea4db59c07de5bb6a9eaea3b7220cc8be0758a2f3e1ef42f1d484f664da5. Source digests remained unchanged. 158/165 accepted, 154 with simulation, 110/117 recovered and seven unresolved.

## QUAL-269 | Live bounds on named runtime sequences

The previous CLI stopped at csharp_livequery.sv:7 and t_queue:53. The corrected packed CLI with the unchanged QUAL-267 reader printed LIVE_QUERY_OK under Clang 19 ASan and UBSan. LLVM measured 43.09% lines and 36.59% branches on the generated model. Five Release checks livequery, liverows, slices, bounded and enumlanes passed. Reference Verilator 5.050 --binary --top-module t stopped at line 18. A display of $size(d,2), $left(d,2) and $right(d,2) returned 5,0,4 after d=new[5]. Retain 4,3,0 for the packed [3:0] element dimension. This disagreement is outside the original driver.

cs371queries ran 16 original drivers with three workers in 78 seconds, all accepted with simulation. Seven gains over frozen D, including the new t_queue result since QUAL-268. Reach replay observed 258/260 identified guards on 14 models with matching output, including 101/101 in t_queue. Two were unobserved in t_queue_class. No sites identified in t_queue_var_slice or t_queue_void_ops. No retries or full-gate credit. Frozen inventory E precedes this change.

## QUAL-270 | Runtime rows under fixed and typed indices

The old packed CLI rejected the declarations beginning at line 4. The updated CLI and unchanged build371 reader passed ROW_SHAPES_OK with Clang 19 ASan and UBSan. LLVM generated header coverage was 60.50% lines and 44.62% branches. Release passed rowshapes, livequery, liverows, slices, bounded, typedmap and associative. Verilator 5.050 stopped at line 16. Isolating map[-2].size() showed an increase from zero to one entries despite a read, then remaining checks passed. Keep non-inserting reads.

cs372rows ran 19 original drivers on three workers in 93 seconds, 16 accepted with simulation and three elaboration failures (t_foreach_array, t_dynarray_multid, t_queue_assignment). Six gains over D include t_queue_array and t_dynarray_concat. Replay observed 450/450 identified guards across 14 models with matching output. t_queue_var_slice and t_dynarray_concat had no stop sites. For the latter, the normal simulation printed only completion. Inverting the first generated comparison in an isolated preview copy produced %Error at line 41 and completion with status zero. Replaying that log through the backend step with simulated zero status correctly raised VSIM_ORACLE. No full-gate credit.

## QUAL-271 | Module string tuples and selected-row iteration

QUAL-270 rejected t_foreach_array at 12 and 77. Module binding alone exposed the native cursor rejection at 77 and spurious size calls at 82 and 102. Registration already gives the loop unique storage. Check Actual_group and the common loop before permitting a non-stack slot. Verilator 5.050 and the instrumented Clang 19 reader with ASan and UBSan model both printed TUPLE_MAP_OK. LLVM lines/branches measured 73.64/49.12% Vt.h, 23.60/14.52% cpp_codegen.cpp for tuplemap and t_foreach_array, 24 visits to the new ownership check. Release build373 passed tuplemap, tuples, rowshapes, liverows, typedmap and associative.

cs373tuple ran 17 original drivers on three workers in 97 seconds. 15 accepted simulations including all ten identified t_foreach_array guards. All 397 identified sites across 14 models observed with matching output. No sites for t_dynarray_concat. Five gains over D. t_foreach and t_foreach_const still failed elaboration with mixed packed axes and omitted cursors. No full-gate credit.

## QUAL-272 | Runtime row typedefs and per-call initializers

QUAL-271 rejected the new probe at lines 5 and 8. Verilator 5.050 and Clang 19 ASan and UBSan with the updated packed CLI and unchanged build373 reader printed ALIAS_ROWS_OK. The generated code allocates refrows within the task and reinitializes on every call. LLVM Vt.h coverage 63.79% lines and 44.34% branches. Release passed aliasrows, tuplemap, rowshapes, liverows and typedmap.

cs374alias ran 15 original drivers in 100 seconds with three workers, 12 accepted simulations. Eight gains over D include t_queue_assignment with its check executed 12 times. Replay observed all 375 identified sites on ten models with matching output. No sites on t_dynarray_concat or t_queue_var_slice. t_queue_arg failed generation, t_queue_unpacked and t_dynarray_multid failed elaboration. No full-gate credit.

## QUAL-273 | Dynamic row values and keyed lifetimes

QUAL-272 rejected the declarations at lines 3, 4 and 6 of the first rowvalues probe. With the first round of fixes t_dynarray_multid exposed an unresolved record member at 211. Correcting it exposed bare size and sum calls lowered as hierarchical references without the subscript. Verilator 5.050 and the debug reader with Clang 19 ASan and UBSan model both printed ROW_VALUES_OK, including the signed byte sum, independent record members and side-effecting subscript. LLVM lines/branches 56.41/42.09% Vt.h, 27.61/17.69% cpp_codegen.cpp over the probe and driver. Release passed rowvalues, aliasrows, tuplemap, rowshapes, liverows, typedmap and associative.

cs375rows ran 17 original drivers on three workers in 117 seconds. 14 accepted simulations and nine gains over D. All 103 source checkh invocations in t_dynarray_multid correspond in count to 103 identified and reached guards. Across 13 models replay observed 497/497 sites with matching output. No sites for t_dynarray_concat. t_dynarray still failed at line 125, t_queue_arg failed generation and t_queue_unpacked failed elaboration. No full-gate credit.

## QUAL-274 | Fresh allocation and source preservation

The old CLI lost the declaration initializer, stopping at line 14 of the early probe. The old generator used resize even for a scalar source. With the same graph build375 published a header for badalloc. The new reader reports VSIM_UNSUPPORTED at 6:7, exits 4 and publishes no model. Before fixing block activation, realloc stopped at 41 and t_dynarray_cast_write reported null at 24. Verilator 5.050 and Clang 19 ASan and UBSan now print REALLOC_OK. LLVM lines/branches measured 59.11/42.50% Vt.h, 36.39/21.92% cpp_codegen.cpp across the final probe and three preview graphs, including the failing class cast. Release passed badalloc, realloc, rowvalues, aliasrows, tuplemap, rowshapes, livequery, liverows, typedmap and associative. Full build376 CTest was frozen before adding badalloc, which ran separately in this selection.

cs376allocation exercised 21 original drivers in 99 seconds on three workers. 20 accepted simulations including all eight t_assoc drivers and seven of eight t_dynarray drivers. Eleven gains over D. Replay observed 629/629 identified sites across 19 models with matching output including 56 in t_dynarray and four in t_dynarray_cast_write. No sites for t_dynarray_concat. t_dynarray_param still stopped at 42. No full-gate credit.

## Frozen C# inventory E | QUAL-268 • 2026-12-16

The cs2238e370 run used 2ab277db1d202b31e9be114908dfbe855eab7d5c and 4c22a1a24a997763f2cdce711c81a51d08c26b6e with build369 reader 8ae1bb032c5d32d4a3f6ef432aa36278f15d9beabd7cead090afc9a02d1c8cf2. See verification/m10/csharp-inventory-e.json and csharp-inventory-e.tsv. The original v5.050 simulator and simulator_st drivers ran on three workers, single-thread two-state, 22:04:32 to 23:04:36 UTC. Driver time 3,602 seconds. Exit 10, 2,238 rows validated. No forced outcomes, negative process statuses or status 124 or 137 recorded. No retries. Flakiness and semantic failure count remain unmeasured.

| Original framework outcome | Count |
| --- | ---: |
| Accepted with simulation | 791 |
| Accepted without simulation | 45 |
| Unsupported adapter | 639 |
| Elaboration failure | 164 |
| Generation failure | 327 |
| Native compilation failure | 4 |
| Simulation failure | 225 |
| Driver or expectation failures | 42 |
| Skipped t_array_pattern_enum | 1 |

From E/test_regress, python3 -B velosim_compare.py ../../cs2238d362 ../../cs2238e370 matched all 2,238 IDs and hashes. D to E went from 816 to 836 accepted, from 772 to 791 with simulation, zero losses. t_param_array9 is the sole gain without simulation. The t_enum_value_assign loss in D recovered. Of the 791, 773 lacked a file golden, 14 used one and four were expected negative simulations. All 791 had C# CLI and reader events. The 45 included 42 compile-only, two lint and one diagnostic. No blanket semantic qualification. Preserve this snapshot separately from later work.

All 165 rand|constr IDs, hashes, phase vectors and accepted IDs matched cs369full. 158 accepted, including 154 simulations. Recovery against the original 117 stays at 110, with the same seven open contracts listed under QUAL-239.

## QUAL-275 | Array values in constant function calls

Before the fix arrayfold stopped at 23 and t_dynarray_param at 42. Slang 12.2.0+1130e4d42 --ast-json reported fixed and dynamic sums in declaration order [50,42,29] and [50,21,8] on the probe, [10,9,7,4] and [10,6,3,1] upstream. Verilator 5.050 --binary rejected the probe at 7:45 on constant CVTUNPACKEDTOQUEUE. Keep the original non-VERILATOR branch. ARRAY_FOLD_OK passed with Clang 19 ASan and UBSan, generated Vt.h 43.82% lines and 25.00% branches. Release passed arrayfold, badalloc, realloc, rowvalues, aliasrows, tuplemap, rowshapes and livequery.

The intermediate cs377dyn build rejected t_dynarray_param, 7/8. The corrected cs377fold ran all eight t_dynarray drivers independently in 45 seconds on three workers, 8/8 accepted with simulation. All 252 identified sites observed across seven models with matching output including 12/12 in t_dynarray_param. t_dynarray_concat has print-only checks. No retries or combined gate credit.

## Reproduction | QUAL-270 through QUAL-275

Use the paired revisions under verification/m10/csharp-focused-270-275.json. Retain v5.050 at 848d926ebd4addacacd294dc84e35d9d4ae8078c. Use the C# channel and upstream preparation under QUAL-168. For each run, select the exact driver IDs in the corresponding cases table. Files in order are csharp-row-shapes.json, csharp-tuple-foreach.json, csharp-alias-rows.json, csharp-row-values.json, csharp-allocation.json and csharp-array-fold.json. Use fresh output directories and confirm their parents exist. Never merge verdicts across pairs.

* Build Vfe.Cli and Vfe.Tests using dotnet build with SDK 11.0.101, -c Release --artifacts-path and a run-specific net directory. Run dotnet on the resulting Vfe.Tests.dll, then run Coverlet.Console 10.1.0 with --target dotnet --targetargs pointing to that assembly, --include '[Vfe]*' and --format cobertura. Run Vfe.FuzzTests with VFE_FUZZ_ITER=256 and dotnet test -c Release --filter FullyQualifiedName~ClassConstraintTests. Property seeds are in source and the evidence tables. Directed negative mutations used an isolated replacement compile item via CustomAfterMicrosoftCommonTargets.
* Use Ubuntu-24.04, CMake Ninja Release, clang++-19 -O3 -DNDEBUG -fvectorize -fslp-vectorize and target velosim_csharp_uhdm. The C++ library supplies the packed reader. No other producer was exercised. Use ctest -V -R '^compiler_csharp_packed$' with the configured packed CLI and dotnet.exe. For generated model coverage, use the same csharp_host.cpp, runtime and generated header with -std=c++20 -O0 -pthread -fsanitize=address,undefined -fno-sanitize-recover=all -fprofile-instr-generate -fcoverage-mapping. Merge profiles with llvm-profdata-19 and report with llvm-cov-19.
* From a fresh prepared test_regress use python3 velosim_backend.py and python3 -u velosim_driver.py --velosim -j 3 with the selected t/ID.py paths. For a full inventory omit the paths. Preserve test_regress, outputs and logs. Run python3 velosim_results.py and compare complete campaigns with velosim_compare.py. For each focused selection use python3 -B with tools/M10Qualification/velosim_reach.py, a new replay output path and a file of accepted simulation IDs, one per line. A zero-site replay is inconclusive even on normal completion.
* For the independent array results run slang --ast-json with separate output paths for csharp_arrayfold.sv and t_dynarray_param.v. Inspect Parameter nodes and keep declaration order. The original source has a separate non-VERILATOR branch. Do not force a preprocessor identity to match a reference limitation.

## QUAL-276 | Queue values with fixed unpacked rows

Frozen build376 on QUAL-274 passed compiler_csharp_packed 1/1 in 1012.85 seconds. Verified all three SHA256 manifests, empty stderr and exit 0. QUAL-275 already implements the nested size and state-dependent predicates from QUAL-241. Rechecked the two exact method_types and null sources with pinned377, adding prints only in disposable headers after each res assignment or around each check-only call. Clang 19 ASan and UBSan reported no issue. Both calls satisfied the dynamic size and signed order constraints, including the second inline minimum. All six null feasibility checks returned 1. Neither source calls $finish. Both strict hosts returned 3 as expected. These observations do not resolve the unsupported diagnostic goldens. Keep all seven QUAL-239 contracts open.

Use the QUAL-270 reproduction steps with pinned378 and verification/m10/csharp-fixed-rows.json. The initial probe's constant invalid index was diagnosed by Slang. Make the invalid slot a runtime input to the store. Slang then passed. FIXED_ROWS_OK passed with ASan and UBSan. Generated Vt.h lines and branches 57.95/44.34%. The LLVM 19 instrumented reader across fixedrows and t_queue_unpacked measured cpp_codegen.cpp 24.59/13.65%. Eight focused CMake probes passed including ROW_ORACLE_OK with 5,040 feasible and 12,880 infeasible. The snapshot copy predated the invalid-index adjustment, so the focused CMake probe list used fresh checkout sources.

cs378fixed selected 17 simulator drivers. The extra t_assoc_default_func is lint only. The driver returned 10 and the wrapper subsequently failed to find its absent result directory. Direct reconciliation yielded 15 accepted simulations in 70 s. 484/484 identified guards reached on 14 matching replays, including eight in t_queue_unpacked. t_dynarray_concat has print checks only. t_queue_arg and t_queue_struct failed generation. No new inventory credit. String and wide row formatting is unqualified.

## QUAL-277 through 279 | Record queues, scope calls and fixed arrays

Use the QUAL-270 commands with clang++-19 build380, Windows Release SDK 11.0.101 and VFE-M10-INTERVAL-117 through 119. Each JSON report under verification/m10 identifies its C# revision or the integrating revision. For exact driver selections use the first entry of each cases row in csharp-eight-targets.json and csharp-fixed-patterns.json. This is two-state evidence. No inventory or four-state credit.

* QUAL-277 reproduced generation failure selecting the city field of a queue element. Forward method inputs as string records by value and select through the actual receiver. The initial implementation still rendered a pointer for %p. Check the transcript independently with Verilator v5.050 using verilator --binary -j 2 --top t on the original t_queue_arg.v and running obj_dir/Vt. The first two application lines matched byte for byte (csharp-record-queue.json). Five malformed or unsupported variants including wrong type, arity, member and ordinary concatenation yielded exit 4 without a header. LLVM 19 reader line/branch coverage on this selection was 32.04/18.92% for cpp_codegen.cpp and 92.55/64.04% for cpp_codegen_string_records.inc. Generated Vt.h measured 49.68/40.91% for recordqueue and 57.07/43.55% for fixedrows with string and 96-bit formatting. Both passed ASan and UBSan.
* QUAL-278 reproduced free std::randomize failing generation at five or more targets. Check simultaneous relations, rollback on infeasibility and a typed map in position eight. The ASan and UBSan check with build379 measured 88.47/53.73% in generated Vt.h. Slang accepted all three positive sources. Eight focused CMake probes passed with build380 and pinned380 including badrecordqueue exit 4. cs380records accepted 25/26 simulations including all eight t_assoc cases and t_queue_arg. t_queue_struct still fails on bar.b.push_back. On 24 matching replays 530/532 identified guards executed. t_dynarray_concat had no stop sites. The two missed guards at t_queue_class lines 36 and 37 occur inside foreach over an empty queue. Both appear in generated code. A separate empty-queue probe exited 0 and singleton probes for both case arms exited 1 at the corresponding stops.
* QUAL-279 replaces unresolved selected stores for bounded fixed patterns. Slang 12.2.0 --std 1800-2023 --top t rejected an initial directed row type with incompatible bounds. The corrected [4:6] row and all three original passing pattern examples elaborated. Generated fixedpatterns passed ASan and UBSan with 82.50/41.67% Vt.h coverage. Eight focused CMake probes passed with pinned381 and build380. cs381patterns accepted 17/22 simulated drivers including t_array_pattern_2d, t_array_pattern_default_recursive and t_array_pattern_unpacked with 11, 8 and 9 guards respectively. Across 15 matching replays 222/222 identified guards ran. t_array_non_blocking_loop and t_array_unpacked_public had no stop sites. Five failures remain in this selection.

The successive frontend runs passed 226, 227 and 228 unit tests and 101, 101 and 102 ClassConstraintTests respectively. Coverlet Vfe line/branch percentages were 57.58/44.47, 57.59/44.48 and 57.63/44.47. See frontend M10-qualification.md for replay seeds, minimized failures and three killed directed mutants. No Stryker score. StrictDoc exports passed on both sides.

## Inventory F | Frozen QUAL-275 (2026-12-17 UTC)

The original v5.050 gate accepted 845 of 2,238 drivers on the first run in 3,152 s, up nine from E with no acceptance losses. 800 accepted drivers ran simulation, including four expected simulation failures. Another 42 compiled only, two linted successfully and one matched an expected compile diagnostic. 1,392 failed and t_array_pattern_enum skipped. Exit 10. Never pool the later focused results. No timeout or kill status and no forced result were observed. Flakiness and the count of independently proven semantic failures remain unmeasured. No automatic qualification credit.

Read verification/m10/csharp-inventory-f.json and csharp-inventory-f.tsv. Use the QUAL-270 reproduction steps with frontend f1055e201b83cb315e7ee4546229c20750f70128, VeloSim 5ca1d9504aa71da1c7e35d8c5ca04efca7f4897c, pinned377/build376, SDK 11.0.101 and three workers. The comparison against cs2238e370 matched every driver ID and SHA256. All 165 rand|constr phase vectors and accepted IDs matched E, including 158 framework acceptances and 154 with simulation. Historical recovery remains 110/117. All five recovered dynamic arrays plus foreach_array, queue, queue_array and queue_assignment simulated. Two other failed drivers changed phase. Inspect t_param_array3 (explicit VFE_CONST_ARRAY_CALL instead of simulation failure) and t_math_shortcircuit_dynsel (generation instead of elaboration).

The run wrote exit, drivers.jsonl and summary.json. An auxiliary post-run check then failed because the launcher omitted baseline.json. Preserved its stderr. Verified sha256sum -c ../inputs.sha256 from test_regress against the manifest written before launch. Used velosim_compare.load_run on all rows with each summary hash checked against that manifest or E's unchanged driver.py and input.vc. Ran python3 -B velosim_compare.py ../../cs2238e370 ../../cs2238f377. Used the exit file timestamp for driver completion. For the next launch, write the output of velosim_results.campaign_hashes for the prepared csharp test_regress to the run's baseline.json before starting.

## QUAL-280 | Packed keys and function calls

C# 4245e63 and VeloSim reader c51f957. Reproduce with QUAL-270 commands and pinned382/build380 using verification/m10/csharp-packed-fields.json. The previous frontend produced unresolved assignment target values (reader exit 4). Slang 12.2.0 accepted both directed examples and both original drivers' sources. Run standalone Verilator 5.050 --binary --timing -Wno-fatal -j 2 --top t on each directed file in separate directories, then obj_dir/Vt. Both matched VeloSim's application lines. LLVM 19 ASan and UBSan passed. Generated Vt.h line/branch coverage was 51.28/37.10% on packedfields and 75.11/60.53% on packedclock. The initial repeat-delay clock generator failed explicitly as unsupported. The checked-in model uses explicit edges. Focused CMake selections passed 8/8 and 5/5, overlapping on packedfields. The first clock wrapper substituted its output directory into a probe name and failed to find the input file. The corrected selection passed. Frontend 229/229 units and 103/103 ClassConstraintTests, Vfe 57.68/44.53%. See VFE-M10-INTERVAL-120 for coverage, mutation and seed. Both StrictDoc exports passed.

Identical cs381patterns and cs382packed selections moved from 17/22 to 19/22 with no acceptance loss. All six t_array_pattern_side_effect sites ran. Only six of twenty t_array_pattern_packed guards executed, with the other fourteen following an initial $finish. The separate clocked probe exercises both directions, old values and NBA publication. 234/248 identified guards across 17 matching replays. Two zero-site replays remain inconclusive. t_array_in_struct, t_array_mda and t_array_pattern_concat remain open. Slang rejected the latter's array-as-element extension at line 24. Preserve the distinction from a standard assignment pattern.

The earlier frozen QUAL-278 full compiler_csharp_packed CTest passed 1/1 in 1129.56 s, exit 0 and empty stderr. Verified ct380.sha256, inputs.sha256 and cli.sha256. It predates both pattern changes. Inventory G on QUAL-280 started 00:06:29 UTC, with a pre-launch baseline.json and inputs.sha256 including driver.py and input.vc.

## QUAL-281 | Portless array constant functions

See verification/m10/csharp-static-rows.json and VFE-M10-INTERVAL-121. Reproduce with QUAL-270 commands using pinned383 and reader build380, including the listed cases for cs383static. Pinned382 rejected both calls in csharp_staticrows.sv at lines 13 and 14 with VFE_CONST_ARRAY_CALL. The new directed probe passed the strict host under LLVM 19 ASan and UBSan. Vt.h line/branch coverage 45.24/27.27%. Slang 12.2.0 --std 1800-2023 --top t --ast-json gave a={15,10,3} and same=1 for both zero and a disposable nonzero (9) initializer. Warnings identified the implicit static local and the skipped initialization. Verilator v5.050 --binary --timing -Wno-fatal -j 2 --top t produced STATIC_ROWS_OK on the checked-in probe.

Focused CMake passed 7/7. Original two-state drivers accepted 10/14 in 61 s, including t_param_array3 with all five guards reached. 66/80 guards ran on ten matching replays. All 14 misses are from the clocked portion of t_array_pattern_packed as discussed in QUAL-280. The 230 frontend units and 104 ClassConstraintTests passed. Coverlet Vfe line/branch coverage 57.73/44.57%. A forced-equal mutant was killed. See frontend M10-qualification.md for the seed, minimized case and scope. Both StrictDoc exports passed. No retry totals or inventory credit.

Full compiler_csharp_packed CTest started on pinned383 in build383 at 00:12:17 UTC. Its separate Ninja configuration uses the hash-verified build380 reader binary with unchanged compiler sources, fresh directed inputs and a separate output tree. The running inventory G predates this change.

## QUAL-282 | Instance-specific int array parameters

Pinned383 failed arrayslots on hierarchical references and used all defaults in the mixed-direction case. Pinned384 recovered t_param_array2 but still failed to resolve selected member syntax in t_param_array8. Pinned385 uses the existing hierarchical array lookup for both parameter and storage declarations. Reproduce via QUAL-270 with pinned385, build380 and the exact cases from verification/m10/csharp-array-slots.json. With Slang 12.2.0 --std 1800-2023 --top t --ast-json the three same-direction actuals become {11,13,17}, {23,29,31} and {3,5,7}. Verilator 5.050 --binary --timing -Wno-fatal -j 2 --top t and VeloSim both printed ARRAY_SLOTS_OK. LLVM 19 ASan and UBSan passed on this probe. Generated header coverage 77.69/53.85% lines/branches. Diagnostic csharp-array-bind.sv printed ARRAY_BIND_OK under pinned384 ASan and UBSan, header coverage 82.24/58.33%. Keep its Verilator reversal discrepancy open. No upstream edits.

cs385arrays accepted 12/14 in 67 seconds, up two on identical IDs vs cs383static. All four guards each for t_param_array2 and t_param_array8 ran. 74/88 guards reached across twelve matching replays. The 14 missed sites are the clocked region in t_array_pattern_packed. t_param_array5 stopped at 28. t_param_array7 now rejects unsupported string and struct actuals instead of using defaults. Six CMake probes passed, 231/231 units and 105/105 ClassConstraintTests. Vfe Coverlet lines/branches 57.77/44.61%. Both StrictDoc exports passed. See VFE-M10-INTERVAL-122 for seeds and directed mutation.

## QUAL-283 | Typed string, wide and packed record parameters

Frontend c9c6245 with build386, a fresh two-state Release Ninja reader built with clang++-19 -O3 -fvectorize -fslp-vectorize. The CMake cache for building this reader references pinned385. The tests selected pinned386 explicitly. Use QUAL-270 commands with those versions and verification/m10/csharp-typed-params.json. Previous pinned385 reported VFE_ARRAY_ACTUAL for the string and struct actuals. Seven focused packed probes passed. cs386typed accepted 19/20 simulations including all 16 guards in t_param_array7. The one remaining failure is t_param_array5 at line 28. Of 288 identified replay sites, 274 ran and 14 followed the initial $finish in t_array_pattern_packed. Do not add focused outcomes to any full inventory.

The earlier equality-only string comparison passed even with numeric packing. Added lexical comparison with unequal lengths. The old build380 reader then stopped at line 12, the updated reader printed TYPED_PARAMS_OK under ASan and UBSan. Generated Vt.h LLVM 19 line/branch coverage was 42.86/39.17%. Instrumented cpp_codegen.cpp in the packed reader via clang++-19 -std=c++26 -march=native -O0 -DNDEBUG -fprofile-instr-generate -fcoverage-mapping with csharp_uhdm.cpp and libvfe_cpp.a. Replayed the directed graph plus t_param_array7, t_param_array8, t_assoc and t_queue_arg. llvm-profdata-19 and llvm-cov-19 reported 35.69/22.91% in cpp_codegen.cpp, including 524 evaluations of the constant type check.

Slang 12.2.0 elaborated the final probe. Verilator 5.050 passed the original directed input and passed the added lexical check, then stopped at line 20 on the added runtime invalid-index check. Preserve this discrepancy. The two-state test expects an empty string for an invalid index. A separate constant out-of-range probe in Slang produced an error and an empty AST value, so it supplies no runtime evidence. Windows Release units passed 232/232. ClassConstraintTests passed 106/106. Vfe coverage 57.78/44.67%. Both StrictDoc exports passed. See VFE-M10-INTERVAL-123 for the killed mutant, negative inputs and replay seed.

Previous frozen build383 CTest on QUAL-281 passed compiler_csharp_packed 1/1 in 1307.78 s. All three manifests verified, stderr empty and exit zero. This predates QUAL-282 and 283.

## QUAL-284 | Return fixed arrays by position

Reproduce via QUAL-270 using the cs387return list in verification/m10/csharp-array-return.json and build386. All 20 original v5.050 drivers simulated and accepted on the first run (123 s), 283/297 stop sites reached in separate replays, missing 14 after the early finish in t_array_pattern_packed. All nine guards in t_param_array5 ran. Before, pinned386 broadcast zero and stopped at line 28. The new csharp_aliasreturn.sv stopped at line 15 with broadcast five. After, ALIAS_RETURN_OK on C# with ASan/UBSan and standalone Verilator 5.050 --binary --timing -Wno-fatal -j 2 --top t. Slang 12.2.0 --std 1800-2023 --top t --ast-json confirmed 9,8,7,6,5. LLVM 19 generated Vt.h lines/branches 50/36.96%. Focused CMake aliasreturn arrayslots typedparams arrayfold staticrows packedclock passed. Both StrictDoc exports passed. See frontend INTERVAL-124 for coverage and mutation.

## QUAL-285 | Bind interface aliases through actual receivers

Use the QUAL-270 replay procedure with verification/m10/csharp-interface-types.json and build386. Pinned387 failed csharp_iftype.sv on both nested and formal references. Pinned388 accepted 17/24 original t_lparam_assign_iface drivers, missing the ordinary named formal path. Pinned389 accepted all 24 including two prior controls. Replays exercised 45/45 guards across 17 drivers. Seven had no stop sites. The expanded cs389iftypes run accepted 34/40 in 150 s with 66/68 guards observed, two missed in t_interface_generic_modport_param, one split model and nine no-stop drivers. Compared with F, 24 new accepts and one loss on t_interface_derived_type (two-dimensional VFE_ARRAY_ACTUAL). Do not add focused results to inventory G. IF_TYPE_OK on ASan/UBSan generated C++ and Verilator 5.050 --binary --timing -Wno-fatal -j 2 --top t. LLVM19 Vt.h 77.86/51.43% lines/branches. Slang 12.2.0 --std 1800-2023 --top t --ast-json reports logic[4:0] and logic[9:0] for the array formal source, rejects direct hierarchical type access on probe lines 20–21. Focused CMake iftype generic ifshape nestedif hierarray aliasreturn and both StrictDoc exports passed. Pinned CTest build389 captured before trimming a trailing blank line. See INTERVAL-125 for managed verification.

## QUAL-286 | Check multidimensional override shape

Repeat QUAL-270 with verification/m10/csharp-row-binding.json, pinned390 and build386. cs390rowbind accepted all 13 original drivers on first attempts in 89 s with 83/83 guards observed across 12 replays. t_interface_derived_type recovered from cs389iftypes VFE_ARRAY_ACTUAL but contains no stop sites and does not consume its matrix in the active branch. The independent csharp_rowbind.sv failed twice at elaboration before. It now prints ROW_BIND_OK under ASan/UBSan. LLVM19 Vt.h lines/branches 76.32/54.76%. Slang 12.2.0 --std 1800-2023 --top t --ast-json rows.json independently produced [7,9,11],[5,5,5] in both scopes and k=5. Verilator 5.050 --binary --timing -Wno-fatal -j 2 --top t rejects tab as nonconstant on line 3. Kept the stronger check. Focused CMake rowbind arrayslots typedparams aliasreturn iftype and both StrictDoc exports passed. See INTERVAL-126 for managed tests.

## QUAL-287 | Inherit interface port headers and resolve concatenation widths

Use QUAL-270 with cs391ifwidth and build386 (verification/m10/csharp-inherited-interfaces.json). First-run 19/23 in 88 s. Recovered t_interface_hierparam_bits (all four guards), t_interface_param_dependency (all 13) and t_interface_typedef2. That last driver has no stop checks. Its six display lines reported 8/16 and 4/32 respectively for p1 and p2 fields and parameters, matching the two declarations. Across all cases 46/51 replay sites were observed, five absent in three generic parameter cases and four drivers without stop sites. Pinned390 failed the permanent probe on y.msg_t. Afterward INHERITED_IF_OK with ASan/UBSan and Verilator 5.050 --binary --timing -Wno-fatal -j 2 --top t. LLVM19 Vt.h lines/branches 75.59/55.77%. Slang 12.2.0 --std 1800-2023 --top t --ast-json rejects q.N in a constant expression at line 25. Focused CMake inheritedif iftype rowbind generic ifshape nestedif passed with both StrictDoc exports. See INTERVAL-127 for managed evidence.

## QUAL-288 | Context-size integral masks and check delayed interface outcomes

Repeat via QUAL-270, build386 and verification/m10/csharp-cast-mask.json. cs392castmask accepted 17/17 in 67 s, 91/91 identified guard sites observed. Includes 10/10 in each inline nested port model. Two no-inline split models lacked instrumentation, two drivers have no stop sites. Pinned391 produced XOR 1 instead of XOR 15 for the four-bit type and stopped in csharp_castmask.sv at line 8. ASan/UBSan and Verilator 5.050 --binary --timing -Wno-fatal -j 2 --top t now print CAST_MASK_OK. Slang 12.2.0 --std 1800-2023 --top t --ast-json reports both masks as 31, 131071 and 9223372036854775807. csharp_delayedif.sv moves the completion witness into the checking process at time 1, before termination at 2. Both tools print DELAYED_IF_OK. Replacing limited.CAP!=9 with limited.CAP!=8 on a scratch copy stopped at line 12, exit 1. This supplies directed coverage for the family without crediting five missed upstream checks. LLVM19 Vt.h lines/branches 68.21/46.51% castmask, 75.86/53.85% delayedif. Focused CMake castmask inheritedif rowbind iftype aliasreturn generic and delayedif passed, as did both StrictDoc exports. See INTERVAL-128.

## Inventory G | Frozen QUAL-280, 2026-12-17 UTC

cs2238g382, 4245e6316f105bc8f69315ed4fb49e491f3d8c5b C# and c51f957b3172386f0ea413471e0dae6840562fa5 VeloSim, upstream v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c. Windows .NET 11.0.101 Release, Linux clang++-19 -O3 -fvectorize -fslp-vectorize, original simulator and simulator_st drivers, single-thread two-state, three workers. 3,718 driver seconds. No retries, no forced outcomes, no timeouts or kills. The launcher reported exit 10 and independently validated all 2,238 rows against the staged input hashes. Stderr empty.

853 framework accepts, 1,384 failed contracts and one skip (t_array_pattern_enum). Of the 808 accepted simulations, 790 had no file golden, 14 had a file golden and four expected a negative simulation. The other 45 were 42 compile-only, two positive lint and one compile diagnostic. All 2,238 driver identities and hashes matched F, with eight new accepts and no losses. t_param_pattern_init advanced from generation to a simulation failure. No inference of flakiness, unique semantic defect count or full qualification. The packed pattern driver misses 14 checks on separate replay.

The 165 rand|constr driver identities, hashes, phase status vectors and accepted IDs match F. Of 158 accepted, 154 simulated. Joining csharp-recovery.json cases by ID and driver hash matches all 117 historical failures. Exactly 110 recovered, including 106 accepted simulations. The other four are listed in crossChecks.historical117 in verification/m10/csharp-inventory-g.json. The same seven QUAL-239 contracts remain open.

From the verified cs2238g382/test_regress directory run `sha256sum -c ../inputs.sha256 && python3 -B velosim_compare.py ../../cs2238f377 ../../cs2238g382`. The G TSV retains all 2,238 cases including prior kind and the first observed signal. Initial signals are triage labels. Later focused runs remain separate.

## QUAL-288 | Associative arrays and open contracts, 2026-12-17 UTC

Reproduce via QUAL-270 with the 20 cs392focus IDs in verification/m10/csharp-associative-recheck.json. Three workers, 55 seconds. All eight t_assoc drivers passed at pinned392 and reached all 250 identified guards. All five additional associative randomization drivers passed. The entire group reached 298/300 guards. The original t_constraint_assoc_arr_basic repeats randomization without calling the final object's self_check, leaving lines 175 and 176 unobserved. No upstream edits.

Exactly seven failed. The adapter rejected three lint contracts and one standalone compile contract. In separate scratch directories run Slang 12.2.0 --std 1800-2023 --top t on each exact source and run the C# CLI --no-skip-identical --uhdm input.uhdm with the same source, then velosim_csharp_uhdm input.uhdm Vt.h and clang++-19 -std=c++20 -fsyntax-only -pthread with generated and runtime includes on csharp_host.cpp. Slang rejects inline_var_ctl_unsup_1. Generation rejects RAND_ACTIVATION at 20 and 21. The other three compile through syntax checking but do not match a Verilator diagnostic contract. The other failures were CLASS_HANDLE_ORDER at 32, VFE_UNSUPPORTED_RANDSEQUENCE at 167 and a simulation stop at 105 in t_constraint_operators. No new gate credit.

Separately, build389 compiler_csharp_packed passed 1/1 in 1287.27 seconds at QUAL-285. Exit 0, all three manifests verified after completion and launcher stderr empty. That run predates the matrix, header inheritance and mask changes.

## QUAL-289 | Fixed array fields in constants and nested type aliases

Use the QUAL-270 workflow with pinned394, build386, 3 workers, and the 31 IDs in verification/m10/csharp-record-constants.json. C# Release 240/240 units and 113/113 class properties, 256 trials (new seeds PCG(1,465001) and PCG(1,466001)). Unit Coverlet lines/branches 58/45.05%, RecordArrays 87.5/64%. A reversed field-lane mutant failed after two shrinks to (2, False, 4), seed 5e_z5rjICIT1. Both StrictDoc exports passed. The new packed recordarray and typechain probes failed before (line 15 stop on 392 and missing nested types on 393), passed on 394 with clang++-19 ASan/UBSan and on Verilator 5.050 --binary --timing -Wno-fatal --top t. Slang 12.2.0 --std 1800-2023 --top t --ast-json independently retained signed -4 and 43. Focused CMake passed both plus iftype, inheritedif, rowbind and castmask.

30/31 accepted with simulation in 161s. All 17 t_lparam_dep_iface cases ran, ten more than 393. 95/95 recognized generated guards reached with matching replay output across 28 cases. Two had no stop sites. t_interface_array_parameter_aggregate previously stopped at line 36. Now its --binary schedule has no clock edges and reports NO_FINISH. Verilator --binary --top t also quiesced at time 0 with no finish marker. Supplemental only, regenerate Vt.h from the same source.uhdm without splitting, compile upstream_host.cpp under ASan/UBSan with VS_TIMING_LOOP=0, VS_SELF_DRIVEN=0, VS_SIM_TIME=1000ULL, VS_MULT=1ULL. The external clock produced the finish marker. Keep the driver failed. No change to frozen H or to the historical 117.

## QUAL-290 | Interface header nets, modport paths and generated consumers

Same workflow as QUAL-270, pinned396 and build386. Use the 13 original drivers in verification/m10/csharp-interface-views.json, three workers. Matched by ID and driver hash. 394 accepted two. 395 accepted ten. 396 accepted twelve with simulation in 64 s. Only t_array_in_struct still stops at line 27. Six counter replays reached 37/37 recognized guards with identical output. Four split models and two without recognized stops are unmeasured. The generated receiver tests have no upstream stops, so csharp_ifacescope.sv checks both outputs at two distinct values.

C# units 242/242. ClassConstraintTests 115/115 with 256 trials for new PCG(1,467001) and PCG(1,468001) properties. See INTERVAL-130 for coverage and negative cases. ASan/UBSan passed ifaceview and ifacescope after reader failure on 394 and 395 respectively. Verilator 5.050 --binary --timing -Wno-fatal --top t agreed on both markers. Focused CMake passed both and typechain, inheritedif, iftype, recordarray. Both StrictDoc exports passed.

Separately build392 frozen at QUAL-288 passed compiler_csharp_packed 1/1 in 1725.38 seconds. Exit 0, empty stderr, inputs.sha256, cli.sha256 and ct392.sha256 verified. That run predates QUAL-289 and QUAL-290.

## QUAL-291 | Unpacked record slices and signed storage bounds

Use QUAL-270 with pinned397 and the 21 drivers in verification/m10/csharp-record-slices.json. The focused inventory used the earlier build386 reader. 11/21 accepted in 92s. All 16 t_array_in_struct guards now reached. 87/101 total guards reached in counter replay. The 14 unobserved in t_array_pattern_packed follow an initial finish before its clocked checks. Keep the qualification gap. See the JSON for the ten still failing. The follow-up negative-range fix uses a distinct reader.

The packed recordslice probe initially stopped at line 19 on pinned395. Correcting stride made the visible values match but inspection found a Wide<65536> temporary for a 64-bit field with range [-2:1]. Adding a prefix sentinel exposed a second failure at line 28 on pinned397 with reader 386. Build398 preserves both sentinels and agrees with Verilator 5.050 --binary --timing -Wno-fatal --top t. ASan/UBSan passed. LLVM generated Vt.h line/branch 50.76/47.92%. Focused CMake passed badextent, recordslice, recordarray, ifaceview and ifacescope with pinned397 and build398.

Ninja built the two CMake object targets for cpp_codegen.cpp and csharp_uhdm.cpp with clang++-19 -O3 -DNDEBUG -fvectorize -fslp-vectorize (-march=native for the generator). Linked these to the existing build386 graph library with -pthread. No C++ frontend execution. Existing unused variable warning in cpp_codegen.cpp. An independent -O0 -fprofile-instr-generate -fcoverage-mapping -fsanitize=undefined -fno-sanitize-recover=all generator processed recordslice, t_array_in_struct and an over-limit member. It produced identical recordslice output to Release and rejected the oversized input with no header. llvm-cov-19 report for cpp_codegen.cpp 21.32/12.07% lines/branches. C# 243/243 units, 116/116 class properties, new PCG(1,469001), 256 trials. See INTERVAL-131 for the killed stride mutation and Coverlet. Both StrictDoc exports passed.

## QUAL-292 | Context-sized packed record assignments

Use QUAL-270, pinned398, build398, verification/m10/csharp-packed-record.json and three workers. 13/15 original drivers accepted through simulation in 73 s. t_struct_packed_value_list and t_struct_pat_width previously stopped and now reached 14/14 and 4/4 guards. t_array_in_struct reached 16/16 with the signed-bound reader. Total reach 98/112. t_array_pattern_packed has 14 unobserved guarded sites as in QUAL-291. t_struct_contents has no recognized stop sites. t_struct_pat reports unsupported int and byte keys at lines 62 and 71. t_struct_unpacked_init_param still loses the member initializer.

C# 244 units and 117 class property tests passed. This property count is unrelated to the historical set of 117 failed drivers. See INTERVAL-132 for the replay seed, minimized mutation, malformed cases and Coverlet. Both StrictDoc exports passed. Pinned397 stopped at csharp_packedrecord.sv line 16. Pinned398 printed PACKED_RECORD_OK under clang++-19 ASan and UBSan, matching Verilator 5.050 --binary --timing -Wno-fatal --top t. The initial block observes the assignment after a delay, so this does not establish scheduling within the same timestep. Generated Vt.h LLVM lines/branches 80.71/58.33%. Focused CMake passed packedrecord, badextent, recordslice and packedfields. A separate frozen full compiler_csharp_packed CTest started on build399 with pinned398 and the build398 reader on Dec 17 at 02:09:24 UTC. Inventory H remains on QUAL-288.

## QUAL-292 | Typed associative array recheck and matched driver outcomes

The independent cs398maps run accepted all eight t_assoc drivers and all five selected associative randomization drivers. The seven historical open contracts still fail. All 20 driver hashes, phase status vectors and verdicts match QUAL-288. The earlier full recovery count stays at 110/117, including 106 simulations. No new full-suite result is claimed. Reproduce using the QUAL-270 workflow, pinned398 Release CLI, build398 reader, three workers and all 20 drivers in verification/m10/csharp-typed-arrays-292.json. The 79 s run had no retries. Instrumented replay observed 250/250 recognized guards in the eight t_assoc cases and 48/50 in the other five accepted cases. The same two guards in t_constraint_assoc_arr_basic remain unobserved. The 117 passing .NET class tests do not count as upstream recoveries.

The report also joins earlier focused runs by ID and driver hash, checking failure events and the original Self PASSED log records. Ten t_lparam_dep_iface recoveries, ten interface variants, one record array slice and two packed record assignments make 23 distinct improvements on those runs. gen8 and its no-inline variant have no recognized guards. Some split models cannot be instrumented. These comparisons neither add to H nor demonstrate full-suite stability.

## QUAL-292 | Reference disagreement on omitted fields

Slang 12.2.0 accepted t_struct_unpacked_init and t_struct_pat but rejected t_struct_unpacked_init_param.v:22:22 for two missing member keys (m_lo and m_mid). The original driver expects the declaration defaults on this partial pattern. VeloSim stopped at line 31 with zero instead of five. Separate the normal variable initializer case from the compatibility behavior for a partial named pattern. Do not silently substitute zero. Reproduce with `slang --std 1800-2023 --top t --ast-json <fresh.json> <source.v>` per source. Logs and ASTs in scope264/state471/defaults. All three inputs compared byte-for-byte with inventory H.

## Inventory H | Frozen QUAL-288, 2026-12-17 UTC

906/2238 original driver acceptances, including 861 with simulation. Net +53 vs G, with 54 newly accepted simulations and one loss. 1331 failures and one skip. No retry or semantic qualification credit. Frozen C# 8a9ec669602a1bfec83ad4b8be7ec12268f5379d, VeloSim e436b1d3efb933c7fd0ce6b1fdc1bcaef176a60d. See verification/m10/csharp-inventory-h.json and csharp-inventory-h.tsv.

Single-thread two-state Windows .NET 11.0.101 Release, pinned392, Linux build386 reader and clang++-19 -O3 -fvectorize -fslp-vectorize. v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c. In the isolated test_regress directory run `python3 -u velosim_driver.py --velosim -j 3` as for G. Exit 10 after 4014 seconds. No forced entries or timeout/kill statuses. Verified inputs.sha256, empty gate.stderr, all 2238 rows and baseline hashes. `python3 -B velosim_compare.py ../../cs2238g382 ../../cs2238h392` matched every driver ID and SHA256. All 165 rand|constr identities, event statuses and verdicts matched G. Still 158 accepted, 154 simulated. Of 117 historical failures, 110 recovered and 106 simulated, with the same seven unresolved.

One lost driver, t_typedef_iface_typedef2, hit VFE_INTERFACE_TYPE at line 18. Its body checks no typedef value. A separate 5.589 s run on QUAL-292, cs398lost, accepted it through simulation after alias specialization work. H remains unchanged. H recorded 94 category transitions including 37 new interface type diagnostics and one array actual diagnostic. t_array_pattern_enum skipped. No estimate of flakiness or new semantic pass total.

## QUAL-293 | Constant declaration defaults in unpacked records

Reproduce as for QUAL-270, pinned399 and build398, three workers, IDs in verification/m10/csharp-record-defaults.json. 11/12 original drivers accepted in 72s. The two previously failing default cases executed their ten recognized checks. Across all accepted cases replay reached 86/86 guards. t_struct_init still fails parsing the mixed replication at line 90. The non-golden t_struct_unpacked_init prints a decimal number for %p. Retain the framework result, exclude it from semantic credit pending aggregate formatting. Slang 12.2.0 accepted the variable declaration source and rejected the partial named parameter pattern at line 22. This fallback is scoped to compatibility with the pinned reference.

The permanent csharp_recordinit.sv failed at line 13 on pinned398. Two independent widths of a parameter value and a 94-bit mask now pass on pinned399 with clang++-19 ASan/UBSan and Verilator 5.050 --binary --timing -Wno-fatal --top t. LLVM Vt.h line/branch 68.60/53.80%. Focused CMake recordinit, packedrecord, recordslice, recordarray passed. Unit 245/245 and class properties 118/118. See INTERVAL-133 for Coverlet and the minimized mutation. Both StrictDoc exports passed. Inventory I and build399 predate this change.

## QUAL-294 | Specialized interface widths through nested receivers

Pinned402 + build398, as QUAL-270 with state475 and cs402typebits (IDs, phase exits and reader digest in verification/m10/csharp-interface-bits.json). 27/29 accepted with simulation in 122s, 72/72 recognized guards reached. The typedef2 test has none. The same seven that failed generation in the direct pinned398 source scan now execute, including the three template mismatch cases, array ports, bisect1, cfg_zero and template_nested. The eighth change relative to intermediate pin400 is t_paramgraph_nested_iface_typedef:92, where the 71-bit channel had been treated as one bit. Two original driver failures are still in generation. Do not add focused drivers to H or I.

On pin399 csharp_ifacebits.sv left unresolved references. Initial fix pin400 produced zero for the nested localparam on line 25. Pin401 fixed traversal but failed to generate v.lanes. Pin402 passed clang++-19 ASan+UBSan (generated Vt.h line/branch 73.08/50.00%) and CMake probes ifacebits typechain iftype inheritedif ifaceview. Slang 12.2.0 rejects the hierarchical queries. Verilator 5.050 --binary --timing -Wno-fatal --top t stops at line 36. An instrumented variant printed D=3 versus inline payload=12. We retain P=10, W=P+1, payload=W+1=12 for both queries. This is compatibility behavior, not an IEEE conformance claim.

Release .NET 11.0.101, 246/246 units, 119/119 ClassConstraintTests, VFE_FUZZ_ITER=256, PCG(1,473001). Forcing the member return width to 1 failed InterfaceTypes_Bits at width 2, seed 0EUm5YWrmcY1. Directed mutation only. Coverlet 10.1.0 Vfe 58.21/45.35%, InterfaceTypes Impl 90.56/79.78, ConstEval 68.03/56.28, Modules 83.18/77.11. Both StrictDoc exports passed.

Independent frozen QUAL-292 build399 compiler_csharp_packed passed 1/1 in 1608.67s at 02:36:13 UTC. Verified ct399.sha256, inputs.sha256, cli.sha256 and zero byte Windows ct399.err. This excludes QUAL-293 and later.

## QUAL-295 | Resolve integral record pattern type keys

Use QUAL-270 with pinned405, state478, build398, cs405keys and verification/m10/csharp-record-keys.json. 16/18 accepted simulations, 109/123 recognized guards reached in replay. t_struct_contents has none. The 14 unobserved guards in t_array_pattern_packed were also unobserved on pinned398. No driver gain claimed. t_struct_pat now elaborates the type keys but generation still rejects the two nested array assignment targets. t_struct_init stops at the mixed replication syntax on line 90.

Original type-key excerpt rejected with VFE_PACKED_RECORD on pin402. Intermediate pin403 reached the multi-item replication, where separator tokens inflated the count. Extended csharp_typekeys.sv including a typed localparam passed Slang 12.2.0 compilation and Verilator 5.050 --binary --timing -Wno-fatal --top t. C# clang++-19 ASan+UBSan passed, LLVM generated Vt.h line/branch 45.86/45.89%. CMake typekeys and recordinit passed. .NET Release 247/247 units and 120/120 ClassConstraintTests, 256 iterations PCG(1,476001). Directed mutation of the binder on pin403 overwrote an explicit key, failing RecordKeys_LastMatch seed 2vWMOXN-aqx1 at (1,false,false). No Stryker score. Final Coverlet Vfe 58.24/45.41%, PackedFields Impl 89.11/68.84 and ConstEval 67.85/56.24. Both StrictDoc exports passed.

## QUAL-296 | Place constant array keys and spliced ranges

QUAL-270 workflow, pin406, state479, build398, cs406placement and verification/m10/csharp-array-placement.json. 21/24 accepted including 20 simulations in 109s. Two gains vs H: t_array_pattern_concat (61/61 recognized guard sites reached) and t_param_pattern_init (14/14). Total reach 196/210. t_array_pattern_packed still has 14 unobserved guards, t_interface_and_struct_pattern has no recognized sites and t_param_array9 did not simulate. t_assign_pattern_cmp generation, t_interface_array_parameter_aggregate NO_FINISH and t_param_pattern3 elaboration remain open.

csharp_placement.sv stopped at line 17 on pin403. Verilator 5.050 --binary --timing -Wno-fatal --top t and C# through ASan/UBSan passed the final probe. LLVM generated Vt.h 41.41% line, 21.43% branch. Verilator rejected a preliminary mixed-width array splice and demonstrated ascending numeric source order on a descending package array. Its t_array_pattern_concat lines 117-118 require the same order. Slang 12.2.0 rejects array-valued elements in scalar pattern positions. Limit this compatibility extension to equal-width one-dimensional sources. CMake placement typekeys arrayfold passed. .NET Release 248/248 units and 121/121 ClassConstraintTests at VFE_FUZZ_ITER=256, PCG(1,479001). Reversing the source enumeration failed ArrayKeys_Ordinal, seed 05FBjOR0Xly1, shrunk to (1,false,false). Directed mutation only. Coverlet Vfe 58.31/45.49%, PatternPlacement Impl 92.64/74.44, ConstEval 68.01/56.4. Both StrictDoc exports passed.

## QUAL-297 | Resolve class member types in the selected specialization

QUAL-270 with pinned407 + build398, state480, cs407classtypes and verification/m10/csharp-class-schema.json. 8/16 accepted with simulation in 38s. All eight are gains versus H, including t_mod_param_class_typedef1 through 6, t_iface_param_class_typedef and t_struct_with_param_class. Replay reached 22/22 generated guards. Remaining failures include a record-valued class parameter, type and value forwarding, and class-scoped static calls.

csharp_schema.sv failed with VFE_UNSUPPORTED_CLASS_TEMPLATE on pin406. Pin407 passed ASan+UBSan generated host (LLVM Vt.h 56.11% line, 50.00% branch) and CMake schema placement typekeys. Slang 12.2.0 --std 1800-2023 --top t --ast-json returned the five expected top-level $bits values 14,6,16,10,1. Verilator 5.050 --binary --timing -Wno-fatal --top t stopped at 24. A display-only variant printed 14,14,16,10,1. The second pair has two 3-bit fields. Preserve six and retain the disagreement.

.NET Release 249/249 units, 122/122 ClassConstraintTests, VFE_FUZZ_ITER=256 PCG(1,480001). Substituting the default parameter for a supplied argument failed ClassTypes_Width with seed f3fe7NpvfgS1 at 1. Direct mutation only. Coverlet Vfe 58.34/45.56%, Classes Impl 93.08/76.77, Types 90.94/84.49. Both StrictDoc exports passed.

## QUAL-298 | Canonicalize caller class arguments

Reproduce per QUAL-270 with pinned408, state481, build398, cs408actuals and verification/m10/csharp-class-actuals.json. Same 16 IDs as QUAL-297. 10/16 accepted simulations in 69s, including new t_class_param_typedef6 (two guards) and t_param_pattern3 (no guards). 24/24 recognized guards reached. t_class_param_typedef5 now passes elaboration but still fails generation.

csharp_classactuals.sv failed at the class definition and caller argument with pin407. Pin408 CMake classactuals and schema passed. Slang 12.2.0 AST values 7,2,9,12 match the probe. Verilator 5.050 --binary --timing -Wno-fatal --top t and clang++-19 ASan+UBSan C# host both passed. Vt.h 38.81/30.00% LLVM line/branch. Release .NET 250/250 units and 123/123 ClassConstraintTests, PCG(1,481001), 256 samples. Removing the vector range from the specialization key failed ClassActuals_Distinct, seed 1T2mHhb6Q221 at width 2. Direct mutation only. Coverlet Vfe 58.37/45.62%, Classes Impl 93.17/76.82 and Types 90.94/84.49. Both StrictDoc exports passed.

## QUAL-299 | Keep full packed record values in class specialization identity

Use QUAL-270 with pinned409, state482, build398 and cs409config. The 36 original IDs in verification/m10/csharp-class-config.json combine the 16 from QUAL-298 with 20 from csharp-typed-arrays-292.json. 23/36 accepted simulations in 165s. Observed 322/324 identified guards on replay. t_param_pattern3 had no recognized guards. For the 20 associative and open-contract cases all hashes, phase exits and verdicts match QUAL-292. Eight typed associative and five randomization drivers accepted, 298/300 recognized guards reached. Both misses are in t_constraint_assoc_arr_basic. All seven QUAL-239 contracts remain open. No gain on these 36 versus prior focused results.

t_mod_param_class_typedef7 now reaches simulation. The generated guard compares 7 with 7 at source line 38 but never runs. Both initial processes wake at time 1. Parent finish prints the success marker first. The strict host correctly returns 5 for a pending startup peer. Keep the red result. t_class_param_typedef5 reaches generation with an unresolved ::func call.

The 96-bit classconfig probe failed to elaborate on pin408. Pin409 passed CMake classconfig classactuals schema and clang++-19 ASan/UBSan, generated Vt.h 39.82/35.29% LLVM line/branch. Slang 12.2.0 AST widths 7 and 11. Verilator 5.050 --binary --timing -Wno-fatal --top t passed. .NET Release 251/251 units, 124/124 ClassConstraintTests, VFE_FUZZ_ITER=256 PCG(1,482001). Mutating the key from ToHexString to ToI64 failed ClassRecord_HighBits, seed 5OEU-qcmruW1 at width 3. Directed mutation only. Coverlet Vfe 58.44/45.69%, Classes Impl 93.34/77.01, Types 90.94/84.49. Both StrictDoc exports passed.

The JSON also joins QUAL-293 through 299 to the ID and driver hash in csharp-inventory-h.tsv. Among 105 distinct focused IDs, 44 failures from H were accepted in a later focused run with simulation. Two had no recognized guards. The join spans several revisions and includes fixes predating QUAL-293. Never add this count to H or I.

## QUAL-300 | Bind static members to concrete class specializations

Repeat QUAL-270 with pinned410, state483, build398, cs410staticowner and verification/m10/csharp-static-owner.json. 9/19 original driver acceptances in 48s. t_class_param_typedef3 through 5 gained versus H, 5/5 recognized guards reached on these three, 43/43 across the set. t_class_static_order has no recognized guards. No new acceptance on the historical seven.

Pin409 failed generation of csharp_staticowner.sv with unresolved ::pack, ::bump and ::count. Pin410 passed generated ASan+UBSan and CMake staticowner classconfig classactuals. LLVM 19 Vt.h line/branch 45.41/33.33%. Slang 12.2.0 --std 1800-2023 --top t --ast-json confirms separate logic[4:0] and logic[8:0] fields. Verilator 5.050 --binary --timing -Wno-fatal --top t stopped at line 21. A display-only variant showed 31 and 1, widths 5 and 5. Preserve 31 and 257 for the independent specializations.

Release .NET 11.0.101 252/252 units and 125/125 ClassConstraintTests with VFE_FUZZ_ITER=256 and PCG(1,483001). Forcing ClassReceiver to use the default class failed StaticClass_Receiver at width 2, seed eRTkZqB1kTP1. Directed mutation only. Coverlet Vfe 58.46/45.73%, Classes Impl 93.35/77.16 and Expressions 85.06/72.83. Both StrictDoc exports passed.

## QUAL-301 | Select the declaring class through nested scopes

Same 19 drivers as QUAL-300, pin411, state484, build398, cs411qualified. 11/19 accepted simulations in 52s and 62/62 recognized guards reached. t_class_static_order has no guards. Gained t_class_static_member and t_class_static_member_pkg with 19/19 recognized guards. See verification/m10/csharp-qualified-static.json.

Pin410 failed generation on three qualified method references in csharp_qualifiedstatic.sv. Pin411 passed ASan+UBSan (Vt.h LLVM line/branch 43.87/33.33%) and CMake qualifiedstatic staticowner. Slang 12.2.0 accepted and Verilator 5.050 --binary --timing -Wno-fatal --top t printed QUALIFIED_STATIC_OK. .NET 11.0.101 Release 253/253 units, 126/126 ClassConstraintTests, PCG(1,484001), VFE_FUZZ_ITER=256. Looking up the package class in the caller instead left an unbound field, failing QualifiedClass_Static, seed blI_OwvAJ7D1 at 4. Direct mutation only. Coverlet Vfe 58.47/45.75%, Classes Impl 93.34/77.17. Both StrictDoc exports passed.

## Inventory I | Frozen QUAL-292, 2026-12-17 UTC

957/2238 original driver acceptances, 912 with simulation. Net +51 versus H and no losses. 1,280 failed and one skipped. Frozen C# d883b7a050780e684127013a41db65b9ff007e1a and VeloSim 4271dc37b7f0ec0aae860f5c740ed2bc635e98c6. See verification/m10/csharp-inventory-i.json and csharp-inventory-i.tsv. No retries or semantic qualification credit.

Original v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st Python drivers. Three workers, 4331s, .NET 11.0.101 Release, clang++-19 -O3 -fvectorize -fslp-vectorize, two-state, pin398. Reproduce per inventory H with cs2238i398. Commands from test_regress after completion are sha256sum -c --quiet ../inputs.sha256 and python3 -B velosim_compare.py ../../cs2238h392 ../../cs2238i398. All 2238 IDs and hashes matched. Exit 10, empty Windows stderr, zero forced verdicts and no recorded timeout, kill or abnormal process signals. No flakiness measurement. The 45 non-simulated acceptances are 42 compile-only, two positive lint and one diagnostic. No change to t_array_pattern_enum skip.

All 165 rand|constr hashes, phase exits and accepted ID sets matched H. 158 accepted and 154 simulated. The original 117 join has 110 recovered, 106 simulated. Seven QUAL-239 contracts remain open. The 105 distinct IDs from QUAL-293 through 299 include 22 later selected acceptances that failed in I, no reverse losses and no extrapolation.

## QUAL-302 | Distinguish type template declarations from executable defaults

As QUAL-270 with pin412, state485, build398 and cs412concrete. 16/23 original driver acceptances in 69s, 76/76 recognized guards reached. Gained t_class_param_typedef2 and t_class_param_unused_default, one guard each. t_class_static_order and t_class_param_mailbox have none. See verification/m10/csharp-concrete-classes.json. The two earlier failures generated an invalid construction in the unused default despite only requesting concrete handle specializations.

Pin411 rejected csharp_concreteclasses.sv with CLASS_VIRTUAL_NEW. Pin412 passed generated clang++-19 ASan+UBSan (LLVM Vt.h line/branch 51.01/35.00%) and CMake concreteclasses qualifiedstatic staticowner classactuals. The negative csharp_baddefault.sv directly uses the default. Exit 4 at 7:11 CLASS_VIRTUAL_NEW with no header in the direct and CMake probes. Slang accepted the positive and Verilator 5.050 --binary --timing -Wno-fatal --top t printed CONCRETE_CLASSES_OK.

Release 254/254 units and 127/127 ClassConstraintTests, VFE_FUZZ_ITER=256 PCG(1,485001). Clearing the entire pending set when visiting a node failed ClassRoots_Default, seed cAgx8xbqASF1 at 1. Direct mutation only. Coverlet Vfe 58.49/45.78%, Classes Impl 93.44/77.46. Both StrictDoc exports passed. Frozen QUAL-299 on build400 passed compiler_csharp_packed 1/1 in 1353.64s, exit 0 and 164 positive probe messages. Verified ct400.sha256, inputs.sha256 and cli.sha256. That CTest predates QUAL-300 to 302.

## QUAL-303 | Required type parameters and concrete bases

Reproduce as QUAL-270 using the 29 driver IDs in verification/m10/csharp-required-bases.json. The original drivers accepted 20 including 19 simulations and compile-only t_class_param_upcast. Replay reached 79/79 recognized guards. All 16 prior acceptances held. The two extends_static cases moved from rejection to simulation. The two added probes t_class_param_subtype2 and t_class_param_upcast also failed in I. The nine remaining failures are retained. No full inventory credit.

Pin 412 rejected csharp_forwardtype.sv with VFE_UNSUPPORTED_CLASS_TEMPLATE. Pin 413 and build398 generated three concrete structs. Clang 19 ASan/UBSan and Verilator 5.050 printed FORWARDTYPE_OK and Slang 12.2 accepted. Packed forwardtype, concreteclasses and the live baddefault negative matched their contracts. Both StrictDoc exports passed. See INTERVAL-143 for managed evidence including the strengthened property after a surviving mutant.

## QUAL-304 | Typed associative keys supplied as class type parameters

Pin 413 rejected both applications of Table at 19 and 20. After vector binding the remaining 79-bit rejection came from requiring an exactly 79-bit literal for a 65-bit positive index. Convert typed int-map index literals before constraint binding and pattern duplicate checks. Keep comparison RHS and wide paired-axis checks strict. Two independent portable probes keyparam and keycasts verify separate high limbs and signed versus unsigned extension. Pin 414 passed both in clang 19 ASan/UBSan and the packed harness alongside forwardtype, concreteclasses, baddefault, widemap, typedmap and entries. Slang accepted both. Verilator 5.050 --binary --timing -Wno-fatal rejects constraint expressions as non-integral in both. No Verilator simulation result for these probes.

Repeat QUAL-270 with the 52 original driver names in verification/m10/csharp-class-key-types.json. 35 accepted, 34 simulated. All previous 20 held. New simulated acceptances t_class_param_func_return and t_class_param_extends2. 383/385 identified guards reached. In the 20-case associative plus open contract subset the same 13 accepted (298/300 guards). At t_constraint_assoc_arr_basic.v lines 175 and 176 the generated method is never called. Lines 206 onward check randomize status twice without invoking test_obj.self_check. The new companion checks every draw under distinct declared key widths. It does not earn missing upstream coverage. Both StrictDoc exports passed. See frontend INTERVAL-144 for managed coverage and mutation replay.

## QUAL-305 | Enum class identity, static map storage and inherited constants

Reproduce QUAL-270 with the 56 names in verification/m10/csharp-enum-actuals.json. The 35 acceptances in QUAL-304 held and t_class_param_enum, t_enum_param_class and t_enum_param_class2 completed simulation. 38/56 accepted including 37 simulations, with 388/390 guards reached. The two uncalled checks from QUAL-304 remain. No semantic credit. t_class_enum now runs and exposes a class formatting defect at line 40. t_class_param_rewrite now fails at generation on name().

C# 414 rejected csharp_enumkey.sv. Pin 415 bound the static maps but initially rejected the separate parameterized enum in csharp_enumlabel.sv. Handling scoped names alone still left dot references unresolved. The packed model on pin 416 handles both parse shapes. Clang 19 ASan/UBSan and the focused packed harness passed enumkey and enumlabel. Keycasts, keyparam and enummap passed again. Slang accepted both new probes. Verilator 5.050 matched ENUMKEY_OK and rejected Derived::First on the second probe at line 19. Both StrictDoc exports passed. See INTERVAL-145 for coverage, nominal identity mutation and seeds.

## QUAL-306 | Enum order and names across class specializations

Pin 416 rejected the dimension of history in csharp_enumorder.sv. Pin 417 passed clang 19 ASan/UBSan and produced ENUMORDER_OK. Slang accepted and Verilator 5.050 matched. The packed harness passed enumorder, enumkey, enumlabel, keyparam and keycasts. Both StrictDoc exports passed. See INTERVAL-146 for managed tests and the swapped-endpoints mutation.

Repeat QUAL-270 on the 13 drivers in verification/m10/csharp-enum-order.json. Nine accepted and simulated. 19/20 recognized guards reached. t_class_param_rewrite previously failed at generation on name(). The two executed receivers select BAR_0 in the outer and nested class. The missing guard is generated for the uncalled inner class of the default specialization. Replay hit counts are 0,1,1 in generated order. t_enum_type_methods now clears the array dimension and rejects next() during generation. The constant-function path in t_enum_const_methods still emits zero for enum_last and stops at 49. A packed member name and class %p formatting remain open. This evidence does not establish general enum compliance.

## QUAL-306 | Cross-check and full packed harnesses

Release compiler_csharp_packed passed 1/1 on the QUAL-299 snapshot (1353.64 s) and separately 1/1 on QUAL-302 (1377.10 s). Both recorded exit zero. Verified the reader and source, CLI and harness SHA256 lists. The later pin 417 harness is a new run. It must finish before updating these results.

To reproduce verification/m10/csharp-classes-vs-i.json, read csharp-inventory-i.tsv as LF and verify its recorded SHA256. In ascending QUAL order, join each group's cases by id and driver_sha256 to the inventory. Require identical hashes. Keep the acceptance flag and mark an accepted simulation only for a four-phase vector. For each driver retain all observations and compare the final one with the original driver-ok kinds. Preserve the qualification, frontend, reader and scenario metadata on every group. Do not project changes to unobserved cases or credit a compile-only check as a simulation.

The highest priority remaining correctness checks are constant-function enum operations and sequence formals. In t_enum_const_methods.v the generated guard at 49 compares zero with two. Investigate missing type information for the local enm in the constant function before extending navigation methods. In t_class_static_default_arg.v an omitted queue default and an explicit queue both generated m_get_first(0ULL). Inspect the C# packed argument type before judging the shared emitter.

## QUAL-307 | Enum navigation inside constant functions

See csharp-enum-frames.json. QUAL-270 procedure, pin 418 against build398. csharp_enumframe stopped at line 20 on 417. On 418 ENUMFRAME_OK under sanitizers, generated Vt.h coverage 45.24% lines and 27.27% branches. Slang 12.2.0 --std 1800-2023 --top t --ast-json confirmed 21, 3 and Gamma. Verilator 5.050 rejected the constant calls (ASSOCSEL). Packed enumframe, enumorder, enumkey and enumlabel passed. Original 13-driver run accepted 10, including all four observed guards in t_enum_const_methods. Of 24 identified guards one in t_class_param_rewrite was unseen. No extrapolation to inventory J. See VFE-M10-INTERVAL-147 for managed coverage and mutation.

## Inventory J | Frozen QUAL-302, 2026-12-17 UTC

989/2238 accepted, 944 simulated, 1248 failed and one skipped. The 32 gains from I all ran simulation. No lost acceptances. This counts original driver outcomes only. See verification/m10/csharp-inventory-j.json and matching TSV. Separately pin417 passed compiler_csharp_packed and repeated 158/165 randomization outcomes, 110/117 historical recoveries including 106 simulations. Seven contracts remain open.

Original v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st Python drivers, no retries or focused additions. Pin412, .NET 11.0.101 Release, clang++-19 -O3 -fvectorize -fslp-vectorize, two-state. Three workers, 3631s. Reproduce per inventory I with cs2238j412. From test_regress run sha256sum -c --quiet ../inputs.sha256 and python3 -B velosim_compare.py ../../cs2238i398 ../../cs2238j412. All 2238 IDs and hashes matched, exit 10, empty Windows stderr. No forced outcomes, recorded timeouts or kills. No flakiness or semantic qualification claim. 42 compile-only, two positive lint and one diagnostic acceptance. t_array_pattern_enum skipped again.

Independently, QUAL-306 pin417 build402 passed compiler_csharp_packed 1/1 in 1516.53s, exit 0, three input manifests checked. See csharp-rand-417.json. In cs165a417 select the first TSV column matching rand|constr, pass each corresponding t/ID.py to python3 -u velosim_driver.py --velosim -j 2 on a fresh tree for 3600s maximum. Exit 10 after 865 driver seconds. Hashes of the inputs verified, both Windows stderr logs empty. Sorted [id,driver_sha256,[[phase,status],...]] JSON arrays and accepted ID lists matched I and J exactly. All 117 ID and hash pairs matched csharp-recovery.json. These 158 acceptances include 154 simulations. The same four compile-only recoveries and seven failures as QUAL-239 remain distinct.

## QUAL-308 | Runtime enum method chains and packed fields

See csharp-enum-paths.json. QUAL-270 procedure, pin419 build403. Before, build398 rejected next and name from csharp_enumpath at lines 13–18. After, ENUMPATH_OK under sanitizers. Generated Vt.h coverage 55.65% lines and 45.74% branches, native generator coverage unmeasured. Slang 12.2.0 --std 1800-2023 --top t accepted the source. Verilator 5.050 rejected the dynamic step. Packed enumpath, enumframe, enumorder, enumkey and enumlabel passed. Original drivers 11/13 including t_enum_name3, with output P:N and completion. Of 24 recognized guards one remained unseen in t_class_param_rewrite. Managed coverage and mutation in VFE-M10-INTERVAL-148.

## QUAL-309 | Queue and dynamic input defaults

QUAL-270 procedure, pin420 build404. Before, csharp_queueinput stopped at 14 with both actual and default emitted as 0ULL. After, QUEUEINPUT_OK under ASan and UBSan, generated Vt.h 55.78% line and 31.82% branch coverage. Slang 12.2.0 accepted and Verilator 5.050 ran QUEUEINPUT_OK. Packed missingqueue rejected at 6:15 with exit 4 and no header. queueinput, enumpath, typedmap, mapalias and sequence passed. See VFE-M10-INTERVAL-149 for managed coverage and mutation. For native coverage recompile cpp_codegen.cpp with the build403 reader's defines and includes, clang++-19 -std=c++26 -march=native -DNDEBUG -O0 -fprofile-instr-generate -fcoverage-mapping. Link its csharp_uhdm.cpp.o and libvfe_cpp.a, run enumpath, queueinput and missingqueue graphs, merge the three reader profiles with llvm-profdata-19 merge -sparse and use llvm-cov-19 report on cpp_codegen.cpp. 28.05% lines and 16.89% branches for the file, 84.38/56.25 for sequence_argument.

Also repeated direct C# checks of all seven QUAL-239 sources with no driver defines. Use vfe-cs.dll --no-skip-identical --uhdm input.uhdm source.v and velosim_csharp_uhdm input.uhdm Vt.h. For each emitted header run clang++-19 -std=c++20 -I. -I<runtime> -fsyntax-only csharp_host.cpp, then replace -fsyntax-only with -pthread -O0 -fsanitize=address,undefined -fno-sanitize-recover=all -o sim and run ./sim. Both method_types and null now generate and pass C++ syntax, as does inline_var_ctl_unsup_2. All three bodies lack finish and returned VSIM_MISSING_FINISH. The original Verilator diagnostic contracts remain unresolved. CLASS_HANDLE_ORDER at 32, RAND_ACTIVATION at 20, VFE_UNSUPPORTED_RANDSEQUENCE at 167 and the quotient stop at 105 remain. See csharp-sequence-formals.json for hashes, exits and the corrected reader invocation.

Original drivers 33/40 simulated, 520/522 recognized guards seen. Both missed sites in t_queue_class. Compared with inventory J, t_queue_empty_pin and t_class_static_default_arg gained acceptance without a lost driver. t_queue_inherit_call now reports unsupported class-element formals during elaboration instead of a native compilation failure.

## QUAL-310 | Nominal literals and aggregate enum presentation

Use QUAL-270 with pin421 and reader build406. Pin420 and build403 stopped at csharp_enumpattern:18. The first patch stopped at 22 because the class field has no module signal cache. Reading the field's own declaration fixed that. ENUMPATTERN_OK under ASan and UBSan, Vt.h 53.62% lines and 38.64% branches. Verilator 5.050 returned the same marker. Slang 12.2.0 accepted the probe. Packed enumpattern, enumpath, enumframe, enumorder, enumkey, enumlabel and typedmap passed. Native coverage follows QUAL-309 with the six source IDs in csharp-enum-patterns.json and plain C# elaboration. Include the rejected t_enum_type_pins reader invocation. File coverage 32.10% lines and 19.69% branches, the three format helpers 92.31–100% lines and 60–66.67% branches. Managed coverage and mutation in VFE-M10-INTERVAL-150. Prior pin419 build403 passed the complete compiler_csharp_packed CTest 1/1 in 1158.56s with exit 0, three verified manifests and empty Windows stderr.

Original 31-driver group accepted 30 simulations, including t_enum_type_methods and t_class_enum. Ten more than J in this group, zero losses. t_enum_type_pins rejected forever_stmt. No extrapolation to the full inventory. Replays saw 481/482 recognized sites, including all 44 in t_enum_type_methods and all four in t_class_enum. One site in t_class_param_rewrite remained unseen.

## QUAL-311 | Synchronous forever with a loop-local break

Build407 pin421, C# producer unchanged. QUAL-270 commands. Build404 rejected csharp_foreverexit as unsupported forever_stmt. Slang 12.2.0 accepted it and Verilator 5.050 and build407 produced FOREVEREXIT_OK. ASan and UBSan run clean. Generated Vt.h coverage 61.36% lines and 47.06% branches. A single generated continue changed to break stopped at 26, exit 1. Packed foreverexit, forevernested, enumpattern, queueinput and missingqueue all met their contracts. For generator coverage follow QUAL-309 with these two forever fixtures and the three extra one-line negative bodies from csharp-forever-exit.json wrapped in module t and initial. All four negatives exited 4 without a header. File coverage 21.16/12.32%, has_local_break 80/70% lines/branches.

In the original drivers 35/59 accepted, all simulated. 11 gains over J including t_enum_type_pins, no losses. All 31 enum, class and associative IDs from QUAL-310 accepted together. t_enum_type_pins finishes immediately and has no recognized guard. The additional directed probe checks actual traversal, skipped writes, the outer increment and termination. Of 486 recognized sites, two unseen in t_class_param_rewrite and t_timing_clkgen3. No claim of temporal loop support.

## QUAL-312 | Group the first packed reader diagnostic

The previous tool grouped 265 of J's 273 generation failures by the reader's class, call and task counts. The corrected tool accounts for all 273 IDs exactly once across 67 groups in csharp-diagnostics-j.json. These are initial diagnostics, not verified causes. The largest groups include 30 hierarchical references, 25 unresolved references, 21 nested fork frames and 15 unresolved functions. Six of the first 30 use modport expressions. Compare simple identity aliases, forwarded interfaces and nested views before attempting general expression ports.

In a separate copy of the v5.050 staging directory install the project's velosim_*.py files and upstream_host.cpp beside the staged velosim_driver.py. With the framework dependencies available run coverage run --branch --source=velosim_diagnostics -m unittest velosim_contracts then coverage run -a --branch --source=velosim_diagnostics velosim_diagnostics.py <J-root> and coverage json. Coverage.py 7.18.0 measured 47/47 lines, 18/18 branches in this module. The full contract suite passed 39/39. DiagnosticTests varied 128 locations and graph count headers with seed 496001, checked malformed headers and paths, and caught a deliberate lines[1:] to lines[0:] mutation. Before correction the new test failed by selecting error: secondary. Sorted result driver IDs exactly match column one of J's generate-failure rows. Driver scripts and results were untouched.

## QUAL-313 | Bind explicit scalar modport views

QUAL-270 procedure, pin423 build407. The previous pin421 reader path rejected p.dst and p.src at line 6. The updated graph ran MODPORTALIAS_OK under ASan and UBSan, generated Vt.h 82.68% lines and 60.42% branches. Verilator 5.050 printed the same marker. Slang 12.2.0 accepted the source. Packed modportalias, ifacebits, ifacescope, ifaceview and foreverexit passed. Managed coverage, malformed cases and mutation in VFE-M10-INTERVAL-153.

The first six modport expression failures identified in QUAL-312 all ran under their unmodified drivers. Original 17-driver group accepted 15 including 14 simulations and one compile-only t_interface_modport_import_export_list. No losses against J. All 23 recognized guards observed, including 4, 5 and 6 in the three ordinary expression drivers. Six split-class runs lack guard replay coverage. The two existing array clock mismatches remain. See csharp-modport-aliases.json.

## QUAL-314 | Arrayed interface connections and fixed-bit clock drivers

Pin 424 (frontend 3097add123fdc4f553b0264fe31e6452e210ec77). cs424ifacelanes uses unchanged build407. Both t_interface_modport_hier variants moved from $stop at line 127 with pin423 to framework acceptance. No losses against J. All 17 modport cases accepted including one compile-only. Overall 42/53 accepted, 40 simulated, 11 failed. Guard replay observed all 118 identified sites in 29 cases with matching output, including all 11 ordinary hierarchy guards. Ten split models, one without sites and two unverified have no reach claim. See verification/m10/csharp-interface-lanes.json and QUAL-270 for replay.

With pin423 csharp_ifacesplit stopped at line 19. With pin424 the split probe printed IFACELANES_OK, but build407 still rejected the timed independent clocks. The shared reader now admits a one-bit constant port slice sourced by a finite timed driver. Build409 6d2271388f4548a305f6aaa086c681b1d376b035ce54bb69ebaa456222d3abfb passed all six focused CMake probes (ifacelanes, ifacesplit, modportalias, ifacebits, ifacescope, ifaceview). Verilator 5.050 printed IFACELANES_OK on both new probes and Slang 12.2.0 accepted both. Generated clang++-19 ASan/UBSan probes passed. LLVM coverage lines/branches for Vt.h 80.68/54.76% split (407), 86.40/60.00% edges (409). Rebuilding the reader at -O0 with -fprofile-instr-generate -fcoverage-mapping and the frozen 407 schema library, both packed inputs cover 23.42/13.89% of cpp_codegen.cpp and 81.03/59.72% of classify_startup_edges excluding lambdas. No full gate credit added.

## QUAL-315 | Instance arrays and whole unpacked words

Pin425 0b7ef2bfea6fd0cf14d36c781ab5bc884cb3b496, reader 247630591c6f60759fcf4fde0b94297a92c768d7, build409. The previous pin rejected quad.y and words.a. The modulelanes model now prints MODULELANES_OK on clang++-19 ASan/UBSan (generated Vt.h LLVM lines/branches 86.06/54.44%). Slang 12.2.0 accepted. Verilator 5.050 default stopped on three ASCRANGE warnings. Reference-only --binary -Wno-fatal retained them and printed MODULELANES_OK. Six focused CMake probes passed (modulelanes, ifacelanes, ifacesplit, ifacebits, ifacescope and hierarray). Original drivers unchanged.

cs425instances accepted 22 simulations in 32 cases. Relative to J, six gains with no losses, including the two already recovered hierarchical modports. The four additional recoveries are t_inst_array_connect, t_inst_array_inl0 and inl1, and t_interface_array_nocolon. Replay observed 99/99 identified guards across 19 cases with matching outputs, including 30 in the four additional cases. Two split builds and one case without sites remain outside reach evidence. See verification/m10/csharp-module-lanes.json and QUAL-270.

## QUAL-316 | Packed slices and concatenated destinations

Pin426 7a68d2dfa3407cef70627d941cbe56db1e8880d0 with build409. Pin425 rejected both actuals of csharp_instanceparts. Now Slang 12.2.0 accepts, Verilator 5.050 prints INSTANCEPARTS_OK and the generated ASan/UBSan probe agrees. LLVM line/branch coverage on generated Vt.h 83.95/56.67%. Focused packed instanceparts, modulelanes, ifacelanes, ifacesplit and portslice passed. No native production edit.

cs426sliced accepted 11/17 simulations, six failures, no losses vs J. t_inst_array_partial has both guards observed with the exact cycle 99 crc c77bb9b3784ea091 and sum a1da9ff8082a4ff6. Replay matched outputs in eight cases covering 46/46 identified sites. Two split models and one without sites have no reach assertion. See verification/m10/csharp-instance-parts.json and QUAL-270.

## QUAL-317 | Unpacked parameter slices in local constants and overrides

Pin427 c616ba298011489701267e2de9dcd3e67d1e46c5 with build409. Pin426 rejected both P actuals. The paramslice probe now prints PARAMSLICE_OK under ASan/UBSan. LLVM generated Vt.h line/branch coverage 77.31/54.17%. Packed paramslice, typedparams, fixedpatterns, arrayfold, instanceparts and modulelanes passed. See QUAL-270 for the procedure.

A reference discrepancy remains. Verilator 5.050 stops at line 18. In a separate display-only copy of this directed probe it printed c=3 2 and x=302. Slang 12.2.0 --ast-json ast.json --top t reports c and the first P in order 2,3. The source declares down[7:3] with 1 through 5, so down[6:5] copies 2 then 3 into ascending indices, as does forwarding a[1:0]. Keep the independent 203 expectation. No change to upstream sources.

cs427paramslice accepted 26/30, 25 simulated, three failed and t_array_pattern_enum skipped by its driver. t_inst_array_slice newly accepted with both guards observed. No losses against J. Of 210 identified guards in 24 replayed cases, 14 in t_array_pattern_packed were unobserved. One case without stop sites and t_param_array9 without simulation. See verification/m10/csharp-parameter-slices.json.

## QUAL-318 | Packed words in fixed unpacked arrays

Pin430 74eb27a6b89ee53023674a3766c6abd3beecad61, build409, QUAL-270 commands. Pin427 rejected the literal word initializer. Pin428 fixed startup but the extended probe still rejected two assignments and t_inst_array_struct at line 35 because packed concatenations had been flattened. Pin430 now prints WORDINIT_OK under ASan/UBSan, generated Vt.h LLVM lines/branches 77.03/50.00%. Seven focused CMake probes passed including fixedinit and queueinput.

Slang 12.2.0 accepted the extended probe. Verilator 5.050 passed the initializer alone but stopped on the self-referencing update at line 15. A diagnostic copy printed up=3,6. Both RHS items use the old array before writeback. With the original 5 and 2, the second expression uses 5[1:0] followed by zero to give 2. Reusing the new 3 would give 6. Keep the staged 3,2 check.

cs430wordassign accepted 21/24 including 20 simulated, two failures and one skip. All six eligible t_inst_array drivers now simulate with matching replay and all 18 identified guards reached. t_inst_array_struct printed 2,1 on each input and output. No losses vs J. Across the larger group 172/186 guards were observed in 18 replays. The 14 misses all belong to t_array_pattern_packed. Source inspection shows an unconditional time-zero finish at line 50 before its later clocked checks. No credit for those checks. One split model, one non-simulation and one without sites. See verification/m10/csharp-word-assignment.json.

## QUAL-319 | Rooted and enclosing module references

Keep pin430 74eb27a6b89ee53023674a3766c6abd3beecad61. Build409 rejected Bank.data, $root.t.first.data and $root.t.b. Build410 passes rootscope under clang++-19 ASan/UBSan and rejects the nonexistent top shadow with exit 4, no header. Slang 12.2.0 accepted rootscope and Verilator 5.050 also printed ROOTSCOPE_OK. Packed rootscope, badroot, hierarray, ifacelanes, modulelanes and wordinit passed. Generated Vt.h LLVM line/branch coverage 83.82/58.93%. Rebuilding the reader as in QUAL-314 with build409 schema library and merging both inputs gave cpp_codegen.cpp 21.78/12.67%, hierarchy_root 79.73/40.00% and its local path walker 81.58/57.50%. Directed negative and previous reader comparison, no separate native mutation run.

cs430roots accepted 13/25 simulations. The three t_var_dotted1 variants are new vs QUAL-318. Both t_var_dotted2 variants still fail. Eleven matching replays observed 156 of 192 generated guard sites. All 36 misses correspond to replicated checks in the inactive mb1 specialization. In the ordinary header around lines 493 and 566 the source P2 == 0 tests are respectively 0 == 0 and 1 == 0, with 28 and 0 hits on each group of twelve. No reach claim for the split model or one case without sites. See verification/m10/csharp-rooted-hierarchy.json and QUAL-270.

## Inventory K | Frozen QUAL-311, 2026-12-17 UTC

K used cs2238k421 from 05:04:26 to 06:03:33 UTC. Driver time 3543s. Exit 10 with 2238 rows validated, zero forced results, timeouts or abnormal signals, empty Windows stderr. Flakiness unmeasured. Windows .NET 11.0.101 Release with Ubuntu-24.04 clang++-19 -O3 -fvectorize -fslp-vectorize, two-state, three workers. See verification/m10/csharp-inventory-k.json and csharp-inventory-k.tsv. Repeat per J with pin421 and build407, verify sha256sum -c --quiet ../inputs.sha256 from the run's test_regress and use python3 -B velosim_compare.py ../../cs2238j412 ../../cs2238k421. No source or driver changes.

The original 2,238 simulator and simulator_st drivers accepted 1,006 cases including 960 simulated, 43 compile-only, two positive lint and a diagnostic. 1,231 failed and t_array_pattern_enum skipped. All IDs and hashes match J. 17 new simulations, one additional compile-only acceptance and one lost simulation. K predates QUAL-313 onward. No retry or focused additions. This is framework acceptance, with no semantic qualification credit.

The sole lost acceptance, t_randomize_std_static, failed generation on the scope draw at line 37. Its writable enum target was mistaken for an enum method receiver. All 165 randomization/constraint identities matched J and 164 phase vectors and verdicts matched. K accepted 157/165, 153 simulated. Of the 117 historical failures, 109 recovered including 105 simulations and four compile-only cases. The original seven and the new regression remain failures in K.

## QUAL-320 | Resolve array storage through generated hierarchy

Pin433 970d5bd91c037088312719c69d769a6e90e0aafa, build410. Pin430 could not resolve either bank with a consumer preceding its instance. genbank now prints GENBANK_OK in Verilator 5.050 and generated clang++-19 ASan/UBSan simulation. Slang 12.2.0 accepted this named-wrapper probe. LLVM coverage of generated Vt.h 54.29% lines and 35.00% branches. All eight focused packed checks passed including badroot, both interface and module arrays. See QUAL-270 and VFE-M10-INTERVAL-160 for commands and managed evidence.

Original cs433genbanks accepted 32/44 with 31 simulations. All 16 identified guards of the two t_var_dotted2 variants were reached, as were five in t_gen_for. No losses against J. The short mem_bank3 path in t_var_dotted2 passes via a Verilator extension. Slang rejected that path at line 25. The named and physical scopes remain distinct. Replay observed 198/234 guards across 21 cases with matching output. The remaining 36 are the inactive specialization described by QUAL-319. Nine without sites, one split model and one non-simulation. See verification/m10/csharp-generated-banks.json.

## QUAL-321 | Restore scope randomization with enum targets

K lost t_randomize_std_static during generation. The shared emitter examined the enum Prefix before recognizing a scope draw. Move is_scope_draw ahead of enum_receiver to match expression sizing. On the same pin433 graph the previous build410 rejected lines 11 and 14 with exit 4 and no header. Build412 now prints ENUMDRAW_OK. Empty queue membership returns zero and preserves LOW, then singleton membership assigns HIGH and next wraps to LOW. Slang 12.2.0 accepted this source. Verilator 5.050 passed the initial singleton-only probe but stopped on the extended empty-domain case. A display copy showed status 0 and changed picked from 2 to 8. Keep the failure atomicity assertion.

QUAL-270 commands with state508 and pin433. Seven packed probes passed including the enum frame, order, key and label controls, typedmap and genbank. ASan/UBSan clean. LLVM Vt.h 55.90/32.98% line/branch. Instrumented reader per QUAL-314 with the build410 schema library and profiles for the final probe and K static graph gave cpp_codegen.cpp 24.05/13.96%, gen_method_call_expr 10.32/5.02%. The final instrumented and release headers compared equal. Previous priority order rejected the probe, no broad mutation campaign.

cs433enumdraw used unchanged seed and drivers, 13/20 accepted with 11 simulations, 7 failed. t_randomize_std_static now simulated, both identified guards reached. All 75 identified sites in eight matching replays observed. Three without sites and two non-simulations. This focused result leaves the seven historical failures open and does not change K. See verification/m10/csharp-enum-scope-draw.json.

## QUAL-322 | Explain standalone C# driver rejections

The cs433contract435 replay used QUAL-321 pin433/build412 in the K two-state environment. Select the exact union of early and late arrays in csharp-adapter-k.json, pass each as t/<id>.py to python3 -u velosim_driver.py --velosim -j 3 after python3 velosim_backend.py in a fresh v5.050 tree. All 438 IDs and driver hashes matched K. All failed before elaboration, exit 10. The 417 early rejections had unsupported options. The 21 late rejections required compile output comparison. No acceptance change or retry credit. See verification/m10/csharp-standalone-options.json for the actual lists and file hashes.

In a fresh test_regress with tools/M10Qualification/velosim_*.py and distro Python dependencies on PYTHONPATH, run python3 velosim_backend.py then coverage run --branch velosim_contracts.py. Two new tests failed before instrumentation. After correcting the isolated environment's import path, 41 passed. Coverage.py 7.18.0 measured 265/285 statements and 149/160 branches in velosim_backend.py. The 40 quoted operand and duplicate trials at seed 509001 detected an isolated sorted(set(rejected)) mutation. StrictDoc exported both documents. No simulator coverage or execution claimed here.

## QUAL-323 | Scoped integral class specializations and factory returns

Pin436 (.NET 11.0.101 Release, Vfe.dll SHA256 874259c8e8ef8948468043bf0bae9d8eb8319ec23931d8ff35abc064e2593df5) passed 271/271 units after value_class_identity_in_lexical_scope failed on 970d5bd9. Coverlet 10.1.0 measured [Vfe]* lines/branches 59.01/46.39%, Classes.cs Impl 93.67/78.01%, Types.cs Impl 90.78/83.96%. All 146 ClassConstraintTests passed with VFE_FUZZ_ITER=256. ScopedValueClass_TruncatesBeforeInterning PCG(1,510001) killed an isolated removal of formal conversion, reduced to (7,18) at seed 19Ime3X-PhD1. Includes unknown-bit, missing, bad name, extra argument and unsupported expression negatives. No full Stryker sweep.

The new csharp_factory.sv failed on pin433. Slang 12.2.0+1130e4d42 accepted it, Verilator 5.050 and the C# graph through build412 both printed SCOPED_FACTORY_OK. ASan/UBSan clean with Vt.h lines/branches 56.17/32.00%. Packed factory, enumdraw and genbank passed together. Focused cs436factory passed 42/43, retaining all 39 K simulations with parameterized class declarations in their same-name .v sources and adding the three t_uvm_return_type variants. t_class_nested_link reaches the native reader and fails on the compilation-unit calls variable. No full inventory credit.

Reproduce with QUAL-270 commands and the case list in csharp-scoped-factory.json. Guard replay matched output for 38 instrumented cases with 187/188 sites observed. One unobserved in t_class_param_rewrite, four other scripts had no stop sites. Each new driver reached its null check. Earlier compiler_csharp_packed CTest runs on pin430/build411 and pin433/build413 both passed 1/1 with all three manifests verified and empty launch stderr. Those precede the factory changes.

## QUAL-324 | Resolve dependent class constants through concrete owners

Pin437 (.NET 11.0.101 Release, Vfe.dll SHA256 6b867a2e591c7ad4d5cf8270978556992fc7b32fb227055b887b2d98e7bf9fe7) passed 272/272 units. typed_class_constant_owners failed on 10cc9b05. Missing members, unbound actuals and extra getter arguments now fail closed. The earlier arithmetic negative now uses an unknown operand because literal addition is supported. Coverlet 10.1.0 [Vfe]* lines/branches 59.04/46.47%, Impl in Classes.cs 93.30/78.09%, ConstEval.cs 69.29/58.16%, Modules.cs 85.35/76.23% and UhdmElaborator.cs 88.36/76.41%. 147/147 ClassConstraintTests passed at VFE_FUZZ_ITER=256. ClassConstants_SpecializedSum PCG(1,511001) caught isolated substitution of zero for an owned constant. CsCheck reduced it to (20,5), seed a8zfXLiHeHj1. No full Stryker sweep.

csharp_classconst.sv failed elaboration with pin436. Slang 12.2.0+1130e4d42 accepted it and Verilator 5.050 printed CLASS_CONSTANTS_OK. Pin437 and build412 matched under ASan/UBSan with Vt.h lines/branches 18.92/23.08%. Packed classconst, factory and enumdraw passed. Focused cs437classconst accepted all 16 simulations with original test contracts. t_class_lparam_chain and t_class_localparam_dotref gained seven and fifteen executed checks respectively.

Use QUAL-270 commands with the case list in csharp-class-constants.json. All 16 guard replays matched output, 84/85 sites reached. As in QUAL-323 the one unobserved site belongs to t_class_param_rewrite. These are focused results outside frozen inventory L.

## QUAL-325 | Forward class layouts and render the dynamic integral object

Pin439 (.NET SDK 11.0.101 Release, Vfe.dll SHA256 28916f77c0c7e1d9f21b5dce9e4d91bc3abe2593c81ff70071d977006aec01a7) passed 274/274 units and 148/148 ClassConstraintTests with VFE_FUZZ_ITER=256. Coverlet 10.1.0 [Vfe]* lines/branches 59.06/46.51%, Classes.cs Impl 92.88/77.68%, Types.cs Impl 90.80/84.03%. ClassForwarding_LateLocal PCG(1,512001) caught removal of local parameter ordering, reduced to width 2 with seed 4USXNFtV6nd1. The unit cases class_forwarding_uses_applied_base and package_class_actuals_see_caller include malformed, unknown and cyclic uses. No full Stryker campaign.

csharp_classforward.sv failed on pin437. Verilator 5.050 printed CLASS_FORWARD_OK while Slang 12.2.0+1130e4d42 rejected use of LAST before its declaration. Later class-local binding is an explicit Verilator compatibility decision. Independent csharp_classpattern.sv passed Slang and Verilator but failed the null check with reader build412. With pin439 the old reader reached simulation and failed the original %p checks on all three t_class_param_mod, pkg and extends drivers. The instrumented reader with virtual integral display passed those three in cs439fmtprobe. These preliminary probes carry no inventory credit.

Release build415 with pin439 then passed all 22 original drivers in cs439forward. Besides previous recoveries the five new simulations are t_class_inc, t_class_super_new and the three formatting cases above. Replay matched the 21 instrumented outputs, 151/155 sites observed. Three post-increment guards in t_class_inc span generated lines without counters. One previously noted t_class_param_rewrite site was unobserved. One driver has no stop sites. No full inventory credit.

Reproduce the focused run as QUAL-270 with the case list in csharp-class-forwarding.json. Both directed cases passed ASan/UBSan and the packed classpattern, classforward, classconst, factory and enumpattern group. Vt.h LLVM 19 lines/branches 47.27/32.00% for forwarding and 54.09/37.88% for pattern. Removing the generated base writer in isolation caused exit 1 with member order or representation. Compile an instrumented reader as QUAL-309 with the pattern graph and three t_class_param_* graphs. cpp_codegen.cpp lines/branches 27.68/16.00%, integral_object_format 96.55/71.43% and integral_pattern_writer 100/100%. Separately, QUAL-323 pin436/build414 passed compiler_csharp_packed 1/1 in 1372.56 seconds with manifests verified.

## QUAL-321 | Frozen C# inventory L

All 2,238 original v5.050 driver IDs and hashes matched K. L recorded 1,032 framework acceptances, including 986 simulations, 43 compile-only successes, two lint successes and one diagnostic contract. The remaining 1,205 failed and t_array_pattern_enum skipped. Driver runtime 3,073 s, exit 10. Net gain of 26 simulations, no lost simulation or acceptance. No forced results, timeout or kill signatures. This is one run, with no retry credit or independent semantic certification.

All 117 historical driver hashes matched. Of those, 110 were accepted and 106 ran simulations. The seven remaining contracts are unchanged from QUAL-239. Among 165 rand|constr drivers, 158 accepted and 154 simulated. Only t_randomize_std_static changed its status sequence from K. It recovered in L.

The simulation acceptances include 967 ordinary contracts, 15 file goldens and four negative simulations. 984 drivers simulated once, one five times and one six times. Reproduce in a fresh copy as described in the compatibility handoff. After both campaigns finish, run python3 -B velosim_compare.py ../../cs2238k421 ../../cs2238l433 from the L test_regress directory. The TSV includes all identities, elapsed times, phase exits and the previous outcome. The JSON records provenance, limits, joins and both ledger hashes.

## QUAL-326 | Bind multiple class type ports in declaration order

Pin440 (.NET 11.0.101 Release Vfe.dll SHA256 f6960bc7aa2b834dd7651fd0c0a0d47ae17c233f323bdbf15b18b1898ab7b6a3) passed 275/275 units and 149/149 ClassConstraintTests with VFE_FUZZ_ITER=256. Coverlet 10.1.0 [Vfe]* lines/branches 59.13/46.59%, Classes.cs Impl 92.90/78.02%. class_type_pairs_are_ordered checks defaults, identity and malformed arguments. TypePair_Layout PCG(1,514001) detected reversing named argument slots, reduced to (1,1), seed 42B8rpp9LJi1. No full Stryker campaign.

Pin439 rejected the two-port Pair declaration. Slang 12.2.0+1130e4d42 accepted both spellings. Verilator 5.050 rejected assignment from a derived object to an equivalent named-formal base handle with reversed argument spelling. It accepted positional assignment and reversed named dispatch in the committed csharp_classpair.sv, printing CLASS_PAIR_OK. Both spellings remain covered for graph identity. Build415 and pin440 passed ASan/UBSan with generated Vt.h lines/branches 53.19/32.14%. The packed group passed classpair, classforward, classpattern, classconst and factory. Original drivers in cs440typepairs accepted 22/24, including seven new simulations beyond the previous focused groups. Two still failed at elaboration on inherited static lookup and bases supplied by type parameters.

Use QUAL-270 commands and the list in csharp-type-pairs.json. Replay matched all 18 instrumented outputs, 130/131 sites observed. t_class_param_rewrite retained its unobserved site. Three drivers had no stop sites and one used split class sources. These seven additional simulations postdate the M freeze.

## QUAL-327 | Resolve bases supplied by a formal class type and inherited static slots

Pin441 (.NET 11.0.101 Release, Vfe.dll SHA256 0bc80279e5ec5c1822a4235adff6c8b5f93a78bf4d9129de65bdfae8b7e813fd) passed 276/276 units. Coverlet 10.1.0 [Vfe]* lines/branches 59.14/46.63%, Classes.cs Impl 92.93/78.47%. formal_base_precedes_lexical_name checks shadowing, the original static slot and invalid integral bases. Passed all 150 ClassConstraintTests with VFE_FUZZ_ITER=256. FormalBase_InheritedStorage PCG(1,515001) killed disabling ancestor traversal. CsCheck reduced to depth 1 at seed 78SLS_ClIWg1. No full Stryker campaign.

csharp_formalbase.sv failed on pin440. Slang 12.2.0+1130e4d42 accepted it. Verilator 5.050 and pin441/build415 printed FORMAL_BASE_OK. ASan/UBSan passed with Vt.h lines/branches 57.67/32.00%. Packed formalbase, classpair, classforward, classpattern, classconst and factory passed together. Both original drivers t_class_param_type and t_class_param_extends3 failed elaboration on pin440 and passed on pin441. The latter does not call the add method that contains its stop, so it cannot independently establish runtime correctness there.

All 20 original drivers in cs441formalbase simulated successfully using the QUAL-270 procedure. Seventeen replays matched output, three had no stop sites. 132/138 generated sites observed. All 22 checks in t_class_param_type were reached. Neither generated site for t_class_param_extends3 was reached. Three multiline increments in t_class_inc lacked instrumentation and the prior unobserved site in t_class_param_rewrite persisted. No inventory credit.

## QUAL-327 | Entire class template cohort

The fresh two-state run cs441templates37 selected every row with first_signal VFE_UNSUPPORTED_CLASS_TEMPLATE in csharp-inventory-l.tsv. All 37 IDs and upstream script hashes matched. Run as in QUAL-270 with pin441 and build415, passing all 37 t/<id>.py scripts at once. In 99 driver seconds 21 ran and were accepted. 12 failed elaboration and four failed generation. Exit 10. This adds t_class_param_typedef_extends and t_recursive_definition to the 19 previously observed successes across separate groups. Use csharp-class-template-cohort.json for the complete case list, timings, phase exits, replay results and remaining construct inventory.

All 16 instrumentable outputs matched with 137/142 generated sites reached. The missing sites were three multi-line increments in t_class_inc and two instances of the uncalled add method in t_class_param_extends3. Four tests have no stop sites. One uses split class sources. No full qualification inferred.

Independent cross-check of QUAL-326 with pin441/build415, outside the 37. In a scratch copy of csharp_classpair.sv replace the declaration with Pair#(.Right(Value),.Left(Inc)) p and invoke Pair#(Inc,Value)::combine(). SHA256 cbbbcdca2651aa11fb6f2de564e378b3221dbf91c44f75ad1bb1d588fdf6f357 with LF endings. The C# graph printed CLASS_PAIR_OK under ASan/UBSan with Vt.h 53.19/32.14% lines/branches. Slang accepted that form while Verilator 5.050 rejected the base assignment. The original upstream scripts remain unchanged.

## QUAL-327 | Independent reference checks for deferred class values

The four candidate sources listed in csharp-class-value-references.json passed Slang with zero errors or warnings, Verilator lint and standalone Verilator simulation through $finish. Pin441 rejected all four during elaboration. t_class_param_noinit declares an unused template and cannot establish instance behavior. Retain the full upstream driver contract on replay. These reference runs grant no gate credit.

## QUAL-328 | Mixed and multiple integral class parameters

C# pin443 with build415 reused from a51e686cd28be8c21077596d85dd3ac357e0652c. See verification/m10/csharp-mixed-class-ports.json. All 37 QUAL-327 driver IDs and hashes matched. The original harness accepted 25 simulations and failed 12, four gains and no losses. The gains were t_class_param_noinit, t_param_cast_default, t_param_order, t_typedef_fwd_nested. The unused template test has no behavioral check. The other three exercised 25 generated stop guards. Across the 25 simulations 19 instrumented replays matched, five had no stop sites and one used split classes. Five of 167 identified sites remain unobserved in two existing cases. No closure inferred. Inventory M predates this change.

Pin441 rejected csharp_mixed.sv with VFE_UNSUPPORTED_CLASS_TEMPLATE. Pin443 printed MIXED_OK under ASan/UBSan and LLVM 19 coverage (Vt.h 54.00% lines and 32.00% branches). Slang 12.2.0 accepted the file. Standalone Verilator 5.050 rejected b=a as distinct types, also with Mirror omitted on both sides. Keeping Mirror omitted and writing a's named arguments in declaration order printed MIXED_OK. The committed test retains the stronger out-of-order spelling. Original drivers were untouched.

Follow QUAL-270 for the CLI, packed CTest and framework workflow, filtering the original test_regress drivers by cases[][0], three workers. CMake probes mixed, formalbase, classpair and classforward passed. See VFE-M10-INTERVAL-168 for .NET coverage and mutation replay. Both StrictDoc exports succeeded. Previous complete compiler_csharp_packed tests 416 and 417 passed in 1382.74 and 1306.73 seconds with input manifests verified. Test 418 started at 07:31:21 UTC on December 17 using pin443 and the same reader.

## QUAL-329 | Preserve associative aliases through class defaults, unit and package scopes

Pin443 rejected the aliaskey and scopemap probes at the default alias and package typedef respectively. A regression negative exposed the dropped unit array shape in the first correction. Pin445 with build415 printed ALIAS_KEY_OK and SCOPE_MAP_OK under ASan and UBSan. Vt.h line/branch coverage was 53.79/32.69% and 45.54/32.00% respectively. The CMake subset aliaskey scopemap mixed typedmap widemap associative passed. See VFE-M10-INTERVAL-169 for the forced alias mutation, negative inputs and Coverlet. Both StrictDoc exports passed.

Standalone Slang 12.2.0 accepted both. Verilator 5.050 printed SCOPE_MAP_OK and rejected assignment between explicit and default-equivalent Store handles at aliaskey line 15. Both independent tools accepted t_class_param_typedef and Verilator printed All Finished. VeloSim still rejects that driver at S::x during generation. Inspecting packed ClassDefn and RefObj via F# Interactive found the two concrete targets correctly bound to Cls1 and Cls2. A helper built by the unused default also published Bar with S=int, leaving the third reference unresolved.

Reproduce per QUAL-270 with the 27 IDs in csharp-key-alias-scope.json. All 14 selected associative-array drivers executed. Across the 27 cases, 24 original simulations passed, 23 guard replays matched, one had no sites. Two of 351 sites were unobserved in t_constraint_assoc_arr_basic. Zero lost acceptances vs L. The four gains vs L already existed at QUAL-328. The three remaining driver failures were t_class_param_typedef, t_class_param_typedef8 and t_class_vparam. No inventory update inferred.

## QUAL-330 | Executable reachability through class helper types

C# pin445 with build415 stopped at unresolved T::x in csharp_classreach.sv. Pin446, Slang 12.2.0 elaboration and standalone Verilator 5.050 agreed on the positive source. Both simulations printed CLASS_REACH_OK. ASan/UBSan clean, LLVM 19 Vt.h 43.55% lines and 29.17% branches. Selecting the default instead forced exit 4 on T::x with no generated header. The independent livehelper and baddefault negatives passed, as did CMake probes classreach aliaskey formalbase classpair classforward. See VFE-M10-INTERVAL-170 for .NET coverage and mutation. Both StrictDoc exports passed.

Use QUAL-270 with cs446classreach and the IDs in csharp-class-application-reach.json. All 37 driver IDs and hashes matched QUAL-328. 26 simulations passed and 11 failed. The one gain was t_class_param_typedef, with all four generated stop sites reached and output preserved. No lost acceptances. Twenty matched guard replays, five with no stop sites, one split-class case. Four of 170 sites were not observed. In t_class_param_extends3 the source contains a single stop inside add, never called by the initial block. The generated copies fell from two to one. No assertion coverage claimed for it.

## QUAL-331 | Qualified class specialization with caller arguments

Pin446 rejected bus::Driver and bus::Beat in csharp_qualifiedports.sv. Pin447 with build415 printed QUALIFIED_PORTS_OK under ASan/UBSan, LLVM 19 Vt.h 46.72% lines and 29.41% branches. Slang 12.2.0 accepted it. Standalone Verilator 5.050 rejected assignment between equivalent reordered Beat types and printed QUALIFIED_PORTS_OK with the inner named arguments in declaration order. The committed probe retains the original order. Packed probes qualifiedports classreach livehelper mixed classforward passed. VFE-M10-INTERVAL-171 records coverage and the mutation. Both StrictDoc exports passed.

Use QUAL-270 and the 21 drivers in csharp-package-class-applications.json, three workers. 20 simulations accepted, 19 matched instrumented replays, one had no sites. 100 of 101 stop sites observed. t_class_param_typedef8 now passes with its guard observed. It was outside the 37-case cohort. No lost acceptance vs L. t_mod_param_class_typedef7 still fails simulation with status 5 despite printing All Finished. Preserve its failure.

## QUAL-325 | Full C# inventory M after the class forwarding changes

Pin439, VeloSim a51e686cd28be8c21077596d85dd3ac357e0652c, frontend 9b8c520ca2c5fe59edb747dd4d106cc0a81efcde, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. December 17, 2026 from 07:01:47 to 07:57:16 UTC. Three two-state workers. Windows .NET 11.0.101 Release, Linux clang++-19 -O3 -fvectorize -fslp-vectorize. See verification/m10/csharp-inventory-m.json and .tsv. The framework accepted 1043/2238 including 997 simulations. 46 accepted without simulation, 1194 failed and one skipped. Eleven more simulations than L and no lost acceptances. No retries. All 117 original failure identities matched, 110 recovered, 106 simulated. Keep the seven open. Focused results after QUAL-325 are outside M.

All input checksums matched. The original driver exited 10 as expected for suite failures. Reconciliation validated 2238 distinct rows. Compare with python3 -B velosim_compare.py ../../cs2238l433 ../../cs2238m439 from the pinned test_regress after checking paths per QUAL-270. All IDs and driver hashes matched. There were zero forced outcomes and zero timeout or kill statuses. The 12 driver failures and 28 expectation or driver failures require individual adjudication. Flakiness and total genuine semantic failures remain unmeasured. No blanket qualification credit.

Of 997 simulated acceptances, 977 had other positive contracts, 16 used positive file goldens and four tested negative simulation. Of 46 other acceptances, 43 compiled, two linted and one checked a diagnostic. Skip t_array_pattern_enum retained. The 165 rand|constr status vectors were unchanged with 158 accepted and 154 simulated. All eleven gains are listed under changes. M's t_class1 output byte hash matches the original golden, while L printed pointer values. Later pin443 passed compiler_csharp_packed CTest 418 in 1488.51 seconds with matching input manifests. This CTest did not change M.

## QUAL-332 | Abstract class methods with specialized signatures

Pin447 rejected csharp_puredispatch.sv at line 6. The new pin448 producer with the previous build415 reader accepted csharp_purewidth.sv incorrectly and generated two uint64_t methods. Update the pair together. Build420 now emits a C++ pure virtual declaration for the abstract read and validates implementations before native lowering. Missing, renamed-argument and 7-vs-8-bit overrides all yielded VSIM_UNSUPPORTED at 8:1, exit 4 with no header, under the instrumented reader. Reproduce the first two by deleting the Bad method or changing its argument to bit [7:0] other and returning other. The committed width check also passed with the release reader. The initial focused CMake invocation requested absent badsignature. The corrected list puredispatch purewidth contractclass badcontractclass pure badpure qualifiedports classreach livehelper passed 9/9. Full CTest 420 started at 08:00:06 UTC.

Slang 12.2.0 accepted the positive probe. Standalone Verilator 5.050 and the VeloSim ASan/UBSan host printed PURE_DISPATCH_OK. Replacing the generated read return by zero produced exit 1 at the dispatch fatal. LLVM 19 Vt.h 58.46% lines and 30.77% branches. Recompile cpp_codegen.cpp and csharp_uhdm.cpp as QUAL-309 with -O0 -fprofile-instr-generate -fcoverage-mapping. Merging just these four reader profiles gave 22.64% lines and 13.05% branches for cpp_codegen.cpp. Both StrictDoc exports passed. See VFE-M10-INTERVAL-172 for managed metrics.

Use QUAL-270 with 18 IDs from csharp-pure-class-methods.json. Seventeen original simulations passed, including t_class_vparam and t_class_virtual_pure. Their single guards were both observed. t_class_virtual fails on nested class inheritance. Fifteen matched replays, one no-stop and one split-class output. 131/132 generated stop sites observed. The absent hit is in t_class_param_extends3, as in QUAL-330.

## QUAL-333 | Qualified bases in nested classes

Pin448 rejected csharp_nestedbase.sv with both VFE_UNSUPPORTED_CLASS_TEMPLATE and VFE_UNSUPPORTED_NESTED_CLASS. Slang 12.2.0 accepted the source, Verilator 5.050 and pin449 with build420 printed NESTED_BASE_OK. ASan and UBSan clean, Vt.h LLVM 19 coverage 50.57% lines and 30.43% branches. Packed subset nestedbase puredispatch purewidth classreach livehelper formalbase qualifiedports passed. Both StrictDoc exports succeeded. See VFE-M10-INTERVAL-173 for mutation and managed coverage.

Reproduce with QUAL-270 and the 25 IDs in csharp-nested-class-bases.json. 24 original simulations accepted. The one failure was t_class_class_extends with an applied nested base. Twenty-three matching guard replays, one case with no sites, 169/170 guards observed. The missing hit is the same uncalled add method as QUAL-330. All four t_class_class, ten t_class_virtual and 22 t_class_extends_this sites were observed. This revision postdates inventory N.

## QUAL-334 | Nested classes extending a specialization

The earlier pin449 rejected csharp_appliedbase.sv with VFE_UNSUPPORTED_NESTED_CLASS. Slang 12.2.0 accepted the probe. Verilator 5.050 and pin450 with build420 printed APPLIED_BASE_OK. ASan/UBSan clean, LLVM 19 Vt.h 56.20% lines and 30.56% branches. The packed CMake subset appliedbase nestedbase classreach puredispatch purewidth qualifiedports passed. See VFE-M10-INTERVAL-174 for mutation, malformed inputs and .NET coverage. Both StrictDoc exports passed.

Use QUAL-270 with the 15 original IDs in csharp-nested-applied-base.json, three workers. Fourteen original simulations passed. All fourteen instrumented replays matched, with 125/125 identified generated stop sites observed, including 16 in t_class_local. This measures generated sites only. t_class_class_extends remains a failure at generation. See the compatibility manifest for running CTests 420 and 421 and gate N.

## QUAL-335 | Continuous constant unpacked arrays

Follow QUAL-270 with pin451 and reader build420. Pin450 rejected MASK during generation. Slang 12.2.0 accepted csharp_arraydrive.sv. Verilator 5.050 and the ASan/UBSan VeloSim host both printed ARRAY_DRIVE_OK. LLVM 19 generated Vt.h coverage 83.04% lines, 52.00% branches. Packed arraydrive, arrayslots, fixedpatterns, arrayfold, aliasrows, aliaskey, typedmap and objectarray passed. See VFE-M10-INTERVAL-175 for managed verification and mutation. Both StrictDoc exports passed.

cs451arraydrive ran 16 original positive drivers and observed all 195 identified guard sites on separate output-matching replays. cs451compileonly additionally accepted t_initarray_nonarray and t_param_array9 without executing them. Original t_initarray_nonarray in M assigned zero to a scalar byte. N rejected IMP_MASK. Pin451 emits an eight-byte array with eight writes. Frozen counts stay unchanged.

Prior full compiler_csharp_packed CTests 420 on pin448 and 421 on pin450 passed 1/1 in 1380.74 and 1346.95 seconds respectively. Verified three manifests per run, exit 0 and empty Windows stderr.

## QUAL-336 | Package method declaration order

QUAL-270 commands, pin452 and build420. Pin451 failed with unresolved Product::twice. Slang 12.2.0 accepted csharp_forwardstatic.sv. Verilator 5.050 and the ASan/UBSan VeloSim host printed FORWARD_STATIC_OK. LLVM 19 generated Vt.h coverage 52.00% lines and 33.33% branches. Packed forwardstatic, appliedbase, nestedbase, puredispatch, purewidth, classforward, forwardtype, qualifiedstatic, staticowner and arraydrive passed including expected rejection. Both StrictDoc exports passed. See VFE-M10-INTERVAL-176 for managed coverage and mutation.

cs452forwardstatic accepted 20/21 original simulations. Observed all 135 identified guards in 18 output-matching replays. t_class_static_order and t_package_twodeep had no identified stop sites. t_class_class_extends no longer reports unresolved uvm_root::m_uvm_get_root. Still rejected at line 50 for FORK_FRAME.

## QUAL-337 | Detached class input handles

QUAL-270 commands with pin452, build422. Use LLVM 19 as QUAL-309 with the same stored pin and the fork controls enabled. Build420 rejected csharp_methodfork.sv at line 9. Slang 12.2.0 accepted both positive files. Verilator 5.050 and VeloSim ASan/UBSan produced METHOD_FORK_OK and METHOD_EXIT_OK. Generated Vt.h line and branch percentages 54.47/38.89 and 65.31/37.50. An initial exit probe without explicit finish correctly returned VSIM_MISSING_FINISH. The permanent child calls finish after checking parent state. In a scratch copy of the generated methodfork header, replacing the enqueue with action() or inverting f_owner != nullptr independently caused exit 1 at line 35. Packed methodexit, methodfork, badmethodfork, badfork, forkstate, detached, process, proctimed, forwardstatic and puredispatch passed with the expected negative diagnostics.

Reader coverage from methodfork, methodexit, badmethodfork, t_class_class_extends and nine generated variations of methodfork. Change join_none to join, guard to arg.value > 0, owner != null, arg.owner != owner, replace the branch with two calls or an assignment, replace wait fork with #1 or add a direct joined fork. All eight rejected with exit 4. Guard equality in place of inequality generated successfully. Merged cpp_codegen.cpp coverage 27.23% lines and 16.88% branches, emit_method_child 100/63.27, method_child_members 100/100. Deterministic variations only. Both StrictDoc exports passed.

cs452methodfork accepted 17/19 simulations in 49s. Observed 66 of 68 guard sites. t_fork_cfunc_finish and t_fork_delay_finish left one each unobserved. t_class_class_extends passed with no stop sites. Its initial does not invoke the guard. t_timing_at_class and t_fork_join_none_class_cap still report FORK_FRAME. Full packed CTest 423 launched 08:47:36 UTC on the same reader plus final probes.

## QUAL-332 | Inventory N results

C# two-state only. VeloSim cf4912990880c98353085291007d54c42e230e61, frontend 3e930036a7b2b3a6876a809a32b273a96f7adb8d, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. Pin448 CLI with build420 reader. Frozen before QUAL-333. All 2238 original driver IDs and hashes matched M. N accepted 1063 including 1017 simulated, 46 without simulation, 1174 failed and one skipped. Twenty more accepted simulations, none lost. No retries. Verification of every accepted result remains open. See verification/m10/csharp-inventory-n.json and its TSV matrix. QUAL-335 addresses the only lost compile-only acceptance separately.

December 17, 2026 UTC 08:02:22 through 08:55:58, framework 53m32s, exit 10. Three workers, limits 300/300/900/120 seconds. No forced events, abnormal process status or reported timeouts. Windows stderr empty. Infrastructure causes in driver errors and flakiness remain unmeasured. Strict qualification count zero. The only skip was t_array_pattern_enum. Follow the prior QUAL-332 setup and run python3 -B velosim_compare.py ../../cs2238m439 ../../cs2238n448 from the run's checked test_regress directory after sha256sum -c --quiet ../inputs.sha256. Reconciled all rows. Classified 639 unsupported contracts, 80 elaboration, 257 generation, two native, 156 simulation, 28 expectation or driver and 12 other driver failures.

Twenty-one new framework acceptances include t_implements without simulation. t_initarray_nonarray regressed from an incorrect scalar assignment to an unresolved reference. Two already failing slice cases moved earlier. All 165 rand or constr driver hashes, verdicts and phase status vectors matched M. Of the original 117 failures, 110 recovered including 106 simulated. The same seven remain open under QUAL-239 and QUAL-309.

## QUAL-338 | Inherited nested types and local enums

QUAL-270 commands with pin455 and build422. Pin452 failed to resolve Local::status_t and Derived::Entry. Pin455 printed INHERITED_TYPE_OK under ASan/UBSan with LLVM 19 Vt.h line and branch coverage 40.43% and 31.58%. Slang 12.2.0 accepted the full probe. Verilator 5.050 rejected multiple :: in Derived::Entry::word_t. In scratch only, substituting typedef Derived::Entry item_t; automatic item_t::word_t w; for the single local declaration made Verilator print INHERITED_TYPE_OK. The permanent probe retains the full path.

Packed inheritedtype, methodfork, badmethodfork, methodexit, forwardstatic, appliedbase, nestedbase, puredispatch, classforward and forwardtype passed. See VFE-M10-INTERVAL-178 for the scope mutation, negative tests and coverage. Both StrictDoc exports passed. cs455inheritedtype accepted all 18 simulations. Separate output-matching replays observed all 162 identified stop sites in 17 simulations. t_class_class_extends contains none. t_class2 and t_class_compare each failed elaboration in cs452inherited.

## QUAL-339 | Nested external functions and tasks

QUAL-270 commands, pin456 and build422. Pin455 rejected the external signatures. VeloSim ASan/UBSan and standalone Verilator 5.050 printed EXTERN_METHOD_OK. LLVM 19 Vt.h line and branch coverage 59.35/30.56 percent. Slang 12.2.0 rejects the nested owner path because it expects implementations in the parent scope. Treat this syntax as Verilator compatibility only. Packed externmethod, inheritedtype, forwardstatic, appliedbase, nestedbase, puredispatch, purewidth, classforward, qualifiedstatic and staticowner passed including expected rejection. Both StrictDoc exports passed. Managed coverage and signature mutation appear under VFE-M10-INTERVAL-179.

cs456externmethods accepted 14/16 simulations. Separate counter replays observed all 95 identified sites in 12 simulations including 11 in t_class_extern and five in t_class_uses_this. t_class_static_order and t_class_class_extends have no stop sites. t_class_extern2 and t_class_extern_typeref still failed at elaboration. The four-driver earlier exploratory run overlaps.

## QUAL-340 | External constructor and result specialization

QUAL-270 commands, pin458 and build422. Pin456 rejected the external type declaration. Slang 12.2.0 accepted csharp_externtype.sv. Verilator 5.050 and ASan/UBSan VeloSim printed EXTERN_TYPE_OK. LLVM 19 Vt.h coverage 61.49% lines and 32.50% branches. Packed externtype, externmethod, inheritedtype, methodexit, methodfork, badmethodfork, forwardstatic, appliedbase, nestedbase, puredispatch, purewidth, classforward, qualifiedstatic and staticowner passed including negative controls. Both StrictDoc exports passed. Managed coverage and mutation under VFE-M10-INTERVAL-180.

cs458externtype accepted 15/16 simulations. Replays matched output and observed all 95 identified guard sites in 12 tests. t_class_class_extends, t_class_extern_typeref and t_class_static_order contain no identified stop sites. The new construction and accessor probe supplies independent evidence. t_class_extern2 still fails elaboration. CTest 423 passed on the earlier pin452. Newer CTest 424 and inventory O are separate, ongoing runs described in m10-compatibility.md.

## QUAL-342 | Unsigned class keys and external factories

Reproduce using QUAL-270 with pin460 and build422. Pin458 rejected csharp_externfactory, pin459 rejected csharp_wordkey at the unsigned base and application. Slang 12.2.0 accepted both. Verilator 5.050 printed EXTERN_FACTORY_OK but failed wordkey's signed-order check. Both generated reference maps use IData keys. Retain the signed control where -1 precedes +1. VeloSim ASan/UBSan printed WORD_KEY_OK and EXTERN_FACTORY_OK with LLVM 19 Vt.h line/branch coverage 56.63/35.14 and 62.92/34.09 percent respectively. Packed probes wordkey externfactory externtype externmethod inheritedtype methodfork forwardstatic appliedbase nestedbase puredispatch purewidth classforward qualifiedstatic staticowner aliaskey keyparam enumkey passed. Both StrictDoc exports passed. Managed coverage and mutation in VFE-M10-INTERVAL-182.

cs460wordkey accepted 28/28 original simulations including t_class_extern2, previously rejected by pin458. Output-matched counter replays observed 339/341 identified sites in 25 tests including both factory guards. t_constraint_assoc_arr_basic never calls AssocArray64bitMoreTest.self_check (lines 175 and 176). Keep the independent keyparam probe. t_class_class_extends, t_class_extern_typeref and t_class_static_order have no identified stop sites. No focused results added to O. Full CTest 424 on earlier pin458 passed 1/1 in 1279.13 seconds at 09:31:39 UTC with exit 0, empty Windows stderr, verified manifests and log SHA256 6b1ab0126da4929ba8d8615bd9a969233560653352d7994b0215480d79844b8d.

## QUAL-343 | Compilation-unit package types in modules

QUAL-270 commands, pin461 build422. Pin460 rejected the base in csharp_unitimports. Slang 12.2.0 accepted it. Verilator 5.050 failed the shadow check, emitting a single pool::Item box for both type arguments. VeloSim retained distinct local and package identities and printed UNIT_IMPORT_OK under ASan/UBSan, LLVM 19 generated header 48.31% lines and 30.56% branches. Packed unitimports wordkey externfactory externtype externmethod inheritedtype appliedbase nestedbase aliaskey qualifiedstatic staticowner passed, both StrictDoc exports passed. Managed coverage, malformed checks and targeted mutations under VFE-M10-INTERVAL-183.

cs461unitimports accepted 18/20 simulations. Counter replays matched output and observed all 115 sites in 17 simulations including both t_uvm_static_func1 checks. t_class_extern_typeref had no stop sites. t_class_extends_dot now exposes an unsupported package-qualified base. t_class_type_param_upcast_chain reaches an incomplete package class with an external task. Separate from frozen O.

## QUAL-344 | Package bases and external methods

Pin461 rejected lib::Base and the class bodies in csharp_pkgextern. QUAL-270 commands with pin462 build422. Slang 12.2.0 accepted. Verilator 5.050 and ASan/UBSan VeloSim returned PACKAGE_EXTERN_OK, LLVM 19 generated header coverage 61.36% lines and 33.33% branches. Packed pkgextern unitimports wordkey externfactory externtype externmethod appliedbase inheritedtype nestedbase staticowner and both StrictDoc exports passed. See VFE-M10-INTERVAL-184 for coverage and mutation.

cs462pkgextern accepted all 20 original simulations against 18 in cs461unitimports on the identical selection. Output matched and all 117 identified sites were observed across 18 counter replays including both t_class_type_param_upcast_chain checks. t_class_extends_dot and t_class_extern_typeref have no stop sites. The same-named class probe checks the inherited storage independently. No credit added to O.

## QUAL-345 | Typed allocation and extends inputs

QUAL-270 pin463 build422. Pin462 rejected both the extends arguments and typed constructors. Slang 12.2.0 accepted the positive probe. Verilator 5.050 and ASan/UBSan VeloSim returned TYPED_NEW_OK. LLVM 19 generated header 60.16% lines and 35.29% branches. Packed typednew pkgextern unitimports wordkey externfactory externtype externmethod appliedbase inheritedtype nestedbase staticowner and separate badtypednew passed. The double base call at 8:9 returned reader exit 4 with no header. Both StrictDoc exports passed. See VFE-M10-INTERVAL-185 for managed metrics.

cs463typednew accepted all 22 original simulations. All 122 identified counter sites observed with matching output in 20 replays, including four in t_class_extends_arg and one in t_class_new_typed. No stop sites in t_class_extends_dot and t_class_extern_typeref. No changes to frozen O.

## QUAL-346 | External constructor defaults and real type arguments

QUAL-270 pin464 build422. Pin463 rejected csharp_externdefault. Slang 12.2.0 accepted the original and a variant omitting defaults in the external definition. Changing the repeated count to 75 instead of 73 produced an error at 14:61. Verilator 5.050 and sanitized VeloSim both returned EXTERN_DEFAULT_OK. LLVM 19 generated header 57.66% lines and 32.50% branches. Packed externdefault badtypednew typednew pkgextern unitimports wordkey externfactory externtype externmethod and both StrictDoc exports passed. Managed metrics under VFE-M10-INTERVAL-186.

cs464externdefault accepted all 23 original simulations. 21 output-matched replays observed all 124 identified sites including two in t_class_new_noparen. t_class_extends_dot and t_class_extern_typeref have no identified guards. No additions to earlier frozen runs.

## QUAL-341 | Frozen C# inventory O

VeloSim 3f34e0bbbf06bd0aa92c0015dae99749c80d0e28, frontend 0324c68081dad576d1737b5ac0c1e73e19c17273, upstream 848d926ebd4addacacd294dc84e35d9d4ae8078c. Pin456 and build422 two-state. The first run from 09:05:15 to 09:58:25 UTC on December 17 returned exit 10. All 2238 original IDs and hashes matched N. 1073 framework acceptances including 1026 simulated, 1164 failed and one skipped. Nine new simulations, no lost acceptances. The compile-only t_initarray_nonarray recovered. No retries. See verification/m10/csharp-inventory-o.json and the per-driver TSV. Later focused passes are separate.

The unchanged commands in m10-compatibility.md reconciled all rows. The 53m08s driver run had zero forced outcomes or timeout/kill statuses. t_array_pattern_enum skipped. The 1026 simulations include 1006 without a file golden, 16 with one and four negative simulations. 47 non-executed acceptances include 44 compile-only, two lint and one diagnostic. C# frontend and frozen reader events confirmed in all 1026 simulated acceptances. No independent semantic credit or flakiness estimate from one run.

Newly accepted simulations are t_class2, t_class_class, t_class_class_extends, t_class_compare, t_class_extends_this, t_class_extern, t_class_local, t_class_uses_this and t_class_virtual. All 165 rand|constr status vectors unchanged, 158 accepted including 154 simulated. The historical 117 failures have 110 recoveries including 106 simulations. Seven open under QUAL-239 and QUAL-309.

## QUAL-348 | Mixed declaration axes in procedural foreach

QUAL-270 pin466 build422. Pin464 rejected mixed axes, pin465 rejected all-omitted lists. Slang 12.2.0 accepted the complete probe. Verilator 5.050 and ASan/UBSan VeloSim printed MIXED_FOREACH_OK, LLVM 19 generated header 59.35% lines and 36.67% branches. Packed mixedforeach grid badgrid columns liverows tuples tuplemap aliaskey wordkey keyparam badtypednew externdefault passed. Both StrictDoc exports passed. See VFE-M10-INTERVAL-188 for managed checks.

cs466mixedforeach accepted 13/18 original simulations. Counter output matched in all 13 with 221/223 sites observed. Two unreachable wide-key sites as in QUAL-342. No gain in driver acceptances. t_foreach now reaches generation and fails at the record member on line 118. t_foreach_const now reaches simulation and stops at 185. t_foreach_nested, t_foreach_iface and t_foreach_sideeff_uvm still fail. These are independent of P. Restored badtypednew in the default packed list after QUAL-346 inadvertently displaced it. CTest 425 lacks that negative probe. Focused checks executed it on both pins.

## QUAL-349 | Packed C# probe registry

QUAL-346 displaced a negative probe from the default list even though focused checks passed it. QUAL-348 restored it. The new tests/native/csharp_registry.cmake checks the complete list against the source files before selecting a subset. With the repository root verified as the current directory and tests/native present, run cmake -P tests/native/csharp_registry.cmake. CMake 3.28.3 validated 272 unique sources plus one excluded Icarus reference. For a focused standalone packed run add '-DVELOSIM_CSHARP_PROBES=mixedforeach;badtypednew;externdefault' before -P in the normal packed invocation. Do not edit the probe loop in a scratch copy. CTest keeps its full selection.

The three-probe selection on pin466 passed including the required exit 4. Negative registry runs rejected empty, duplicate, unknown and parent-path selections. In isolated copies of the registry, deleting badtypednew, repeating it or inserting missing_source each failed. CMake --trace-format=json-v1 with --trace-source set to each registry path recorded all 30 command-start lines excluding else and block terminators across the nine runs. No CMake branch metric. Both StrictDoc exports passed.

Full CTest 426 PID 2912502 started 10:11:58 UTC on pin466 Vfe.dll fb0f08bbcf2fc99d083fd2ecee844c4454379afe5eb33b90ef979d357bda193a, frontend cf668e5f3689bf432d2bf766fc31c69f84258e87, build422 reader and the new registry snapshot. The startup log confirmed 272 probes. Verify build426/ct426.log, ct426.exit, ct426.done and pinned466/ct426.err. Run sha256sum -c --quiet inputs.sha256 cli.sha256 ct426.sha256 inside build426. CTest reports an inner 3200 second timeout. The outer launcher allows 6800 seconds. Earlier CTest 425 remains separate and excludes badtypednew. Both are separate from inventory P. Use fresh pin467, state541 and build427 or later.

## QUAL-350 | Nested packed member foreach

Pin467, build422, two-state. Follow QUAL-270 and QUAL-349 with memberaxis;mixedforeach;grid;badgrid;columns;liverows;tuples;tuplemap;wordkey (9 passed). Pin466 failed to resolve size at line 15. Slang 12.2.0 accepted csharp_memberaxis.sv. Verilator 5.050 and sanitized C# execution printed MEMBER_AXIS_OK, trace 210210 and sum 14. LLVM 19 Vt.h lines/branches 67.94/42.50 percent. See VFE-M10-INTERVAL-190 for managed verification. Focused cs467memberaxis results in verification/m10/csharp-member-axis.json. CTest 425 on the earlier pin464 passed 1/1 in 1424.59 s at 10:20:15 UTC with clean manifests and empty stderr, log SHA256 a233f3db57c5ee2a5cb6adb23910ba30ddc53f3aaa8b55b819eced6edc245d93. That snapshot excludes badtypednew.

## QUAL-351 | Whole-loop breaks and string bounds

Pin468, build422, two-state. QUAL-270 and QUAL-349 with foreachflow;memberaxis;mixedforeach;grid;badgrid;columns;liverows;tuples;tuplemap;wordkey (10 passed). Pin467 failed escape at 25. Slang 12.2.0 accepted csharp_foreachflow.sv. Verilator 5.050 and sanitized C# printed FOREACH_FLOW_OK. LLVM 19 Vt.h lines/branches 67.53/52.27 percent. See VFE-M10-INTERVAL-191 for managed coverage. CTest 426 on pin466 passed 1/1 including 272 registered probes in 1439.30 s at 10:35:58 UTC. Rechecked inputs, CLI and launcher manifests, empty stderr. Log SHA256 aa705fc8a602f556e3786cbf429c31cb35a7edde7f5d239c14e195948d07cde3.

## QUAL-352 | Constant function fixed foreach

Pin469, build422, two-state. QUAL-270 and QUAL-349 with constaxes;foreachflow;memberaxis;mixedforeach;grid;badgrid;columns;liverows;tuples;tuplemap;wordkey;arrayfold (12 passed). Pin468 silently emitted two zero parameters. Verilator 5.050 and ASan/UBSan C# printed FOREACH_CONST_OK after checking 3231 and 9. Slang 12.2.0 rejected the nonlocal shape reference at line 8 and accepted the variant moving the declaration at line 3 inside fold. LLVM 19 Vt.h line/branch 45.12/27.27 percent. See VFE-M10-INTERVAL-192. Verilator 5.050 compiled t_foreach_const with two Info messages for 7 and 8 and simulated through finish. Slang rejected it with 15 errors.

## QUAL-353 | String bounds and elaboration output

Pin470 build422 two-state. QUAL-270 and QUAL-349 with consttext;constaxes;foreachflow;arrayfold;memberaxis (5 passed). Pin469 rejected both constant calls. Slang 12.2.0 accepted. Verilator 5.050 and C# both emitted Info for 5 and 4 padded to eleven columns during compilation. Verilator and sanitized C# simulation printed CONST_TEXT_OK. LLVM 19 Vt.h lines/branches 45.12/27.27 percent. See VFE-M10-INTERVAL-193.

## QUAL-354 | Constant nested packed record iteration

Pin471, build422, two-state. QUAL-270 and QUAL-349 with constrecord;consttext;constaxes;foreachflow;arrayfold;memberaxis;badgrid;grid (8 passed). Pin470 rejected the fold at 14. Slang 12.2.0 accepted. Verilator 5.050 and sanitized C# both printed CONST_RECORD_OK after validating order-sensitive 2154. LLVM 19 Vt.h line/branch 45.12/27.27 percent. Original t_foreach_const now emitted the same Info pair 7 and 8 during elaboration as Verilator, ran through finish and passed its original driver. Replay observed 16/16 stop sites. See VFE-M10-INTERVAL-194 for managed evidence.

## QUAL-347 | Reconciled C# inventory P

December 17 UTC. Independent Windows clones on codex/m10-completion. VeloSim 330118bad189aaf55cd307e014d6d7a2baa73a81 and frontend 1182f8bbacb78d22d3eea7de5f210b447cbf517f. Windows .NET SDK 11.0.101 Release, pin464 Vfe.dll 3b943bbc20f43abc3fbea409eb9bb2d299d283f634a2a0899e558262c39c6591. WSL Ubuntu-24.04 build422 reader e4a9cb3bba03096c9a177aecce43bc7802b2972e1288104fea77bb322b4a1d35. clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. The original Verilator v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers use the same adapter and limits as O. Three workers, phase limits 300/300/900/120 seconds and 28800 overall.

Original Verilator v5.050 two-state run cs2238p464 finished 2026-12-17 10:52:32 UTC. All 2,238 IDs and driver hashes matched O. First run 1,082 driver acceptances (1,035 simulations, 47 without simulation), 1,155 failures and one skip t_array_pattern_enum. Gained 9 simulations with zero losses. No retries, forced exits or phase timeouts observed. No independent semantic qualification credit assigned. Flakiness unmeasured. The driver reported 3,188 s and exit 10. All manifests rechecked, gate.stderr empty and 2,238 ledger rows validated. See verification/m10/csharp-inventory-p.json and csharp-inventory-p.tsv. Compare from cs2238p464/test_regress with python3 -B velosim_compare.py ../../cs2238o456 ../../cs2238p464. The 1,035 accepted simulations include 1,015 without file golden, 16 with golden and four expected failures. Other acceptances were 44 compile-only, two lint and one diagnostic.

New simulations were t_class_extends_arg, t_class_extends_dot, t_class_extern2, t_class_extern_typeref, t_class_new_noparen, t_class_new_typed, t_class_type_param_upcast_chain, t_sv_bus_mux_demux, t_uvm_static_func1. Failures by first observed phase include 639 unsupported, 65 elaboration, 253 generation, 2 native, 156 simulation, 28 expectations or driver and 12 driver failures. These are symptoms. Confirmed semantic and infrastructure totals remain unclassified. All 165 rand|constr hashes and status vectors matched O, with 158 accepted including 154 simulated. The original 117 have 110 recoveries including 106 simulations and the same seven open per QUAL-239/309.

## QUAL-355 | Class record matrix iteration

Pin472, build422, two-state. QUAL-270 and QUAL-349 with classmatrix;constrecord;foreachflow;memberaxis;columns;grid;badgrid;liverows;tuples;tuplemap (10 passed). Pin471 failed unresolved size at 9 and 10. Slang 12.2.0 accepted. Verilator 5.050 and sanitized C# printed CLASS_MATRIX_OK, checking the sum 90 after resolving a local shadow and selecting a row of a 2 by 3 matrix. LLVM 19 Vt.h lines/branches 70.83/47.62 percent. See VFE-M10-INTERVAL-195 for managed tests.

## QUAL-356 | Frozen C# inventory Q

December 17 UTC. Independent Windows clones on codex/m10-completion. VeloSim cd89157462e6adb755b06c12a5cf0b1301194abe and frontend 24afea19e34a437032628ce365e9fc1b90a04b6b. Windows .NET SDK 11.0.101 Release, pin472 Vfe.dll 57888288fd4927cfc1118a1eaa1b9718c3b84c13a4feed03bdf8915189e82ac8. WSL Ubuntu-24.04 build422 reader e4a9cb3bba03096c9a177aecce43bc7802b2972e1288104fea77bb322b4a1d35. clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. The original Verilator v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers use the same adapter and limits as P. Three workers, phase limits 300/300/900/120 seconds and 28800 overall.

WSL /tmp/m10dev1212/cs2238q472 PID 3051942 started 11:00:57 UTC. Verify all directories first. Check campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned472/gate.stderr. From cs2238q472/test_regress verify sha256sum -c --quiet ../inputs.sha256 and run python3 -B velosim_compare.py ../../cs2238p464 ../../cs2238q472 after completion. Compare all IDs, driver hashes, 165 rand|constr status vectors and 117 historical failures. Baseline in scope264/inventory464. Q includes QUAL-355 and excludes later work.

## QUAL-357 | Unsigned sparse record owners

Pin474, build422, two-state. QUAL-270 and QUAL-349 with sparserows;classmatrix;constrecord;columns;tuples;tuplemap;wordkey;grid;badgrid (9 passed on the initial probe), then sparserows and classmatrix on the extended probe. Pin472 failed unresolved size at 14. Initial pin473 and tightened pin474 each simulated 10/10 in separate original-driver groups. Use the latter for comparison. Slang 12.2.0 accepted, Verilator 5.050 emitted SIDEEFFECT with -Wno-fatal and returned SPARSE_ROWS_OK. ASan/UBSan C# returned the same after checking 3 owners, 4 entries, trace 1234 and 74 on re-entry. LLVM 19 Vt.h line/branch 70.92/50.00 percent. In separate scratch Vt.h copies remove the outer next mask or remove the high-word equality conjunct in the inner condition. Recompile the host with clang++-19 -std=c++20 -O0 -pthread. Both returned 1 at line 20, respectively 4 owners/5 entries and 3 owners/7 entries. An initial malformed guard mutation failed compilation and was excluded. See VFE-M10-INTERVAL-197. The tested pin predates trimming one trailing blank line in SparseRows.cs.

Full CTest 428 started 11:08:51 UTC PID 3076362 with pin474, build422 reader and 279 registered probes. Verify ct428.log, ct428.exit and ct428.done plus sha256sum -c --quiet inputs.sha256 cli.sha256 ct428.sha256 under build428. Check pinned474/ct428.err. CTest 427 and inventory Q are independent earlier snapshots.

## QUAL-358 | Constant string results and decimal formatting

VFE-M10-INTERVAL-198, pin475 state549, frontend ba47babe6cd2a338f1763b0b3861300f319dfb66. Follow QUAL-270 with csharp_constformat.sv, build422 and the selected drivers and hashes in verification/m10/csharp-const-format.json. Pin474 failed line 18. Slang 12.2.0 accepted. Verilator 5.050 and pin475 under ASan/UBSan printed CONST_FORMAT_OK. Generated Vt.h LLVM19 coverage 45.12% lines, 27.27% branches. Clean Release .NET 11.0.101, 303 unit tests passed, Coverlet 10.1.0 [Vfe]* 59.85% lines and 47.79% branches. 176 ClassConstraintTests passed at VFE_FUZZ_ITER=256. CsCheck PCG(1,549001) caught signedness mutation 0dtbTMyQE671 shrunk to -516. Targeted mutation only. Seven packed probes passed (constformat consttext constrecord constaxes arrayfold sparserows classmatrix). cs475constformat accepted and simulated all 14, including t_const_string_func and t_param_implicit_string which failed P. Replay observed 59/67 sites. All eight t_string_octal counts are null despite checks in generated code. Four drivers have no identified sites including the compile-time comparison in t_const_string_func. In a private scratch copy changing expected FOOBAR0123 to FOOBAR0124 and displaying the_foo gave actual=FOOBAR0123 and stop at 19, exit 1. No suite edits or qualification credit.

Prior complete packed runs verified, same reader. Build427 pin471 277 probes passed 1/1 in 1405.90s ending 11:15:55 UTC log SHA256 4f267871c1776fc9b91148b06f12cb6a79b246dacf94df7cf2f85ad824d553bb. Build428 pin474 279 probes passed 1/1 in 1368.73s ending 11:31:41 UTC log SHA256 d8b63914af22026cee16368a3508fb061abb71a6d1992f363cb88947bc7f9e4f. Exit 0, empty stderr and verified input, CLI and test hashes for both.

## QUAL-359 | Independent sparse record member traversal

VFE-M10-INTERVAL-199, 8fc9006d7dd6cf03c9560e21ea407422efa16e2b. Reproduce per QUAL-270 with pin476 state550 build422 and csharp_sparseseek.sv. Pin475 rejected standalone row selection at line 9. Slang 12.2.0 accepted. Verilator 5.050 passed ordering, then reported 12 visits at line 31 after missing reads. The C# path under ASan and UBSan reported SPARSE_SEEK_OK with 8 visits and no entries created on reads. See [IEEE 1800-2017](https://fpga.mit.edu/6205/_static/F25/documentation/1800-2017.pdf) sections 7.8.6–7.8.7. Missing-entry warnings remain open. LLVM19 Vt.h 65.94% lines, 45.12% branches. SDK 11.0.101 Release, 304 units passed, Coverlet 10.1.0 [Vfe]* 59.86/47.81%, SparseRows.cs 100/76.85%. 177 ClassConstraintTests passed at VFE_FUZZ_ITER=256 including standalone rerun after a transient DLL copy retry. Zero-key exclusion mutant detected by PCG(1,550001), seed ez079crQI2X1 reduced to 31. No Stryker campaign. Both StrictDoc exports succeeded. Packed sparseseek constformat sparserows classmatrix constrecord columns tuples tuplemap wordkey grid badgrid passed including expected rejection. cs476sparseseek first attempts 17/17 simulated, 305/307 sites hit, two uncalled t_constraint_assoc_arr_basic sites, no recognized guards in t_math_shortcircuit_assocsel and t_sys_readmem_assoc. No qualification credit inferred. Full packed build429 pin476 (281 probes) started 11:44:32 UTC PID 3203223. Verify inputs.sha256 cli.sha256 ct429.sha256, ct429.log, ct429.exit and ct429.done in build429 and pinned476/ct429.err before counting it.

## QUAL-356 | Inventory Q reconciled

December 17 UTC. Independent Windows clones on codex/m10-completion. VeloSim cd89157462e6adb755b06c12a5cf0b1301194abe and frontend 24afea19e34a437032628ce365e9fc1b90a04b6b. Windows .NET SDK 11.0.101 Release, pin472 Vfe.dll 57888288fd4927cfc1118a1eaa1b9718c3b84c13a4feed03bdf8915189e82ac8. WSL Ubuntu-24.04 build422 reader e4a9cb3bba03096c9a177aecce43bc7802b2972e1288104fea77bb322b4a1d35. clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. The original Verilator v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers use the same adapter and limits as P. Three workers, phase limits 300/300/900/120 seconds and 28800 overall.

The 2,238 original two-state C# drivers accepted 1,084 first attempts including 1,037 simulations (+2 vs P, no losses), 44 compile only, 2 positive lint and 1 diagnostic. 1,153 failed and t_array_pattern_enum skipped. No retries. t_foreach_const and t_foreach_nested now simulated successfully. t_foreach advanced to a generated-source check and still failed. No other category transitions.

All IDs and driver hashes matched P. Unchanged rand|constr verdicts and phase vectors across 165 drivers, 158 accepted including 154 simulations. Matched the original 117 by hash with 110 accepted, 106 simulated, and the same seven blocked per QUAL-239. Do not add focused results. No forced or detected timeout or kill results. Flakiness and true semantic failure counts remain unmeasured. Zero independent qualification credits inferred.

639 unsupported contracts, 252 generation, 156 simulation, 63 elaboration, 28 expectation or driver, 13 driver and 2 native failures. These are stage counts. The generated-source contract for t_foreach requires actual constant propagation through calls. Preserve its failure until that behavior is implemented and observed.

Run cs2238q472 started 11:00:57 UTC December 17 and ended 11:53:20. Driver time 3141 s, exit 10. Empty gate.stderr. Validated 2,238 rows, checked inputs.sha256 from the run test_regress directory and ran python3 -B velosim_compare.py ../../cs2238p464 ../../cs2238q472 there. See verification/m10/csharp-inventory-q.json and csharp-inventory-q.tsv. Of the simulated acceptances 1,017 were positive without file golden, 16 positive golden and four expected negative. Includes 1,035 with one execution and one each with five and six executions.

## QUAL-360 | Fixed byte literals and integer atom signedness

VFE-M10-INTERVAL-200, frontend 798e0fb02b5a34b87d057efc1952c134b3df5235, VeloSim commit introducing verification/m10/csharp-byte-literal.json. Follow QUAL-270 on state551 pin477 build430. Pin476 failed csharp_byteliteral line 10. Pin477 with build422 failed at line 16 and csharp_atomsign at 16. Identical packed inputs passed both with build430 under ASan/UBSan. Vt.h LLVM19 lines/branches 45.45/37.07% and 49.61/34.38% respectively. Instrumenting cpp_codegen.cpp (-O0 -fprofile-instr-generate -fcoverage-mapping) over both graphs gave 19.35/11.54%. Slang 12.2.0 accepted both, with a separate AST of localparam arrays indexed in declaration order confirming [65,66,67,0] and [87,88]. Verilator 5.050 passed atomsign but failed byteliteral at 10. [IEEE 1800-2017 section 5.9](https://fpga.mit.edu/6205/_static/F25/documentation/1800-2017.pdf#page=78) distinguishes unpacked byte alignment. t_string_byte expects the opposite leading zero and still fails at 19. Keep it in the denominator. SDK 11.0.101 Release 305 unit, 178 ClassConstraintTests passed, VFE_FUZZ_ITER=256. Coverlet 10.1.0 [Vfe]* 59.89% lines / 47.85% branches. PCG(1,551001) caught space padding mutation 2ILi_uivUDA1 shrunk to length 11. No Stryker campaign. Both StrictDoc exports passed.

cs477byteliteral on build422 accepted 14/15 including 13 simulations. cs477atomsign build430 accepted 31/32 with 30 simulations and one compile only. Original t_string now passed with all 45 guards observed, all 17 associative selections preserved. Overall 387/397 sites observed with eight unavailable counts in t_string_octal and two uncalled t_constraint_assoc_arr_basic sites. Full packed build430, 283 probes, started 11:54:34 UTC PID 3231267. Verify ct430.log, ct430.exit, ct430.done and manifests before counting.

## QUAL-361 | Wide string casts in the C# consumer

Pin477 798e0fb02b5a34b87d057efc1952c134b3df5235 unchanged. Build431 uses QUAL-270 flags and C# graphs only. State552 csharp_widestringcast.sv failed bit 64 at line 18 with build430. Slang 12.2.0 accepted. Verilator 5.050 and build431 with ASan/UBSan printed WIDE_STRING_CAST_OK. LLVM19 coverage on generated Vt.h lines 40.14% and branches 28.33%, runtime header 3.74% and 6.11%, separately instrumented -O0 cpp_codegen.cpp 17.89% and 9.41%. Run cmake --build build --target velosim_csharp_string_words then ctest --test-dir build -R '^compiler_csharp_string_words$' --output-on-failure in the checked Linux build431 root. Passed 1/1. The independent bit oracle uses mt19937 seed 552001, 0..257 bits by 0..40 bytes, 10578 checks of value, padding and sentinel bounds. ASan/UBSan old helper failed width 1 length 1 bit 0. Corrected helper passed. Reversing the partial-byte condition in a separate mutant failed the zero-width sentinel at length 1. cs478widecast passed 9/10 simulations, 108/108 identified sites observed including t_string_to_bit 26/26. t_const_string_func has no identified runtime guards. t_string_byte remains failed at 19. StrictDoc export passed.

## QUAL-362 | Separate literal and dynamic text widths

VFE-M10-INTERVAL-202 pin480 c37c102df285f762351965621aaf277f05545646. QUAL-270 state554 reader build431. Pin477 stopped at 10 on initial csharp_textwidth, pin479 at 11 after adding equality cases. Slang 12.2.0 accepted and Verilator 5.050 and ASan/UBSan C# passed TEXT_WIDTH_OK. Vt.h LLVM19 33.59% lines and 17.31% branches. SDK 11.0.101 Release, 306 unit tests, 179 ClassConstraintTests at VFE_FUZZ_ITER=256 passed. Coverlet 10.1.0 [Vfe]* 59.92% lines and 47.87% branches. On pin479 PCG(1,553001) caught replacement instead of removal of NULs. Seed 0nwQJmlQbNi1 minimized to zero-length payload. Targeted mutation only. Both StrictDoc exports passed.

cs480textwidth simulated and accepted 11/13 original drivers. Of 119 identified replay sites 111 observed, eight t_string_octal counts null and no t_const_string_func runtime sites. t_string_byte failed 19. t_string_size advanced from a stop at 37, then 38 on pin479, to simulation exit zero and a genuine golden mismatch. Five packed %s fields print empty instead of spaces. No acceptance. Full packed build432 (pin480, 285 probes) started 12:07:49 UTC PID 3239694. Check ct432.log, ct432.exit, ct432.done and input, CLI and CTest hashes before counting.

## QUAL-363 | Frozen C# inventory R

December 17 UTC. Independent Windows clones on codex/m10-completion. VeloSim a2ee92dd778a5fbef63580831876da3c237402f4 and frontend c37c102df285f762351965621aaf277f05545646. Windows .NET SDK 11.0.101 Release, pin480 Vfe.dll 7b79e0646f5d62184c98bedc1d527a5c5ef9a53f97f57dc8d01beb1caf0d69dd. WSL Ubuntu-24.04 build431 reader b04b47b0b33d092991c58bcce2e4fa555ab901591e6bd5d645c11aff95d2345a. clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. The original Verilator v5.050 848d926ebd4addacacd294dc84e35d9d4ae8078c simulator and simulator_st drivers use the same adapter and limits as Q. Three workers, phase limits 300/300/900/120 seconds and 28800 overall.

WSL /tmp/m10dev1212/cs2238r480 PID 3240949 started 12:09:43 UTC. Verify all directories first. Check campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned480/gate.stderr. From cs2238r480/test_regress verify sha256sum -c --quiet ../inputs.sha256 and run python3 -B velosim_compare.py ../../cs2238q472 ../../cs2238r480 after completion. Compare all IDs, driver hashes, 165 rand|constr status vectors and 117 historical failures. Baseline in scope264/inventory472. R includes QUAL-362 and excludes later work.

Full CTest build429 pin476 281 probes passed 1/1, 1506.41 seconds. Exit 0 December 17 12:09:40 UTC, ct429.log SHA256 0a1ac380901f0948226d51fb604c39e6940be8c8d0841ce746e9c3c70ce60478. Input, CLI and CTest manifests verified, empty stderr.

WSL /tmp/m10dev1212 full compiler_csharp_packed build430 pin477 PID 3231267 started 11:54:34 UTC, 283 probes. Build432 pin480 PID 3239694 started 12:07:49 UTC, 285 probes, using the build431 reader. Check build430/ct430.log ct430.exit ct430.done and pinned477/ct430.err and sha256sum -c --quiet inputs.sha256 cli.sha256 ct430.sha256 from build430. Likewise build432, ct432, pinned480. CTest limit 3200s outer 6800. Both active at 12:09:54 UTC, manifests verified.

Q remains the latest reconciled inventory. R is pending. The 17 selected map simulations passed on build430. Post-Q focused recoveries include t_foreach_sideeff_uvm, t_const_string_func, t_param_implicit_string, t_string and t_string_to_bit. No additions to Q. t_string_size finishes but still fails five %s zero padding fields. Distinguish integral zeros and quoted literals from dynamic empty strings in the formatter. Keep t_string_byte failed. Continue with sparse map warnings and typed associative member methods. No four-state or other frontend campaigns.

## QUAL-364 | Packed fields and dynamic string formatting

C# 402cfd6b965c050ac13985274debcb69a27ea735, SDK 11.0.101 Release pin481 and WSL build434 clang++-19 Release, two-state. Follow QUAL-270 and QUAL-349 with the IDs in verification/m10/csharp-format-fields.json. cs481fmtzero accepted and simulated 20/22 including t_string_size, t_string_dyn_num and t_string. 328/330 stop sites observed with two absent in t_constraint_assoc_arr_basic and five drivers with no sites. t_string_byte and t_display_enum_format still failed. No inventory credit. Full packed CTest build434 started 12:36:08 UTC, 286 probes, pending. Previous build430 pin477 passed 283 probes in 1463.82 s and build432 pin480 passed 285 in 1545.78 s. Both 1/1 exit 0 with verified inputs, CLI, CTest manifests and empty stderr. Log hashes 52ceb101761d9cd7c550def1517b60dcb859a875ffef03682e85f77346706077 and 914247cf61d4e45687655ff25bea24f2fdba564c268490f983f25ffc1eed530b respectively.

state555 before lost padding and embedded NUL bytes, emitting AB for 00410042. Slang 12.2 accepted. Verilator 5.050 --binary -Wno-fatal and instrumented C# graph consumer with ASan/UBSan agreed on 12 lines after the fix. A first attempt failed t_string_dyn_num, isolating a folded versus live zero difference with +v=0. LLVM 19 -fprofile-instr-generate -fcoverage-mapping probe line/branch coverage 17.40/8.45% cpp_codegen.cpp, 62.90/46.00% Vt.h, 8.13/22.43% runtime header. VFE-M10-INTERVAL-204 passed 307 units and 180 ClassConstraintTests with VFE_FUZZ_ITER=256, 59.92/47.88% Vfe Coverlet. CsCheck PCG(1,555001) killed the reversed type predicate, seed dqkx7Zsg74k1 shrank to 0.

## QUAL-365 | Typed associative owner and member queries

VFE-M10-INTERVAL-205 C# 98cd0d9ba79ebdc1b92ebabb61ea3945cf44a268, Windows SDK 11.0.101 Release pin483, build435, state557. QUAL-270 and QUAL-349 procedures with verification/m10/csharp-sparse-query.json. Pin481 rejected csharp_sparsequery.sv during elaboration. Slang 12.2.0 accepted. Verilator 5.050 --binary -Wno-fatal stopped at 22 after queries on a nonexistent owner inserted a row. Preserve non-inserting reads per QUAL-359. The instrumented reader and clang++-19 ASan/UBSan run printed SPARSE_QUERY_OK. LLVM19 line/branch cpp_codegen.cpp 19.40/10.63%, Vt.h 40.23/34.82%, runtime header 3.15/4.47%. 308 units and 181 ClassConstraintTests passed, 256 CsCheck iterations. Coverlet [Vfe]* 59.95/47.92%, SparseRows 100/77.01%. Swapped axis mutant killed, PCG(1,556001) seed 6VMcsIT4koo1 reduced to 10. Both StrictDoc exports successful.

cs483sparsequery 17/17 original drivers accepted and simulated, 305/307 identified sites observed. Two absent counts in t_constraint_assoc_arr_basic and two drivers without recognized sites. No credit added to R. CTest build435 287 probes started 12:48:15 UTC PID 3363663. Sparsequery, sparseseek and sparserows already passed, full run pending.

## QUAL-366 | Typed sparse navigation and missing-value warnings

Pin484 C# 4acde71540b00e098029728ce459d39980d53469, state558, build436. Follow QUAL-270 and QUAL-349 with csharp_sparsecursor.sv, csharp_sparseseek.sv and verification/m10/csharp-sparse-cursor.json. Pin483 failed elaboration. Slang 12.2 accepted. Verilator 5.050 stopped at line 23 because include/verilated_types.h:1114 uses find for prev and key 8 was absent. Follow [IEEE 1800-2017](https://fpga.mit.edu/6205/_static/F25/documentation/1800-2017.pdf) 7.9.7 for strict predecessor and 7.8.6 for missing-value warnings. The generated C# models passed ASan/UBSan, including row boundaries, absent cursors, aliases and exactly two warnings at line 26 for (3,1) and (0,7). Changing packed sparse_rows to sparse_rouw returned 4 at 9:13 with no output. LLVM19 instrumented reader over those two models covered cpp_codegen.cpp 22.07/13.06% lines/branches. Vt.h 40.88/35.50% cursor, 65.59/45.00% seek. Focused packed sparsecursor sparseseek sparsequery sparserows tuplemap passed 5/5 on instrumented reader. WSL release cs484sparsecursor simulated 17/17 unchanged drivers, 305/307 sites observed, same limits as QUAL-365. No full inventory credit. SDK 11.0.101, 309 units, 182 ClassConstraintTests, Coverlet [Vfe]* 59.96/47.96%, SparseRows 100/79.72%. CsCheck PCG(1,558001), first-only mutant detected at seed 0vOE_yMR1-O1 reduced to 499. Both StrictDoc exports passed.

## QUAL-363 | Inventory R reconciled

Frozen two-state C# run cs2238r480 on a2ee92dd778a5fbef63580831876da3c237402f4 with frontend c37c102df285f762351965621aaf277f05545646 (pin480 build431), Verilator 848d926ebd4addacacd294dc84e35d9d4ae8078c. See the frozen launch procedure above. December 17, 12:09:43–13:09:50 UTC, driver 3604 s, exit 10. All 2238 IDs and driver hashes matched Q. Inputs verified, gate.stderr empty, 2238 validated rows. First attempts only. 1091 accepted including 1044 simulations (+7, zero losses), 44 compile-only, two lint and one diagnostic. 1146 failed and t_array_pattern_enum skipped. No forced or timeout/kill statuses. Flakiness and semantic failure totals unmeasured. No automatic qualification credit. All 165 rand|constr vectors matched Q. 110/117 historical failures recovered including 106 simulated, same seven unresolved as QUAL-239. No later focused results included. See verification/m10/csharp-inventory-r.json and csharp-inventory-r.tsv.

New simulations t_const_string_func, t_display_string, t_for_local, t_foreach_sideeff_uvm, t_param_implicit_string, t_string and t_string_to_bit. Two earlier failures now stop during elaboration (t_display_p_elab and t_unroll_nested_param). t_string_size reached golden comparison and still failed in R. 639 unsupported, 251 generation, 149 simulation, 65 elaboration, 27 expectation or driver, 13 driver and two native failures. These are phase classifications.

## QUAL-367 | Typed map selection, enum values and format arguments

VFE-M10-INTERVAL-207 frontend 14d00a12dd944388a379635b90f3c42fc79422e1. Windows .NET 11.0.101 Release pin486, WSL build438 using unchanged build437 reader, two-state. Follow QUAL-270 and QUAL-349 with verification/m10/csharp-enum-selection.json. Both new probes passed Slang 12.2 and Verilator 5.050 --binary -Wno-fatal. Before, csharp_enummapfmt.sv stopped at 14 and csharp_enumbits.sv rejected A/B/C selects. t_display_enum_format stopped at 110, then 123 when W96B was emitted as 1, then 134 for invalid %0p, then 185 when %t used current time and left the real argument unconsumed. The permanent test caught the hex fallback at 20. New probes passed using instrumented clang++-19 and ASan/UBSan. LLVM19 line/branch coverage on final enummapfmt Vt.h 40.00/37.11%, runtime header 8.28/22.32%, cpp_codegen.cpp 22.15/11.97%. Enumbits Vt.h 38.84/32.69% before the additional runtime changes. Both passed in packed Release build438.

cs486enumbits simulated 17/17 in 56 seconds. Replays observed 339/341 sites including 86/86 t_display_enum_format. Two absent in t_constraint_assoc_arr_basic, three drivers without sites. For t_bitsel_enum the driver only requires completion. Also compiled a separate C++20 ASan/UBSan host on cs486pre adding the split fragment directory to -I, checked out0==0, out1==1 after eval and verified finish without error. SDK tests 311 units and 184 ClassConstraintTests at VFE_FUZZ_ITER=256. Coverlet 10.1.0 [Vfe]* 60.00/48.03%. See INTERVAL-207 for targeted CsCheck mutation seeds and limits. Both StrictDoc exports succeeded. Full CTest build438 pin486 PID 3424853 started 13:10:27 UTC with 290 probes. Await exit and manifest verification.

## QUAL-368 | Frozen C# inventory S

December 17 UTC. Frozen VeloSim 524240bddf94190e81a37cd91e55c936a4bc3a3c, frontend 14d00a12dd944388a379635b90f3c42fc79422e1. Windows .NET 11.0.101 Release pin486 Vfe.dll 6fc09ae5062fa02ee031e8938a906105e72f4b4f5af966090c4fd77d3d4d8372, WSL Ubuntu-24.04 build438 reader 22d2a752e6d990549c1ebf0629cdba23e5ff76e55786d2af5438959e17097c4a from build437, clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state only. All 2238 original Verilator v5.050 drivers 848d926ebd4addacacd294dc84e35d9d4ae8078c with identical adapter and limits to R, three workers, 300/300/900/120 second phases and 28800 overall. No retries. Includes QUAL-367.

WSL /tmp/m10dev1212/cs2238s486 started 13:13:16 UTC PID 3426640. Verify directories and campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned486/gate.stderr. From cs2238s486/test_regress check sha256sum -c --quiet ../inputs.sha256 and only after complete.utc run python3 -B velosim_compare.py ../../cs2238r480 ../../cs2238s486. Reconcile all IDs, hashes, 165 rand|constr outcomes and historical 117 failures. Baseline scope264/inventory480. R remains latest reconciled at 1091 accepted (1044 simulations), 1146 failed, one skipped. Historical 110/117 including 106 simulated. Keep the seven QUAL-239 conflicts open. Do not count focused results in the inventory.

Full compiler_csharp_packed CTests pending on build435 pin483 (287 probes PID 3363663 from 12:48:15 UTC) and build438 pin486 (290 probes PID 3424853 from 13:10:27 UTC). Inspect respective ct435.log, ct435.exit, ct435.done, pinned483/ct435.err and equivalent ct438 files in build438 and pinned486. Verify sha256sum -c --quiet inputs.sha256 cli.sha256 ct435.sha256 and corresponding ct438 files in their build directories. Full packed 434 pin481 passed 286 probes in 1961.87 seconds.

Next inspect lost elaboration in t_display_p_elab and t_unroll_nested_param, generic map default signaling and typed selection. Keep tests and acceptance intact. C# only, issue 58 updated through INTERVAL-207.

## QUAL-369 | Text locators and pure sort keys

VFE-M10-INTERVAL-209 1bee9c7a8cb623627909087dcfe237a38fdad3f6, Windows SDK 11.0.101 Release pin487. WSL Ubuntu 24.04 clang++-19 two-state build439 reader ca2737bf3706ee50ac478e91ef6e511be856a1ca212416bc9cf59ee002824b76. Replay QUAL-270 and QUAL-349 using verification/m10/csharp-text-locator.json. Pin486 diagnosed eight projection sites on csharp_textlocator.sv. Slang 12.2 accepted, Verilator 5.050 --binary -Wno-fatal and ASan/UBSan VeloSim printed TEXT_LOCATOR_OK. LLVM19 line/branch Vt.h 45.66/46.25%, runtime header 3.12/4.40%, cpp_codegen.cpp 21.73/12.85%. 312 units and 185 ClassConstraintTests passed with VFE_FUZZ_ITER=256. Coverlet [Vfe]* 60.03/48.13%, ArrayMethods 94.11/71.42%. Targeted StringVar to IntVar mutant detected with CsCheck seed eR-NyRFeucb1 reduced to 1026. No Stryker run.

cs487textlocator ran 18 simulations in 20 original drivers. All 17 associative controls and t_array_method passed. t_array_query_with advanced to unresolved get_true. t_with still failed projection binding. Replays reached 341/343 identified sites, two unobserved in t_constraint_assoc_arr_basic, two drivers without sites. No change to frozen S.

Full compiler_csharp_packed results for QUAL-368 pending jobs, both 1/1 passed, exit 0 and empty stderr. Checked inputs.sha256, cli.sha256 and matching ct manifests. Build435 pin483 287 probes in 1785.19 seconds ct435.log dd61a20a5cb276f231c7fee1c3b531808a073649df708c0fadc97fd6908ef75b. Build438 pin486 290 probes in 1536.91 seconds ct438.log 07ebd26ad6bccc581c45b14bd36ad1da9df17b6736bfa02e7a4a812ae7b8633f.

## QUAL-370 | Local query initialization and iterator predicates

VFE-M10-INTERVAL-210 0a12d483f5fc53848c944c513b47e83f618d7a24, Windows SDK 11.0.101 Release pin488. WSL Ubuntu 24.04 clang++-19 two-state build440 reader 215b738bfb61563793a21a9a2778433e5260eca38f91b125947393956e59c6e2. Replay QUAL-270 and QUAL-349 using verification/m10/csharp-query-init.json. Pin487 failed resolving bare enabled and get_true. Slang 12.2 accepted with implicit-static diagnostics. Verilator 5.050 --binary -Wno-fatal and ASan/UBSan VeloSim printed QUERY_INIT_OK with distinct first and second call assertions. LLVM19 line/branch Vt.h 60.50/42.11%, runtime header 3.12/4.40%, cpp_codegen.cpp 24.18/13.69%. 313 units, 186 ClassConstraintTests passed with VFE_FUZZ_ITER=256. Coverlet [Vfe]* 60.07/48.21%. Inherited-lifetime mutation detected by CsCheck seed eqk_kquU1pj1 shrunk to 51. No Stryker run. Both StrictDoc exports passed.

cs488queryinit ran 13 simulations in 14 original drivers. t_array_query_with recovered with 6/6 sites observed. t_func_automatic_clear rejected map-returning calls at lines 136 and 141 as before. Observed 279/283 sites. Two unobserved in t_constraint_assoc_arr_basic, two in t_queue_class within an empty queue traversal. Focused packed 8/8 queryinit textlocator projection locator typedmap mapalias queueinput sequence. No change to frozen S.

## QUAL-371 | Projected scalar casts and fixed-axis folds

VFE-M10-INTERVAL-211 5b221f5393f00288ca74c57202e5192f2db22d5b, Windows SDK 11.0.101 Release pin489. WSL Ubuntu 24.04 clang++-19 two-state build441 reader 19d7e452d860abf059ce8eb8ac28046a4ef13eade0c0fa3f2387c7fc2780a6b7. Replay QUAL-270 and QUAL-349 using verification/m10/csharp-project-fold.json. Pin488 rejected five sites. The first frontend change advanced to fixed matrix extent rejection in both t_with and csharp_projectfold.sv. FixedPatternStores now also handles complete literal matrices in sequential blocks. Slang 12.2 accepted. Verilator 5.050 --binary -Wno-fatal and ASan/UBSan VeloSim printed PROJECT_FOLD_OK. LLVM19 line/branch Vt.h 63.68/42.11%, runtime header 3.12/4.38%, cpp_codegen.cpp 22.75/12.91%. 314 units, 187 ClassConstraintTests passed with VFE_FUZZ_ITER=256. Coverlet [Vfe]* 60.10/48.25%. Mixed operator mutation detected with CsCheck seed e7bsdAGvPdz1 shrunk to 141. No Stryker. Both StrictDoc exports passed.

cs489projectfold simulated 10/12. Observed 257/259 sites including 16/16 t_with and 6/6 t_array_query_with. Two unobserved t_constraint_assoc_arr_basic. t_inside3 and t_queue_method still rejected. Full packed build441 pin489 started 13:53:35 UTC PID 3558068 with 293 probes. Check ct441.log, ct441.exit, ct441.done, pinned489/ct441.err and sha256sum -c --quiet inputs.sha256 cli.sha256 ct441.sha256.

## QUAL-372 | Single evaluation of class membership subjects

VFE-M10-INTERVAL-212 924b2a2f42cca21895597e4777758816f3d46fa1, Windows SDK 11.0.101 Release pin490. WSL Ubuntu 24.04 clang++-19 two-state build442 reader 676ce842e2cc8ef267a777f7796d9953e9abb87d8007f7f90acef6c42b810df3. Replay QUAL-270 and QUAL-349 with verification/m10/csharp-handle-find.json. Pin489 rejected both handle find sites. Slang 12.2 accepted. Verilator 5.050 --binary -Wno-fatal and ASan/UBSan VeloSim printed HANDLE_FIND_OK. The expanded probe checks signed ranges, call counts and self-assignment. LLVM19 line/branch Vt.h 51.23/40.62%, runtime header 3.12/4.40%, cpp_codegen.cpp 25.77/14.64%. 315 units, 188 ClassConstraintTests passed with VFE_FUZZ_ITER=256. Coverlet [Vfe]* 60.14/48.29%. Duplicating the subject failed CsCheck seed 9gMhOy1-Yd21 shrunk to 424. No Stryker. Both StrictDoc exports passed.

cs490handlefind simulated 5/7. Observed 131/133 sites including 6/6 t_inside3. Two unobserved in the empty foreach of t_queue_class. t_inside_dyn and t_inside_queue_elem rejected width and string domains. Separate cs490pre passed t_inside_impure_unsized but emitted two get_val calls for the first successful range. A stronger counter probe failed. Do not treat the upstream pass as semantic evidence.

## QUAL-373 | Single evaluation of integral function membership

VFE-M10-INTERVAL-213 b1daf0e1f5af47748b0fe93da2f4b455b89fdffc. Windows SDK 11.0.101 Release pin491. WSL clang++-19 two-state instrumented reader 8a5822011e0ace29240d54ea7c16263e7706b78bea28a6a037a2de13144a5e49 built as QUAL-309 with build441 support objects. QUAL-270 and QUAL-349 replay verification/m10/csharp-call-set.json using this reader and two workers. Before, t_inside_impure_unsized passed even though the generated split fragment called get_val twice in a successful range check. The original counter is never checked. Pin490 instrumented csharp_callset.sv stopped at line 12 with first: 2. Slang 12.2 accepted. Verilator 5.050 --binary -Wno-fatal and updated ASan/UBSan VeloSim printed CALL_SET_OK. The new original split fragment has one subject per expression. LLVM19 line/branch Vt.h 44.53/30.00%, runtime header 3.12/4.38%, cpp_codegen.cpp 20.64/11.04%. 316 units, 189 ClassConstraintTests passed with VFE_FUZZ_ITER=256. Coverlet [Vfe]* 60.15/48.30%. Width mutant killed with CsCheck eJiSfq7NExu1 shrunk to 146. No Stryker. Both StrictDoc exports passed.

cs491pre simulated 5/5. Observed 24/26 sites, two unobserved t_queue_class in its empty queue. Frozen inventory S predates this correction. Its acceptance counts include an unverified semantic result for t_inside_impure_unsized. No additional driver credit.

Reference implementation review used [Verilator v5.050 V3Width.cpp](https://github.com/verilator/verilator/blob/848d926ebd4addacacd294dc84e35d9d4ae8078c/src/V3Width.cpp#L3498-L3614) for materialization of impure subjects before comparison, [Surelog CompileExpression.cpp](https://github.com/chipsalliance/Surelog/blob/09a23194c3b189640dc15de2a79c050b9e81923b/src/DesignCompile/CompileExpression.cpp#L3004-L3026) for traversal of every set member and [Slang OperatorExpressions.cpp](https://github.com/MikePopoloski/slang/blob/1130e4d42f799d2915b3253dfa9ff429f8cd3e14/source/ast/expressions/OperatorExpressions.cpp#L1767-L1825) for single subject evaluation and recursive membership. Surelog represents a pair of endpoints with vpiListOp. We retain both endpoints using the existing Range schema. This was source review, no new Surelog execution or graph equivalence claim.

## QUAL-374 | Text and unequal-width sequence membership

VFE-M10-INTERVAL-214 d26664633152e6efd65f96e8b23f523c651f6016, Windows SDK 11.0.101 Release pin492. WSL clang++-19 two-state instrumented reader 155e3ef6342c0d384211e0fc91902d7a2e553dd699cdd7fbd9df9122df824ce4 as QUAL-309 with build441 support objects. Replay QUAL-270 and QUAL-349 using verification/m10/csharp-sequence-set.json with this reader and two workers. Pin490 rejected all eight membership sites on csharp_sequenceset.sv using build441. The first revision recovered t_inside_queue_elem but rejected quoted literals. Final ASan/UBSan probe emitted SEQUENCE_SET_OK. LLVM19 line/branch Vt.h 45.09/39.09%, runtime header 3.12/4.40%, cpp_codegen.cpp 18.25/9.44%, cpp_codegen_scope_random.inc 4.28/4.95%. 317 units, 190 ClassConstraintTests passed with VFE_FUZZ_ITER=256. Coverlet [Vfe]* 60.16/48.31%. Removing the first element failed CsCheck seed fyNnkmw-Dj41 shrunk to 252. No Stryker. Both StrictDoc exports passed.

cs492final ran all 12 simulations successfully in 76 s, including t_inside_dyn and t_inside_queue_elem. Replays hit 196/200 sites, two absent each in t_queue_class and t_constraint_assoc_arr_basic. Only t_inside_queue_elem passed in the first cs492pre attempt of those two. These are focused development runs, separate from the frozen inventory.

Reference disagreement retained. Use slang --top t --ast-json domain.json verification/m10/sequence-set-oracle.sv with 12.2.0+1130e4d42. The observed parameter has width four and value 0110 for 3 and 1 against bit elements, then -1 and 255 against signed byte elements. Fixed-array constant checks agreed. Verilator v5.050 --binary -Wno-fatal on csharp_sequenceset.sv failed at line 11. Its generated Slow.cpp passed 1U as the argument for 3 against one-bit elements. The comparison domain must represent both operands. The C# path retains the wider subject here. This is a deliberate disagreement on the independent probe. No changes to the upstream driver or the constrained random sampler. See QUAL-373 for inspected revisions.

## QUAL-368 | Inventory S reconciled

Frozen VeloSim 524240bddf94190e81a37cd91e55c936a4bc3a3c and C# frontend 14d00a12dd944388a379635b90f3c42fc79422e1, pin486 build438 as specified above. Completed 14:11:05 UTC on December 17. All 2238 original v5.050 driver IDs and hashes matched R. No retries, forced verdicts, timeouts or kills. The original framework exited 10 in 3466 seconds with 1095 accepted, 1142 failed and one upstream skip (t_array_pattern_enum). Of 1048 accepted simulations, 1025 had no file golden, 19 had golden comparisons and four were negative runs. The 47 accepted without simulation include 44 compile-only, two lint and one diagnostic. No blanket semantic credit. In particular, the archived fragment for t_inside_impure_unsized contains four get_val call expressions for two subjects. QUAL-373 documents the stronger check and later correction.

Four new simulations vs R, zero losses. t_bitsel_enum, t_display_enum_format, t_string_dyn_num and t_string_size. All 165 rand|constr driver hashes and phase status vectors matched R, 158 accepted including 154 simulated. Historical 117 failures unchanged at 110 accepted including 106 simulated. Seven conflicts remain as in QUAL-239 and QUAL-309. Flakiness unmeasured. See verification/m10/csharp-inventory-s.json and csharp-inventory-s.tsv (LF SHA-256 5e01aef1ba81034607cb1ed1880417e7169064d02ebf940c8379ca6728306a0a). The later 12/12 focused run in QUAL-374 is not included.

## QUAL-375 | Frozen C# inventory T

December 17 UTC. VeloSim 2fe9bfec738eb79a3e20960bb0e22d3e0afda56a and C# frontend d26664633152e6efd65f96e8b23f523c651f6016. Windows SDK 11.0.101 Release pin492 Vfe.dll SHA-256 e1074884df45dd60c874a460fc1492207ac31c9e5448e8bcb93d65b0d36daaed, WSL Ubuntu 24.04 build443 reader e3303d7447c8ebc7dcc43908a7a478100641dceb124de5ee99fe7df09530a5fa, clang++-19 -O3 -fvectorize -fslp-vectorize -march=native. Two-state. Unchanged original 2238 Verilator v5.050 drivers 848d926ebd4addacacd294dc84e35d9d4ae8078c, three workers, 300/300/900/120 seconds and overall 28800, no retries. Includes QUAL-369 through QUAL-374. No C++ or Rust frontend campaigns. Port work tracked under issue 58 through comment 7808623517.

Started 14:12:06 UTC WSL /tmp/m10dev1212/cs2238t492 PID 3607643. Verify campaign.log, start.utc, complete.utc, exit, reconcile.log, summary.json and Windows CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned492/gate.stderr. Verify directories exist. From cs2238t492/test_regress use sha256sum -c --quiet ../inputs.sha256 then after complete.utc run python3 -B velosim_compare.py ../../cs2238s486 ../../cs2238t492. Check all 2238 IDs, 165 rand|constr and the 117 historical failures against scope264/inventory486. S remains latest reconciled with 1095 accepted including 1048 simulations, 1142 failures and one skip. S contains a confirmed duplicated call in an accepted driver, see QUAL-373. The five subsequent focused recoveries have no inventory credit until reconciled.

Full compiler_csharp_packed CTests active. WSL build441 pin489 started 13:53:35 PID 3558068 with 293 probes. Build443 pin492 started 14:12:07 PID 3607739 with 296 probes. Verify ct441.log, ct441.exit, ct441.done, pinned489/ct441.err and corresponding ct443 files with pinned492/ct443.err. In each build directory verify sha256sum -c --quiet inputs.sha256 cli.sha256 ct441.sha256 substituting the correct build number.

Continue C# only. Inspect remaining array methods t_queue_method, typed map returns t_func_automatic_clear and side effects in membership operands. Compare against local Verilator ref5050/src/V3Width.cpp, Surelog 09a23194 and Slang 1130e4d42 sources in scope264/guides566. See QUAL-373 for source links and QUAL-374 for the independent Slang disagreement test. Retain all upstream contracts.

## QUAL-376 | Full text projection keys and integral iterator selections

VFE-M10-INTERVAL-216 b1ae118bf5357a5fe565175126d038a927370c5e, Windows SDK 11.0.101 Release pin493. WSL Ubuntu clang++-19 two-state instrumented reader aba7f159beaffc166d87815ba28f0dca3ad12d942bff640590991113d44d18fa as QUAL-309 with build443 support objects. Replay QUAL-270 and QUAL-349 with verification/m10/csharp-text-fold.json and two workers. Pin492 rejected the text and bit projections. Slang 12.2 accepted, Verilator 5.050 --binary -Wno-fatal and ASan/UBSan VeloSim emitted TEXT_FOLD_OK. LLVM19 line/branch Vt.h 41.14/47.86%, runtime header 3.58/4.40%, cpp_codegen.cpp 20.30/11.52%. 318 units, 191 ClassConstraintTests passed with VFE_FUZZ_ITER=256. Coverlet [Vfe]* 60.17/48.37%. Case transform mutation detected by CsCheck seed dBSz8umszqB1 shrunk to 172. No Stryker. Both StrictDoc exports passed.

cs493pre simulated 5/6, replayed 168/168 sites. t_queue_method now rejects three handle and two packed record projections. Inventory T remains frozen on pin492. Full packed build441 pin489 passed all 293 probes in 1750.89 seconds, exit 0 with empty stderr. Verified inputs, CLI and test hashes. ct441.log SHA-256 4065759ade0422f42b41e367a3401fbd38501f9656aae75384b7a9f6dd40ee5f. Corrected six narrative frontend links in QUAL-369 to QUAL-374 to match the original StrictDoc UIDs.

## QUAL-377 | Class key projection and index identity

Frontend VFE-M10-INTERVAL-217 e466837925603530b3f2fa8ef7d6276561ea4b0d, pin494. Replay QUAL-270 and QUAL-349 using verification/m10/csharp-object-key.json with the instrumented reader as QUAL-309, build443 support objects and two workers. Slang 12.2.0 accepted csharp_objectkey.sv. Verilator 5.050 and C# with ASan/UBSan simulation printed OBJECT_KEY_OK, pin492 rejected three sites. LLVM19 line/branch Vt.h 53.73/45.24%, runtime header 3.12/4.40%, cpp_codegen.cpp 25.08/14.19%. 5/6 original simulations accepted, 5 replay matches, 131/133 identified sites observed. Two t_queue_class sites unobserved. Separate QUAL-375 build443 pin492 full packed CTest passed 296 probes in 1597.07 s, exit 0 at 14:38:45 UTC Dec 17, inputs/cli/ct443 manifests verified, empty stderr, log SHA256 8d642d4a6299bfd5ed7153afc6c20029007cd2d47ea5550bb5713290ff766696. Inventory T still running.

## QUAL-378 | Nested packed record locators

Frontend VFE-M10-INTERVAL-218 55b180d0157f22b164465c78ebb19607c1c2e0da, pin495. Replay QUAL-270 and QUAL-349 using verification/m10/csharp-record-find.json with the instrumented reader as QUAL-309, build443 support objects and two workers. Slang 12.2.0 accepted csharp_recordfind.sv. Verilator 5.050 and C# with ASan/UBSan simulation printed RECORD_FIND_OK, pin493 rejected three sites. LLVM19 line/branch Vt.h 45.60/47.96%, runtime header 3.12/4.40%, cpp_codegen.cpp 20.60/10.34%. 6/6 original simulations accepted including t_queue_method, six replay matches, 247/247 identified sites observed including 82 there. No inventory credit until a subsequent frozen run.

## QUAL-379 | Typed associative results at automatic declarations

Frontend VFE-M10-INTERVAL-219 4b5bdec1ae0658b24912cb8d0549e5a7484ba2f4, pin496. Repeat QUAL-378 using verification/m10/csharp-map-init-call.json with the same instrumented reader and two workers. Slang 12.2.0 accepted csharp_mapinitcall.sv. Verilator 5.050 and C# with ASan/UBSan simulation printed MAP_INIT_CALL_OK. Pin495 rejected both map initializer calls. LLVM19 line/branch Vt.h 63.27/38.00%, runtime header 3.12/4.40%, cpp_codegen.cpp 22.36/12.78%. 9/10 original simulations accepted, nine replay matches and 332/332 identified sites observed. The tenth reached the original line 101 stop with qn=1 expected 3. No credit. Sources inspected in the QUAL-373 checkouts include Verilator V3Width.cpp:2406, Surelog CompileExpression.cpp:5345, Slang ast/types/Type.cpp:486 and ast/symbols/VariableSymbols.cpp:34. C# graph generation reuses the reader's typed map return ABI. No new runtime dependency.

## QUAL-380 | Array result shape on loop entry

Frontend VFE-M10-INTERVAL-220 7b98a34cc523f4867adfd7fd535b0939fae9e639, pin497. Repeat QUAL-378 using verification/m10/csharp-array-init-call.json with the same instrumented reader and two workers. Slang 12.2.0 accepted csharp_arrayinitcall.sv. Verilator 5.050 and C# with ASan/UBSan simulation printed ARRAY_INIT_CALL_OK. Pin495 failed length. LLVM19 line/branch Vt.h 66.04/42.86%, runtime header 3.12/4.40%, cpp_codegen.cpp 23.77/13.82%. 5/6 original simulations accepted, five replay matches and 121/121 identified sites observed. The sixth retained the line 101 stop as in QUAL-379. Inspection shows t_dyn and t_unpack calls at block entry, though this failing simulation did not reach them.

## QUAL-381 | Automatic scalar re-entry and static locals

Frontend VFE-M10-INTERVAL-221 b546f904900c7523dfc6cc4215968f7fe0ecd866, pin498. Repeat QUAL-378 using verification/m10/csharp-loop-lifetime.json, build444 support objects and two workers. Slang 12.2.0 accepted csharp_looplifetime.sv. Verilator 5.050 and C# with ASan/UBSan simulation printed LOOP_LIFETIME_OK. Pin496 failed lifetime and its generated assignment was constant 101. LLVM19 line/branch Vt.h 62.39/36.67%, runtime header 3.12/4.40%, cpp_codegen.cpp 17.99/10.39%. 13/15 original simulations accepted. 12 matching replays, 248/248 sites observed and t_class_static_order had no sites. All 11 t_func_automatic_clear sites observed three times each, including both map declarations. t_mod_automatic also recovered. No inventory credit. Remaining stops are t_func_return_init line 50 and t_var_init_static_automatic at named fork lowering. See Verilator V3LinkParse.cpp:514, Slang ast/symbols/VariableSymbols.cpp:34 and SubroutineSymbols.cpp:115 in QUAL-373 source checkouts.

## QUAL-382 | Explicit static function result identity

Frontend VFE-M10-INTERVAL-222 7c8fa269c13551145aac33fded67935dfad4c6d6, pin499. Repeat QUAL-378 using verification/m10/csharp-return-storage.json, build444 support objects and two workers. Slang 12.2.0 accepted csharp_returnstorage.sv. Pin498 reset the string result and generated constant 1 twice for count_up. Pin499 with ASan/UBSan simulation printed RETURN_STORAGE_OK. LLVM19 line/branch Vt.h 52.80/31.25%, runtime header 3.12/4.40%, cpp_codegen.cpp 17.87/10.31%. Replacing auto& _ret = fn6_collect_result with an empty local std::string _ret in a separate generated header and recompiling the host at -O0 triggered shared at line 21, exit 1. 9/9 original simulations accepted, eight matching replays, 143/143 identified sites observed. t_const_string_func has no identified sites. Additional cs499table t_param_array3 executed and passed in 12.264 s without replay.

Reference conflict. Slang 1130e4d42 source/ast/symbols/SubroutineSymbols.cpp lines 148–156 assigns the implicit result variable the function lifetime, citing 6.21 and 13.4.1. The Verilator 5.050 --binary --top-module t -Wno-fatal -j 2 cross-site run stopped at shared. Its generated C++ has separate collect__0 and collect__1 return slots. Icarus 12.0 (iverilog -g2012 then vvp) also stopped there. A display-only variant returned red, blue, red, blue, 1, 1. Retain the independent expectation across sites. A separate repeated single call site using foreach, recorded as sameSiteSource in the JSON, printed first=x second=xxx and SAME_SITE_OK under both Verilator 5.050 and C# with ASan/UBSan. Original t_func_return_init recovered with all four stop sites observed. This demonstrates the narrower agreement, not universal simulator consensus.

## QUAL-383 | C# inventory U queued

December 17 UTC. VeloSim 878d4125bc23de8a74343bfb20337f14541b6200 and C# frontend 7c8fa269c13551145aac33fded67935dfad4c6d6, SDK 11.0.101 Release pin499 Vfe.dll SHA-256 688b166999d4628e08c6ccd9f7381dca16c3a419f456227549f4a2d346bc5290. WSL Ubuntu 24.04 build446 Release clang++-19 -O3 -fvectorize -fslp-vectorize -march=native, two-state. Frozen inputs for all 2238 original Verilator v5.050 drivers 848d926ebd4addacacd294dc84e35d9d4ae8078c. Three workers, 300/300/900/120 s and 28800 s overall. No retries. C++ and Rust frontend parity pending under frontend issue 58 through comment 7810432039. No new inventory credit.

At 15:11 UTC inventory T, build446 and full packed CTest build444 are active. S remains the latest reconciled inventory. T predates QUAL-376 through QUAL-382. U is queued to start only after T validates all 2238 rows and build446 succeeds. In WSL /tmp/m10dev1212 check scope264/state573/release.{start,pid,exit,done}, build446/build.log, scope264/state573/queue.{start,pid}, cs2238t492 and cs2238u499. Queue PID 3784915, release PID 3775887. Check CODEX_ARTIFACT_ROOT/VeloSim/m10-port222/pinned499 gate.stderr and release.err. Require matching input hashes and empty error logs. Verify build444/ct444.{log,exit,done} against its manifests. After each complete.utc rerun the QUAL-375 comparisons, S to T then T to U. Inspect the t_inside_impure_unsized split fragment in T, two get_val call expressions observed on interim check. Inspect all lost acceptances first. Focused recoveries after T are t_queue_method, t_func_automatic_clear, t_mod_automatic and t_func_return_init. Review the distinct-site conflict in QUAL-382. Next work includes named fork declarations in t_var_init_static_automatic, verifying static constant contexts and declaration calls when the callee is defined later. Keep the 7 historical conflicts separate as in QUAL-309.

Additional focused Release check. Build445 pin498 on 0b224cf2840e7bb4534bd988c130029290be43d7 and b546f904900c7523dfc6cc4215968f7fe0ecd866, reader SHA-256 1a2a0ed7ab64344fb7433ea4254d5c219599ddbe72bfa3e5d583452703185565. Run the packed CMake script with VELOSIM_CSHARP_PROBES set to mapinitcall;arrayinitcall;looplifetime;objectkey;recordfind. All five passed of 302 registered. Manifests verified. focused.log SHA-256 96f1246a3be6ab312e94610d759065940f6bb0a2adff234a458e5d24b7746e68.

## QUAL-375 | Inventory T reconciled

Frozen VeloSim 2fe9bfec738eb79a3e20960bb0e22d3e0afda56a, frontend d26664633152e6efd65f96e8b23f523c651f6016, pin492 build443 as above. Dec 17 15:13:54 UTC. Original Python framework exit 10 in 3706 seconds. All 2238 IDs and hashes matched S. 1100 accepted including 1053 simulated (1030 without a file golden, 19 golden, four negative). 47 without simulation (44 compile-only, two lint and one diagnostic), 1137 failed and one skip t_array_pattern_enum. No forced outcomes, retries, timeouts or kills. Flakiness and total semantic failures unmeasured. See verification/m10/csharp-inventory-t.json and csharp-inventory-t.tsv (LF SHA256 0da9eeab72e526c0ea289355d7c755c4208b76594348c3835db15cca922e66a8).

Five simulation gains, zero losses. t_array_query_with, t_inside3 and t_with formerly failed elaboration, t_inside_dyn and t_inside_queue_elem failed generation. The split t_inside_impure_unsized fragment contains two get_val calls versus four in S. All 165 rand|constr phase status vectors unchanged with 158 accepted including 154 simulated. Historical 117 failures unchanged with 110 accepted including 106 simulated and seven conflicts outstanding.

## QUAL-383 | Inventory U running

878d4125bc23de8a74343bfb20337f14541b6200 with frontend 7c8fa269c13551145aac33fded67935dfad4c6d6. Release build446 reader bcc7652578fb849fc636a5c4a982afd209104f6c14eca05d4ea66d7c945bf50f, pin499 as above. WSL cs2238u499 started 15:13:58 UTC PID 3784915. Initial manifest verified, stderr empty on check. Full compiler_csharp_packed CTest in build446 started 15:13:40 PID 3793593, 303 probes. Also check build444. Verify both completions and compare U against T, including any lost acceptances and the four focused gains after T. No credit from in-flight work.

## QUAL-383 | Inventory U reconciled

Reproduced on Ubuntu 24.04 Linux x86_64: VeloSim 878d4125bc23de8a74343bfb20337f14541b6200, frontend 7c8fa269c13551145aac33fded67935dfad4c6d6, .NET SDK 11.0.101 Release pin499 Vfe.dll SHA-256 84983920ffbfae9616d054d88cb073e81c6518798135b42c5da980d70bf4cee3, build446 reader SHA-256 d0286561d7863bedd503062faaec302e5115fac3f96d355425f225869784346f with Clang 19.1.1 -O3 -fvectorize -fslp-vectorize -march=native. Full 303-probe compiler_csharp_packed CTest passed 1/1 in 1389.03 s, exit 0, ct446.log SHA-256 33933e0b74a77d489cc070cbbf33f4a4ac05f50935e74fba53153c606ef3dc9e.

Dec 17 17:17:52 UTC (cs2238u499). Original Python framework exit 10 in 2590 seconds across 3 workers, 0 retries, 0 forced, 0 timeouts or kills. All 2238 IDs and hashes matched T. 1106 accepted including 1059 simulated (1036 without a file golden, 19 golden, 4 negative), 47 without simulation (44 compile-only, 2 lint, 1 diagnostic), 1131 failed and 1 skip (t_array_pattern_enum). Six simulation gains, zero losses: t_func_automatic_clear, t_func_return_init, t_interface_virtual_func_static_direct, t_mod_automatic, t_queue_method and t_var_static_param. t_unpacked_str_pair shifted generate-failure to simulate-failure; t_math_cond_huge shifted elaborate-failure to native-failure (Clang 19 bracket nesting limit 256). The split t_inside_impure_unsized fragment retains 2 get_val calls. All 165 rand|constr phase status vectors unchanged with 158 accepted including 154 simulated. Historical 117 failures unchanged at 110 accepted including 106 simulated and 7 conflicts remaining. See verification/m10/csharp-inventory-u.json and csharp-inventory-u.tsv (LF SHA-256 7d474146281b22d66dbb62e3b89e2ebd99f314110d32096ecc887ca9ba0b859c).

Confirmed false-positive acceptances observed during U audit: t_alias_simple accepted at cycle 0 while NetAliasSyntax is silently dropped; t_disable_empty accepted while DisableStatementSyntax is silently dropped to NullStmt.

## QUAL-384 | Force/release soundness and MinTypMax qualification

Paired frontend b0b3e2f6b28dfc8b19fc31625230370e108362f6 (pin500, Vfe.Tests 326/326, ClassConstraintTests 198/198, Coverlet 60.45/48.70%, 4/4 mutant kills) with build447 Release (velosim_csharp_uhdm f97a844b677a425824454264ab8601a59956e2cd3f871df0d215c71d18eb90b7). Full 306-probe compiler_csharp_packed CTest passed 1/1 in 1437.40 s (ct447.log SHA-256 448965149910ed8c4b754269e098b63e7a014d3bf70fb73c8a4b9c309b42d250); 56/56 non-paused CTests passed; ASan/UBSan clean and 76.02% LLVM line coverage on csharp_forcerelease Vt.h. Focused Verilator campaign cs500force achieved 7 genuine simulation gains (t_clocked_release_combo, t_force_cond, t_force_multi, t_force_release_var, t_force_subnet, t_force_subvar, t_param_mintypmax), closed false positive t_force_struct_partial via unconditional unsupported_live_force_ validation, and verified honest elaboration rejections for assign/deassign, ->/->>, and wait_order. Reachability observed 54/56 guards (the 2 non-observed sites are split-classes t_event_control_prev_name_collision and upstream's duplicate else if (cyc == 13) in t_force_subnet.v:40). Archived in verification/m10/csharp-force-release.json.

## QUAL-385 | Named block scopes, synchronous forks/disables and non-delayed lifetimes

Paired frontend `a76cb5d35f82712dc83ec76b5ceebdd64288423a` (`pin501`, `Vfe.Tests` 328/328, `ClassConstraintTests` 199/199, merged Coverlet 60.86/49.56/72.14%, 3/3 mutant kills) with `build448` Release (`velosim_csharp_uhdm` `20e61b48c58abe3fe03986461205755311b4b84ab7621256bcbf485e30317bcc`). 56/56 non-paused CTests passed (only the 2 pre-existing `vfe_cpp` failures match baseline `build447`); 9/9 focused `csharp_packed.cmake` probes passed (`namedfork_sync`, `baddisable`, `badfork`, `badmethodfork`, etc.; full 308-probe suite deferred to `QUAL-386`). ASan/UBSan clean and LLVM coverage recorded on both `velosim_csharp_uhdm` (24.75% line / 42.68% fn on `cpp_codegen.cpp`) and `csharp_namedfork_sync` `Vt.h` (61.15% line / 34.00% branch). Focused Verilator v5.050 campaign `cs501fork` (15 drivers): 7/7 targets simulated and passed (`t_disable_empty`, `t_disable_genfor2`, `t_for_break`, `t_for_disable_dot`, `t_fork_label_timing`, `t_func_recurse_param`, `t_var_init_static_automatic`), 8/8 async fork/disable controls honestly rejected (`t_disable`, `t_disable_empty_outside`, `t_disable_inside`, `t_disable_outside`, `t_disable_outside2`, `t_disable_outside3`, `t_disable_task_simple`, `t_unroll_automatic_task_fork`), and `velosim_reach.py` observed 5/5 stop-site targets (`t_disable_empty` and `t_fork_label_timing` have zero stop sites). Archived in `verification/m10/csharp-named-fork-sync.json`.

## QUAL-386 | Priority B forward calls, live net aliases, supply nets, $unit storage, implication/equivalence and full 311-probe qualification

Paired frontend `9659191760c5224ca57bb298c00235afdaa513c1` (`pin502`, `Vfe.Tests` 332/332, `ClassConstraintTests` 200/200 at `PCG(1,576001)`, merged Coverlet 61.11/49.82/72.23%, 3/3 mutant kills) with `build449` Release (`velosim_csharp_uhdm` `8fd242d37bb876f4342c6719483f89de95f98ff0191913b5a362bfb42860a9cd`). 56/56 non-paused CTests passed, `four_state_truth_table` passed in both `build449` and `asan449`, and the FULL **311/311** `compiler_csharp_packed` suite passed in `1455.66 s` (`packed311.log` SHA-256 `8dac363487d34315637aefa719cc9ff2a2119e050ffa96ed08838053c74a17dc`). ASan/UBSan + LLVM coverage clean across 2-state (`alias2` 70.75%, `pri2` 50.61%, reader `cpp_codegen.cpp` 33.70% line / 51.83% fn) and 4-state (`alias4` 66.23%, `imply4` 35.45%, `cpp_codegen_4state.inc` 48.88% line / 80.00% fn) plus negative checks (`csharp_badargs.sv` elaboration exit 1; 4-state `priorityb` reader exit 4). Focused Verilator v5.050 campaign `cs502prib` (15 drivers): 12/15 passed (`t_alias_simple`, `t_class_name`, `t_class_nested_link`, `t_for_comma`, `t_func_defaults`, `t_func_named`, `t_func_return_init`, `t_inside_unbounded`, `t_inst_sv`, `t_unbounded`, `t_array_query_with`, `t_queue_method`), `velosim_reach.py` observed 11/11 stop-site targets (`t_class_name` has 0 stop sites; `t_inside_unbounded` 16/16 non-null guards hit plus 2 lambda `null`-enclosing guards, `output_match=True`), and 3 non-Priority-B failures (`t_inside_unbounded_both` `-Wno-INSIDETRUE`, `t_iff` event-control `iff`, `t_math_arith` 4-state `1'bx`). Archived in `verification/m10/csharp-priority-b.json`.

## QUAL-387 | Two-state C++20 coroutine fork/disable/VDynScope runtime and full 313-probe qualification

Paired frontend `db4a5448113fe28837405b865c40774d0278619b` (`pin503`, `Vfe.dll` SHA-256 `e4edcf0b45db9360fca7dc8c52c63d19545affbddabcbe69a8f465be237ba244`, `vfe-cs.dll` SHA-256 `571ec9d33f45dc8f54159ed035ee63e4edd0a986e395bba52feee3b9af7bdf00`, `Vfe.Tests` 333/333, `ClassConstraintTests` 201/201 at `VFE_FUZZ_ITER=256` `PCG(1,577001)`, merged Coverlet 61.17/49.91/72.26%, 2/2 mutant kills) with `build450` Clang 19.1.1 Release (`velosim_csharp_uhdm` SHA-256 `0957896687a88ff0cb503186908f45f674f7186391b9e0c2f70cf7509c5dab7c`, `velosim_verilated.hpp` SHA-256 `fda6ae26e73084168bb535529a9ade104b9579c02ea498e80b13f1095897e008`). 57/57 non-paused CTests passed in `418.09 s` (including `coro_runtime_tests` and `four_state_truth_table`, with the 2 pre-existing `vfe_cpp` failures `compiler_codegen` and `compiler_object_random`), `host_contracts.py` passed `3/3` in `10.500 s`, focused `14/14` `csharp_packed.cmake` passed, and the FULL **313/313** `compiler_csharp_packed` suite passed in `1524.43 s` (`packed313.log` SHA-256 `aa0faabfb4db38043400a43b62f813525c500a80b052b41df192cbe4ef92d886`, including `coro_fork_disable`, 4-state `coro_4state_reject` exit 4, and `badargs` exit 1). ASan/UBSan/LSan (`asan450`) clean with `CORO_RUNTIME_TESTS_OK`, `CORO_FORK_DISABLE_OK` (0 `-Wreturn-type`, 0 leaks/errors), `FOUR_STATE_RC=4` (`unsupported statement fork_stmt`, `Vt4.h` absent), and `llvm-cov-19` measuring `cpp_codegen.cpp` 30.47% lines / 17.14% branches / 46.52% functions / 21.11% regions, `velosim_verilated.hpp` 16.09% lines / 63.49% branches / 24.08% functions / 51.40% regions (total 28.16% lines / 18.10% branches). Focused Verilator v5.050 `cs503coro` (16 drivers): **14/14** `$finish`-bearing targets passed (`1` `driver-ok-golden`: `t_unroll_automatic_task_fork` exact `diff -u` match; `13` `driver-ok-other`: `t_disable`, `t_disable_empty_outside`, `t_disable_fork1`, `t_disable_inside`, `t_disable_outside`, `t_disable_outside2`, `t_disable_outside3`, `t_disable_outside4`, `t_disable_task_join`, `t_disable_task_simple`, `t_fork_dynscope`, `t_fork_dynscope_out`, `t_fork_repeat`), `velosim_reach.py` observed `12/12` stop-site targets (`output_match=True`; `t_fork_repeat` and `t_unroll_automatic_task_fork` have 0 stop sites), and `t_disable_fork2`/`t_disable_fork3` printed `*-* All Finished *-*` before host exit `3` (`NO_FINISH`, omitted `$finish`). Full 2,238-driver Inventory V (`cs2238v503`) running asynchronously. Archived in `verification/m10/csharp-coro-fork-disable.json`.

## QUAL-388 | Inventory V reconciled

Reconciled all 2,238 original Verilator v5.050 simulator and simulator_st drivers (`2026-12-17T22:16:09Z` to `2026-12-18T00:07:28Z`, `cs2238v503`, `6678 s` across 2 workers, Python framework exit `10`, `reconcile.exit = 0`, 0 retries/forced/timeouts/kills) at VeloSim `56e8f9172d620d8fc75bd448e683f23a11289d58` (`build450`, `velosim_csharp_uhdm` `0957896687a88ff0cb503186908f45f674f7186391b9e0c2f70cf7509c5dab7c`, `velosim_verilated.hpp` `fda6ae26e73084168bb535529a9ade104b9579c02ea498e80b13f1095897e008`) and frontend `db4a5448113fe28837405b865c40774d0278619b` (`pin503`, `Vfe.dll` `e4edcf0b45db9360fca7dc8c52c63d19545affbddabcbe69a8f465be237ba244`, `vfe-cs.dll` `571ec9d33f45dc8f54159ed035ee63e4edd0a986e395bba52feee3b9af7bdf00`). Accepted drivers rose from `1,106` to **`1,169`** (**+63 net**, **0 lost acceptances**): **`1,118`** simulated (`1,093` without golden, `21` golden [+`t_unroll_automatic_task_fork`, `t_unroll_nested`], `4` negative; **+59 net new simulations**, **0 lost simulations**) plus **`51`** without simulation (`48` compile-only [+`t_mailbox_class`, `t_semaphore_class`, `t_semaphore_class_nested`, `t_vlprocess_missing`], `2` lint, `1` diagnostic), `1,068` failed (`640` unsupported, `171` generate, `129` simulate, `85` elaborate, `24` expectation, `13` driver, `6` native), and `1` upstream skip (`t_array_pattern_enum`). `velosim_reach.py` verified **59/59** newly recovered simulations: **47/47** stop-site targets `observed` with `output_match=True` (`0` unverified) and `12` `no-stop-sites` (2 expected zero-hit guards: `t_disable_inside` `[402, 397]` intentional negative post-disable guard and `t_force_subnet` `[194, 189]` upstream duplicate `cyc == 13` arm). All 165 `rand|constr` phase status vectors unchanged (`158` accepted, `154` simulated) and historical 117 unchanged (`110/117`, `106` simulated). See `verification/m10/csharp-inventory-v.json` and `csharp-inventory-v.tsv` (LF SHA-256 `c94350f303a39b9ae69df4e0daa76e859f47be2f73d89558af4a2992ee57579b`).

## QUAL-389 | Wave 227 Priority C semantics, IEEE 1800 streaming, unique/unique0/priority checks, and 4-state operator parity

Paired frontend `4b1ac4f1d414b503facebfecc513c0090a28fdc3` (`pin504`, `Vfe.dll` `e9781a3011c8c1c1daa2b0d4663be9d67a9dda9e1422dab913da04817732c774`, `vfe-cs.dll` `8cecb7ade8293c531297251cfa944810399622adf9697398d71066cbe7cb2ef2`, `Vfe.Tests` 335/335, `Vfe.FuzzTests` 205/205 at `VFE_FUZZ_ITER=256` `PCG(1,578001)`, merged Coverlet 61.27/49.98/72.39%, 2/2 mutant kills) with `build451` Clang 19.1.1 Release (`velosim_csharp_uhdm` `efeae4bd5e58e83358cf404b11618f0f2281869424c0b22a6552dad07f55df8b` during verified runs, rebuilt after 1-line `qkind` diagnostic adjustment in `cpp_codegen.cpp:8358` to `c6afcf72fd3a57c0c1ed645c73b54dd7c2550f45f84ebc6f795165e41b702699`; `velosim_verilated.hpp` `6cf423d530fc647aac90e361f8ae278523a04dd0d215815d50336e8a42cafba8`; `velosim_lv.hpp` `d5521615239e7207200ee5a0562cf25c12a3dede8fdb74bb1ec0bce3fd438efb`). Verified: `57/57` non-paused fast CTests (`task-4477` 56/57 + `compiler_scope_constraints` 1/1 in `26.37 s` after replacing obsolete `x ** x` at line 367 with `replication_four` + `sysfunc_four`), `host_contracts.py` `3/3` (`9.515 s`), focused `10/10` packed probes (`wave227_2state`, `wave227_4state`, `uniqueif_fail`, `coro_fork_disable`, `coro_4state_reject`, `priorityb`, `namedfork_sync`, `forcerelease`, `alias_live`, `stop`), ASan/UBSan/LSan clean (`CORO_RUNTIME_TESTS_OK`, `FOUR_STATE_TESTS_OK (rc=0)`, `WAVE227_2STATE_OK`, `WAVE227_4STATE_OK`, `uniqueif_fail` rc=1) with `llvm-cov-19` measuring `cpp_codegen.cpp` 33.83% lines / 18.31% branches, `cpp_codegen_4state.inc` 51.25% lines / 43.20% branches, `velosim_lv.hpp` 95.82% lines / 81.97% branches, `velosim_verilated.hpp` 14.00% lines / 68.52% branches, and focused 18-driver `cs504w227` (`13/18` `driver-ok-other`, 1 honest `t_stream_bitqueue` elaboration error, 4 `t_uniqueif_fail1..4` negative adapter mismatches). `velosim_reach.py` and full 316-probe `compiler_csharp_packed` are explicitly deferred per user request until Wave 228+ closes remaining gaps. Archived in `verification/m10/csharp-wave227.json`.

## QUAL-393 | Inventory W reconciled (pin511 + build451, F1–F9, full verification gates)

Paired C# frontend `34f78ae0a1c95aa16eccd81fbecab4c7ffdbc823` (`VFE-M10-INTERVAL-231`, `pin511`: `Vfe.dll` SHA-256 `12cbb45066c28b6b2d675fc6ace171248e079c0ab0349624483f401c20621827`, `vfe-cs.dll` SHA-256 `f5d3bc54bc42ae5d6663549a34a21159ca0b2662271ea3275eec03b2f230877c`, `RailwayForge.dll` SHA-256 `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`, `Vfe.Tests` `342/342`, `Vfe.FuzzTests` `233/233` at `VFE_FUZZ_ITER=256`, merged Coverlet `[Vfe]` `62.44%`/`50.5%`/`75.52%`, `4/4` isolated mutants killed) with VeloSim implementation `7fffa9fa7c6551c756897ddf0244f59a2aab7f3f` (`build451` Clang 19.1.1 Release `-O3 -fvectorize -fslp-vectorize -march=native`: `velosim_csharp_uhdm` SHA-256 `7f47e4ee9f16581cd5f5c35a2f18be6e520655dff90ce3f5804ac0f7ecd16428`, `velosim_cc` SHA-256 `bd17ad05079cbcb74a3893544d5a97f32750c121edd5aa951d12e63599bd49d3`, `velosim_verilated.hpp` SHA-256 `4d798e8769ae4fe459bee3bc64a3ebbff778592351af24715baa0a88f87e9d54`, `velosim_lv.hpp` SHA-256 `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`). Full verification gates passed cleanly: `59/59` non-paused fast CTests in `281.65 s`, FULL `318/318` `compiler_csharp_packed` across 6 shards (`334.0 s` + `324.0 s`), `3/3` `host_contracts.py`, `41/41` `velosim_contracts.py`, and `asan451` ASan/UBSan/LSan (`0` errors across all 8 sections) with `llvm-cov-19` measuring `cpp_codegen.cpp` `40.16%` line / `23.88%` branch / `60.83%` func, `cpp_codegen_4state.inc` `60.90%` line / `49.04%` branch / `72.34%` func, `velosim_lv.hpp` `85.45%` line / `81.97%` branch, and `29.91%` / `18.13%` / `38.27%` overall.

Clean Inventory W (`cs2238w511`, `2026-12-18T14:50:56Z` to `2026-12-18T15:57:35Z`, `3827 s` across 16 shards, `-j 3` per shard, zero retries, `reconcile.exit = 0`) reconciled all `2,238` original Verilator v5.050 drivers: **`1,384`** `driver_ok` (**+215** vs Inventory V's `1,169`, **+284** vs Inventory T's `1,100`) including **`1,316`** simulated (`1,270` `driver-ok-other`, `42` `driver-ok-golden`, `4` `driver-ok-negative`; **+198 new simulations**, **0 lost**) and **`68`** `no-simulation` (`64` compile-only, `3` positive lint, `1` compile diagnostic; **+17**, **0 lost**), `1` upstream skip (`t_array_pattern_enum`), and `853` failures (`534` unsupported [-106], `155` simulate [+26], `105` generate [-66], `20` driver [+7], `17` expectation [-7], `15` elaborate [-70], `7` native [+1]; `0` `signal-termination`, `0` `timeout-or-kill`). Across all `198` newly recovered positive simulations, `velosim_reach.py` verified `100` `observed` (`100/100` `output_match=True`, `607` positive guard hits, `13` `None` coroutine/timing entries, and `98` zero-hit guards across `t_assigndly_dynamic` `7/8`, `t_package` `7/8`, `t_mod_interface_array6` `32/128`), `71` `no-stop-sites`, `23` `custom-arguments`, `4` `split-classes`, and `0` `unverified`.

**Independent Audit Transparency Notes**:
1. Seven of the 198 new `driver-ok-other` simulations (`t_assigndly_dynamic`, `t_delay_1step`, `t_event_array_fire`, `t_fork_join_none_any_nested`, `t_interface_array_parameter_aggregate`, `t_process_propagation`, `t_virtual_interface_member_trigger_real`) terminated early without printing `*-* All Finished *-*` (`semanticFailureCount = 7` vs `0` in Inventory V) because their upstream `.py` drivers do not set `check_finished=True`.
2. In `rand|constr` (`159/165` accepted, `155` simulated) and historical 117 (`111/117`, `107` simulated), `t_constraint_operators` transitioned `simulate-failure -> driver-ok-other` solely because coupled-component `_rng` call ordering shifted the draw away from the `7/257` upstream-discrepant seeds documented in `QUAL-236` (`Vt_constraint_operators___024root__build0__Slow.cpp` and `csharp_wordcast` remain unchanged; `QUAL-236` remains open).

Archived in `verification/m10/csharp-inventory-w.json` and `csharp-inventory-w.tsv` (LF SHA-256 `066bc7f51e0df0f0c6a000ebbbeff173440f931e37a6e32e2558371ffce8630f`).


## QUAL-394 | Wave 231 Phase 1–3 focused qualification (pin512 + build451, 40/44 drivers, 59/59 fast CTests)

Paired C# frontend `fdfc0f79ff99506fba2a2c96af643619bf030c2d` (`VFE-M10-INTERVAL-232`, `pin512`: `Vfe.dll` `745759b5e759978e1ae04304743c315d7d71e9308cee7e3ffc027faa5c498a74`, `vfe-cs.dll` `0a32dc2580435a714d0f9916a51ac641387f0148cc6c85a08c51d670e5eee836`, `RailwayForge.dll` `3a5e6d71d41915188c5ef47af76250fd30ce58692d38414f8ff67f538f6eff1b`) with `build451` Clang 19.1.1 Release (`velosim_csharp_uhdm` `b5558ae5953166579ba4d99255aad2a7d8e3bb4a4ce339f27f89d5fe4c758d89`, `velosim_cc` `a5b0663afaa99b4da3c3c8dc15f1e71998d58e7d6108af1602bddbeff4e91fca`, `velosim_verilated.hpp` `a23fa3dda216ef926e39f795c08e64f40381bce3e84f2b4a453acad22bace6ea`, `velosim_lv.hpp` `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`, `velosim_backend.py` `7919b44a69545d823de206c0da909b23de3359775ed85c87200b33fe0e6faabd`).

- Unit & contract suites (all 0 failures): `Vfe.Tests` `352/352`, `Vfe.FuzzTests` `233/233` (`VFE_FUZZ_ITER=256`, `45 s`), fast CTests `59/59` (`340.56 s`, including `compiler_monitor` `16.14 s` after guarding constructor `sv_post_flush` with `_finished && !_aborted`; `compiler_csharp_packed` not re-run in this wave), `velosim_contracts.py` `41/41` (`1.171 s`), `host_contracts.py` `3/3` (`13.063 s`).
- Focused 44-driver Verilator v5.050 run (`cs512w231a`, `-j 3`, `2:57`): **`40/44` `driver_ok`** (`7` `driver-ok-golden`, `31` `driver-ok-other`, `2` `no-simulation`, `39` simulated; `0` `elaborate-failure`, `0` `simulate-failure`, `0` regressions). Progression: Phase 1 `26/40` -> Phase 2 `35/40` (`37/44`) -> Phase 3/Final `37/40` (`40/44`).
- `All Finished` audit: **`31/32` OK** (`t_assigndly_dynamic` and `t_assigndly_dynamic_delay` still have empty `vlt_sim.log`; IEEE 1800 automatic lifetime intentionally kept). Golden spot-checks verified: `t_sys_file_basic_mcd`, `t_timescale_unit`, and `t_time_passed` match exact expected output.
- Remaining 4 failures (documented honestly): `t_clocking_timing1` (`generate-failure`: intra-assignment cycle delay), `t_event_control_expr` (`driver-failure`: `glob_one` on zero-`initial` model where `vlt_sim.log` prints `*-* All Finished *-*`), `t_order` (`generate-failure`: `--no-timing` inertial delay contract), `t_unpacked_struct_eq` (`native-failure`: nested unpacked struct array member lowering).

Archived in `verification/m10/csharp-wave231.json`.

## QUAL-395 | Wave 232 native polish & focused qualification (pin513 + build452, 34/34 drivers, 59/59 fast CTests)

Paired C# frontend `5ce7415fb46b8e3c0b5cdd18cce952178d61e927` (`VFE-M10-INTERVAL-233`, `pin513`: `Vfe.dll` `c3d024af44fe8a0c95cff321a3bda8d6186a2d3144bdc6e5317f6957f777b66e`, `vfe-cs.dll` `94e94b68d389838871b92311c2a346562c18cda04168e464be36da6efc1f6a25`, `RailwayForge.dll` `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`) with `build452` Clang 19.1.1 Release (`velosim_csharp_uhdm` `fe9c2f2f72ce5807fcfc4d8fabd909aa431a2a423a31f456dac6bc1a9b346253`, `velosim_cc` `3cb15150d1e1e4da4c0819d56dba8a7ad1ccbfa1fbdb625c9f87bb20c12e1d28`, `velosim_verilated.hpp` `8f92556a3b1edb60af874ed86d67c9a2d2f058703888bd2db4936c39dc14c4ea`, `velosim_lv.hpp` `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`, `velosim_vpi_decls.h` `cc92a4de65a0588098d3fd8b513109e66d03e7a00800d3d3a2af8a1e283cb3f6`, `velosim_backend.py` `7919b44a69545d823de206c0da909b23de3359775ed85c87200b33fe0e6faabd`).

- Native changes (`native/compiler/velosim_verilated.hpp`, `native/compiler/cpp_codegen.cpp`, `tests/native/compiler_tests.cpp`): `vsim_rt::VScalarRef` + `VTriggerSched::last_fire_time`, B1–B8 direct-UHDM regressions in `wave232_regressions()` (coroutine scalar `ref`, negative runtime `lo` in `slice_read`/`Wide::set_bits`, 2-state plain `case` X/Z arms as `false`, mixed-record unpacked fixed-array `std::array`, clocking `##0`/history deque/output drive, Verilator `-Info:`/`-Warning:` prefixes, `OT::HierPath` packed-range remap via `Slice::leaf_ts` + `resolve_hier(..., /*quiet=*/true)`, and narrow `as_sel_i64` for 32-bit unsigned select arithmetic at the 4 packed-vector select sites matching Verilator v5.050, Icarus Verilog 12.0, and Slang).
- Unit & contract suites (all 0 failures): `Vfe.Tests` `360/360`, `Vfe.FuzzTests` `233/233` (`VFE_FUZZ_ITER=256`), fast CTests `59/59` (`274.64 s`, `-E '^compiler_csharp_packed$'`, including `compiler_codegen` `1/1` in `0.03 s`), `velosim_contracts.py` `41/41` (`1.020 s`), `host_contracts.py` `3/3` (`10.638 s`).
- Focused Wave 232 Verilator v5.050 run (`cs513w232`): **`34/34` `driver_ok`** (`6/6` canaries + `28/28` targets, `0` failed, `0` forced, all event statuses `0`). `All Finished` audit: **`32/34`** print `*-* All Finished *-*`; only `t_var_init_static_automatic` (prints iterations 0–2) and `t_inst_nansi` (empty output) legitimately omit it in upstream `.v` source.
- Honest exclusions preserved: `t_math_signed5` and `t_math_signed5_timing` (`` `ifndef VERILATOR `` 4-state X-checks under `--binary --no-timing`/timing; never globally inject `-DVERILATOR`), `t_math_shortreal`, `t_process`, `t_var_types`, `t_interface_virtual_timing`, `t_interface_virtual_sched_nba`, and deferred `t_timing_intra_assign_func`.

Archived in `verification/m10/csharp-wave232.json`.

## QUAL-396 | Wave 233 native fixes & focused qualification (pin514 + build452, 36/36 drivers, 59/59 fast CTests)

Paired C# frontend `e6ba71f30a2dcb32b8bd5296cb6910cdf7d743e2` (`VFE-M10-INTERVAL-234`, `pin514`: `Vfe.dll` `7e93094488a9ddecf763729e98891ab2a75f17e0aa8de5037ac6574cba7bd856`, `vfe-cs.dll` `60572744389cf9a8382610f46a04c1ae3a758d950cc4d18e0fb06170a79ab088`, `RailwayForge.dll` `3a5e6d71d41915188c5ef47af6250fd30ce58692d38414f8ff67f538f6eff1b`) with `build452` Clang 19.1.1 Release (`velosim_csharp_uhdm` `5881432748efd9835df6be41c32aa946b754d1923e5b8ebdef2fe3e275f3fee4`, `velosim_cc` `44fc689676e104359c5573678767fdbf4ccc91c4a5c88c1ca4f92e38ce0863e4`, `velosim_verilated.hpp` `8f92556a3b1edb60af874ed86d67c9a2d2f058703888bd2db4936c39dc14c4ea`, `velosim_lv.hpp` `62ad1f017706ef9e0fcac4ce5b28383b0a4ee4f49ee1147dacadca554f1bcae6`, `velosim_vpi_decls.h` `cc92a4de65a0588098d3fd8b513109e66d03e7a00800d3d3a2af8a1e283cb3f6`, `velosim_backend.py` `7919b44a69545d823de206c0da909b23de3359775ed85c87200b33fe0e6faabd`, `upstream_host.cpp` `cbb4561b9dd02699670d4cc08833335f012a0f84a6612e9d726877127cd341c4`).

- Native changes (`native/compiler/cpp_codegen.cpp`, `tests/native/compiler_tests.cpp`): `VpiInout` clocking drive/sample (`output_target_expr`/`target_expr` on `ModuleInst` and `InterfaceInst`, `rd_raw()` in `emit_coro`), `get_packed_range` restricted to 1-D scalar vector typespecs matching `PartSelect` width (`IntegerTypespec`/`TimeTypespec` included), `DEC:x`/`DEC:z`/`DEC:?` + unsigned X/Z extension in `emit_case_xz_const_eq`, `Vt::vsim_slice_shr` helper keeping `Slow.cpp` free of `<<`/`>>`, `opts_.allow_delays` guard for `--no-timing` intra-assign delays, edge-free `chg_nodes` `IK::Seq` startup with `!inertial_.empty()`, coroutine marking + `VifAccess` / array-element `BitSelect` intra-assign lowering, skipping `is_mailbox`/`is_semaphore`/`is_process` in `is_scalar_ref` and `vif_fn_param_list`, and `integral_from_real_expr` conversion across all 4 scalar initializer sites (`gen_finit`, function locals, `emit_coro_sig_init`, `emit_scalar_init`). Added `W233-1`..`W233-8` in `wave233_regressions()`.
- Unit & contract suites (0 failures): `Vfe.Tests` `364/364`, `Vfe.FuzzTests` `233/233` (`VFE_FUZZ_ITER=256`, `28 s`), fast CTests `59/59` (`363.82 s`, `-E '^compiler_csharp_packed$'`, `compiler_codegen` `1/1` in `0.03 s`), `velosim_contracts.py` `41/41` (`1.190 s`), `host_contracts.py` `3/3` (`14.649 s`).
- Focused Wave 233 Verilator v5.050 run (`cs514w233`): **`36/36` `driver_ok`** (`15/15` fixes + `2/2` clocking + `19/19` controls, `0` failed, `0` forced, `33` `driver-ok-other`, `2` `driver-ok-golden`, `1` `driver-ok-no-sim` [`t_parse_delay`]). Every simulated driver whose upstream `.v` contains `All Finished` printed `*-* All Finished *-*` (including `t_bitsel_struct2`, `t_virtual_interface_member_trigger_real`, `t_clocking_inout`, and `t_clocking_react`).
- Clean Inventory X (`cs2238x514`) runs next; intermediate `cs2238x513` is NOT archived. Honest IEEE 1800 / 2-state exclusions remain for `t_select_plus`, `t_tri_eqcase_input`, and `t_tri_root_ref` alongside prior standing exclusions.

Archived in `verification/m10/csharp-wave233.json`. See issue #58 comment `7859193430`.

## QUAL-397 | Clean Inventory X archived (`cs2238x514`, `1,450/2,238` `driver_ok`, `+66` net vs W)

Reconciled clean 16-shard C# Inventory X (`cs2238x514`, `2026-12-19T02:24:29Z` to `2026-12-19T03:29:43Z`, `3,690 s`, `-j 3` per shard, zero retries; supersedes unarchived intermediate `cs2238x513`) at `VeloSim` `ffa354a9cc8425e94894fb299902e64931c41115` (`build452` Clang 19.1.1 Release) paired with C# frontend `e6ba71f30a2dcb32b8bd5296cb6910cdf7d743e2` (`pin514` `.NET SDK 11.0.101` Release):

- **Integrity**: `reconcile.exit=0`, `compare.exit=0`, `identicalIdsAndHashes=2238`, all 16 `shard_*.exit=10`, `0` `forced`, `0` `timeout-or-kill`, `0` `signal-termination`.
- **Headline counts (vs Inventory W `cs2238w511`)**: **`1,450/2,238` `driver_ok`** (`+66` net vs `1,384`; `+281` vs V; `+350` vs T); **`1,381`** accepted simulations (`1,326` `driver-ok-other` [`+56`], `51` `driver-ok-golden` [`+9`], `4` `driver-ok-negative`; `+68` new, `3` lost); **`69`** `no-simulation` (`65` compile-only [`+1`, `t_langext_order`], `3` lint, `1` diagnostic); `1` upstream skip (`t_array_pattern_enum`); `787` driver failures (`534` `unsupported-failure`, `118` `simulate-failure` [`-37`], `104` `generate-failure` [`-1`], `21` `driver-failure` [`+1`], `8` `expectation-or-driver-failure` [`-9`], `1` `elaborate-failure` [`-14`, `t_randsequence_svtests`], `1` `native-failure` [`-6`, `t_func_public`]).
- **Honest IEEE 1800 / 2-state exclusions (only 3 losses vs W, 0 regressions outside them)**: `t_select_plus` (Icarus Verilog 12.0 also stops at line 65), `t_tri_eqcase_input` (`1'bz === clk` against 2-state input), and `t_tri_root_ref` (runtime `8'hzz` vs 2-state net).
- **`All Finished` & randomization audits**: `0/68` newly passing positive sims missing `*-* All Finished *-*` where upstream `.v` contains it. W's 7 early-termination drivers: **4/7 fixed** (`t_delay_1step`, `t_fork_join_none_any_nested`, `t_process_propagation`, `t_virtual_interface_member_trigger_real`); 3 remain (`t_assigndly_dynamic`, `t_event_array_fire`, `t_interface_array_parameter_aggregate`). `rand|constr`: `159/165` `driver_ok` (`historical117`: `111/117` recovered, `107` simulated, `0` lost; same 6 standing exceptions).
- **Reachability (`reach514x` on 68 new positive sims)**: `51` `observed` (`51/51` `output_match=true`, `469` guards: `437` positive hits, `11` zero hits [`t_assigndly_dynamic_delay`: 1, `t_event_control_expr_noinl`: 4, `t_param`: 3, `t_param_no_parentheses`: 3], `21` `null` [`t_case_orig`, `t_case_x`, `t_sys_file_basic_mcd`]), `16` `no-stop-sites`, `1` `custom-arguments` (`t_struct_init_trace`), `0` `split-classes`, `0` `unverified`.

Archived in `verification/m10/csharp-inventory-x.json` and `verification/m10/csharp-inventory-x.tsv` (LF SHA-256 `67707dc82b7a4c1978cd90217bea71b0e1a8a29aadcd8d8e24fbffb3c70289a2`).

