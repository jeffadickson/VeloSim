using System.Numerics;

namespace RandomDesigns;

/// <summary>Expected results stay outside the simulation, including the bytes read back.</summary>
static class SystemChecks
{
    public const string Prefix = "// expected SYSTEM ";

    // Directly address the three initial words needed for an early MT19937
    // output. This needs neither a mutable stream nor a full twist.
    static uint Draw(int seed, int index)
    {
        uint Word(int n) => (uint)(seed * BigInteger.ModPow(69069, n, BigInteger.One << 32) & uint.MaxValue);
        uint pair = (Word(index) & 0x80000000) | (Word(index + 1) & 0x7fffffff);
        uint y = Word(index + 397) ^ (pair >> 1) ^ ((pair & 1) * 0x9908b0df);
        y ^= y >> 11;
        y ^= (y << 7) & 0x9d2c5680;
        y ^= (y << 15) & 0xefc60000;
        return y ^ (y >> 18);
    }

    public static string Design(BigInteger seed, bool four)
    {
        var r = new Choices(seed);
        int x = 2 * r.Between(-200, 200) + 1, y = 2 * r.Between(-200, 200) + 1;
        int width = r.Between(9, 63), ticks = r.Between(1, 32) * 250;
        int first = r.Between(0, 255), last = r.Between(0, 255), start = r.Between(1, 100000);
        int limit = r.Between(2, 1000);
        // The clocked four-state host accepts a positive integer delay and runs for 1100 ticks.
        if (four) ticks /= 250;
        string delay = four ? ticks.ToString() : $"({ticks}.0 / 1000)";
        int[] expected = [1, Math.Min(x, y), Math.Max(x * 4, y * 4 + 1), width, 1, 0, ticks, ticks,
            four ? 1 : 1000, 1, y * 4 + 1, 0, 0, first, last, -1, unchecked((int)Draw(start, 0)),
            unchecked((int)Draw(start, 1)), 0x1ca1ca1c, unchecked((int)Draw(4357, 0)), (int)(Draw(4357, 1) % limit) - 5];
        string format = string.Join(" ", expected.Select(_ => "%0d"));
        return $$"""
            {{Prefix}}{{string.Join(" ", expected)}}
            // system functions, {{(four ? "four-state, " : "")}}seed {{seed}}
            `timescale {{(four ? "1ps" : "1ns")}}/1ps
            module t;
              logic signed [{{width-1}}:0] word;
              int x = {{x}}, y = {{y}}, s = {{start}}, fd, w, a, b, c, eof, i, u, v, global_draw, uniform_draw;
              initial begin
                #{{delay}};
                fd = $fopenw("system.dat"); w = $fputc({{first + 256}}, fd); $fclose(fd);
                fd = $fopena("system.dat"); a = $fputc({{last}}, fd); $fclose(fd);
                fd = $fopenr("system.dat"); b = $fgetc(fd); c = $fgetc(fd); eof = $fgetc(fd); $fclose(fd);
                for (i = 0; i < 2; i++) begin
                  u = v;
                  v = $mti_random(s);
                end
                global_draw = $mti_random;
                uniform_draw = $mti_dist_uniform(s, -5, {{limit-5}});
                $display("SYSTEM {{format}}",
                  $simparam$str("custom","fallback-{{start}}") == "fallback-{{start}}",
                  $rtoi($min(x,y) / 2 * 2), $rtoi($max(x,y + 0.25) * 4),
                  $sizeof(word), $is_signed(word), $is_signed(word[{{width-1}}:0]),
                  $simtime, $rtoi($abstime * 1e12 + 0.5),
                  $rtoi($simparam("timeUnit") * 1e12 + 0.5), $rtoi($simparam("timePrecision") * 1e12 + 0.5),
                  $rtoi($simparam("custom", y + 0.25) * 4), w, a, b, c, eof, u, v, s, global_draw, uniform_draw);
                $finish;
              end
            endmodule
            """;
    }
}
