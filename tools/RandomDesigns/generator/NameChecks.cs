using System.Numerics;

namespace RandomDesigns;

/// <summary>Keep the expected transcript outside the generated model.</summary>
static class NameChecks
{
    public const string Prefix = "// expected NAMES ";

    public static string Design(BigInteger seed)
    {
        var random = new Choices(seed);
        // Always keep the confusable pairs together. Vary both their order
        // and the values, including the argument that can shadow a0.
        List<string> ports = ["a", "c", "d", "v", "name", "t0", "s0", "rt", "nm", "ctx", "path",
            "a0", "_arg0", "_ret", "eval", "eval_step", "trace", "contextp", "rootp",
            "eventsPending", "nextTimeSlot", "Vt", "_ctx", "_finished", "seq0", "R0",
            "n_a", "x$y", "x_y", "vsEsc_782479", "template", "_template"];
        random.Shuffle(ports);
        var values = ports.ToDictionary(p => p, _ => random.Between(1, 20000));
        int arg = random.Between(25000, 30000);
        int expected = arg + values["a0"] + values["_arg0"] + values["_ret"];
        string set = string.Join("\n    ", ports.Select(p => $"{p} = {values[p]};"));
        string format = string.Join(" ", ports.Select(_ => "%0d"));
        return $$"""
            {{Prefix}}{{string.Join(" ", ports.Select(p => values[p]))}} {{expected}}
            // name checks, seed {{seed}}
            module t(output logic [31:0] {{string.Join(", ", ports)}});
              function automatic int combine(input int x);
                return x + a0 + _arg0 + _ret;
              endfunction
              initial begin
                {{set}}
                $display("NAMES {{format}} %0d", {{string.Join(", ", ports)}}, combine({{arg}}));
                $finish;
              end
            endmodule
            """;
    }
}
