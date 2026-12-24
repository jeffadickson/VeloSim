namespace VeloSim;

public enum FrontendMode { Surelog, Vfe, Parallel }

public sealed partial class DesignPipeline(IProcessRunner? runner = null)
{
    private readonly bool customRunner = runner is not null;
    private readonly IProcessRunner runner = runner ?? new ProcessRunner();

    internal static bool IsBuiltinUhdmTool(string? tool) =>
        tool is not null && tool.Equals("builtin", StringComparison.OrdinalIgnoreCase);

    /// <summary>Parses a frontend selector (<c>surelog</c>, <c>vfe</c>, <c>parallel</c>/<c>dual</c>); null or empty uses VELOSIM_FRONTEND, defaulting to Surelog.</summary>
    public static FrontendMode ParseFrontendMode(string? value)
    {
        value = string.IsNullOrWhiteSpace(value) ? Environment.GetEnvironmentVariable("VELOSIM_FRONTEND") : value;
        if (string.IsNullOrWhiteSpace(value)) return FrontendMode.Surelog;
        return value.Trim().ToLowerInvariant() switch
        {
            "surelog" => FrontendMode.Surelog,
            "vfe" => FrontendMode.Vfe,
            "parallel" or "dual" => FrontendMode.Parallel,
            _ => throw new ArgumentException("Unknown frontend: " + value + " (expected surelog, vfe or parallel)."),
        };
    }

    public async Task<string> CompileAsync(IReadOnlyList<string> sources, string top, string outputDirectory, string? surelog = null, string? normalizer = null, int workers = 1, TimeSpan? timeout = null, CancellationToken cancellationToken = default, FrontendMode? frontend = null, string? vfe = null)
    {
        if (string.IsNullOrWhiteSpace(top)) throw new ArgumentException("Top name required.");
        var mode = frontend ?? ParseFrontendMode(null);
        var directory = Path.GetFullPath(outputDirectory); Directory.CreateDirectory(directory);
        var normalized = Path.Combine(directory, "normalized.json"); var ir = Path.Combine(directory, "design.ir.json");
        if (File.Exists(normalized) || File.Exists(ir)) throw new IOException("Pipeline output artifacts already exist.");
        string? envNormalizer = Environment.GetEnvironmentVariable("VELOSIM_UHDM_NORMALIZER");
        var normalizerPath = normalizer ?? envNormalizer ?? "velosim-uhdm-normalize";
        bool useBuiltin = IsBuiltinUhdmTool(normalizerPath)
            || (!customRunner && normalizer is null && envNormalizer is null && ArtifactMetadata.ResolveExecutable(normalizerPath, directory) is null);
        var normalizeTimeout = timeout ?? TimeSpan.FromMinutes(3);
        switch (mode)
        {
            case FrontendMode.Surelog:
            {
                var elaboration = await new SurelogFrontend(runner).ElaborateAsync(sources, Path.Combine(directory, "surelog"), top, surelog, workers, timeout: timeout, cancellationToken: cancellationToken).ConfigureAwait(false);
                var json = await NormalizeAsync(elaboration.UhdmPath, normalized, top, normalizerPath, useBuiltin, directory, normalizeTimeout, "Surelog", cancellationToken).ConfigureAwait(false);
                await File.WriteAllTextAsync(ir, NormalizedUhdm.Lower(json).ToJson(), cancellationToken).ConfigureAwait(false);
                return ir;
            }
            case FrontendMode.Vfe:
            {
                var elaboration = await new VfeFrontend(runner).ElaborateAsync(sources, Path.Combine(directory, "vfe"), top, vfe, timeout: timeout, cancellationToken: cancellationToken).ConfigureAwait(false);
                var json = await NormalizeAsync(elaboration.UhdmPath, normalized, top, normalizerPath, useBuiltin, directory, normalizeTimeout, "VFE", cancellationToken).ConfigureAwait(false);
                await File.WriteAllTextAsync(ir, NormalizedUhdm.Lower(json).ToJson(), cancellationToken).ConfigureAwait(false);
                return ir;
            }
            default:
            {
                // Shadow mode: run both frontends concurrently, require identical normalized UHDM and lowered IR, with detailed diagnostics.
                var surelogRun = TryAsync(new SurelogFrontend(runner).ElaborateAsync(sources, Path.Combine(directory, "surelog"), top, surelog, workers, timeout: timeout, cancellationToken: cancellationToken));
                var vfeRun = TryAsync(new VfeFrontend(runner).ElaborateAsync(sources, Path.Combine(directory, "vfe"), top, vfe, timeout: timeout, cancellationToken: cancellationToken));
                var (surelogElab, surelogElabError) = await surelogRun.ConfigureAwait(false);
                var (vfeElab, vfeElabError) = await vfeRun.ConfigureAwait(false);
                if (surelogElabError is not null && vfeElabError is not null) throw new InvalidOperationException($"Parallel comparison failed: both frontends failed elaboration.\n  Surelog: {surelogElabError.Message}\n  VFE: {vfeElabError.Message}");
                if (vfeElabError is not null) throw new InvalidOperationException($"Parallel comparison failed: VFE elaboration failed while Surelog succeeded ({surelogElab!.UhdmPath}).\n  VFE error: {vfeElabError.Message}");
                if (surelogElabError is not null) throw new InvalidOperationException($"Parallel comparison failed: Surelog elaboration failed while VFE succeeded ({vfeElab!.UhdmPath}).\n  Surelog error: {surelogElabError.Message}");
                var vfeNormalized = Path.Combine(directory, "normalized.vfe.json");
                var surelogNormTask = TryAsync(NormalizeAsync(surelogElab!.UhdmPath, normalized, top, normalizerPath, useBuiltin, directory, normalizeTimeout, "Surelog", cancellationToken));
                var vfeNormTask = TryAsync(NormalizeAsync(vfeElab!.UhdmPath, vfeNormalized, top, normalizerPath, useBuiltin, directory, normalizeTimeout, "VFE", cancellationToken));
                var (a, surelogNormError) = await surelogNormTask.ConfigureAwait(false);
                var (b, vfeNormError) = await vfeNormTask.ConfigureAwait(false);
                if (surelogNormError is not null && vfeNormError is not null) throw new InvalidOperationException($"Parallel comparison failed: both frontends failed UHDM normalization.\n  Surelog: {surelogNormError.Message}\n  VFE: {vfeNormError.Message}");
                if (vfeNormError is not null) throw new InvalidOperationException($"Parallel comparison failed: VFE UHDM normalization failed while Surelog succeeded ({normalized}).\n  VFE error: {vfeNormError.Message}");
                if (surelogNormError is not null) throw new InvalidOperationException($"Parallel comparison failed: Surelog UHDM normalization failed while VFE succeeded ({vfeNormalized}).\n  Surelog error: {surelogNormError.Message}");
                if (!string.Equals(a, b, StringComparison.Ordinal)) throw new InvalidOperationException(DescribeDifference("normalized UHDM", normalized, a!, vfeNormalized, b!));
                var design = NormalizedUhdm.Lower(a!);
                var surelogIr = design.ToJson();
                var vfeIr = NormalizedUhdm.Lower(b!).ToJson();
                if (!string.Equals(surelogIr, vfeIr, StringComparison.Ordinal))
                {
                    var vfeIrPath = Path.Combine(directory, "design.vfe.ir.json");
                    await File.WriteAllTextAsync(vfeIrPath, vfeIr, cancellationToken).ConfigureAwait(false);
                    await File.WriteAllTextAsync(Path.Combine(directory, "design.surelog.ir.json"), surelogIr, cancellationToken).ConfigureAwait(false);
                    throw new InvalidOperationException(DescribeDifference("lowered IR", Path.Combine(directory, "design.surelog.ir.json"), surelogIr, vfeIrPath, vfeIr));
                }
                await File.WriteAllTextAsync(ir, surelogIr, cancellationToken).ConfigureAwait(false);
                return ir;
            }
        }
    }

    private static async Task<(T? Value, Exception? Error)> TryAsync<T>(Task<T> task)
    {
        try { return (await task.ConfigureAwait(false), null); }
        catch (Exception ex) when (ex is not OperationCanceledException) { return (default, ex); }
    }

    private async Task<string> NormalizeAsync(string uhdmPath, string normalizedPath, string top, string normalizer, bool builtin, string directory, TimeSpan timeout, string label, CancellationToken cancellationToken)
    {
        if (builtin)
        {
            Uhdm.UhdmNormalizer.NormalizeFileTo(uhdmPath, normalizedPath, top);
        }
        else
        {
            var result = await runner.RunAsync(normalizer, [uhdmPath, normalizedPath, top], directory, timeout, cancellationToken).ConfigureAwait(false);
            if (result.ExitCode != 0) throw new InvalidOperationException($"{label} UHDM normalizer failed (exit {result.ExitCode}) on {uhdmPath}: {result.StandardError}\n{result.StandardOutput}");
        }
        var json = await File.ReadAllTextAsync(normalizedPath, cancellationToken).ConfigureAwait(false);
        try
        {
            using var document = System.Text.Json.JsonDocument.Parse(json);
            if (document.RootElement.ValueKind == System.Text.Json.JsonValueKind.Object &&
                document.RootElement.TryGetProperty("format", out var format) &&
                format.ValueKind == System.Text.Json.JsonValueKind.String && format.GetString() == "velosim.rtl.v1")
                throw new IrValidationException("Structural velosim.rtl.v1 requires compile-rtl --exporter <velosim-uhdm-rtl>; compile expects legacy normalized UHDM.");
        }
        catch (System.Text.Json.JsonException) { /* Legacy lowerer owns malformed-input diagnostics. */ }
        return json;
    }

    internal static string DescribeDifference(string stage, string surelogPath, string surelogText, string vfePath, string vfeText)
    {
        int limit = Math.Min(surelogText.Length, vfeText.Length), index = 0, line = 1, col = 1;
        while (index < limit && surelogText[index] == vfeText[index]) { if (surelogText[index] == '\n') { line++; col = 1; } else col++; index++; }
        return $"Frontend divergence in {stage}: Surelog ({surelogText.Length} chars, {surelogPath}) vs VFE ({vfeText.Length} chars, {vfePath}) first differ at line {line}, col {col} (offset {index}).\n  Surelog: {Snippet(surelogText, index)}\n  VFE:     {Snippet(vfeText, index)}";
    }

    private static string Snippet(string text, int index)
    {
        int start = Math.Max(0, index - 24), end = Math.Min(text.Length, index + 60);
        return text[start..end].Replace("\r", "\\r", StringComparison.Ordinal).Replace("\n", "\\n", StringComparison.Ordinal);
    }
}
