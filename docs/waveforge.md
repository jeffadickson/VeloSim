# WaveForge events in VeloSim

Use the [example](../examples/waveforge.sv) and [module-local include](../examples/velosim_waveforge.svh).
The original WaveForge `samples/wave_tags.svh` works too. Choose one header.
Include it once inside each instrumented module, assign a unique 16-bit
ID to each source file and compile with `-DWAVEFORGE_TAGS`. With the define
absent, the macros leave the caller's semicolon in place. Avoid side effects
in arguments because disabling the macros removes their evaluation.

## Run the example

From the VeloSim root on Linux, set `BUILD` to a configured native compiler
build directory. This uses a fresh working directory for each simulation.

```bash
set -eu
test -d examples && test -d verification/m10 && test -d "${BUILD:?}" || exit 1
cmake --build "$BUILD" -j 3 --target velosim_cc
cc="$(realpath "$BUILD/bin/velosim_cc")"
test -x "$cc"
test -d "${TMPDIR:-/tmp}"
run=$(mktemp -d)
test -d "$run"
for mode in two four; do
  opt=
  if [ "$mode" = four ]; then opt=--4state; fi
  "$cc" --binary --trace --top transfer -Iexamples -DWAVEFORGE_TAGS $opt \
    --Mdir "$run/$mode" examples/waveforge.sv
  (test -d "$run/$mode" && cd "$run/$mode" && ./Vtransfer)
done
echo "$run"
```

Open either `transfer.vcd` in WaveForge. Select all tagged signals or
`transfer.wf_tag`. Select source 37 to link the example's lines. For JSON
use the WaveForge CLI with `study transfer.vcd tags - -` from the capture
directory. The time unit of a duration is one VCD precision tick.

| Macro | Payload and expected result |
|---|---|
| `WF_NOTE(id, text)` | Timestamped comment. The example fills all 32 bytes at tick 2. |
| `WF_ASSERT(id, ok, text)` | Reduction OR of the expression. Zero fails, a known one passes, otherwise X or Z gives unknown in four-state mode. |
| `WF_BEGIN(id, key, text)` | Open a transaction under a 32-bit key. |
| `WF_END(id, key, text)` | Close the earliest open transaction for that scope, source and key. At ticks 17 and 20 key 19 completes in 14 and 15 ticks. |
| `WF_COVER(id, bin, text)` | A hit on a 32-bit bin. WaveForge counts bin 4 twice. |
| `WF_STATE(id, old, new, text)` | Two unsigned 16-bit state codes, old in the high half. The example transitions from 32769 to 3. |
| `WF_CHECKPOINT(id, key, text)` | A named point in time with a 32-bit identifier. It does not save or restore simulator state. |

`WF_ASSERT` records an observation. Use a SystemVerilog assertion or
`$fatal` separately to fail a simulation. The example's four verdicts are
fail, unknown, unknown and pass in four-state mode. In two-state mode the
middle two expressions collapse to zero and fail. There is no mode switch.
Bin hits describe instrumentation only. They confer no test qualification.

## Contract and limits

* One writer and at most one event **per scope per precision tick**.
  Sampling captures the final held value. Simultaneous writes to the same
  scope can overwrite each other. Separate producers into different scopes.
* Use source lines 1 through 65535, known IDs, keys and states, and 1 to 32
  printable ASCII bytes. Wider packed operands truncate to the formal width.
  Longer messages lose their leading bytes. Empty or nonprintable messages
  can make the reader reject the capture.
* The generated host supports `--binary --trace` and `--main --trace` with
  a literal `$dumpfile` before `$dumpvars()`, `$dumpvars(0, top)` or
  `$dumpvars(0, u)` for one instance `u` below the calling scope.
  The default name is `dump.vcd`. It writes VCD relative to the process
  working directory. Use a fresh directory to avoid overwriting a trace.
  A custom C++ host owns its trace handle and must call `dump` after eval.
  Selective depth, dump toggling and native FST output are outside this contract.
* Four-state timed startup supports positive literal delays at direct
  statement boundaries, blocking writes, uniform timescales and a single
  worker. Timed startup with edge processes, active VPI, nonblocking writes
  or nested suspension is outside this subset. The tested tasks use
  automatic storage and packed inputs. Two-state testing also includes
  a periodic clock and an edge-triggered bin hit.
* No compiler branch depends on an event name. The buses are ordinary
  SystemVerilog variables. The generated host samples after each deadline,
  including termination. `wf_tag` carries a 16-bit marker (5746 hex for
  notes or 5747 hex for structured events), source, line and ordinal.
  `wf_fields` carries an 8-bit kind, eight reserved zero bits, the repeated
  ordinal and 32 payload bits. `wf_text0` is the low word of the packed
  message. WaveForge performs transaction matching and counting. This
  reuses its [decoder](https://github.com/jeffadickson/WaveForge/blob/1fcf4e1c57cafd7afc12fce741ae4121cbe3f70a/src/Core/SimulatorTags.cs)
  without a simulator-side event database.

## Verification

Run `ctest --test-dir "$BUILD" -R '^compiler_waveforge$' --output-on-failure`
after the directory checks and build above. This test has no viewer dependency.
For an independent end-to-end comparison, continue the Linux session with
Icarus and the .NET SDK installed.

```bash
test -d "$run" && test -d examples && test -d verification/m10 || exit 1
iverilog -g2012 -DWAVEFORGE_TAGS -Iexamples -s transfer -o "$run/iv" examples/waveforge.sv
(cd "$run" && vvp ./iv)
dotnet fsi verification/m10/WaveForge.fsx generate "$run/batch.sv"
"$cc" --binary --trace --4state --top batch -Iexamples -DWAVEFORGE_TAGS \
  --Mdir "$run/prop" "$run/batch.sv"
(test -d "$run/prop" && cd "$run" && ./prop/Vbatch)
```

Set `WAVEFORGE_CLI` to the WaveForge executable. The decoder can run on
a separate machine with the same four files. For Windows set `WF_RUN`
to the copied capture directory, preserving the two mode subdirectories.
From this checkout run the following.

```powershell
$run = $env:WF_RUN
foreach ($folder in @('verification/m10', $run, "$run/two", "$run/four")) {
    if (-not (Test-Path -LiteralPath $folder -PathType Container)) { throw $folder }
}
dotnet fsi verification/m10/WaveForge.fsx verify $env:WAVEFORGE_CLI `
    "$run/two/transfer.vcd" "$run/four/transfer.vcd" "$run/transfer.vcd" "$run/batch.vcd"
if ($LASTEXITCODE) { throw 'WaveForge comparison failed' }
```

The archived IDs reproduce the actual CsCheck draw. Regenerating a sequence
in a separate process with the same seed differed at the second case.
For the original viewer contract, use `events.sv` and `wave_tags.svh`
from the linked revision, select `--top events_tb` and add the samples
directory to the include path. In a disposable copy of the viewer test
output replace only `events.vcd` with the generated `events.dump`. Then
run `dotnet vstest Tests.dll --Tests:StructuredTagTests.PairByKeyBeforeFiltering`
from that verified copy. See [measured results](../verification/m10/waveforge.json).

## Verify the same macros with Verilator

VSIM-M10-QUAL-138 uses the same transfer example without changing the
source. Verilator 5.050 and 5.020 require an explicit 32-bit payload for
the one-bit assertion reduction. The header pads it with 31 known zeros
and leaves the low bit four-state. Both versions ran with default diagnostics.
The measured two-state verdicts are fail, fail, fail, pass. The middle
two verdicts depend on the simulator's X/Z handling. The Verilator runs
do not demonstrate four-state uncertainty.

Continue in the Linux session above. Use a separate `run` directory
per version. The additional batch exercises high-bit checkpoint IDs.

```bash
set -eu
test -d "$run" && test -d examples && test -f "$run/batch.sv" || exit 1
test ! -e "$run/verilator"
mkdir "$run/verilator"
test -d "$run/verilator"
verilator --version
verilator --binary --trace --timing -j 2 --top-module transfer \
  --Mdir "$run/verilator/obj" -DWAVEFORGE_TAGS -Iexamples examples/waveforge.sv
verilator --binary --trace --timing -j 2 --top-module batch \
  --Mdir "$run/verilator/checkpoints" -DWAVEFORGE_TAGS -Iexamples "$run/batch.sv"
(test -d "$run/verilator/obj" && test -d "$run/verilator/checkpoints" &&
  cd "$run/verilator" && ./obj/Vtransfer && ./checkpoints/Vbatch)
```

Copy both VCDs under `verilator` with the preceding three simulator
captures. The optional trailing arguments to the verifier are Verilator
transfer captures. It accepts the older `TOP.transfer.wf_tag` scope and
checks the structured metadata, including the closing tick on each begin.

```powershell
$run = $env:WF_RUN
foreach ($folder in @('verification/m10', $run, "$run/two", "$run/four", "$run/verilator")) {
    if (-not (Test-Path -LiteralPath $folder -PathType Container)) { throw $folder }
}
dotnet fsi verification/m10/WaveForge.fsx verify $env:WAVEFORGE_CLI `
    "$run/two/transfer.vcd" "$run/four/transfer.vcd" "$run/transfer.vcd" `
    "$run/verilator/batch.vcd" "$run/verilator/transfer.vcd"
if ($LASTEXITCODE) { throw 'Verilator capture comparison failed' }
```

The [Verilator results](../verification/m10/waveforge-verilator.json)
also cover the unmodified WaveForge sample with its own header and
consumer test. Only 5.050 ran the 128-checkpoint batch.
