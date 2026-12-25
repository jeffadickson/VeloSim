using System.Runtime.InteropServices;

namespace VeloSim;

/// <summary>Forwards <c>velosim cc ...</c> to the native velosim_cc compiler (Verilator-compatible command line).</summary>
public static class CompilerCli
{
    public static string ResolveExecutable(string? explicitPath = null)
    {
        if (!string.IsNullOrWhiteSpace(explicitPath)) return explicitPath;
        var fromEnvironment = Environment.GetEnvironmentVariable("VELOSIM_CC");
        if (!string.IsNullOrWhiteSpace(fromEnvironment)) return fromEnvironment;
        var name = OperatingSystem.IsWindows() ? "velosim_cc.exe" : "velosim_cc";
        var windows = RuntimeInformation.OSArchitecture == Architecture.Arm64 ? "win-arm64" : "win-x64";
        var relative = new[] { Path.Combine("artifacts", windows, "bin", name), Path.Combine("artifacts", "native-win", "bin", name), Path.Combine("artifacts", "native", "bin", name), Path.Combine("bin", name) };
        foreach (var start in new[] { Environment.CurrentDirectory, AppContext.BaseDirectory })
        {
            var direct = Path.Combine(start, name);
            if (File.Exists(direct)) return direct;
            for (var directory = new DirectoryInfo(start); directory is not null; directory = directory.Parent)
                foreach (var candidate in relative)
                {
                    var path = Path.Combine(directory.FullName, candidate);
                    if (File.Exists(path)) return path;
                }
        }
        return name;
    }

    public static async Task<int> RunAsync(string[] args, TextWriter output, TextWriter error, IProcessRunner? runner = null, CancellationToken cancellationToken = default)
    {
        var result = await (runner ?? new ProcessRunner()).RunAsync(ResolveExecutable(), args, Environment.CurrentDirectory, TimeSpan.FromHours(1), cancellationToken).ConfigureAwait(false);
        if (result.StandardOutput.Length > 0) output.Write(result.StandardOutput);
        if (result.StandardError.Length > 0) error.Write(result.StandardError);
        return result.ExitCode;
    }
}
