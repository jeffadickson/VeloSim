namespace Qualification;

/// <summary>Exact test-specific oracle; negative results cannot count as positive simulations.</summary>
public sealed record Contract(string Kind, string Stdout, string Stderr, int ExitCode, string Description);
/// <summary>Observed process state. Freshness and compilation are independent of run output.</summary>
public sealed record Observation(int ExitCode, bool Timeout, bool FreshArtifact, bool CompileSucceeded, string Stdout, string Stderr);
/// <summary>Fail-closed qualification acceptance and denominator validation.</summary>
public static class Checker
{
    /// <summary>Accept only fresh, successfully built evidence satisfying the complete oracle.</summary>
    public static bool Accept(Contract contract, Observation observed)
    {
        bool lifecycle = contract.Kind switch {
            "positive" => observed.ExitCode == 0 && observed.FreshArtifact && observed.CompileSucceeded,
            "negative" => observed.FreshArtifact && observed.CompileSucceeded,
            "compile-negative" => !observed.FreshArtifact && !observed.CompileSucceeded && observed.ExitCode != 0,
            _ => false
        };
        return lifecycle && !observed.Timeout && observed.ExitCode == contract.ExitCode &&
            observed.Stdout == contract.Stdout && observed.Stderr == contract.Stderr;
    }

    /// <summary>Require a bijection with eligible IDs; duplicate attempts belong in separate batches.</summary>
    public static void ValidateIds(string[] eligible, string[] actual)
    {
        if (eligible.Any(string.IsNullOrWhiteSpace) || actual.Any(string.IsNullOrWhiteSpace) ||
            eligible.Distinct(StringComparer.Ordinal).Count() != eligible.Length ||
            actual.Distinct(StringComparer.Ordinal).Count() != actual.Length ||
            !eligible.ToHashSet(StringComparer.Ordinal).SetEquals(actual))
            throw new InvalidDataException("Missing, duplicate, empty or unexpected test IDs");
    }
}
