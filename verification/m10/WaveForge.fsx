// VSIM-M10-QUAL-137. Replay saved CsCheck inputs and verify through the
// public WaveForge CLI. No dependency on the viewer's internal classes.
open System
open System.Diagnostics
open System.IO
open System.Text.Json

let keys = File.ReadAllLines(Path.Combine(__SOURCE_DIRECTORY__, "waveforge-ids.txt"))
if keys.Length <> 128 then failwith "Incomplete checkpoint corpus"
let expected = keys |> Array.map (fun s -> Convert.ToUInt32(s, 16))

let writeBatch path =
    let parent = Path.GetDirectoryName(Path.GetFullPath(path:string))
    if not (Directory.Exists parent) || File.Exists path then failwith "Expected a fresh batch file in an existing directory"
    let lines =
        [| yield "`timescale 1ns/1ns"
           yield "module batch;"
           yield "`include \"velosim_waveforge.svh\""
           yield "initial begin $dumpfile(\"batch.vcd\"); $dumpvars(0,batch);"
           for value in expected do
               yield sprintf "#1 `WF_CHECKPOINT(65535,32'h%08x,\"checkpoint\");" value
           yield "#1 $finish;end endmodule" |]
    File.WriteAllLines(path,lines)

let readTags (cli:string) (capture:string) =
    if not (File.Exists cli && File.Exists capture) then failwith $"Missing {cli} or {capture}"
    let start = ProcessStartInfo(cli, UseShellExecute=false, RedirectStandardOutput=true)
    for arg in ["study";capture;"tags";"-";"-"] do start.ArgumentList.Add(arg)
    use child = Process.Start start
    let result = child.StandardOutput.ReadToEndAsync()
    if not (child.WaitForExit(120000)) then
        child.Kill(true)
        child.WaitForExit()
        failwith $"Timed out reading {capture}"
    if child.ExitCode <> 0 then failwith $"Could not decode {capture}"
    use doc = JsonDocument.Parse(result.Result)
    doc.RootElement.EnumerateArray() |> Seq.map (fun r -> r.Clone()) |> Array.ofSeq

let field (name:string) (row:JsonElement) = row.GetProperty(name)
let number name row = (field name row).GetInt64()
let tag row = field "tag" row
let outcome row = (field "outcome" (tag row)).GetString()

let verify cli two four icarus batch (verilator:string array) =
    let rows = readTags cli four
    let reference = readTags cli icarus
    let fast = readTags cli two
    if rows.Length <> 13 || reference.Length <> 13 || fast.Length <> 13 then failwith "Expected 13 example events"
    // Compare the structured payload, position and source location. Display
    // text and the ordering of independent VCD declarations may differ.
    let completion (row:JsonElement) =
        match row.TryGetProperty("lastTick") with
        | true, value -> Some(value.GetInt64())
        | _ -> None
    let same a b =
        number "tick" a = number "tick" b && number "line" a = number "line" b &&
        completion a = completion b && JsonElement.DeepEquals(tag a, tag b)
    for i = 0 to rows.Length - 1 do
        if not (same rows[i] reference[i]) then failwith $"Icarus disagreement at index {i}"
        if i = 7 || i = 9 then
            if outcome rows[i] <> "unknown" || outcome fast[i] <> "fail" ||
               number "tick" fast[i] <> number "tick" rows[i] then failwith $"Wrong mode at index {i}"
        elif not (same rows[i] fast[i]) then failwith $"Unexpected mode disagreement at index {i}"
    if outcome rows[5] <> "fail" || outcome rows[10] <> "pass" then failwith "Wrong verdict"
    if [for i in [2;3;11;12] -> number "durationTicks" (tag rows[i])] <> [14L;15L;14L;15L] then failwith "FIFO latency"
    if [for i in [6;8] -> number "hits" (tag rows[i])] <> [1L;2L] then failwith "Bin hits"
    // Compare *all* verdicts against the verified two-state capture. Older
    // Verilator versions add a TOP scope around the same instrumented module.
    for path in verilator do
        let decoded = readTags cli path
        if decoded.Length <> fast.Length then failwith $"Expected 13 Verilator events in {path}"
        for i = 0 to decoded.Length - 1 do
            let scope = (field "signal" decoded[i]).GetString()
            if (scope <> "transfer.wf_tag" && scope <> "TOP.transfer.wf_tag") || not (same fast[i] decoded[i]) then
                failwith $"Verilator disagreement at index {i} in {path}"
        printfn "Verified all seven macros across 13 Verilator events in %s" path
    let checkpoints = readTags cli batch
    if checkpoints.Length <> expected.Length then failwith "Missing checkpoint"
    for i = 0 to expected.Length - 1 do
        let row = checkpoints[i]
        if number "tick" row <> int64 (i+1) || number "line" row <> int64 (i+5) ||
           number "sourceId" (tag row) <> 65535L || number "checkpoint" (tag row) <> int64 expected[i] then
            failwith $"Wrong checkpoint at index {i}"
    printfn "Verified 13 events per mode, Icarus agreement and 128 checkpoints"

match fsi.CommandLineArgs |> Array.skip 1 with
| [|"generate";path|] -> writeBatch path
| args when args.Length >= 6 && args[0] = "verify" ->
    verify args[1] args[2] args[3] args[4] args[5] args[6..]
| _ -> failwith "Use generate new.sv or verify CLI two.vcd four.vcd icarus.vcd batch.vcd [verilator.vcd ...]"
