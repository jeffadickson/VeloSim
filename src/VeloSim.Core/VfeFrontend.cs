namespace VeloSim;

/// <summary>Elaborates SystemVerilog with the in-process-capable VFE frontend (vfe-cs) and writes a UHDM artifact compatible with the Surelog path.</summary>
public sealed class VfeFrontend(IProcessRunner? runner = null)
{
    private readonly IProcessRunner runner = runner ?? new ProcessRunner();
    public async Task<Elaboration> ElaborateAsync(IReadOnlyList<string> sources, string outputDirectory, string? top = null, string? executable = null, IReadOnlyList<string>? includeDirectories = null, IReadOnlyList<string>? defines = null, TimeSpan? timeout = null, CancellationToken cancellationToken = default)
    {
        ArgumentNullException.ThrowIfNull(sources);
        if (sources.Count == 0 || sources.Any(string.IsNullOrWhiteSpace)) throw new ArgumentException("Source files required.");
        if (defines?.Any(d => string.IsNullOrWhiteSpace(d) || d.Any(char.IsWhiteSpace)) == true) throw new ArgumentException("Invalid macro definition.");
        var output = Path.GetFullPath(outputDirectory); Directory.CreateDirectory(output);
        var uhdm = Path.Combine(output, "vfe.uhdm");
        if (File.Exists(uhdm)) throw new IOException("Output directory contains an existing UHDM artifact.");
        var args = new List<string> { "--uhdm", uhdm };
        if (top is not null) { if (string.IsNullOrWhiteSpace(top)) throw new ArgumentException("Top name required."); args.AddRange(["--top", top]); }
        foreach (var d in includeDirectories ?? []) args.AddRange(["-I", Path.GetFullPath(d)]);
        foreach (var d in defines ?? []) args.AddRange(["-D", d]);
        args.AddRange(sources.Select(Path.GetFullPath));
        var result = await runner.RunAsync(executable ?? Environment.GetEnvironmentVariable("VELOSIM_VFE") ?? "vfe-cs-aot", args, output, timeout ?? TimeSpan.FromMinutes(3), cancellationToken).ConfigureAwait(false);
        if (result.ExitCode != 0) throw new InvalidOperationException($"VFE failed ({result.ExitCode}): {result.StandardError}\n{result.StandardOutput}");
        if (!File.Exists(uhdm)) throw new IOException("VFE did not produce a UHDM artifact.");
        return new(uhdm, args.AsReadOnly(), result);
    }
}
