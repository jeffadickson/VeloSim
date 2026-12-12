# M10 r53 independent audit

Read [REPORT.md](REPORT.md) for the verdict and qualification limits. Production
and frontend sources are unchanged. The original 586/1112 result remains
unverified; these probes are a separate suite.

## One-command Windows quick start

From the independent VeloSim checkout, with the separately cloned pinned frontend:

```powershell
if (-not (Test-Path -LiteralPath './audit/m10-r53' -PathType Container)) { throw 'Wrong checkout' }
if (-not (Test-Path -LiteralPath '../frontend' -PathType Container)) { throw 'Clone and pin frontend first' }
./audit/m10-r53/Reproduce.ps1 -Frontend ../frontend
```

Requirements: PowerShell, Git, .NET 10-compatible SDK/runtime on Windows and WSL,
Ubuntu-24.04 with CMake/Ninja/Clang 19 and compatible libstdc++, Icarus 12 for
reference comparisons, and a writable existing `CODEX_ARTIFACT_ROOT` or
`E:\Artifacts`. No install, global configuration change, shared process cleanup,
production edit or CI dispatch is performed. Linux builds stay on native Linux
storage; large raw results and .NET artifacts go to the unique E: run root.
The script checks directories and the exact frontend pin before use.

The unmodified build currently fails on a missing `<cstring>` declaration. The
script preserves that failure and applies **only** `-include cstring` as a build
flag. Full CTest still returns nonzero for the unbuilt frontend test; inspect the
recorded logs rather than calling this an 8/8 pass. Probe execution proceeds
against the available private compiler. The runner returns zero when it has
produced valid observations, including semantic failures; `summary.csv` contains
the per-contract results. Infrastructure/corrupt-evidence errors return 2.

The tested shorter rerun uses the already pinned, private archived build:

```powershell
if (-not (Test-Path -LiteralPath './audit/m10-r53' -PathType Container)) { throw 'Wrong checkout' }
if (-not (Test-Path -LiteralPath '../frontend' -PathType Container)) { throw 'Frontend missing' }
./audit/m10-r53/Reproduce.ps1 -Frontend ../frontend -ExistingPrivateBuild /tmp/velosim-m10-r53-audit-20261211/release -SupplementalOnly
```

That machine-local path is an example from this audit, not a portable prerequisite.
Pass your own verified private build path or omit the option for a clean build.
Raw output roots are never reused. One compiler/test worker is used; generated
compile/link phases have 60-second limits, execution five seconds and the batch
host a 16-evaluation budget with explicit failure if unfinished. No general RAM
cap or free-memory job termination is imposed, per the user's machine policy.
Review available disk space before longer campaigns. There is no parallel replay.

## Direct runner, checker and resume

Build/test the tool with `dotnet test tests/Qualification.Tests.csproj` from this
directory, supplying `--artifacts-path` and `--results-directory` on your artifact
volume as in Reproduce.ps1. The executable supports these stable operations:

```text
Qualification run manifest.json /absolute/velosim_cc /absolute/cxx NEW-root [start count]
Qualification check NEW-root/selected.json NEW-root/results.jsonl NEW-root
Qualification import suite eligible.txt normalized-statuses.tsv scripts-root NEW-snapshot
```

Use `dotnet path/to/Qualification.dll` in place of `Qualification` unless using an
explicitly published native executable. `run` validates IDs and creates new
per-test directories, separately records generation, C++ compilation, linking and
execution, and preserves exact contracts and hashes. It copies a fixed independent
batch host. It is appropriate for these standalone probes; custom upstream mains,
libraries, simulator switches or output normalization need an explicitly reviewed
adapter before original-suite replay. Do not substitute this host for an upstream
custom driver and call the original test qualified.

Resume by selecting the next manifest index and count into another **new** root.
Retry suspicious cases with the same manifest/mode/seed into a new root; keep the
first record. Selected manifests pin source/driver hashes and tool inventory.
Re-run `check` before using a batch. Do not concatenate attempts and pretend they
are unique tests: each batch requires exactly one record per selected ID. Aggregate
by `(ID, variant, input hash, tool hashes)` and preserve attempt/run identities.
The published CSV is deterministic and contains separate expected-negative results.

The checker rejects bad output, stderr, nonzero exits, timeouts, stale/failed
builds, missing/duplicate IDs/phases, altered inputs/logs/drivers/headers, wrong
verdicts and mismatched inventory. Automated tests include deliberate corruption.
It does not authenticate a maliciously fabricated inventory or hash every OS and
shared-library dependency. Source/binary hashes and the audit Git revision travel
with results; signatures or remote attestation are outside this audit.

## Recovering the blocked exact regression

On the workstation holding the original inputs, use explicit paths. Do not run
the original scripts until reviewed for shared paths, cleanup and driver/oracle
requirements. All following variables must identify stable originals or **new**
audit destinations; never point outputs at Claude's directories.

```powershell
param([string]$Suite, [string]$Eligible, [string]$RawR53, [string]$Scripts, [string]$NormalizedStatuses, [string]$Snapshot, [string]$ToolDll)
foreach ($p in @($Suite, $Scripts)) {
    if (-not (Test-Path -LiteralPath $p -PathType Container)) { throw "Missing input directory: $p" }
}
foreach ($p in @($Eligible, $RawR53, $NormalizedStatuses, $ToolDll)) {
    if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { throw "Missing input file: $p" }
}
if (-not (Test-Path -LiteralPath (Split-Path -Parent $Snapshot) -PathType Container)) { throw 'Snapshot parent missing' }
if (Test-Path -LiteralPath $Snapshot) { throw 'Snapshot must be new' }
git -C $Suite rev-parse HEAD
if ($LASTEXITCODE -ne 0) { throw 'Suite revision unavailable' }
git -C $Suite status --porcelain
Get-FileHash -LiteralPath $Eligible, $RawR53 -Algorithm SHA256
dotnet $ToolDll import $Suite $Eligible $NormalizedStatuses $Scripts $Snapshot
if ($LASTEXITCODE -ne 0) { throw 'Incomplete or unstable snapshot; preserve for diagnosis' }
Get-FileHash -LiteralPath $Eligible, $RawR53 -Algorithm SHA256
```

`normalized-statuses.tsv` must contain exactly `test_ID<TAB>STATUS`, no header,
one row per original eligible ID. Derive it only after inspecting the actual raw
format; retain and hash raw r53 and every earlier run/retry separately. The
importer rejects changed files, duplicate IDs, missing `.pl` oracles/scripts and
any denominator other than 1112. Its flat snapshot plus logical-path inventory is
for stable capture, not an executable replacement suite. Suite revision/dirty
state, original log archives, flags, variants and test-specific replay recipes
must be supplied with the import. The current importer does not automatically
reconstruct them. The original pass identities cannot be inferred from 586.

Before executing a recovered test, construct an explicit recipe from its `.pl`
oracle and driver: expected compile failure versus positive simulation, exact
flags/top/defines/includes/timescale/state/seed, source and custom-main hashes,
fresh compile/link outputs, output/count oracle and runtime policy. Only then
adapt a private copy of the harness and invoke it serially in new directories.
Map original PASS to confirmed false pass only on a demonstrated violation with
matching identities and inputs. Keep unsupported, flaky, infrastructure and
unverified outcomes separate. This integration is blocked, not completed here.

## Additional bounded checks

From a Linux shell, with existing private source parent directories:

```bash
test -d "$PRIVATE_SOURCE" && test -d "$(dirname "$RAW")"
bash audit/m10-r53/instrument-linux.sh "$PRIVATE_SOURCE" "$RAW"
test -f "$PRIVATE_SOURCE/build-instrumented/bin/velosim_cc"
bash audit/m10-r53/fuzz-linux.sh "$PRIVATE_SOURCE/build-instrumented/bin/velosim_cc" "$NEW_NATIVE_FUZZ_ROOT"
```

The first command instruments the compiler/frontend with ASan, UBSan and LLVM
source coverage. It runs only `compiler_codegen`; it does not instrument generated
simulators. To instrument the latter, pass the audit's `sanitized-cxx.sh` as the
runner C++ compiler (executable on Linux), with a fresh output root. The wrapper
hash and its fixed Clang invocation identify this separate scope.

The AFL++ command is a 60-second, seed-530053, single-worker **blind** smoke run
(`-n`), without a RAM cap (`-m none`), two-second input timeout and three private
seeds. It covers parser/elaborator/codegen crashes and hangs, not simulation
semantics or coverage-guided exploration. Preserve findings and replay them
before assigning root cause. No long campaign or global safety claim follows.

For mutation testing, copy `tool/` and `tests/` into a new artifact-side snapshot,
then run from its tests directory:

```powershell
if (-not (Test-Path -LiteralPath $SnapshotTests -PathType Container)) { throw 'Snapshot missing' }
if (-not (Test-Path -LiteralPath (Split-Path -Parent $MutationOutput) -PathType Container)) { throw 'Output parent missing' }
Set-Location -LiteralPath $SnapshotTests
dotnet stryker --config-file stryker-config.json --output $MutationOutput --skip-version-check
```

Stryker scope is `Checker.cs`, concurrency one; importer/process orchestration is
not mutation-qualified. FsCheck uses fixed replay seed 530053 and 1000 generated
strings with shrinking. Keep TRX, coverage, mutation JSON and raw fuzz statistics
on the artifact volume. Requirements use real `.sdoc`; validate using a private
StrictDoc installation, for example `strictdoc export requirements.sdoc --output-dir NEW-doc-output`.

`bootstrap-docs-linux.sh NEW-venv EXISTING-raw-root` installs the pinned optional
documentation tools in `docs-requirements.txt`; `validate-docs-linux.sh PRIVATE-venv
NEW-doc-output` runs real StrictDoc export and Sphinx with warnings as errors.
Python is used only by those required third-party documentation tools and the
Sphinx configuration. Sphinx 9.1.0 is compatible with this machine's Python 3.12
and StrictDoc's Docutils requirement; the initial Sphinx 8.2.3 combination was
rejected by pip's dependency resolver. No package constraints were bypassed.

`reference-linux.sh NEW-private-root` performs external four-state observations
with Icarus and the signed struct-member reference with the installed packaged
Verilator. Exact package versions, tool hashes, compile commands and outputs are
retained. Reference output includes simulator-specific finish notices; compare
the documented semantic values without treating those notices as HDL errors.

`native-helper-linux.sh NEW-native-root` attempts a .NET 10 Native AOT build in
an isolated source snapshot, retaining warnings-as-errors and the actual publish
log. Reflection-based JSON serialization must be qualified for AOT before using
such a binary; a failed publish is a compatibility limitation, not a native build.

Primary reuse references: [.NET ProcessStartInfo.ArgumentList](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.processstartinfo.argumentlist),
[StrictDoc](https://github.com/strictdoc-project/strictdoc),
[Stryker.NET](https://stryker-mutator.io/docs/stryker-net/introduction/),
[AFL++](https://github.com/AFLplusplus/AFLplusplus),
[FsCheck](https://fscheck.github.io/FsCheck/).

## Execution record

The final Windows quick-start invocation used `-ExistingPrivateBuild` and
`-SupplementalOnly` as shown above. It ran 40 tool tests and 11 supplemental
designs. The previously built compiler used the two build scripts above.
The reviewed 29-design batch and the three-model sanitizer repeat were also
rechecked with the final managed checker. The 76 records in
`evidence/results.jsonl` retain earlier attempts and repeats. Use the
`reviewed` and `supplemental` batches for the 40 distinct probe IDs.

Other executed commands are shown below with private paths represented by
variables. Each output directory was new for its respective run.

```bash
test -d "$AUDIT" && test -d "$PRIVATE_SOURCE" && test -d "$RAW"
bash "$AUDIT/reference-linux.sh" "$NEW_REFERENCE_ROOT"
dotnet "$TOOL_DLL" run "$AUDIT/probes/manifest.json" "$PRIVATE_SOURCE/build/bin/velosim_cc" "$AUDIT/sanitized-cxx.sh" "$NEW_SAN_ROOT" 0 3
dotnet "$TOOL_DLL" check "$NEW_SAN_ROOT/selected.json" "$NEW_SAN_ROOT/results.jsonl" "$NEW_SAN_ROOT"
cmake --build "$PRIVATE_SOURCE/build" --target vfe_cpp_tests --parallel 1
bash "$AUDIT/native-helper-linux.sh" "$NEW_AOT_ROOT"
bash "$AUDIT/validate-docs-linux.sh" "$DOCS_ENV" "$NEW_DOCS_ROOT"
```

The explicit frontend test target failed compilation. Native AOT restore failed
with NU1903 under the configured warning policy. The executable evidence uses
managed .NET 10. The final checker mutation campaign used the Stryker command
above and killed 28 of 30 eligible mutants. The blind AFL campaign used AFL's
internal deadline and needed manual cleanup. The delivered wrapper adds a GNU
timeout around that invocation. Its shell syntax was checked; a second campaign
using the added outer deadline was not run.
