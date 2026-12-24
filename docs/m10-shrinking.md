# Reducing a VeloSim failure

The offline command `qualification.shrink` minimizes a standalone annotated
SystemVerilog case against two distinct VeloSim builds. Keep the original
upstream suite immutable. Work on a local copy. Use a new output root
under an existing scratch directory. The simulator and the normal
regression runner do not call this command.

## What survives a reduction

The model must build successfully, exit 1 and report a single Verilog
`$stop` at the requested source line. The control must build the identical
source, exit 0 without errors and end with the specified witness line.
Both simulations require empty stderr. Put a unique witness **after**
the checked property, outside all removable regions. Avoid multiplexing
different assertions onto one source line. A matching failure signature
does not prove identical internal causation.

The reducer preserves physical source lines by blanking removed regions.
It checks both the input and final output twice on fresh builds and
uses each candidate once during search. A timeout, compilation error,
missing executable, wrong stop or missing witness cannot qualify.
The control is a second build. For the example it contains the real array
correction. This is differential testing, not independent IEEE validation.

## Marking a case

Use complete blocks with one marker per line. Reuse a name for linked
regions such as a class, its construction and its transactions. Regions
cannot nest. Decimal annotations have a name and an inclusive floor.
Use the same initial value and floor at every occurrence of a name.

```systemverilog
// vsim:begin background
repeat (/*vsim:transactions:1*/128) send_packet();
// vsim:end background
bit [/*vsim:msb:0*/63:0] data;
```

Mark only plain nonnegative decimal integer tokens. The annotation reader
is textual. It does not parse SystemVerilog. Keep syntax boundaries,
seeding, the failure predicate and the control witness protected. Use
linked groups for dependencies such as a queue and its constraints.
For a failing generated test, save its seed and transaction stream before
reduction. The CLI seed chooses search order, not the simulation stream.

The algorithm tries deleting all groups, then successively smaller chunks.
It searches for lower numeric values using a floor and bisection, then
revisits earlier choices after progress. Nonmonotone failures can have
smaller reproducers that the bounded search misses. A candidate budget
excludes the four mandatory replay observations. Each observation runs
the target first and only then the control if the target matches.
Build and simulation deadlines are 1200 and 120 seconds respectively.

## Running the example

From the VeloSim checkout use PowerShell with absolute executable paths
in VELOSIM_TARGET and VELOSIM_CONTROL, and an existing writable scratch
folder in CODEX_ARTIFACT_ROOT. The example requires the historical AO
compiler and a corrected compiler such as 080201d with frontend 3ec77bb.
A current compiler alone should fail the baseline check.

```powershell
$q = Join-Path $PWD 'tools/M10Qualification'
$dir = Join-Path $q 'tool'
$probes = Join-Path $q 'probes'
$tests = Join-Path $q 'shrink-tests'
foreach ($p in @($dir,$probes,$tests,$env:CODEX_ARTIFACT_ROOT)) {
    if (!$p -or !(Test-Path -LiteralPath $p -PathType Container)) { throw 'Missing directory' }
}
foreach ($p in @($env:VELOSIM_TARGET,$env:VELOSIM_CONTROL)) {
    if (!$p -or !(Test-Path -LiteralPath $p -PathType Leaf)) { throw 'Missing compiler' }
}
$out = Join-Path $env:CODEX_ARTIFACT_ROOT ("shrink-" + [guid]::NewGuid())
dotnet test $tests -c Release --collect:"XPlat Code Coverage"
if ($LASTEXITCODE) { throw 'Reducer tests failed' }
dotnet run --project $dir -c Release -- shrink (Join-Path $probes 'shrink-real.sv') $out $env:VELOSIM_TARGET $env:VELOSIM_CONTROL 2state 15 SUM_CHECKED 8 2238
if ($LASTEXITCODE) { throw 'No verified reproducer' }
```

The fixed contract is top t, timescale 1ns/1ns, --verilator-compat,
--binary and -O0. Choose 2state or 4state explicitly. Use only standalone
inputs without external files, environment-dependent state or side effects.
The chosen compiler must support the requested flags. Only two-state
execution has been exercised here. The raw evidence directory retains
every candidate and executable for inspection. Budget disk space accordingly.
A successful run publishes reduced.sv last. Read request.json, attempts.jsonl,
the phase logs and summary.json to audit accepted and rejected candidates.
An unchanged source is possible. Neither success nor shrinkage earns gate credit.

## Why use both libraries

[CsCheck 5.0.1](https://www.nuget.org/packages/CsCheck/5.0.1) uses
[randomized generation and shrinking](https://github.com/AnthonyLloyd/CsCheck).
[Hedgehog 2.0.4](https://www.nuget.org/packages/Hedgehog/2.0.4) supports
[generator-integrated shrinking](https://github.com/hedgehogqa/fsharp-hedgehog).
Both are Apache-2.0 test dependencies. They exercise the same reduction
properties through separate .NET generators. Neither is linked into the
simulator. Neither library reconstructs the generator for a saved SV file.
[C-Reduce](https://github.com/csmith-project/creduce) targets C/C++ and
would need an external interestingness test and SV-specific transformations.
We reuse the existing process and evidence utilities and implement the
small SV annotation and differential replay contract locally. Z3 is
unnecessary for deleting groups and replaying real builds. A future
typed generator and solver-backed legality check belong to RED-003.

## Constrained-random packet case

Use the same command with probes/shrink-packet.sv, a fresh output
directory, line 25 and witness PACKET_CHECKED. The object seed is
8137. A hard equality requires a magnitude of two. The removable
background group contains both a channel constraint and 16 randomized
transactions. The retained draw checks success and the actual magnitude
before the real-array sum check. A failed randomization or a different
magnitude stops on line 22 and cannot satisfy the oracle on line 25.

The original bug is in real array code generation. This example tests
reduction of a constrained stimulus around it. It does not assert that
a randomization solver was the cause of the historical failure.
