namespace VeloSim;

public enum FrontendMode { Surelog, Vfe, Parallel }

public sealed class DesignPipeline(IProcessRunner? runner = null)
{
    private readonly IProcessRunner runner = runner ?? new ProcessRunner();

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
        var normalizerPath = normalizer ?? Environment.GetEnvironmentVariable("VELOSIM_UHDM_NORMALIZER") ?? "velosim-uhdm-normalize";
        var normalizeTimeout = timeout ?? TimeSpan.FromMinutes(3);
        switch (mode)
        {
            case FrontendMode.Surelog:
            {
                var elaboration = await new SurelogFrontend(runner).ElaborateAsync(sources, Path.Combine(directory, "surelog"), top, surelog, workers, timeout: timeout, cancellationToken: cancellationToken).ConfigureAwait(false);
                var design = await NormalizeAndLowerAsync(elaboration.UhdmPath, normalized, top, normalizerPath, directory, normalizeTimeout, cancellationToken).ConfigureAwait(false);
                await File.WriteAllTextAsync(ir, design.ToJson(), cancellationToken).ConfigureAwait(false);
                return ir;
            }
            case FrontendMode.Vfe:
            {
                var elaboration = await new VfeFrontend(runner).ElaborateAsync(sources, Path.Combine(directory, "vfe"), top, vfe, timeout: timeout, cancellationToken: cancellationToken).ConfigureAwait(false);
                var design = await NormalizeAndLowerAsync(elaboration.UhdmPath, normalized, top, normalizerPath, directory, normalizeTimeout, cancellationToken).ConfigureAwait(false);
                await File.WriteAllTextAsync(ir, design.ToJson(), cancellationToken).ConfigureAwait(false);
                return ir;
            }
            default:
            {
                // Shadow mode: run both frontends concurrently, require identical normalized UHDM and lowered IR.
                var surelogTask = new SurelogFrontend(runner).ElaborateAsync(sources, Path.Combine(directory, "surelog"), top, surelog, workers, timeout: timeout, cancellationToken: cancellationToken);
                var vfeTask = new VfeFrontend(runner).ElaborateAsync(sources, Path.Combine(directory, "vfe"), top, vfe, timeout: timeout, cancellationToken: cancellationToken);
                await Task.WhenAll(surelogTask, vfeTask).ConfigureAwait(false);
                var vfeNormalized = Path.Combine(directory, "normalized.vfe.json");
                var design = await NormalizeAndLowerAsync(surelogTask.Result.UhdmPath, normalized, top, normalizerPath, directory, normalizeTimeout, cancellationToken).ConfigureAwait(false);
                var vfeDesign = await NormalizeAndLowerAsync(vfeTask.Result.UhdmPath, vfeNormalized, top, normalizerPath, directory, normalizeTimeout, cancellationToken).ConfigureAwait(false);
                var a = await File.ReadAllTextAsync(normalized, cancellationToken).ConfigureAwait(false);
                var b = await File.ReadAllTextAsync(vfeNormalized, cancellationToken).ConfigureAwait(false);
                if (!string.Equals(a, b, StringComparison.Ordinal)) throw new InvalidOperationException($"Frontend divergence: Surelog and VFE normalized UHDM differ ({normalized} vs {vfeNormalized}).");
                if (!string.Equals(design.ToJson(), vfeDesign.ToJson(), StringComparison.Ordinal)) throw new InvalidOperationException("Frontend divergence: Surelog and VFE lowered IR differ.");
                await File.WriteAllTextAsync(ir, design.ToJson(), cancellationToken).ConfigureAwait(false);
                return ir;
            }
        }
    }

    private async Task<IrDesign> NormalizeAndLowerAsync(string uhdmPath, string normalizedPath, string top, string normalizer, string directory, TimeSpan timeout, CancellationToken cancellationToken)
    {
        var result = await runner.RunAsync(normalizer, [uhdmPath, normalizedPath, top], directory, timeout, cancellationToken).ConfigureAwait(false);
        if (result.ExitCode != 0) throw new InvalidOperationException($"UHDM normalizer failed ({result.ExitCode}): {result.StandardError}\n{result.StandardOutput}");
        return NormalizedUhdm.Lower(await File.ReadAllTextAsync(normalizedPath, cancellationToken).ConfigureAwait(false));
    }
}
