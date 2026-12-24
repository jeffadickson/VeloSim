using System.Diagnostics;
using System.Globalization;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace VeloSim;

/// <summary>Stryker.NET-modeled RTL mutation operator categories.</summary>
public enum RtlMutatorKind
{
    Arithmetic,
    Equality,
    Comparison,
    Logical,
    Bitwise,
    Unary,
    BooleanCondition,
    Constant,
    Statement
}

/// <summary>Stryker.NET-compatible mutant lifecycle statuses.</summary>
public enum RtlMutantStatus
{
    Pending,
    Killed,
    Survived,
    Timeout,
    CompileError,
    Ignored,
    NoCoverage
}

/// <summary>Stryker.NET-compatible mutation score thresholds (High / Low / Break).</summary>
public sealed record RtlMutationThresholds(int High = 80, int Low = 60, int Break = 0)
{
    public void Validate()
    {
        if (High is < 0 or > 100) throw new ArgumentOutOfRangeException(nameof(High), "Threshold High must be 0..100.");
        if (Low is < 0 or > 100) throw new ArgumentOutOfRangeException(nameof(Low), "Threshold Low must be 0..100.");
        if (Break is < 0 or > 100) throw new ArgumentOutOfRangeException(nameof(Break), "Threshold Break must be 0..100.");
        if (Low > High) throw new ArgumentException("Threshold Low cannot exceed Threshold High.");
    }
}

/// <summary>Stryker.NET-modeled configuration for RTL mutation testing campaigns.</summary>
public sealed record RtlMutationConfig
{
    public RtlMutationThresholds Thresholds { get; init; } = new();
    public IReadOnlySet<RtlMutatorKind> ExcludedMutators { get; init; } = new HashSet<RtlMutatorKind>();
    public IReadOnlyList<string> IgnorePaths { get; init; } = [];
    public int TimeoutMs { get; init; } = 5000;
    public int Concurrency { get; init; } = 0;
    public bool UseSchemata { get; init; } = true;
    public int SimdLanes { get; init; } = 8;
    public RtlTargetLanguage Target { get; init; } = RtlTargetLanguage.Cpp;
    public RtlStateMode StateMode { get; init; } = RtlStateMode.FourState;
    public int MaxMutants { get; init; } = 0;
    public string SelectorSignalName { get; init; } = "vs_mutant_id";
}

/// <summary>Single discovered or evaluated RTL mutant.</summary>
public sealed record RtlMutant(
    int Id,
    RtlMutatorKind Mutator,
    string Location,
    string Original,
    string Replacement,
    string Description,
    RtlMutantStatus Status = RtlMutantStatus.Pending,
    string? StatusReason = null,
    long DurationMs = 0)
{
    public string MutatorName => Mutator.ToString();
}

/// <summary>Single cycle of input port assignments for schemata mutation evaluation.</summary>
public sealed record RtlStimulusCycle(IReadOnlyDictionary<string, ulong> Inputs);

/// <summary>Stryker.NET-modeled mutation testing report with JSON schema v1 and console formatting.</summary>
public sealed record RtlMutationReport(
    string DesignName,
    RtlMutationThresholds Thresholds,
    IReadOnlyList<RtlMutant> Mutants,
    long TotalDurationMs,
    bool UsedSchemata,
    int SimdLanes,
    RtlTargetLanguage Target)
{
    public int KilledCount => Mutants.Count(m => m.Status == RtlMutantStatus.Killed);
    public int SurvivedCount => Mutants.Count(m => m.Status == RtlMutantStatus.Survived);
    public int TimeoutCount => Mutants.Count(m => m.Status == RtlMutantStatus.Timeout);
    public int CompileErrorCount => Mutants.Count(m => m.Status == RtlMutantStatus.CompileError);
    public int IgnoredCount => Mutants.Count(m => m.Status == RtlMutantStatus.Ignored);
    public int NoCoverageCount => Mutants.Count(m => m.Status == RtlMutantStatus.NoCoverage);
    public int TotalDetected => KilledCount + TimeoutCount;
    public int TotalUndetected => SurvivedCount + NoCoverageCount;
    public int TotalValid => TotalDetected + TotalUndetected;
    public double MutationScore => TotalValid == 0 ? 100.0 : 100.0 * TotalDetected / TotalValid;
    public bool PassedBreakThreshold => MutationScore >= Thresholds.Break;
    public string ThresholdBand =>
        MutationScore >= Thresholds.High ? "High"
        : MutationScore >= Thresholds.Low ? "Low"
        : "Break";

    /// <summary>Serializes the report in Stryker Mutation Testing Elements JSON schema v1.</summary>
    public string ToStrykerJson()
    {
        using var stream = new MemoryStream();
        using (var w = new Utf8JsonWriter(stream, new JsonWriterOptions { Indented = true }))
        {
            w.WriteStartObject();
            w.WriteString("schemaVersion", "1");
            w.WriteStartObject("thresholds");
            w.WriteNumber("high", Thresholds.High);
            w.WriteNumber("low", Thresholds.Low);
            w.WriteNumber("break", Thresholds.Break);
            w.WriteEndObject();
            w.WriteStartObject("metrics");
            w.WriteNumber("mutationScore", Math.Round(MutationScore, 2));
            w.WriteNumber("killed", KilledCount);
            w.WriteNumber("survived", SurvivedCount);
            w.WriteNumber("timeout", TimeoutCount);
            w.WriteNumber("compileErrors", CompileErrorCount);
            w.WriteNumber("ignored", IgnoredCount);
            w.WriteNumber("noCoverage", NoCoverageCount);
            w.WriteNumber("totalValid", TotalValid);
            w.WriteBoolean("passedBreakThreshold", PassedBreakThreshold);
            w.WriteNumber("durationMs", TotalDurationMs);
            w.WriteBoolean("usedSchemata", UsedSchemata);
            w.WriteNumber("simdLanes", SimdLanes);
            w.WriteString("target", Target.ToString().ToLowerInvariant());
            w.WriteEndObject();
            w.WriteStartObject("files");
            w.WriteStartObject(DesignName);
            w.WriteString("language", "systemverilog-rtl-ir");
            w.WriteStartArray("mutants");
            foreach (var m in Mutants)
            {
                w.WriteStartObject();
                w.WriteString("id", m.Id.ToString(CultureInfo.InvariantCulture));
                w.WriteString("mutatorName", m.MutatorName);
                w.WriteString("replacement", m.Replacement);
                w.WriteString("original", m.Original);
                w.WriteString("description", m.Description);
                w.WriteString("locationPath", m.Location);
                w.WriteString("status", m.Status.ToString());
                if (m.StatusReason is not null) w.WriteString("statusReason", m.StatusReason);
                w.WriteNumber("duration", m.DurationMs);
                w.WriteEndObject();
            }
            w.WriteEndArray();
            w.WriteEndObject();
            w.WriteEndObject();
            w.WriteEndObject();
        }
        return Encoding.UTF8.GetString(stream.ToArray());
    }

    /// <summary>Formats a Stryker.NET-style console summary with survived mutant details.</summary>
    public string FormatConsoleSummary()
    {
        var sb = new StringBuilder();
        sb.AppendLine($"VeloSim RTL Mutation Report ({DesignName})");
        sb.AppendLine($"  Mode: {(UsedSchemata ? "Mutant Schemata (single compilation)" : "Standalone")} | Target: {Target} | SIMD Lanes: {SimdLanes} | Duration: {TotalDurationMs} ms");
        sb.AppendLine($"  Killed: {KilledCount} | Survived: {SurvivedCount} | Timeout: {TimeoutCount} | CompileError: {CompileErrorCount} | Ignored: {IgnoredCount} | NoCoverage: {NoCoverageCount}");
        sb.AppendLine(string.Create(CultureInfo.InvariantCulture,
            $"  Mutation Score: {MutationScore:F2}% ({TotalDetected}/{TotalValid}) [Band: {ThresholdBand}, High>={Thresholds.High}%, Low>={Thresholds.Low}%, Break>={Thresholds.Break}%]"));
        sb.AppendLine($"  Threshold Gate: {(PassedBreakThreshold ? "PASS" : "FAIL")}");
        var survived = Mutants.Where(m => m.Status == RtlMutantStatus.Survived).ToList();
        if (survived.Count > 0)
        {
            sb.AppendLine("  Survived Mutants:");
            foreach (var m in survived)
                sb.AppendLine($"    [#{m.Id}] {m.MutatorName} @ {m.Location}: {m.Original} -> {m.Replacement}");
        }
        return sb.ToString();
    }
}

/// <summary>
/// Stryker.NET-modeled RTL mutation testing engine supporting mutant discovery, standalone mutant IR generation,
/// single-compilation Mutant Schemata IR, lockstep N-lane SIMD parallel mutant evaluation, and custom evaluators.
/// </summary>
public static class RtlMutationEngine
{
    private static readonly IReadOnlyDictionary<string, (RtlMutatorKind Kind, string[] Replacements)> BinaryOpMutations =
        new Dictionary<string, (RtlMutatorKind, string[])>(StringComparer.Ordinal)
        {
            ["add"] = (RtlMutatorKind.Arithmetic, ["sub"]),
            ["sub"] = (RtlMutatorKind.Arithmetic, ["add"]),
            ["mul"] = (RtlMutatorKind.Arithmetic, ["add"]),
            ["div"] = (RtlMutatorKind.Arithmetic, ["mul"]),
            ["mod"] = (RtlMutatorKind.Arithmetic, ["div"]),
            ["eq"] = (RtlMutatorKind.Equality, ["neq"]),
            ["neq"] = (RtlMutatorKind.Equality, ["eq"]),
            ["caseeq"] = (RtlMutatorKind.Equality, ["caseneq"]),
            ["caseneq"] = (RtlMutatorKind.Equality, ["caseeq"]),
            ["wildeq"] = (RtlMutatorKind.Equality, ["wildneq"]),
            ["wildneq"] = (RtlMutatorKind.Equality, ["wildeq"]),
            ["lt"] = (RtlMutatorKind.Comparison, ["le", "gt"]),
            ["le"] = (RtlMutatorKind.Comparison, ["lt", "ge"]),
            ["gt"] = (RtlMutatorKind.Comparison, ["ge", "lt"]),
            ["ge"] = (RtlMutatorKind.Comparison, ["gt", "le"]),
            ["and"] = (RtlMutatorKind.Logical, ["or"]),
            ["or"] = (RtlMutatorKind.Logical, ["and"]),
            ["bitand"] = (RtlMutatorKind.Bitwise, ["bitor", "bitxor"]),
            ["bitor"] = (RtlMutatorKind.Bitwise, ["bitand", "bitxor"]),
            ["bitxor"] = (RtlMutatorKind.Bitwise, ["bitand", "bitor"]),
            ["bitxnor"] = (RtlMutatorKind.Bitwise, ["bitxor"]),
            ["shl"] = (RtlMutatorKind.Bitwise, ["shr"]),
            ["shr"] = (RtlMutatorKind.Bitwise, ["shl"]),
            ["ashr"] = (RtlMutatorKind.Bitwise, ["shr"]),
        };

    private static readonly IReadOnlyDictionary<string, (RtlMutatorKind Kind, string[] Replacements)> UnaryOpMutations =
        new Dictionary<string, (RtlMutatorKind, string[])>(StringComparer.Ordinal)
        {
            ["not"] = (RtlMutatorKind.Logical, ["identity"]),
            ["bitnot"] = (RtlMutatorKind.Unary, ["identity"]),
            ["neg"] = (RtlMutatorKind.Unary, ["identity"]),
            ["redand"] = (RtlMutatorKind.Unary, ["redor"]),
            ["redor"] = (RtlMutatorKind.Unary, ["redand"]),
            ["rednand"] = (RtlMutatorKind.Unary, ["rednor"]),
            ["rednor"] = (RtlMutatorKind.Unary, ["rednand"]),
            ["redxor"] = (RtlMutatorKind.Unary, ["redxnor"]),
            ["redxnor"] = (RtlMutatorKind.Unary, ["redxor"]),
        };

    private sealed record MutationPlan(
        RtlMutant Mutant,
        string TargetPath,
        string ActionKind,
        string Payload);

    /// <summary>Discovers all applicable RTL mutants in a velosim.rtl.v1 design.</summary>
    public static IReadOnlyList<RtlMutant> DiscoverMutants(string irJson, RtlMutationConfig? config = null)
    {
        config ??= new RtlMutationConfig();
        config.Thresholds.Validate();
        _ = RtlDesign.Parse(irJson);
        return DiscoverPlans(irJson, config).Select(p => p.Mutant).ToArray();
    }

    /// <summary>Applies a single mutant to the RTL IR and returns a validated standalone velosim.rtl.v1 JSON.</summary>
    public static string ApplyMutant(string irJson, RtlMutant mutant)
    {
        var plans = DiscoverPlans(irJson, new RtlMutationConfig());
        var plan = plans.FirstOrDefault(p => p.Mutant.Id == mutant.Id && p.Mutant.Location == mutant.Location && p.Mutant.Replacement == mutant.Replacement)
            ?? throw new ArgumentException($"Mutant #{mutant.Id} ({mutant.Location} -> {mutant.Replacement}) not found in design.");
        var root = JsonNode.Parse(irJson)?.AsObject() ?? throw new IrValidationException("Invalid RTL IR JSON.");
        ApplyStandaloneMutation(root, plan);
        string mutated = root.ToJsonString();
        _ = RtlDesign.Parse(mutated);
        return mutated;
    }

    /// <summary>
    /// Builds a Stryker.NET-style single-compilation Mutant Schemata IR with an injected 32-bit 2-state
    /// selector input port (<paramref name="selectorSignalName"/>). Setting selector == 0 executes the exact
    /// original design; setting selector == k activates only mutant #k.
    /// </summary>
    public static string BuildSchemataIr(string irJson, IReadOnlyList<RtlMutant> mutants, string selectorSignalName = "vs_mutant_id")
    {
        var root = JsonNode.Parse(irJson)?.AsObject() ?? throw new IrValidationException("Invalid RTL IR JSON.");
        var signals = root["signals"]?.AsArray() ?? throw new IrValidationException("Missing signals array.");
        if (signals.Any(s => s?["name"]?.GetValue<string>() == selectorSignalName))
            throw new IrValidationException($"Design already declares signal '{selectorSignalName}'.");

        signals.Add((JsonNode)new JsonObject
        {
            ["name"] = selectorSignalName,
            ["width"] = 32,
            ["direction"] = "input",
            ["two_state"] = true
        });

        var activeIds = mutants.Where(m => m.Status != RtlMutantStatus.Ignored).Select(m => m.Id).ToHashSet();
        var plans = DiscoverPlans(irJson, new RtlMutationConfig())
            .Where(p => activeIds.Contains(p.Mutant.Id))
            .ToList();

        var exprByPath = plans
            .Where(p => p.ActionKind is "op" or "unary_id" or "const" or "bool_cond")
            .GroupBy(p => p.TargetPath, StringComparer.Ordinal)
            .ToDictionary(g => g.Key, g => g.ToList(), StringComparer.Ordinal);

        var stmtRemoveByPath = plans
            .Where(p => p.ActionKind == "stmt_remove")
            .ToDictionary(p => p.TargetPath, p => p, StringComparer.Ordinal);

        if (root["continuous"] is JsonArray cont)
        {
            for (int i = 0; i < cont.Count; ++i)
            {
                if (cont[i] is JsonObject assign && assign["value"] is JsonNode val)
                    ReplaceChild(assign, "value", TransformExprSchemata(val, $"continuous[{i}].value", exprByPath, selectorSignalName));
            }
        }
        if (root["body"] is JsonNode body)
            ReplaceChild(root, "body", TransformStmtSchemata(body, "body", exprByPath, stmtRemoveByPath, selectorSignalName));
        if (root["initialization"] is JsonNode init && init is not null)
            ReplaceChild(root, "initialization", TransformStmtSchemata(init, "initialization", exprByPath, stmtRemoveByPath, selectorSignalName));

        string schemata = root.ToJsonString();
        _ = RtlDesign.Parse(schemata, RtlDesignLimits.Large);
        return schemata;
    }

    /// <summary>Parses a JSON array of stimulus cycles: [{"clk":0,"rst":1,...}, ...].</summary>
    public static IReadOnlyList<RtlStimulusCycle> ParseStimulusJson(string json)
    {
        using var doc = JsonDocument.Parse(json);
        if (doc.RootElement.ValueKind != JsonValueKind.Array)
            throw new ArgumentException("Stimulus JSON must be an array of cycle objects.");
        var result = new List<RtlStimulusCycle>();
        foreach (var el in doc.RootElement.EnumerateArray())
        {
            if (el.ValueKind != JsonValueKind.Object)
                throw new ArgumentException("Each stimulus cycle must be a JSON object mapping input port names to unsigned integers.");
            var map = new Dictionary<string, ulong>(StringComparer.Ordinal);
            foreach (var prop in el.EnumerateObject())
                map[prop.Name] = prop.Value.GetUInt64();
            result.Add(new RtlStimulusCycle(map));
        }
        return result;
    }

    /// <summary>
    /// Runs a Stryker.NET-style custom evaluation campaign where the caller supplies the test evaluator
    /// for each standalone mutant IR, with bounded concurrency and per-mutant timeouts.
    /// </summary>
    public static async Task<RtlMutationReport> RunCustomCampaignAsync(
        string irJson,
        string designName,
        Func<RtlMutant, string, CancellationToken, Task<(RtlMutantStatus Status, string? Reason)>> evaluator,
        RtlMutationConfig? config = null,
        CancellationToken token = default)
    {
        config ??= new RtlMutationConfig();
        config.Thresholds.Validate();
        var totalSw = Stopwatch.StartNew();
        var discovered = DiscoverMutants(irJson, config);
        var results = new RtlMutant[discovered.Count];
        int concurrency = config.Concurrency > 0 ? config.Concurrency : Math.Max(1, Environment.ProcessorCount);
        using var sem = new SemaphoreSlim(concurrency, concurrency);

        var tasks = new List<Task>(discovered.Count);
        for (int i = 0; i < discovered.Count; ++i)
        {
            int idx = i;
            var m = discovered[idx];
            if (m.Status == RtlMutantStatus.Ignored)
            {
                results[idx] = m;
                continue;
            }

            tasks.Add(Task.Run(async () =>
            {
                await sem.WaitAsync(token).ConfigureAwait(false);
                var sw = Stopwatch.StartNew();
                try
                {
                    string mutatedIr;
                    try
                    {
                        mutatedIr = ApplyMutant(irJson, m);
                    }
                    catch (Exception ex)
                    {
                        results[idx] = m with { Status = RtlMutantStatus.CompileError, StatusReason = ex.Message, DurationMs = sw.ElapsedMilliseconds };
                        return;
                    }

                    using var cts = CancellationTokenSource.CreateLinkedTokenSource(token);
                    if (config.TimeoutMs > 0) cts.CancelAfter(config.TimeoutMs);
                    try
                    {
                        var (status, reason) = await evaluator(m, mutatedIr, cts.Token).ConfigureAwait(false);
                        results[idx] = m with { Status = status, StatusReason = reason, DurationMs = sw.ElapsedMilliseconds };
                    }
                    catch (OperationCanceledException) when (!token.IsCancellationRequested)
                    {
                        results[idx] = m with { Status = RtlMutantStatus.Timeout, StatusReason = $"Exceeded {config.TimeoutMs} ms timeout.", DurationMs = sw.ElapsedMilliseconds };
                    }
                }
                finally
                {
                    sem.Release();
                }
            }, token));
        }

        await Task.WhenAll(tasks).ConfigureAwait(false);
        return new RtlMutationReport(designName, config.Thresholds, results, totalSw.ElapsedMilliseconds, false, 1, config.Target);
    }

    /// <summary>
    /// Runs a Stryker.NET-modeled single-compilation Mutant Schemata campaign over a stimulus sequence.
    /// When <c>config.SimdLanes</c> is 4 or 8, evaluates 3 or 7 mutants simultaneously in lockstep SIMD
    /// against golden lane 0 using O(1) output divergence masks.
    /// </summary>
    public static async Task<RtlMutationReport> RunSchemataCampaignAsync(
        string irJson,
        string top,
        IReadOnlyList<RtlStimulusCycle> stimulus,
        RtlMutationConfig? config = null,
        CancellationToken token = default)
    {
        config ??= new RtlMutationConfig();
        config.Thresholds.Validate();
        if (config.SimdLanes is not (1 or 4 or 8))
            throw new ArgumentOutOfRangeException(nameof(config), "SimdLanes must be 1, 4, or 8.");

        var totalSw = Stopwatch.StartNew();
        var design = RtlDesign.Parse(irJson);
        var discovered = DiscoverMutants(irJson, config);
        var active = discovered.Where(m => m.Status != RtlMutantStatus.Ignored).ToList();
        if (active.Count == 0)
            return new RtlMutationReport(top, config.Thresholds, discovered, totalSw.ElapsedMilliseconds, true, config.SimdLanes, config.Target);

        string schemataIr = BuildSchemataIr(irJson, active, config.SelectorSignalName);
        var outputPorts = design.Signals.Where(s => s.Direction == "output").Select(s => s.Name).ToArray();
        var inputPorts = design.Signals.Where(s => s.Direction == "input").Select(s => s.Name).ToArray();

        string workDir = Path.Combine(Path.GetTempPath(), $"velosim-mutate-{Guid.NewGuid():N}");
        string sdkDir = Path.Combine(workDir, "sdk");
        string irPath = Path.Combine(workDir, "schemata.rtl.json");
        Directory.CreateDirectory(sdkDir);
        try
        {
            await File.WriteAllTextAsync(irPath, schemataIr, token).ConfigureAwait(false);
            await RtlExternalSdk.ExportAsync(
                irPath, top, sdkDir, token,
                stateMode: config.StateMode,
                target: config.Target,
                limits: RtlDesignLimits.Large,
                lanes: config.SimdLanes).ConfigureAwait(false);

            var outcomes = config.Target switch
            {
                RtlTargetLanguage.Cpp => await RunCppSchemataRunnerAsync(sdkDir, top, inputPorts, outputPorts, stimulus, active, config, token).ConfigureAwait(false),
                RtlTargetLanguage.Rust => await RunRustSchemataRunnerAsync(sdkDir, top, inputPorts, outputPorts, stimulus, active, config, token).ConfigureAwait(false),
                RtlTargetLanguage.CSharp => await RunCSharpSchemataRunnerAsync(workDir, sdkDir, top, inputPorts, outputPorts, stimulus, active, config, token).ConfigureAwait(false),
                _ => throw new ArgumentOutOfRangeException(nameof(config), "Unsupported target.")
            };

            var finalMutants = discovered.Select(m =>
                outcomes.TryGetValue(m.Id, out var res)
                    ? m with { Status = res.Status, StatusReason = res.Reason, DurationMs = res.DurationMs }
                    : m).ToArray();

            return new RtlMutationReport(top, config.Thresholds, finalMutants, totalSw.ElapsedMilliseconds, true, config.SimdLanes, config.Target);
        }
        finally
        {
            try { if (Directory.Exists(workDir)) Directory.Delete(workDir, recursive: true); } catch { }
        }
    }

    private static async Task<Dictionary<int, (RtlMutantStatus Status, string? Reason, long DurationMs)>> RunCppSchemataRunnerAsync(
        string sdkDir, string top, string[] inputPorts, string[] outputPorts,
        IReadOnlyList<RtlStimulusCycle> stimulus, IReadOnlyList<RtlMutant> active,
        RtlMutationConfig config, CancellationToken token)
    {
        bool isSimd = config.SimdLanes > 1;
        bool twoState = config.StateMode == RtlStateMode.TwoState;
        string setSuffix = twoState ? "all" : "all_u64";
        string setLaneSuffix = twoState ? "" : "_u64";

        var sb = new StringBuilder();
        sb.AppendLine($"#include \"V{top}.h\"");
        sb.AppendLine("#include <chrono>");
        sb.AppendLine("#include <cstdint>");
        sb.AppendLine("#include <iostream>");
        sb.AppendLine("#include <vector>");
        sb.AppendLine("struct Cycle {");
        foreach (string inp in inputPorts) sb.AppendLine($"    uint64_t p_{inp};");
        sb.AppendLine("};");
        sb.AppendLine("static const Cycle kCycles[] = {");
        foreach (var cyc in stimulus)
        {
            sb.Append("    {");
            sb.AppendJoin(", ", inputPorts.Select(p => (cyc.Inputs.TryGetValue(p, out ulong v) ? v : 0UL) + "ULL"));
            sb.AppendLine("},");
        }
        sb.AppendLine("};");
        sb.AppendLine($"static constexpr size_t kNumCycles = {stimulus.Count};");
        sb.AppendLine("static const uint32_t kMutantIds[] = {" + string.Join(", ", active.Select(m => m.Id.ToString(CultureInfo.InvariantCulture))) + "};");
        sb.AppendLine($"static constexpr size_t kNumMutants = {active.Count};");
        sb.AppendLine("int main() {");
        if (isSimd)
        {
            int batchSize = config.SimdLanes - 1;
            sb.AppendLine($"    for (size_t base = 0; base < kNumMutants; base += {batchSize}) {{");
            sb.AppendLine("        auto t0 = std::chrono::steady_clock::now();");
            sb.AppendLine($"        V{top} dut;");
            sb.AppendLine($"        dut.set_{config.SelectorSignalName}_{setSuffix}(0ULL);");
            sb.AppendLine($"        size_t count = (base + {batchSize} <= kNumMutants) ? {batchSize} : (kNumMutants - base);");
            sb.AppendLine("        for (size_t l = 0; l < count; ++l)");
            sb.AppendLine($"            dut.set_{config.SelectorSignalName}{setLaneSuffix}(static_cast<int>(l + 1), kMutantIds[base + l]);");
            sb.AppendLine("        uint32_t killedMask = 0U;");
            sb.AppendLine("        uint32_t killCycle[8] = {0};");
            sb.AppendLine("        for (size_t c = 0; c < kNumCycles; ++c) {");
            foreach (string inp in inputPorts)
                sb.AppendLine($"            dut.set_{inp}_{setSuffix}(kCycles[c].p_{inp});");
            sb.AppendLine("            dut.eval();");
            sb.AppendLine("            uint32_t div = 0U;");
            foreach (string outp in outputPorts)
                sb.AppendLine($"            div |= dut.diverged_mask_{outp}(0);");
            sb.AppendLine("            uint32_t newly = div & ~killedMask;");
            sb.AppendLine("            if (newly) {");
            sb.AppendLine("                for (size_t l = 0; l < count; ++l)");
            sb.AppendLine("                    if (newly & (1U << (l + 1))) killCycle[l + 1] = static_cast<uint32_t>(c + 1);");
            sb.AppendLine("                killedMask |= newly;");
            sb.AppendLine("            }");
            sb.AppendLine("        }");
            sb.AppendLine("        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();");
            sb.AppendLine("        for (size_t l = 0; l < count; ++l) {");
            sb.AppendLine("            bool killed = (killedMask & (1U << (l + 1))) != 0U;");
            sb.AppendLine("            std::cout << kMutantIds[base + l] << ' ' << (killed ? \"K\" : \"S\") << ' ' << killCycle[l + 1] << ' ' << ms << '\\n';");
            sb.AppendLine("        }");
            sb.AppendLine("    }");
        }
        else
        {
            sb.AppendLine("    struct Out4 { uint64_t v, x, z; bool operator!=(const Out4& o) const { return v != o.v || x != o.x || z != o.z; } };");
            sb.AppendLine("    auto read4 = [](const vsrtl::W& w) -> Out4 { return {w.v.limb[0], w.x.limb[0], w.z.limb[0]}; };");
            sb.AppendLine("    std::vector<Out4> golden;");
            sb.AppendLine($"    golden.reserve(kNumCycles * {Math.Max(1, outputPorts.Length)});");
            sb.AppendLine($"    {{ V{top} g; g.{config.SelectorSignalName} = 0;");
            sb.AppendLine("       for (size_t c = 0; c < kNumCycles; ++c) {");
            foreach (string inp in inputPorts)
                sb.AppendLine($"           g.{inp} = kCycles[c].p_{inp};");
            sb.AppendLine("           g.eval();");
            foreach (string outp in outputPorts)
                sb.AppendLine($"           golden.push_back(read4(g.{outp}.value()));");
            sb.AppendLine("       } }");
            sb.AppendLine("    for (size_t m = 0; m < kNumMutants; ++m) {");
            sb.AppendLine("        auto t0 = std::chrono::steady_clock::now();");
            sb.AppendLine($"        V{top} dut; dut.{config.SelectorSignalName} = kMutantIds[m];");
            sb.AppendLine("        uint32_t killCyc = 0;");
            sb.AppendLine("        size_t gi = 0;");
            sb.AppendLine("        for (size_t c = 0; c < kNumCycles; ++c) {");
            foreach (string inp in inputPorts)
                sb.AppendLine($"            dut.{inp} = kCycles[c].p_{inp};");
            sb.AppendLine("            dut.eval();");
            foreach (string outp in outputPorts)
                sb.AppendLine($"            if (read4(dut.{outp}.value()) != golden[gi++]) {{ killCyc = static_cast<uint32_t>(c + 1); break; }}");
            sb.AppendLine("        }");
            sb.AppendLine("        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();");
            sb.AppendLine("        std::cout << kMutantIds[m] << ' ' << (killCyc ? \"K\" : \"S\") << ' ' << killCyc << ' ' << ms << '\\n';");
            sb.AppendLine("    }");
        }
        sb.AppendLine("    return 0;");
        sb.AppendLine("}");

        string driverPath = Path.Combine(sdkDir, "mutate_driver.cpp");
        string exePath = Path.Combine(sdkDir, "mutate_driver");
        await File.WriteAllTextAsync(driverPath, sb.ToString(), token).ConfigureAwait(false);
        string vpiSrc = isSimd ? "" : $" \"{Path.Combine(sdkDir, "vpi.cpp")}\"";
        await RunProcessAsync("g++", $"-std=c++20 -O2 -I\"{sdkDir}\" \"{driverPath}\"{vpiSrc} -o \"{exePath}\"", sdkDir, token).ConfigureAwait(false);
        string stdout = await RunProcessAsync(exePath, "", sdkDir, token).ConfigureAwait(false);
        return ParseRunnerOutput(stdout);
    }

    private static async Task<Dictionary<int, (RtlMutantStatus Status, string? Reason, long DurationMs)>> RunRustSchemataRunnerAsync(
        string sdkDir, string top, string[] inputPorts, string[] outputPorts,
        IReadOnlyList<RtlStimulusCycle> stimulus, IReadOnlyList<RtlMutant> active,
        RtlMutationConfig config, CancellationToken token)
    {
        bool isSimd = config.SimdLanes > 1;
        bool twoState = config.StateMode == RtlStateMode.TwoState;
        string crateName = $"velosim_{top}";
        string setSuffix = twoState ? "all" : "all_u64";
        string setLaneSuffix = twoState ? "" : "_u64";

        var sb = new StringBuilder();
        sb.AppendLine($"use {crateName}::V{top};");
        sb.AppendLine("use std::time::Instant;");
        sb.AppendLine("fn main() {");
        sb.AppendLine($"    let cycles: &[[u64; {inputPorts.Length}]] = &[");
        foreach (var cyc in stimulus)
        {
            sb.Append("        [");
            sb.AppendJoin(", ", inputPorts.Select(p => (cyc.Inputs.TryGetValue(p, out ulong v) ? v : 0UL) + "u64"));
            sb.AppendLine("],");
        }
        sb.AppendLine("    ];");
        sb.AppendLine("    let mutant_ids: &[u64] = &[" + string.Join(", ", active.Select(m => m.Id.ToString(CultureInfo.InvariantCulture) + "u64")) + "];");
        if (isSimd)
        {
            int batchSize = config.SimdLanes - 1;
            sb.AppendLine($"    for chunk in mutant_ids.chunks({batchSize}) {{");
            sb.AppendLine("        let t0 = Instant::now();");
            sb.AppendLine($"        let mut dut = V{top}::new();");
            sb.AppendLine($"        dut.set_{config.SelectorSignalName}_{setSuffix}(0);");
            sb.AppendLine("        for (l, &mid) in chunk.iter().enumerate() {");
            sb.AppendLine($"            dut.set_{config.SelectorSignalName}{setLaneSuffix}(l + 1, mid);");
            sb.AppendLine("        }");
            sb.AppendLine("        let mut killed_mask: u32 = 0;");
            sb.AppendLine("        let mut kill_cycle = [0u32; 8];");
            sb.AppendLine("        for (c, cyc) in cycles.iter().enumerate() {");
            for (int i = 0; i < inputPorts.Length; ++i)
                sb.AppendLine($"            dut.set_{inputPorts[i]}_{setSuffix}(cyc[{i}]);");
            sb.AppendLine("            dut.eval();");
            sb.AppendLine("            let mut div: u32 = 0;");
            foreach (string outp in outputPorts)
                sb.AppendLine($"            div |= dut.diverged_mask_{outp}(0);");
            sb.AppendLine("            let newly = div & !killed_mask;");
            sb.AppendLine("            if newly != 0 {");
            sb.AppendLine("                for l in 0..chunk.len() {");
            sb.AppendLine("                    if (newly & (1u32 << (l + 1))) != 0 { kill_cycle[l + 1] = (c + 1) as u32; }");
            sb.AppendLine("                }");
            sb.AppendLine("                killed_mask |= newly;");
            sb.AppendLine("            }");
            sb.AppendLine("        }");
            sb.AppendLine("        let ms = t0.elapsed().as_millis();");
            sb.AppendLine("        for (l, &mid) in chunk.iter().enumerate() {");
            sb.AppendLine("            let killed = (killed_mask & (1u32 << (l + 1))) != 0;");
            sb.AppendLine("            println!(\"{} {} {} {}\", mid, if killed { \"K\" } else { \"S\" }, kill_cycle[l + 1], ms);");
            sb.AppendLine("        }");
            sb.AppendLine("    }");
        }
        else
        {
            sb.AppendLine("    let mut golden: Vec<u64> = Vec::new();");
            sb.AppendLine($"    {{ let mut g = V{top}::new(); g.set_{config.SelectorSignalName}(0);");
            sb.AppendLine("       for cyc in cycles {");
            for (int i = 0; i < inputPorts.Length; ++i)
                sb.AppendLine($"           g.set_{inputPorts[i]}(cyc[{i}]);");
            sb.AppendLine("           g.eval();");
            foreach (string outp in outputPorts)
                sb.AppendLine($"           golden.push(g.{outp}());");
            sb.AppendLine("       } }");
            sb.AppendLine("    for &mid in mutant_ids {");
            sb.AppendLine("        let t0 = Instant::now();");
            sb.AppendLine($"        let mut dut = V{top}::new(); dut.set_{config.SelectorSignalName}(mid);");
            sb.AppendLine("        let mut kill_cyc: u32 = 0;");
            sb.AppendLine("        let mut gi: usize = 0;");
            sb.AppendLine("        for (c, cyc) in cycles.iter().enumerate() {");
            for (int i = 0; i < inputPorts.Length; ++i)
                sb.AppendLine($"            dut.set_{inputPorts[i]}(cyc[{i}]);");
            sb.AppendLine("            dut.eval();");
            foreach (string outp in outputPorts)
                sb.AppendLine($"            if dut.{outp}() != golden[gi] {{ kill_cyc = (c + 1) as u32; break; }} gi += 1;");
            sb.AppendLine("        }");
            sb.AppendLine("        let ms = t0.elapsed().as_millis();");
            sb.AppendLine("        println!(\"{} {} {} {}\", mid, if kill_cyc != 0 { \"K\" } else { \"S\" }, kill_cyc, ms);");
            sb.AppendLine("    }");
        }
        sb.AppendLine("}");

        string binDir = Path.Combine(sdkDir, "src", "bin");
        Directory.CreateDirectory(binDir);
        await File.WriteAllTextAsync(Path.Combine(binDir, "mutate_driver.rs"), sb.ToString(), token).ConfigureAwait(false);
        string stdout = await RunProcessAsync("cargo", "run --quiet --release --bin mutate_driver", sdkDir, token).ConfigureAwait(false);
        return ParseRunnerOutput(stdout);
    }

    private static async Task<Dictionary<int, (RtlMutantStatus Status, string? Reason, long DurationMs)>> RunCSharpSchemataRunnerAsync(
        string workDir, string sdkDir, string top, string[] inputPorts, string[] outputPorts,
        IReadOnlyList<RtlStimulusCycle> stimulus, IReadOnlyList<RtlMutant> active,
        RtlMutationConfig config, CancellationToken token)
    {
        bool isSimd = config.SimdLanes > 1;
        string appDir = Path.Combine(workDir, "app");
        Directory.CreateDirectory(appDir);
        string csproj = $$"""
            <Project Sdk="Microsoft.NET.Sdk">
              <PropertyGroup>
                <OutputType>Exe</OutputType>
                <TargetFramework>net11.0</TargetFramework>
                <LangVersion>15.0</LangVersion>
                <Nullable>enable</Nullable>
                <ImplicitUsings>enable</ImplicitUsings>
                <TreatWarningsAsErrors>true</TreatWarningsAsErrors>
              </PropertyGroup>
              <ItemGroup>
                <ProjectReference Include="{{Path.Combine(sdkDir, $"V{top}.csproj")}}" />
              </ItemGroup>
            </Project>
            """;
        await File.WriteAllTextAsync(Path.Combine(appDir, "app.csproj"), csproj, token).ConfigureAwait(false);

        var sb = new StringBuilder();
        sb.AppendLine("using System.Diagnostics;");
        sb.AppendLine("using VeloSim.Generated;");
        sb.AppendLine("ulong[][] cycles = [");
        foreach (var cyc in stimulus)
        {
            sb.Append("    [");
            sb.AppendJoin(", ", inputPorts.Select(p => (cyc.Inputs.TryGetValue(p, out ulong v) ? v : 0UL) + "UL"));
            sb.AppendLine("],");
        }
        sb.AppendLine("];");
        sb.AppendLine("ulong[] mutantIds = [" + string.Join(", ", active.Select(m => m.Id.ToString(CultureInfo.InvariantCulture) + "UL")) + "];");
        if (isSimd)
        {
            int batchSize = config.SimdLanes - 1;
            sb.AppendLine($"for (int b = 0; b < mutantIds.Length; b += {batchSize})");
            sb.AppendLine("{");
            sb.AppendLine("    var sw = Stopwatch.StartNew();");
            sb.AppendLine($"    var dut = new V{top}();");
            sb.AppendLine($"    dut.Set_{config.SelectorSignalName}_All(0UL);");
            sb.AppendLine($"    int count = Math.Min({batchSize}, mutantIds.Length - b);");
            sb.AppendLine("    for (int l = 0; l < count; ++l)");
            sb.AppendLine($"        dut.Set_{config.SelectorSignalName}(l + 1, mutantIds[b + l]);");
            sb.AppendLine("    uint killedMask = 0U;");
            sb.AppendLine("    int[] killCycle = new int[8];");
            sb.AppendLine("    for (int c = 0; c < cycles.Length; ++c)");
            sb.AppendLine("    {");
            for (int i = 0; i < inputPorts.Length; ++i)
                sb.AppendLine($"        dut.Set_{inputPorts[i]}_All(cycles[c][{i}]);");
            sb.AppendLine("        dut.Eval();");
            sb.AppendLine("        uint div = 0U;");
            foreach (string outp in outputPorts)
                sb.AppendLine($"        div |= dut.DivergedMask_{outp}(0);");
            sb.AppendLine("        uint newly = div & ~killedMask;");
            sb.AppendLine("        if (newly != 0U)");
            sb.AppendLine("        {");
            sb.AppendLine("            for (int l = 0; l < count; ++l)");
            sb.AppendLine("                if ((newly & (1U << (l + 1))) != 0U) killCycle[l + 1] = c + 1;");
            sb.AppendLine("            killedMask |= newly;");
            sb.AppendLine("        }");
            sb.AppendLine("    }");
            sb.AppendLine("    long ms = sw.ElapsedMilliseconds;");
            sb.AppendLine("    for (int l = 0; l < count; ++l)");
            sb.AppendLine("    {");
            sb.AppendLine("        bool killed = (killedMask & (1U << (l + 1))) != 0U;");
            sb.AppendLine("        Console.WriteLine($\"{mutantIds[b + l]} {(killed ? \"K\" : \"S\")} {killCycle[l + 1]} {ms}\");");
            sb.AppendLine("    }");
            sb.AppendLine("}");
        }
        else
        {
            sb.AppendLine($"var golden = new List<ulong>(cycles.Length * {Math.Max(1, outputPorts.Length)});");
            sb.AppendLine($"{{ var g = new V{top}(); g.{config.SelectorSignalName} = 0UL;");
            sb.AppendLine("  for (int c = 0; c < cycles.Length; ++c) {");
            for (int i = 0; i < inputPorts.Length; ++i)
                sb.AppendLine($"    g.{inputPorts[i]} = cycles[c][{i}];");
            sb.AppendLine("    g.Eval();");
            foreach (string outp in outputPorts)
                sb.AppendLine($"    golden.Add(g.{outp});");
            sb.AppendLine("  } }");
            sb.AppendLine("foreach (ulong mid in mutantIds)");
            sb.AppendLine("{");
            sb.AppendLine("    var sw = Stopwatch.StartNew();");
            sb.AppendLine($"    var dut = new V{top}(); dut.{config.SelectorSignalName} = mid;");
            sb.AppendLine("    int killCyc = 0, gi = 0;");
            sb.AppendLine("    for (int c = 0; c < cycles.Length; ++c)");
            sb.AppendLine("    {");
            for (int i = 0; i < inputPorts.Length; ++i)
                sb.AppendLine($"        dut.{inputPorts[i]} = cycles[c][{i}];");
            sb.AppendLine("        dut.Eval();");
            foreach (string outp in outputPorts)
                sb.AppendLine($"        if (dut.{outp} != golden[gi++]) {{ killCyc = c + 1; break; }}");
            sb.AppendLine("    }");
            sb.AppendLine("    Console.WriteLine($\"{mid} {(killCyc != 0 ? \"K\" : \"S\")} {killCyc} {sw.ElapsedMilliseconds}\");");
            sb.AppendLine("}");
        }

        await File.WriteAllTextAsync(Path.Combine(appDir, "Program.cs"), sb.ToString(), token).ConfigureAwait(false);
        string stdout = await RunProcessAsync("dotnet", "run -c Release --nologo", appDir, token).ConfigureAwait(false);
        return ParseRunnerOutput(stdout);
    }

    private static Dictionary<int, (RtlMutantStatus Status, string? Reason, long DurationMs)> ParseRunnerOutput(string stdout)
    {
        var map = new Dictionary<int, (RtlMutantStatus, string?, long)>();
        foreach (string rawLine in stdout.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries))
        {
            string[] parts = rawLine.Split(' ', StringSplitOptions.RemoveEmptyEntries);
            if (parts.Length < 4 || !int.TryParse(parts[0], CultureInfo.InvariantCulture, out int id)) continue;
            bool killed = parts[1] == "K";
            int killCyc = int.TryParse(parts[2], CultureInfo.InvariantCulture, out int kc) ? kc : 0;
            long ms = long.TryParse(parts[3], CultureInfo.InvariantCulture, out long d) ? d : 0;
            map[id] = killed
                ? (RtlMutantStatus.Killed, $"Output diverged from golden at cycle {killCyc}.", ms)
                : (RtlMutantStatus.Survived, "Outputs matched golden across all stimulus cycles.", ms);
        }
        return map;
    }

    private static async Task<string> RunProcessAsync(string fileName, string args, string cwd, CancellationToken token)
    {
        using var proc = new Process
        {
            StartInfo = new ProcessStartInfo
            {
                FileName = fileName,
                Arguments = args,
                WorkingDirectory = cwd,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                UseShellExecute = false
            }
        };
        proc.Start();
        var outTask = proc.StandardOutput.ReadToEndAsync(token);
        var errTask = proc.StandardError.ReadToEndAsync(token);
        await proc.WaitForExitAsync(token).ConfigureAwait(false);
        string stdout = await outTask.ConfigureAwait(false);
        string stderr = await errTask.ConfigureAwait(false);
        if (proc.ExitCode != 0)
            throw new InvalidOperationException($"{fileName} {args} exited with {proc.ExitCode}:\n{stdout}\n{stderr}");
        return stdout;
    }

    // ---- AST Discovery & Schemata IR Rewriting ----

    private static List<MutationPlan> DiscoverPlans(string irJson, RtlMutationConfig config)
    {
        var root = JsonNode.Parse(irJson)?.AsObject() ?? throw new IrValidationException("Invalid RTL IR JSON.");
        var plans = new List<MutationPlan>();
        int nextId = 1;

        void Add(RtlMutatorKind kind, string path, string original, string replacement, string actionKind, string payload)
        {
            if (config.MaxMutants > 0 && plans.Count >= config.MaxMutants) return;
            bool ignored = config.ExcludedMutators.Contains(kind) ||
                config.IgnorePaths.Any(p => path.Contains(p, StringComparison.Ordinal));
            var status = ignored ? RtlMutantStatus.Ignored : RtlMutantStatus.Pending;
            string? reason = ignored ? "Excluded by mutation configuration." : null;
            var mutant = new RtlMutant(nextId++, kind, path, original, replacement, $"{kind}: {original} -> {replacement} at {path}", status, reason);
            plans.Add(new MutationPlan(mutant, path, actionKind, payload));
        }

        void WalkExpr(JsonNode? node, string path, bool allowConst)
        {
            if (node is not JsonObject obj || obj["kind"]?.GetValue<string>() is not string kind) return;

            if (BinaryOpMutations.TryGetValue(kind, out var bin))
            {
                foreach (string repl in bin.Replacements)
                    Add(bin.Kind, path, kind, repl, "op", repl);
            }
            else if (UnaryOpMutations.TryGetValue(kind, out var un))
            {
                foreach (string repl in un.Replacements)
                    Add(un.Kind, path, kind, repl, repl == "identity" ? "unary_id" : "op", repl);
            }
            else if (kind == "const" && allowConst && obj["bits"]?.GetValue<string>() is string bits && bits.Length > 0 && bits.All(c => c is '0' or '1'))
            {
                bool allZero = bits.All(c => c == '0');
                string flipped = allZero
                    ? new string('0', bits.Length - 1) + "1"
                    : new string('0', bits.Length);
                Add(RtlMutatorKind.Constant, path, $"{bits.Length}'b{bits}", $"{bits.Length}'b{flipped}", "const", flipped);
            }

            if (obj["args"] is JsonArray args)
            {
                for (int i = 0; i < args.Count; ++i)
                    WalkExpr(args[i], $"{path}.args[{i}]", allowConst);
            }
            if (obj["value"] is JsonNode val) WalkExpr(val, $"{path}.value", allowConst);
            if (obj["index"] is JsonNode idx) WalkExpr(idx, $"{path}.index", false);
            if (obj["base"] is JsonNode bas) WalkExpr(bas, $"{path}.base", false);
        }

        void WalkStmt(JsonNode? node, string path, bool inBlock)
        {
            if (node is not JsonObject obj || obj["kind"]?.GetValue<string>() is not string kind) return;
            switch (kind)
            {
                case "process":
                case "repeat":
                case "runtime_repeat":
                case "while":
                case "do":
                    if (obj["condition"] is JsonNode wc)
                    {
                        Add(RtlMutatorKind.BooleanCondition, $"{path}.condition", "condition", "1'b0", "bool_cond", "0");
                        WalkExpr(wc, $"{path}.condition", true);
                    }
                    WalkStmt(obj["body"], $"{path}.body", false);
                    break;
                case "parallel":
                    if (obj["items"] is JsonArray pitems)
                        for (int i = 0; i < pitems.Count; ++i) WalkStmt(pitems[i], $"{path}.items[{i}]", false);
                    break;
                case "block":
                    if (obj["items"] is JsonArray bitems)
                        for (int i = 0; i < bitems.Count; ++i) WalkStmt(bitems[i], $"{path}.items[{i}]", true);
                    break;
                case "if":
                    if (obj["condition"] is JsonNode ic)
                    {
                        Add(RtlMutatorKind.BooleanCondition, $"{path}.condition", "if(cond)", "if(1'b1)", "bool_cond", "1");
                        Add(RtlMutatorKind.BooleanCondition, $"{path}.condition", "if(cond)", "if(1'b0)", "bool_cond", "0");
                        WalkExpr(ic, $"{path}.condition", true);
                    }
                    WalkStmt(obj["then"], $"{path}.then", false);
                    WalkStmt(obj["else"], $"{path}.else", false);
                    break;
                case "case":
                    WalkExpr(obj["value"], $"{path}.value", false);
                    if (obj["items"] is JsonArray citems)
                        for (int i = 0; i < citems.Count; ++i)
                            if (citems[i] is JsonObject ci) WalkStmt(ci["body"], $"{path}.items[{i}].body", false);
                    break;
                case "nba":
                case "blocking":
                    if (inBlock)
                    {
                        string tgt = obj["target"]?["name"]?.GetValue<string>() ?? "target";
                        Add(RtlMutatorKind.Statement, path, $"{kind}({tgt})", "noop", "stmt_remove", "");
                    }
                    WalkExpr(obj["value"], $"{path}.value", true);
                    break;
            }
        }

        if (root["continuous"] is JsonArray cont)
            for (int i = 0; i < cont.Count; ++i)
                if (cont[i] is JsonObject a) WalkExpr(a["value"], $"continuous[{i}].value", true);
        if (root["body"] is JsonNode body) WalkStmt(body, "body", false);
        if (root["initialization"] is JsonNode init && init is not null) WalkStmt(init, "initialization", false);

        return plans;
    }

    private static JsonNode Detach(JsonNode n) => n.Parent is not null ? n.DeepClone() : n;
    private static void ReplaceChild(JsonObject obj, string key, JsonNode? next)
    {
        if (next is not null && !ReferenceEquals(obj[key], next)) obj[key] = Detach(next);
    }
    private static void ReplaceElem(JsonArray arr, int idx, JsonNode? next)
    {
        if (next is not null && !ReferenceEquals(arr[idx], next)) arr[idx] = Detach(next);
    }

    private static void ApplyStandaloneMutation(JsonObject root, MutationPlan plan)
    {
        if (root["continuous"] is JsonArray cont)
            for (int i = 0; i < cont.Count; ++i)
                if (cont[i] is JsonObject a && a["value"] is JsonNode v)
                    ReplaceChild(a, "value", RewriteExprSingle(v, $"continuous[{i}].value", plan));
        if (root["body"] is JsonNode body)
            ReplaceChild(root, "body", RewriteStmtSingle(body, "body", plan));
        if (root["initialization"] is JsonNode init && init is not null)
            ReplaceChild(root, "initialization", RewriteStmtSingle(init, "initialization", plan));
    }

    private static JsonNode RewriteExprSingle(JsonNode node, string path, MutationPlan plan)
    {
        if (path == plan.TargetPath)
            return BuildMutatedExpr(node.DeepClone(), plan);
        if (node is JsonObject obj)
        {
            if (obj["args"] is JsonArray args)
                for (int i = 0; i < args.Count; ++i)
                    if (args[i] is JsonNode a) ReplaceElem(args, i, RewriteExprSingle(a, $"{path}.args[{i}]", plan));
            if (obj["value"] is JsonNode val) ReplaceChild(obj, "value", RewriteExprSingle(val, $"{path}.value", plan));
            if (obj["index"] is JsonNode idx) ReplaceChild(obj, "index", RewriteExprSingle(idx, $"{path}.index", plan));
            if (obj["base"] is JsonNode bas) ReplaceChild(obj, "base", RewriteExprSingle(bas, $"{path}.base", plan));
        }
        return node;
    }

    private static JsonNode RewriteStmtSingle(JsonNode node, string path, MutationPlan plan)
    {
        if (path == plan.TargetPath && plan.ActionKind == "stmt_remove")
            return new JsonObject { ["kind"] = "block", ["items"] = new JsonArray() };
        if (node is JsonObject obj && obj["kind"]?.GetValue<string>() is string kind)
        {
            switch (kind)
            {
                case "process":
                case "repeat":
                case "runtime_repeat":
                case "while":
                case "do":
                    if (obj["condition"] is JsonNode wc) ReplaceChild(obj, "condition", RewriteExprSingle(wc, $"{path}.condition", plan));
                    if (obj["body"] is JsonNode wb) ReplaceChild(obj, "body", RewriteStmtSingle(wb, $"{path}.body", plan));
                    break;
                case "parallel":
                case "block":
                    if (obj["items"] is JsonArray items)
                        for (int i = 0; i < items.Count; ++i)
                            if (items[i] is JsonNode it) ReplaceElem(items, i, RewriteStmtSingle(it, $"{path}.items[{i}]", plan));
                    break;
                case "if":
                    if (obj["condition"] is JsonNode ic) ReplaceChild(obj, "condition", RewriteExprSingle(ic, $"{path}.condition", plan));
                    if (obj["then"] is JsonNode th) ReplaceChild(obj, "then", RewriteStmtSingle(th, $"{path}.then", plan));
                    if (obj["else"] is JsonNode el) ReplaceChild(obj, "else", RewriteStmtSingle(el, $"{path}.else", plan));
                    break;
                case "case":
                    if (obj["value"] is JsonNode cv) ReplaceChild(obj, "value", RewriteExprSingle(cv, $"{path}.value", plan));
                    if (obj["items"] is JsonArray citems)
                        for (int i = 0; i < citems.Count; ++i)
                            if (citems[i] is JsonObject ci && ci["body"] is JsonNode cb)
                                ReplaceChild(ci, "body", RewriteStmtSingle(cb, $"{path}.items[{i}].body", plan));
                    break;
                case "nba":
                case "blocking":
                    if (obj["value"] is JsonNode av) ReplaceChild(obj, "value", RewriteExprSingle(av, $"{path}.value", plan));
                    break;
            }
        }
        return node;
    }

    private static JsonNode BuildMutatedExpr(JsonNode origClone, MutationPlan plan)
    {
        if (plan.ActionKind == "op" && origClone is JsonObject opObj)
        {
            opObj["kind"] = plan.Payload;
            return opObj;
        }
        if (plan.ActionKind == "unary_id" && origClone is JsonObject uObj && uObj["args"] is JsonArray uArgs && uArgs.Count == 1)
            return uArgs[0]!.DeepClone();
        if (plan.ActionKind == "const" && origClone is JsonObject cObj)
        {
            cObj["bits"] = plan.Payload;
            return cObj;
        }
        if (plan.ActionKind == "bool_cond")
            return new JsonObject { ["kind"] = "const", ["bits"] = plan.Payload };
        return origClone;
    }

    private static JsonNode TransformExprSchemata(
        JsonNode node, string path,
        Dictionary<string, List<MutationPlan>> exprByPath,
        string selector)
    {
        JsonNode originalUnmutated = node.DeepClone();
        if (node is JsonObject obj)
        {
            if (obj["args"] is JsonArray args)
                for (int i = 0; i < args.Count; ++i)
                    if (args[i] is JsonNode a) ReplaceElem(args, i, TransformExprSchemata(a, $"{path}.args[{i}]", exprByPath, selector));
            if (obj["value"] is JsonNode val) ReplaceChild(obj, "value", TransformExprSchemata(val, $"{path}.value", exprByPath, selector));
            if (obj["index"] is JsonNode idx) ReplaceChild(obj, "index", TransformExprSchemata(idx, $"{path}.index", exprByPath, selector));
            if (obj["base"] is JsonNode bas) ReplaceChild(obj, "base", TransformExprSchemata(bas, $"{path}.base", exprByPath, selector));
        }

        JsonNode current = node;
        if (exprByPath.TryGetValue(path, out var plans))
        {
            foreach (var plan in plans)
            {
                JsonNode mutated = BuildMutatedExpr(originalUnmutated.DeepClone(), plan);
                current = new JsonObject
                {
                    ["kind"] = "cond",
                    ["args"] = new JsonArray(
                        MakeSelectorCompare("eq", selector, plan.Mutant.Id),
                        mutated,
                        Detach(current))
                };
            }
        }
        return current;
    }

    private static JsonNode TransformStmtSchemata(
        JsonNode node, string path,
        Dictionary<string, List<MutationPlan>> exprByPath,
        Dictionary<string, MutationPlan> stmtRemoveByPath,
        string selector)
    {
        if (node is JsonObject obj && obj["kind"]?.GetValue<string>() is string kind)
        {
            switch (kind)
            {
                case "process":
                case "repeat":
                case "runtime_repeat":
                case "while":
                case "do":
                    if (obj["condition"] is JsonNode wc) ReplaceChild(obj, "condition", TransformExprSchemata(wc, $"{path}.condition", exprByPath, selector));
                    if (obj["body"] is JsonNode wb) ReplaceChild(obj, "body", TransformStmtSchemata(wb, $"{path}.body", exprByPath, stmtRemoveByPath, selector));
                    break;
                case "parallel":
                case "block":
                    if (obj["items"] is JsonArray items)
                        for (int i = 0; i < items.Count; ++i)
                            if (items[i] is JsonNode it) ReplaceElem(items, i, TransformStmtSchemata(it, $"{path}.items[{i}]", exprByPath, stmtRemoveByPath, selector));
                    break;
                case "if":
                    if (obj["condition"] is JsonNode ic) ReplaceChild(obj, "condition", TransformExprSchemata(ic, $"{path}.condition", exprByPath, selector));
                    if (obj["then"] is JsonNode th) ReplaceChild(obj, "then", TransformStmtSchemata(th, $"{path}.then", exprByPath, stmtRemoveByPath, selector));
                    if (obj["else"] is JsonNode el) ReplaceChild(obj, "else", TransformStmtSchemata(el, $"{path}.else", exprByPath, stmtRemoveByPath, selector));
                    break;
                case "case":
                    if (obj["value"] is JsonNode cv) ReplaceChild(obj, "value", TransformExprSchemata(cv, $"{path}.value", exprByPath, selector));
                    if (obj["items"] is JsonArray citems)
                        for (int i = 0; i < citems.Count; ++i)
                            if (citems[i] is JsonObject ci && ci["body"] is JsonNode cb)
                                ReplaceChild(ci, "body", TransformStmtSchemata(cb, $"{path}.items[{i}].body", exprByPath, stmtRemoveByPath, selector));
                    break;
                case "nba":
                case "blocking":
                    if (obj["value"] is JsonNode av) ReplaceChild(obj, "value", TransformExprSchemata(av, $"{path}.value", exprByPath, selector));
                    break;
            }
        }

        if (stmtRemoveByPath.TryGetValue(path, out var rem))
        {
            return new JsonObject
            {
                ["kind"] = "if",
                ["condition"] = MakeSelectorCompare("neq", selector, rem.Mutant.Id),
                ["then"] = Detach(node),
                ["else"] = new JsonObject { ["kind"] = "block", ["items"] = new JsonArray() }
            };
        }
        return node;
    }

    private static JsonObject MakeSelectorCompare(string op, string selector, int mutantId) => new()
    {
        ["kind"] = op,
        ["args"] = new JsonArray(
            new JsonObject { ["kind"] = "ref", ["name"] = selector },
            new JsonObject { ["kind"] = "const", ["bits"] = Convert.ToString(mutantId, 2).PadLeft(32, '0') })
    };
}
