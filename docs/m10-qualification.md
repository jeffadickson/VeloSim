# M10 qualification procedure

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
