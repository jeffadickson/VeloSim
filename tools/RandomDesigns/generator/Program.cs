using System.Globalization;
using System.Numerics;
using RandomDesigns;

// Writes one random SystemVerilog design that is legal, free of races and never reads an unset value. See README.md of RandomDesigns.
//     generator SEED [--size 1.0] [--four] [--plain] [--known-faults] [--with objects,buses] > t.sv
//     generator SEED --count N --to FOLDER     N designs from SEED on, as FOLDER/SEED.sv
BigInteger? seed = null; double size = 1; int count = 0; string folder = "", with = ""; HashSet<string> set = [];
for (var i = 0; i < args.Length; i++)
{
    var value = i + 1 < args.Length ? args[i + 1] : "";
    switch (args[i])
    {
        case "--size" when double.TryParse(value, CultureInfo.InvariantCulture, out size): i++; break;
        case "--count" when int.TryParse(value, out count): i++; break;
        case "--to" when value != "": folder = value; i++; break;
        case "--with" when value != "": with = value; i++; break;
        case "--four" or "--plain" or "--known-faults": set.Add(args[i]); break;
        case var a when seed is null && BigInteger.TryParse(a, out var n): seed = n; break;
        default: Console.Error.WriteLine($"generator: can't use {args[i]}"); return 2;
    }
}
if (seed is not { } first || count > 0 && folder == "") { Console.Error.WriteLine("generator SEED [--size 1.0] [--four] [--plain] [--known-faults] [--count N --to FOLDER]"); return 2; }

string Make(BigInteger s) => new Gen(new Choices(s), s, size, set.Contains("--four"), set.Contains("--known-faults"), set.Contains("--plain"), with).Design();
Exception? failed = null;
// Expressions and statements nest, so the stack is larger than usual.
var work = new Thread(() =>
{
    try
    {
        if (count == 0) { using var o = Console.OpenStandardOutput(); o.Write(System.Text.Encoding.UTF8.GetBytes(Make(first))); return; }
        Directory.CreateDirectory(folder);
        for (var i = 0; i < count; i++) File.WriteAllText(Path.Combine(folder, $"{first + i}.sv"), Make(first + i));
    }
    catch (Exception e) { failed = e; }
}, 256 << 20);
work.Start(); work.Join();
if (failed is null) return 0;
Console.Error.WriteLine($"generator: {failed}"); return 1;
