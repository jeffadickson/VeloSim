using System.Numerics;

namespace RandomDesigns;

/// <summary>Compute the answers here, before any simulator sees the tables.</summary>
static class LookupChecks
{
    public const string Failure = "RULE lookup ";
    public const string Start = "// begin lookup checks";
    public const string End = "// end lookup checks";

    readonly record struct Axis(int First, int Step, int Count)
    {
        public int At(int offset) => First + Step * offset;
        public override string ToString() => $"[{First}:{At(Count - 1)}]";
    }

    public static string Design(BigInteger seed, bool four = false) =>
        $"// lookup checks, seed {seed}, with lookups\nmodule t;\n{Block(new Choices(seed), four)}\nendmodule\n";

    public static string Block(Choices random, bool four, bool standalone = true)
    {
        // Each axis runs in declaration order. Choose opposite directions and
        // varying origins so that a transposition or a reversed range is visible.
        int step = random.Below(2) == 0 ? -1 : 1;
        var rows = new Axis(random.Between(-3, 3), step, random.Between(2, 4));
        var cols = new Axis(random.Between(-3, 3), -step, random.Between(2, 5));
        int count = rows.Count * cols.Count;
        var numbers = random.Some(Enumerable.Range(1, 120).ToArray(), count);
        for (int n = 0; n < count; n++) if (n == 0 || random.Below(2) == 0) numbers[n] = -numbers[n];
        var tags = random.Some(Enumerable.Range(1, 255).ToArray(), count);
        string Pattern(int length, Func<int, string> item) => "'{" + string.Join(", ", Enumerable.Range(0, length).Select(item)) + "}";
        string Matrix(Func<int, string> item) => Pattern(rows.Count, i => Pattern(cols.Count, j => item(i * cols.Count + j)));
        string Pair(int k) => $"'{{8'h{numbers[k] & 255:x}, 8'h{tags[k]:x}}}";
        List<string> lines = [
            Start,
            "  typedef struct packed { bit signed [7:0] delta; bit [7:0] tag_byte; } lookup_pair_t;",
            $"  localparam lookup_pair_t lookup_line{rows} = {Pattern(rows.Count, Pair)};",
            $"  localparam int lookup_int{rows}{cols} = {Matrix(k => numbers[k].ToString())};",
            $"  localparam lookup_pair_t lookup_grid{rows}{cols} = {Matrix(Pair)};",
            // Verilator 5.050 can crash compiling a variable index into an unpacked record constant.
            "`ifndef VERILATOR",
            "  typedef struct { bit [7:0] hi; bit [7:0] lo; } lookup_fields_t;",
            $"  localparam lookup_fields_t lookup_fields{rows}{cols} = {Matrix(Pair)};",
            $"  int lookup_r = {rows.First}, lookup_c = {cols.First};",
            "  int lookup_start = lookup_fields[lookup_r][lookup_c].lo;",
            "`endif",
            "  initial begin : check_lookups",
            "    int row_idx, col_idx, observed;"
        ];
        void Check(string label, string expr, int expected)
        {
            lines.Add($"    observed = {expr};");
            lines.Add($"    if (observed !== {expected}) $display(\"{Failure}{label} [%0d][%0d] got %0d expected {expected}\", row_idx, col_idx, observed);");
        }
        // Compare both ends and a sample of other cells to literals, never
        // to another table read or to a simulator's interpretation of a cast.
        foreach (int k in new[] { 0, count - 1 }.Concat(random.Some(Enumerable.Range(1, count - 2).ToArray(), 2)))
        {
            int i = k / cols.Count, j = k % cols.Count;
            lines.Add($"    row_idx = {rows.At(i)}; col_idx = {cols.At(j)};");
            Check("line", "lookup_line[row_idx].delta + 1", numbers[i] + 1);
            Check("int", "lookup_int[row_idx][col_idx]", numbers[k]);
            Check("record", "lookup_grid[row_idx][col_idx].delta + 1", numbers[k] + 1);
            Check("tag", "lookup_grid[row_idx][col_idx].tag_byte", tags[k]);
            lines.Add("`ifndef VERILATOR");
            // The four-state model cannot yet format a structure with %p.
            if (four)
            {
                Check("hi", "lookup_fields[row_idx][col_idx].hi", numbers[k] & 255);
                Check("lo", "lookup_fields[row_idx][col_idx].lo", tags[k]);
            }
            else
            {
                string text = $"'{{hi:'h{numbers[k] & 255:x}, lo:'h{tags[k]:x}}}";
                lines.Add($"    if ($sformatf(\"%p\", lookup_fields[row_idx][col_idx]) != \"{text}\") $display(\"{Failure}format [%0d][%0d] got %p expected {text}\", row_idx, col_idx, lookup_fields[row_idx][col_idx]);");
            }
            lines.Add("`endif");
        }
        // An invalid inner index can otherwise alias a valid cell in another row.
        lines.Add("`ifndef VERILATOR");
        lines.Add($"    row_idx = {rows.First}; col_idx = {cols.At(cols.Count)};");
        Check("bounds", "lookup_int[row_idx][col_idx]", 0);
        lines.Add($"    row_idx = {rows.First}; col_idx = {cols.First};");
        Check("startup", "lookup_start", tags[0]);
        Check("postincrement", "lookup_grid[row_idx++][col_idx++].tag_byte", tags[0]);
        Check("row once", "row_idx", rows.First + 1);
        Check("column once", "col_idx", cols.First + 1);
        lines.Add("`endif");
        if (standalone) lines.Add("    $display(\"LOOKUPS_DONE\"); $finish;");
        lines.Add("  end");
        lines.Add(End);
        return string.Join("\n", lines);
    }
}
