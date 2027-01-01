using System.Numerics;
using System.Text;

namespace RandomDesigns;

/// <summary>Count each source before resolution. A force changes visibility only.</summary>
static class DriverChecks
{
    public const string Prefix = "// expected DRIVERS ";
    public const string Four = "// expected DRIVERS4 ";

    public static bool IsDesign(string line) => line.StartsWith(Prefix, StringComparison.Ordinal) || line.StartsWith(Four, StringComparison.Ordinal);

    public static string Design(BigInteger seed, bool four)
    {
        var random = new Choices(seed);
        int count = random.Between(3, 7);
        var expected = new StringBuilder(four ? Four.TrimEnd() : Prefix.TrimEnd());
        var text = new StringBuilder();
        text.AppendLine($"// driver checks, seed {seed}");
        text.AppendLine("`timescale 1ps/1ps");
        text.AppendLine("""
            `ifdef HUNTER_DRIVER_VPI
            module t(input bit clk);
            `else
            module t;
            `endif
            """);
        text.AppendLine($"  reg [{count-1}:0] enabled, data; tri bus;");
        for (int i = 0; i < count; i++)
            text.AppendLine($"  assign bus = enabled[{i}] ? data[{i}] : 1'bz;");
        string visible = four ? "$write(\"%b\", bus);" : "";
        text.AppendLine($$"""
              wire busy = $countdrivers(bus);
              integer flag, total, zeros, ones, unknowns, multiple;
            `ifndef HUNTER_DRIVER_VPI
              task report;
                begin
                  multiple = $countdrivers(bus, flag, total, zeros, ones, unknowns);
                  $write(" %0d%0d%0d%0d%0d%0d%0d", multiple, flag, total, zeros, ones, unknowns, busy);
                  {{visible}}
                end
              endtask
              initial begin
            """);
        text.AppendLine(four ? "    $write(\"DRIVERS4\");" : "    $write(\"DRIVERS\");");
        // Timed four-state processes cannot run with VPI. Let the host
        // advance the same stimuli through a combinational table instead.
        var replay = new StringBuilder();
        char? forced = null;
        for (int step = 0; step < 12; step++)
        {
            int command = 0;
            if (step is 3 or 6 or 8)
            {
                char force = four && step == 6 ? 'x' : four && step == 8 ? 'z' : (char)('0' + random.Between(0, 1));
                text.AppendLine($"    force bus = 1'b{force};");
                command = force;
                forced = force;
            }
            if (step == 9)
            {
                text.AppendLine("    release bus;");
                command = 'r';
                forced = null;
            }
            string values = new(Enumerable.Range(0, count).Select(i => step switch
            {
                0 or 5 => 'z',
                1 => i == 0 ? '1' : 'z',
                2 => '1',
                3 => i == 0 ? '0' : '1',
                4 or 10 when four => i == 0 ? 'x' : 'z',
                7 when four => i == 0 ? 'x' : '1',
                _ => "01zx"[random.Between(0, four ? 3 : 2)]
            }).ToArray());
            int zeros = values.Count(v => v == '0'), ones = values.Count(v => v == '1'), xs = values.Count(v => v == 'x');
            int active = zeros + ones + xs;
            int multiple = active > 1 ? 1 : 0;
            expected.Append($" {multiple}{(forced.HasValue ? 1 : 0)}{active}{zeros}{ones}{xs}{multiple}");
            if (four)
            {
                char resolved = active == 0 ? 'z' : xs != 0 || zeros * ones != 0 ? 'x' : ones != 0 ? '1' : '0';
                expected.Append(forced ?? resolved);
            }
            string mask = new(values.Select(v => v == 'z' ? '0' : '1').ToArray());
            string drive = $"enabled = {count}'b{mask}; data = {count}'b{values.Replace('z','0')};";
            text.AppendLine($"    {drive}");
            replay.AppendLine($"      {step}: begin {drive} host_op = {command}; end");
            text.AppendLine("    #1; report();");
        }
        text.AppendLine("    $display; $finish;");
        text.AppendLine("  end");
        text.AppendLine("""
            `else
              // Replay the same drivers on one bit with mixed SV and VPI
              // ownership. The adjacent bit is a guard against whole writes.
              tri [1:0] pair;
              assign pair[0] = 1'b1;
            """);
        for (int i = 0; i < count; i++)
            text.AppendLine($"  assign pair[1] = enabled[{i}] ? data[{i}] : 1'bz;");
        // Only the host forces this vector. Its consumer must see the force
        // without any SV force statement or driver-count query on the net.
        text.AppendLine($"  wire [1:{count}] observed = enabled;");
        text.AppendLine($$"""  wire [2:1][1:{{count}}] table_bits = {enabled, ~enabled};""");
        text.AppendLine($"  wire [{count - 1}:0] row_tap = table_bits[1];");
        text.AppendLine("""
              wire table_bit = table_bits[2][2];
              wire observed_bit = observed[2];
              bit [3:0] step;
              integer host_op, pair_flag, pair_total, pair_zeros, pair_ones, pair_unknowns;
              bit pair_multiple;
              always_comb pair_multiple = $countdrivers(pair[1], pair_flag, pair_total, pair_zeros, pair_ones, pair_unknowns);
              always @(posedge clk) begin
                case (host_op)
                  48: force pair[1] = 1'b0;
                  49: force pair[1] = 1'b1;
                  120: force pair[1] = 1'bx;
                  122: force pair[1] = 1'bz;
                  default: release pair[1];
                endcase
              end
              always_comb multiple = $countdrivers(bus, flag, total, zeros, ones, unknowns);
              always_comb begin
                case (step)
            """);
        text.Append(replay);
        text.AppendLine("""
                  default: begin enabled = 0; data = 0; host_op = 0; end
                endcase
              end
            `endif
            endmodule
            """);
        return expected.AppendLine().Append(text).ToString();
    }
}
