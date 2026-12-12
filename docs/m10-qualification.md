# M10 qualification procedure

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
ctest --test-dir "$build" --output-on-failure
q=tools/M10Qualification
dotnet test "$q/tests/Qualification.Tests.csproj" --artifacts-path "$root/build" \
  --results-directory "$root/results" --collect 'XPlat Code Coverage' --logger trx
tool="$root/build/bin/Qualification/debug/Qualification.dll"
for batch in manifest supplemental; do
  out="$root/$batch"
  dotnet "$tool" run "$q/probes/$batch.json" "$build/bin/velosim_cc" /usr/bin/clang++-19 "$out"
  dotnet "$tool" check "$out/selected.json" "$out/results.jsonl" "$out"
done
bash "$q/feedback.sh" "$build/bin/velosim_cc" "$root/benchmark"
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
