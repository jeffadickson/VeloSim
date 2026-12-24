namespace Qualification;

// A candidate must preserve the original failure signature. A successful
// control must reach the final witness without any preceding errors.
internal static partial class Shrink
{
    internal static bool Match(bool control, int exit, bool timeout, string stdout,
                               string stderr, int line, string witness)
    {
        if (timeout || stderr.Length != 0) return false;
        var lines = stdout.Replace("\r\n", "\n").TrimEnd('\n').Split('\n');
        var errors = lines.Where(s => s.StartsWith("%Error", StringComparison.Ordinal)).ToArray();
        return control
            ? exit == 0 && errors.Length == 0 && lines[^1] == witness
            : exit == 1 && errors.Length == 1 && lines[^1] == $"%Error: case.sv:{line}: Verilog $stop"
              && !lines.Contains(witness);
    }
}
