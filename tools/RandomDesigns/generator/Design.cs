using System.Numerics;

namespace RandomDesigns;

/// <summary>The package, the modules and the test bench around them.</summary>
public sealed partial class Gen
{
    const int Cycles = 60;

    public string Design()
    {
        sampled = P(0.35) || four;
        MakeEnums(); MakeStructs(); use2 = On("clk2", 0.6); edge2 = Pick("posedge clk2", "negedge clk2");
        if (!use2 && On("delay", 0.3)) delay = "#1 ";
        rst0 = On("rst0", 0.6); var pack = Typedefs(); var inPackage = On("pack");
        if (inPackage)
        {
            List<string> body = []; W = 8;
            for (int i = 0, n = Between(0, 3); i < n; i++) { var w = Width(); var sg = On("signed", 0.4); pkgParams.Add(($"K{i}", w, sg)); body.Add($"localparam logic {(sg ? "signed " : "")}[{w - 1}:0] K{i} = {Const(w, sg)};"); }
            for (var left = Between(0, 2); left > 0; left--) { modParams = [.. pkgParams]; var (f, t) = Function([]); body.AddRange(t); pkgFuncs.Add(f); }
            if (On("task")) { var (f, t) = TaskWithOutput(); body.AddRange(t); pkgFuncs.Add(f); }
            pack = ["package pk;", .. pack.In(), .. body.In(), "endpackage", "import pk::*;"];
            if (P(0.4)) { pkgFuncs = [.. pkgFuncs.Select(f => f with { Name = "pk::" + f.Name })]; pkgParams = [.. pkgParams.Select(p => ("pk::" + p.Name, p.W, p.Signed))]; }
        }
        if (style["import"] > 0.5)
        {
            foreach (var f in CFunctions)
                pack.Add($"import \"DPI-C\" {(f.Ret is null ? "" : Pick("pure ", ""))}function {f.Ret?.Word() ?? "void"} {f.Name}({Join([.. f.Args.Select((t, i) => $"input {t.Word()} a{i}"), .. f.Out is null ? [] : new[] { $"output {f.Out.Word()} z" }])});");
            pack.AddRange(["import \"DPI-C\" function int c_text(input string a);", "import \"DPI-C\" function void c_reverse(input int a[], output int z[]);",
                "import \"DPI-C\" function void c_turn(inout int a, input int b);", "import \"DPI-C\" function int c_swap(inout bit [127:0] a, inout bit [127:0] b);"]);
            pkgFuncs = [.. pkgFuncs, .. r.Some(CFunctions, 3)];
        }
        List<Mod> ms = [];
        for (int i = 0, n = size >= 1 ? Pick(0, 0, 1, 1, 2, 3) : Pick(0, 0, 0, 1); i < n; i++) ms.Add(Module($"m{i}", ms[Math.Max(0, ms.Count - 2)..]));
        var dut = Module("dut", ms[Math.Max(0, ms.Count - 3)..], true);
        var bench = TestBench(dut);
        // A separate stream leaves the rest of each existing design reproducible.
        if (!plain && used.Contains("tables"))
        {
            used.Add("lookups");
            bench.Add(LookupChecks.Block(new Choices(BigInteger.Parse(title)), four, standalone: false));
        }
        List<string> all = [$"// random design, seed {title}, with {string.Join(' ', used)}", .. pack, .. modules.SelectMany(m => m), .. bench, "endmodule"];
        all.InsertRange(inPackage ? 2 : 1, casts.Select(w => $"typedef logic [{w - 1}:0] b{w}_t;"));   // a package sees nothing outside
        return string.Join("\n", all) + "\n";
    }

    List<string> TestBench(Mod dut)
    {
        string Start(int or) => Hex(r.Bits(64) | or);
        List<string> o = [four ? "module t(input logic clk);" : "module t;", four ? "  logic rst_n = 1, clk2 = 0;" : $"  logic clk = 0, rst_n = {(rst0 ? 0 : 1)}, clk2 = 0;", "  int cyc = 0;", $"  localparam int W = {dut.W};", $"  logic [63:0] s0 = 64'h{Start(1)}, s1 = 64'h{Start(2)};",
            "  function automatic logic [63:0] nx(input logic [63:0] v);", "    v ^= v << 13; v ^= v >> 7; v ^= v << 17; return v;", "  endfunction"];
        o.AddRange(dut.Ins.Select(s => $"  {s.Decl()} = {Init(s.T)};")); o.AddRange(dut.Outs.Select(s => $"  {s.Decl()};"));
        o.Add($"  dut dut(.clk(clk), .rst_n(rst_n), .clk2(clk2), {Join(dut.Ins.Concat(dut.Outs).Select(s => $".{s.Name}({s.Name})"))});");
        if (!four) o.AddRange(TiedWrites(Pick("dut.", "t.dut.", "$root.t.dut."), dut).SelectMany(i => i).In());
        o.AddRange(["  always @(posedge clk) begin", "    s0 <= nx(s0); s1 <= nx(s1 + 64'd1); cyc <= cyc + 1;"]);
        void Drive(string n, Ty t, int k)
        {
            if (t is Ua u) { for (var i = 0; i < u.N; i++) Drive($"{n}[{u.At(i)}]", u.E, k + i * 5); return; }
            if (t is Us us) { for (var i = 0; i < us.Fields.Count; i++) Drive($"{n}.{us.Fields[i].Name}", us.Fields[i].Type, k + i * 7); return; }
            var e = string.Join(" , ", Enumerable.Range(0, (t.W + 63) / 64).Select(j => $"s{j % 2} >> {(k + 11 * j) % 23}"));
            if (t.W > 64) e = $"{{{e}}}";
            var when = Pick("", "", $"if (s1[{k % 60} +: 2] == 0) ");
            o.Add($"    {when}{n} <= {(t is En ? t.Word() + "'(" : "")}{t.W}'({e}){(t is En ? ")" : "")};");
        }
        for (var i = 0; i < dut.Ins.Count; i++) if (!On("tied", 0.3)) Drive(dut.Ins[i].Name, dut.Ins[i].T, i * 9 + 1);
        List<string> clk2 = use2 ? [$"  initial begin #1; forever #{Pick(5, 15, 20, 35)} clk2 = ~clk2; end"] : [], outs = [];
        void Flat(string n, Ty t)
        {
            if (t is Ua u) for (var i = 0; i < u.N; i++) Flat($"{n}[{u.At(i)}]", u.E);
            else if (t is Us us) foreach (var (f, y) in us.Fields) Flat($"{n}.{f}", y);
            else outs.Add(n);
        }
        foreach (var s in dut.Outs) Flat(s.Name, s.T);
        var show = $"$display(\"%0d {string.Join(" ", outs.Select(_ => "%h"))}\", cyc, {Join(outs.Select(x => $"{{{x}}}"))});"; var stop = $"    if (cyc == {Cycles}) {End}";
        if (four) o.AddRange(["    rst_n <= !(cyc inside {2, 3, 30});", $"    {show}", stop, "  end"]);
        else if (sampled)   // reads at the clock edge, as most real designs do
        {
            o.AddRange([$"    {show}", stop, "  end", "  always #5 clk = ~clk;", .. clk2]);
            o.Add($"  initial begin {(rst0 ? "" : $"#{Pick(2, 12, 17)} rst_n = 0; ")}#{Pick(10, 30) + (rst0 ? 2 : 0)} rst_n = 1; #200 rst_n = 0; #20 rst_n = 1; end");
        }
        else
        {
            o.Add("  end");
            if (P(0.5)) o.AddRange([.. clk2, "  always #5 clk = ~clk;", $"  initial begin #8; repeat ({Cycles}) begin {show} #5 {show} #5; end $finish; end", $"  initial begin #7 {(rst0 ? "" : "rst_n = 0; ")}#20 rst_n = 1; #200 rst_n = 0; #20 rst_n = 1; end"]);
            else
            {
                if (use2) o.Add($"  initial begin #2; forever #{Pick(13, 26)} clk2 = ~clk2; end");
                o.AddRange(["  initial begin", $"    for (int k = 0; k < {Cycles}; k++) begin", "      #5 clk = 1; #2 rst_n = (k % 23) != 3;", $"      #1 {show} #2 clk = 0;", $"      #3 {show}", "    end", "    $finish;", "  end"]);
            }
        }
        return o;
    }
}
