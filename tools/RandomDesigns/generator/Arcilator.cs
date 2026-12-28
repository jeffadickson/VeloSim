using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace RandomDesigns;

/// <summary>
/// Arcilator, the simulator of CIRCT, as one more opinion. It can't run testbenches, because each process has to read and write at a fixed place in
/// one order of all logic. So VeloSim runs the design and records its waveforms. Each module that the testbench contains then runs in Arcilator
/// by itself: it gets the recorded inputs, and its outputs are compared with the recorded ones at the end of each time step.
///     CIRCT      the folder of circt-verilog, circt-opt, arcilator and llc, .../bin, from a release of github.com/llvm/circt
/// </summary>
public sealed partial class Simulators
{
    public string Circt = Env("CIRCT", "");

    /// <summary>A port of a module. Its type as CIRCT writes it, such as i8 or !hw.struct&lt;x: i16, y: i16&gt;.</summary>
    sealed record Port(string Name, string Type, bool Input) { public int Bits = Width(Type); public bool Clock; }

    // The usual steps of circt-verilog once more. The first time they leave loops and unused variables of functions behind, which Arcilator refuses.
    const string Again = "builtin.module(hw.module(sroa,llhd-mem2reg,llhd-hoist-signals,llhd-hoist-nets,llhd-deseq,llhd-lower-processes,cse,canonicalize,llhd-unroll-loops,cse,canonicalize,"
        + "llhd-remove-control-flow,cse,canonicalize,map-arith-to-comb{enable-best-effort-lowering=true},llhd-combine-drives,llhd-sig2reg,cse,canonicalize))";

    /// <summary>Runs the modules in t.sv's testbench with Arcilator. "ok" if one or more ran. The text is then the first difference, or "", and Left names the modules that it can't run.</summary>
    public (string Kind, string Text, List<string> Left) Arcilator(string folder)
    {
        if (Circt == "") throw new Failed("set CIRCT in the environment, to the bin folder of a CIRCT release");
        var sub = Path.Combine(folder, "arcilator"); Directory.CreateDirectory(sub);
        string Tool(string name) => Path.Combine(Circt, name);
        static string Last(string text) => string.Join('\n', text.Split('\n').Where(l => l.Contains("error")).Take(1));
        var design = File.ReadAllText(Path.Combine(folder, "t.sv"));
        File.WriteAllText(Path.Combine(sub, "circt.sv"), SeparateTargets(design));
        File.WriteAllText(Path.Combine(sub, "t.sv"), TestbenchHead().Replace(design, "$0 initial begin $dumpfile(\"dump.vcd\"); $dumpvars; end", 1));
        var r = Sh([Tool("circt-verilog"), "--ir-hw", "-Wno-multiple-always-assigns", "--top", "t", "circt.sv", "-o", "t.mlir"], sub, 120);
        if (r.Code != 0) return (r.Crashed ? "Arcilator's reader crashed" : "Arcilator can't read it", r.Text, []);
        if (Elaborate(sub) is { } failed) return ($"recording for Arcilator: {failed.Kind}", failed.Text, []);
        var (kind, text) = VeloSim(sub, "recorded", Models["trace"]);
        if (kind != "ok") return ($"recording for Arcilator: {kind}", text, []);
        var waves = new Waves(Path.Combine(sub, "recorded", "dump.vcd"));

        var ir = File.ReadAllText(Path.Combine(sub, "t.mlir")); var top = TopModule().Match(ir);
        if (!top.Success) return ("Arcilator can't read it", "no module t", []);
        r = Sh([Tool("circt-verilog"), "--ir-moore", "-Wno-multiple-always-assigns", "--top", "t", "circt.sv", "-o", "early.mlir"], sub, 120);
        var declared = r.Code == 0 ? DeclaredContents(File.ReadAllText(Path.Combine(sub, "early.mlir"))) : [];
        HashSet<string> resets = [];
        // Registers with an asynchronous reset: a synchronous one, and the value of the reset for as long as it is active.
        var others = AsyncReset().Replace(ir.Remove(top.Index, top.Length), "$1$2_held = seq.firreg $3 reset sync $4, $5$6 : $7\n$1$2 = comb.mux $4, $5, $2_held : $7");
        others = Function().Replace(BodiesApart(WithoutReferences(others), resets), "$1 private @");
        List<string> units = [], left = []; Dictionary<string, List<Port>?> made = [];
        foreach (Match m in Instance().Matches(top.Value))
        {
            string name = m.Groups[1].Value, module = m.Groups[2].Value; var scope = $"t.{name}";
            if (!made.TryGetValue(module, out var ports))
            {
                ports = Ports(others, module); foreach (var p in ports) p.Clock = p.Type == "!seq.clock" || others.Contains($"seq.to_clock %{p.Name}\n");
                var missing = ports.Where(p => p.Input && waves.Find(scope, p.Name, p.Bits) == null).Select(p => p.Name).ToList();
                ports = [.. ports.Where(p => p.Input || waves.Find(scope, p.Name, p.Bits) != null)];
                var why = missing.Count > 0 ? $"no waveform of {string.Join(", ", missing)}" : ports.All(p => p.Input) ? "no outputs" : Build(module, ports);
                if (why != "") { left.Add($"{module}: {why}"); ports = null; }
                made[module] = ports;
            }
            if (ports != null) units.Add($"{scope} {module} {string.Join(" ", ports.Select(p => $"{(p.Clock ? "clock" : !p.Input ? "out" : resets.Contains($"{module} {p.Name}") ? "reset" : "in")}:{p.Name}:{p.Bits}"))}");
        }
        if (units.Count == 0) return ("Arcilator can't run it", left.Count > 0 ? string.Join("\n", left) : "the testbench has no modules", left);
        File.WriteAllLines(Path.Combine(sub, "units.txt"), units);
        string program = Environment.ProcessPath!, own = typeof(Simulators).Assembly.Location;   // a fault of the compiled module ends only that process
        r = Sh([.. Path.GetFileNameWithoutExtension(program) == "dotnet" ? new[] { program, own } : [program], "replay", folder], folder, 2 * RunSeconds, false);
        return r.Code == 0 ? ("ok", r.Text.Trim(), left) : ("Arcilator's model failed", r.Text, left);

        // Makes module.so with the state in module.json. Returns why it can't, or "".
        string Build(string module, List<Port> ports)
        {
            var all = Ports(others, module); StringBuilder o = new(); var known = ports.Select(p => p.Name).ToHashSet(); static string Plain(Port p) => p.Type is "!seq.clock" ? p.Type : $"i{p.Bits}";
            o.Append($"hw.module @arc_top({string.Join(", ", ports.Select(p => p.Input ? $"in %{p.Name} : {Plain(p)}" : $"out {p.Name} : {Plain(p)}"))}) {{\n");
            foreach (var p in ports.Where(p => p.Input && p.Type != Plain(p))) o.Append($"  %{p.Name}_typed = hw.bitcast %{p.Name} : ({Plain(p)}) -> {p.Type}\n");
            var outs = all.Where(p => !p.Input).ToList();
            o.Append($"  {string.Join(", ", outs.Select(p => $"%{p.Name}_out"))} = hw.instance \"u\" @{module}({string.Join(", ", ports.Where(p => p.Input).Select(p => $"{p.Name}: %{p.Name}{(p.Type != Plain(p) ? "_typed" : "")}: {p.Type}"))}) -> ({string.Join(", ", outs.Select(p => $"{p.Name}: {p.Type}"))})\n");
            foreach (var p in outs.Where(p => known.Contains(p.Name) && p.Type != Plain(p))) o.Append($"  %{p.Name}_plain = hw.bitcast %{p.Name}_out : ({p.Type}) -> {Plain(p)}\n");
            var given = ports.Where(p => !p.Input).ToList();
            o.Append($"  hw.output {string.Join(", ", given.Select(p => $"%{p.Name}{(p.Type != Plain(p) ? "_plain" : "_out")}"))} : {string.Join(", ", given.Select(Plain))}\n}}\n");
            File.WriteAllText(Path.Combine(sub, $"{module}.mlir"), others.Insert(others.LastIndexOf('}'), o.ToString()));
            (string, string[])[] steps = [
                ("circt-opt", ["--symbol-dce", $"{module}.mlir", "-o", $"{module}.one.mlir"]),
                ("circt-opt", [$"--pass-pipeline={Again}", $"{module}.one.mlir", "-o", $"{module}.two.mlir"]),
                ("", []),
                ("circt-opt", [$"--pass-pipeline={Again}", $"{module}.three.mlir", "-o", $"{module}.again.mlir"]),
                ("arcilator", [$"{module}.again.mlir", "--emit-llvm", "--no-generate-driver", $"--state-file={module}.json", "-o", $"{module}.ll"]),
                ("llc", ["-O1", "--relocation-model=pic", "-filetype=obj", $"{module}.ll", "-o", $"{module}.o"])];
            Ran c;   // a step without a tool is InitialContents
            string Lost(string text) => OneModule().Matches(text).SelectMany(m => declared.Where(d => m.Value.Contains($" @{d.Module}(") && Regex.IsMatch(m.Value, $@"%{Regex.Escape(d.Name)}(_\w+)? = seq\.| = seq\.firmem "))).Select(d => d.Name).FirstOrDefault() ?? "";
            foreach (var (tool, options) in steps)
            {
                // Arcilator 1.166.1 lets registers that read a latch take its value from after the clock edge. An incomplete case makes a latch for CIRCT too.
                if (tool == "arcilator" && File.ReadLines(Path.Combine(sub, $"{module}.again.mlir")).FirstOrDefault(l => l.Contains(" = llhd.sig ")) is { } latch) return $"has a latch or a variable with several drivers ({latch.Trim().Split(' ')[0]})";
                if (tool == "") { File.WriteAllText(Path.Combine(sub, $"{module}.three.mlir"), InitialContents(File.ReadAllText(Path.Combine(sub, $"{module}.two.mlir")))); continue; }
                c = Sh([Tool(tool), .. options], sub, 120);
                if (c.Code == 0 && options[0] == "--symbol-dce" && Lost(File.ReadAllText(Path.Combine(sub, $"{module}.one.mlir"))) is { Length: > 0 } lost) return $"CIRCT loses the declared contents of {lost}";
                if (c.Code != 0) return $"{tool} {(c.Code == Ran.Late ? "takes too long" : c.Crashed ? "crashed" : Last(c.Text))}";
            }
            if (File.ReadAllText(Path.Combine(sub, $"{module}.ll")) is var ll && RuntimeCall().Match(ll) is { Success: true } call) return $"needs Arcilator's runtime ({call.Groups[1].Value})";
            c = Sh([Cxx, "-shared", $"{module}.o", "-o", $"{module}.so"], sub, 60); return c.Code == 0 ? "" : c.Text;
        }
    }

    [GeneratedRegex(@"^  hw\.module @t\(.*?^  }\n", RegexOptions.Multiline | RegexOptions.Singleline)] private static partial Regex TopModule();
    [GeneratedRegex(@"^module t\b[^;]*;", RegexOptions.Multiline)] private static partial Regex TestbenchHead();
    [GeneratedRegex(@"^ .* = hw\.instance ""([^""]+)"" (?:sym @\w+ )?@([\w$.]+)\(", RegexOptions.Multiline)] private static partial Regex Instance();
    [GeneratedRegex(@"^( *)(%[\w$.#-]+) = seq\.firreg (.*?) reset async (%[\w$.#-]+), (%[\w$.#-]+)(.*) : (.*)$", RegexOptions.Multiline)] private static partial Regex AsyncReset();
    [GeneratedRegex(@"(llhd\.coroutine|func\.func) @")] private static partial Regex Function();
    [GeneratedRegex(@"\bcall [^@\n]*@(arcRuntime\w*)")] private static partial Regex RuntimeCall();
    [GeneratedRegex(@"^( *)assign \{([\w, ]+)\} = ([^;]*);", RegexOptions.Multiline)] private static partial Regex Several();

    /// <summary>assign {a, b} = c in other words, because CIRCT's reader crashes if a is a net and b a variable.</summary>
    static string SeparateTargets(string text)
    {
        var n = 0;
        return Several().Replace(text, m =>
        {
            var names = m.Groups[2].Value.Split(',').Select(x => x.Trim()).ToList(); var whole = $"arc_whole{n++}";
            return $"{m.Groups[1].Value}wire [$bits({{{m.Groups[2].Value}}})-1:0] {whole} = {m.Groups[3].Value};"
                + string.Concat(names.Select((x, i) => $" assign {x} = {whole}[{(i + 1 < names.Count ? $"$bits({{{string.Join(", ", names.Skip(i + 1))}}})" : "0")} +: $bits({x})];"));
        });
    }

    /// <summary>The parts of a list that commas separate, outside of brackets.</summary>
    static List<string> Parts(string list)
    {
        List<string> o = []; int depth = 0, from = 0;
        for (var i = 0; i < list.Length; i++)
            if (list[i] is '<' or '(' or '{' or '[') depth++; else if (list[i] is '>' or ')' or '}' or ']') depth--;
            else if (list[i] == ',' && depth == 0) { o.Add(list[from..i].Trim()); from = i + 1; }
        if (list[from..].Trim() is { Length: > 0 } last) o.Add(last);
        return o;
    }

    /// <summary>
    /// Moves what a clocked process calculates out of it. CIRCT unrolls loops only in combinational logic, and Arcilator then refuses the process with the loop. The process
    /// keeps the wait for the edge and takes the results. An asynchronous reset counts only at the clock edge then: resets gets "module port" for those.
    /// </summary>
    static string BodiesApart(string ir, HashSet<string> resets)
    {
        var n = 0;
        return ClockedProcess().Replace(ir, m =>
        {
            string results = m.Groups["results"].Value, types = m.Groups["types"].Value, test = m.Groups["test"].Value, body = m.Groups["body"].Value; var name = results.Split(':')[0];
            if (LeavesProcess().IsMatch(body) || !body.Contains("^bb")) return m.Value;
            string[] signals = [.. Parts(m.Groups["given"].Value.Split(" : ")[0])], old = [.. Parts(m.Groups["old"].Value).Select(x => x.Split(':')[0])]; if (signals.Length != old.Length) return m.Value;
            bool Uses(string text, string value) => Regex.IsMatch(text, Regex.Escape(value) + @"(?![\w$.#-])");
            var clock = Enumerable.Range(0, signals.Length).Where(i => signals.Length == 1 || !Uses(body, signals[i])).ToList(); if (clock.Count != 1) return m.Value;
            // The lines of the test that belong to the clock. Those that also need the old value of a reset are left out.
            HashSet<string> others = [.. old.Where((_, i) => i != clock[0])], own = [old[clock[0]]]; List<string> kept = []; var edge = "";
            foreach (var line in test.Split('\n', StringSplitOptions.RemoveEmptyEntries))
            {
                var value = line.Trim().Split(' ')[0]; if (Uses(body, value)) return m.Value;
                if (others.Any(x => Uses(line[line.IndexOf('=')..], x))) { others.Add(value); continue; }
                kept.Add(line); if (own.Any(x => Uses(line[line.IndexOf('=')..], x))) { own.Add(value); edge = value; }
            }
            if (edge == "") return m.Value;
            var module = Regex.Matches(ir[..m.Index], @"^  hw\.module (?:private )?@([\w$.]+)\(", RegexOptions.Multiline)[^1].Groups[1].Value; foreach (var (x, i) in signals.Select((x, i) => (x, i))) if (i != clock[0]) resets.Add($"{module} {x.TrimStart('%')}");
            string first = m.Groups["first"].Value, wait = m.Groups["wait"].Value, second = m.Groups["second"].Value, apart = $"%arc_body{n++}"; var count = Parts(types).Count;
            string All(string of) => count == 1 ? of : string.Join(", ", Enumerable.Range(0, count).Select(i => $"{of}#{i}"));
            return $"    {apart}{(count > 1 ? $":{count}" : "")} = llhd.combinational -> {types} {{\n      cf.br {m.Groups["start"].Value}\n{Regex.Replace(body, Regex.Escape(wait) + @"\(", "^arc_end(")}"
                + $"    ^arc_end({m.Groups["values"].Value}):\n      llhd.yield {m.Groups["yields"].Value}\n    }}\n"
                + $"    {results} = llhd.process -> {types} {{\n{first}    {wait}({m.Groups["values"].Value}):\n      llhd.wait yield ({m.Groups["yields"].Value}), ({signals[clock[0]]} : i1), {second}({signals[clock[0]]} : i1)\n"
                + $"    {second}({old[clock[0]]}: i1):\n{string.Concat(kept.Select(l => l + "\n"))}      cf.cond_br {edge}, ^arc_take, {m.Groups["none"].Value}\n    ^arc_take:\n      cf.br {wait}({All(apart)} : {types})\n    }}\n";
        });
    }
    // The first block goes to the one that waits, which goes to the one that tests for the edge.
    [GeneratedRegex(@"^    (?<results>%\w+(?::\d+)?) = llhd\.process -> (?<types>[^\n]*) \{\n(?<first>      cf\.br (?<wait>\^bb\d+)\([^\n]*\n)    \k<wait>\((?<values>[^\n]*)\):[^\n]*\n      llhd\.wait yield \((?<yields>[^\n]*?)\), \([^()\n]*\), (?<second>\^bb\d+)\((?<given>[^\n]*)\)\n"
        + @"    \k<second>\((?<old>[^\n]*)\):[^\n]*\n(?<test>(?:      %[^\n]*\n)*)      cf\.cond_br %[\w#]+, (?<start>\^bb\d+), (?<none>\k<wait>\([^\n]*)\n(?<body>    \k<start>:.*?)^    \}\n", RegexOptions.Multiline | RegexOptions.Singleline)] private static partial Regex ClockedProcess();
    [GeneratedRegex(@"llhd\.(wait|halt|drv|current_time)|\bsim\.|\bcall\b")] private static partial Regex LeavesProcess();

    /// <summary>Without the references to variables inside of modules that t reads by their names. They are outputs of the module here, and keep CIRCT from making registers of the variables.</summary>
    static string WithoutReferences(string ir)
    {
        static bool Kept(string port) => !port.Contains("!llhd.ref<");
        List<bool> keeps = [];   // for each output of the module that these lines belong to
        return string.Join('\n', ir.Split('\n').Select(line =>
        {
            if (line.StartsWith("  hw.module "))
            {
                int from = line.IndexOf('(') + 1, to = Closing(line, from); var ports = Parts(line[from..to]); keeps = [.. ports.Where(p => p.StartsWith("out ")).Select(Kept)];
                return $"{line[..from]}{string.Join(", ", ports.Where(p => p.StartsWith("in ") || Kept(p)))}{line[to..]}";
            }
            if (line.StartsWith("    hw.output ") && keeps.Contains(false))
            {
                var both = line[14..].Split(" : "); string Some(string list) => string.Join(", ", Parts(list).Where((_, i) => keeps[i]));
                return keeps.Contains(true) ? $"    hw.output {Some(both[0])} : {Some(both[1])}" : "    hw.output";
            }
            if (line.Contains(" = hw.instance ") && line.IndexOf(" -> (", StringComparison.Ordinal) is > 0 and var arrow && !Kept(line[arrow..]))
            {
                var equals = line.IndexOf(" = ", StringComparison.Ordinal); int from = arrow + 5, to = Closing(line, from); var outs = Parts(line[from..to]); var results = Parts(line[..equals]).Where((_, i) => Kept(outs[i])).ToList();
                return $"    {(results.Count > 0 ? $"{string.Join(", ", results)} = " : "")}{line[(equals + 3)..from]}{string.Join(", ", outs.Where(Kept))}{line[to..]}";
            }
            return line;
        }));
    }

    /// <summary>
    /// Variables that an initial block fills, such as memories. CIRCT keeps that block as a process of its own, and Arcilator refuses it. Here it becomes a constant.
    /// If clocked logic stores there too, the constant counts until the first clock edge, at which the register takes all of it.
    /// </summary>
    static string InitialContents(string ir)
    {
        const string end = @"(?![\w$.#-])"; var n = 0;
        return OneModule().Replace(ir, whole =>
        {
            var text = whole.Value;
            foreach (Match m in FillingProcess().Matches(text))
            {
                string results = m.Groups["results"].Value, block = m.Value, more = ""; var types = Parts(m.Groups["types"].Value); var ok = true; List<(string Old, string New)> changes = [];
                for (var i = 0; i + 1 < types.Count; i += 2)
                {
                    var type = types[i]; var width = Width(type); var filled = Regex.Match(text, $@"^    llhd\.assign (%[\w.-]+), {results}#{i} if {results}#{i + 1} : .*\n", RegexOptions.Multiline); if (!filled.Success || width < 0) { ok = false; break; }
                    string memory = Regex.Escape(filled.Groups[1].Value), me = $"%arc_fill{n++}";
                    if (Regex.Match(text, $@"^    (%[\w.-]+) = llhd\.prb {memory} : ", RegexOptions.Multiline) is { Success: true } read)
                    {
                        var now = Regex.Replace(block, Regex.Escape(read.Groups[1].Value) + end, me + "_empty");
                        if (now != block) { block = now; more += $"    {me}_zero = hw.constant 0 : i{width}\n    {me}_empty = hw.bitcast {me}_zero : (i{width}) -> {type}\n"; }
                    }
                    if (Regex.Match(text, $@"^    llhd\.assign {memory}, (%[\w.-]+) : .*\n", RegexOptions.Multiline) is not { Success: true } stored) continue;
                    var register = stored.Groups[1].Value; var kept = Regex.Match(text, $@"^    {Regex.Escape(register)} = seq\.firreg (.* clock (%[\w.-]+).*)\n", RegexOptions.Multiline); if (!kept.Success || kept.Value.Contains(" reset ")) { ok = false; break; }
                    changes.Add((filled.Value, ""));
                    changes.Add((kept.Value, $"    {me}_register = seq.firreg {kept.Groups[1].Value}\n    {me}_true = hw.constant true\n    {me}_started = seq.firreg {me}_true clock {kept.Groups[2].Value} : i1\n    {register} = comb.mux {me}_started, {me}_register, {results}#{i} : {type}\n"));
                }
                // Only constants may go in, because what an initial block reads later changes nothing.
                HashSet<string> inside = [.. Regex.Matches(block, @"(%[\w$.-]+)(?::\d+)?(?: =|: )").Select(x => x.Groups[1].Value)], constants = [.. Regex.Matches(text + more, @"^    (%[\w$.-]+) = hw\.(?:constant|aggregate_constant|bitcast %arc_)", RegexOptions.Multiline).Select(x => x.Groups[1].Value)];
                if (!ok || Regex.Matches(block, @"%[\w$.-]+").Any(x => !inside.Contains(x.Value) && !constants.Contains(x.Value))) continue;
                text = text.Replace(m.Value, more + block.Replace("llhd.process", "llhd.combinational").Replace("llhd.halt", "llhd.yield"));
                foreach (var (old, other) in changes) text = text.Replace(old, other);
            }
            return text;
        });
    }
    [GeneratedRegex(@"^  hw\.module .*?^  }\n", RegexOptions.Multiline | RegexOptions.Singleline)] private static partial Regex OneModule();
    [GeneratedRegex(@"^    (?<results>%\w+):\d+ = llhd\.process -> (?<types>[^\n]*) \{\n(?:(?!    \}\n|      llhd\.(?:wait|drv|current_time)|      sim\.)[^\n]*\n)*      llhd\.halt [^\n]*\n    \}\n", RegexOptions.Multiline)] private static partial Regex FillingProcess();

    /// <summary>Arrays that are declared with contents other than 0. CIRCT 1.166.1 forgets those of an array that a clocked process writes, without a word.</summary>
    static List<(string Module, string Name)> DeclaredContents(string moore)
    {
        List<(string, string)> found = [];
        foreach (Match module in MooreModule().Matches(moore))
        {
            var made = MooreValue().Matches(module.Value).DistinctBy(m => m.Groups[1].Value).ToDictionary(m => m.Groups[1].Value, m => m.Groups[2].Value);
            bool Zero(string value) => made.TryGetValue(value, out var how)
                && (how.StartsWith("moore.constant ") ? how.StartsWith("moore.constant 0 ") : Regex.IsMatch(how, @"^moore\.(array_create|struct_create|concat|replicate|packed_to_sbv|sbv_to_packed) ") && Regex.Matches(how.Split(" : ")[0], @"%[\w$.-]+").All(m => Zero(m.Value)));
            foreach (var (name, how) in made)
                if (Regex.Match(how, @"^moore\.variable (%[\w$.-]+) : <u?array<") is { Success: true } start && !Zero(start.Groups[1].Value)) found.Add((module.Groups[1].Value, name[1..]));
        }
        return found;
    }
    [GeneratedRegex(@"^  moore\.module (?:private )?@([\w$.-]+)\(.*?^  }\n", RegexOptions.Multiline | RegexOptions.Singleline)] private static partial Regex MooreModule();
    [GeneratedRegex(@"^    (%[\w$.-]+) = (moore\.[^\n]*)", RegexOptions.Multiline)] private static partial Regex MooreValue();

    static List<Port> Ports(string ir, string module)
    {
        var at = ir.IndexOf($" @{module}(", StringComparison.Ordinal); if (at < 0) throw new Failed($"no module {module} in CIRCT's output");
        at += module.Length + 3;
        return [.. Parts(ir[at..Closing(ir, at)]).Select(p => { var c = p.IndexOf(" : ", StringComparison.Ordinal); var type = p[(c + 3)..].Trim(); return new Port(p[..c].Split(' ')[1].TrimStart('%'), type.EndsWith('}') ? type[..type.LastIndexOf('{')].Trim() : type, p.StartsWith("in ")); })];
    }

    /// <summary>The number of bits of a type, or -1 if a waveform can't have it as one value.</summary>
    static int Width(string type)
    {
        if (type == "!seq.clock") return 1;
        if (type[0] == 'i' && int.TryParse(type[1..], out var n)) return n;
        foreach (var kind in new[] { "!hw.array<", "!hw.struct<" })
        {
            if (!type.StartsWith(kind)) continue;
            var inside = type[kind.Length..^1];
            if (kind == "!hw.array<") { var x = inside.IndexOf('x'); return int.Parse(inside[..x]) * Width(inside[(x + 1)..]); }
            return Parts(inside).Sum(p => Width(p[(p.IndexOf(':') + 1)..].Trim()));
        }
        return -1;
    }

    /// <summary>The waveforms of a run (VCD).</summary>
    sealed class Waves
    {
        readonly Dictionary<string, (string Id, int Bits)> all = []; readonly string file;
        /// <summary>Reads the names. generate blocks are core_0 here, as in CIRCT, and not core[0].</summary>
        public Waves(string file)
        {
            this.file = file; List<string> scope = [];
            foreach (var line in File.ReadLines(file))
            {
                var p = line.Split(' ', StringSplitOptions.RemoveEmptyEntries);
                if (p is ["$scope", _, var name, ..]) scope.Add(name.Replace("[", "_").Replace("]", ""));
                else if (p is ["$upscope", ..]) scope.RemoveAt(scope.Count - 1);
                else if (p is ["$var", _, var bits, var id, var v, ..]) all.TryAdd($"{string.Join(".", scope)}.{v.Split('[')[0]}", (id, int.Parse(bits)));
                else if (p is ["$enddefinitions", ..]) break;
            }
        }
        public string? Find(string scope, string name, int bits) => all.Where(a => a.Key.EndsWith($"{scope}.{name}") && (a.Key.Length == scope.Length + name.Length + 1 || a.Key[^(scope.Length + name.Length + 2)] == '.') && a.Value.Bits == bits).Select(a => a.Value.Id).FirstOrDefault();

        /// <summary>The changes of these signals, by time.</summary>
        public List<(long Time, List<(string Id, string Bits)> Changes)> Changes(HashSet<string> ids)
        {
            List<(long, List<(string, string)>)> o = []; var inside = false;
            foreach (var line in File.ReadLines(file))
            {
                if (!inside) { inside = line.StartsWith("$enddefinitions"); continue; }
                if (line.Length == 0 || line[0] == '$') continue;
                if (line[0] == '#') { o.Add((long.Parse(line[1..]), [])); continue; }
                var (id, bits) = line[0] == 'b' && line.IndexOf(' ') is var s ? (line[(s + 1)..], line[1..s]) : (line[1..], line[..1]);
                if (!ids.Contains(id)) continue;
                if (o.Count == 0) o.Add((0, []));
                o[^1].Item2.Add((id, bits));
            }
            return o;
        }
    }

    /// <summary>Runs the modules of units.txt with the recorded inputs, and prints the first wrong output. It runs in a process of its own.</summary>
    public static unsafe int Replay(string folder)
    {
        var sub = Path.Combine(folder, "arcilator"); var waves = new Waves(Path.Combine(sub, "recorded", "dump.vcd"));
        foreach (var unit in File.ReadLines(Path.Combine(sub, "units.txt")))
        {
            var p = unit.Split(' '); string scope = p[0], module = p[1];
            using var state = JsonDocument.Parse(File.ReadAllText(Path.Combine(sub, $"{module}.json"))); var model = state.RootElement.EnumerateArray().First(m => m.GetProperty("name").GetString() == "arc_top");
            var library = NativeLibrary.Load(Path.Combine(sub, $"{module}.so"));
            delegate* unmanaged<byte*, void> Entry(string which) => model.GetProperty(which).GetString() is { Length: > 0 } name ? (delegate* unmanaged<byte*, void>)NativeLibrary.GetExport(library, name) : null;
            delegate* unmanaged<byte*, void> initial = Entry("initialFnSym"), eval = Entry("evalFnSym");
            var size = model.GetProperty("numStateBytes").GetInt32(); var memory = (byte*)NativeMemory.AlignedAlloc((nuint)size + 64, 64); new Span<byte>(memory, size + 64).Clear();
            Dictionary<string, List<(string Kind, string Name, int Bits, int At)>> ports = [];
            foreach (var port in p[2..])
            {
                var f = port.Split(':'); var place = model.GetProperty("states").EnumerateArray().First(s => s.GetProperty("name").GetString() == f[1] && s.GetProperty("type").GetString() == (f[0] == "out" ? "output" : "input"));
                var id = waves.Find(scope, f[1], int.Parse(f[2]))!; if (!ports.TryGetValue(id, out var same)) ports[id] = same = [];
                same.Add((f[0], f[1], int.Parse(f[2]), place.GetProperty("offset").GetInt32()));   // several ports may share one signal
            }
            var steps = waves.Changes([.. ports.Keys]); Dictionary<string, string> now = [];
            // Before its first edge a clock hasn't stored a reset yet. A reset that becomes active later could count too late, see BodiesApart.
            var quiet = ports.Where(x => x.Value.Any(y => y.Kind == "clock")).Select(x => x.Key).ToHashSet(); var resets = ports.Where(x => x.Value.Any(y => y.Kind == "reset")).Select(x => x.Key).ToHashSet(); HashSet<string> released = [];
            for (var i = 0; i < steps.Count; i++)
            {
                var changes = steps[i].Changes; foreach (var (id, bits) in changes) now[id] = bits;
                void Set(bool clocks) { foreach (var (id, bits) in changes) foreach (var port in ports[id]) if (port.Kind != "out" && (i == 0 || port.Kind == "clock" == clocks)) Write(memory + port.At, port.Bits, bits); }
                // What a clock edge stores is what was there before. Everything else changes after the edge.
                Set(true); if (i == 0 && initial != null) initial(memory);
                eval(memory); Set(false); eval(memory);
                if (i == steps.Count - 1 || changes.Any(c => released.Contains(c.Id))) break;   // $finish may stop a time step in the middle
                if (i > 0) { quiet.ExceptWith(changes.Where(c => c.Bits == "1").Select(c => c.Id)); released.UnionWith(changes.Select(c => c.Id).Where(resets.Contains)); }
                if (quiet.Count > 0) continue;
                foreach (var (id, bits) in now)
                    foreach (var port in ports[id].Where(x => x.Kind == "out"))
                        if (Read(memory + port.At, port.Bits) is var got && got != bits.TrimStart('0').PadLeft(1, '0')) { Console.WriteLine($"{scope}.{port.Name} ({module}) at {steps[i].Time}: VeloSim {bits.TrimStart('0').PadLeft(1, '0')}, Arcilator {got}"); return 0; }
            }
        }
        return 0;
    }

    static unsafe void Write(byte* to, int width, string bits)
    {
        new Span<byte>(to, (width + 7) / 8).Clear();
        for (var i = 0; i < bits.Length; i++) if (bits[^(i + 1)] == '1') to[i / 8] |= (byte)(1 << i % 8);
    }
    static unsafe string Read(byte* from, int width)
    {
        var o = new char[width]; for (var i = 0; i < width; i++) o[width - 1 - i] = (from[i / 8] >> i % 8 & 1) == 1 ? '1' : '0';
        return new string(o).TrimStart('0').PadLeft(1, '0');
    }
}
