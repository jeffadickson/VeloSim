using System.Text.RegularExpressions;

namespace RandomDesigns;

/// <summary>
/// The clock edges after which a signal can change: P rising, N falling, D the divided clock, Q the second clock, T 4 time units after an
/// edge. With p and n it changes at once with the rising or falling edge, so that nothing may read it at that edge.
/// </summary>
[Flags]
public enum Edges { None = 0, P = 1, N = 2, D = 4, Q = 8, T = 16, p = 32, n = 64, AtOnce = p | n }

public abstract class Ty
{
    public int W;          // bits, 0 for an unpacked type
    public bool Signed;
    public abstract string Decl();
}

/// <summary>A type with a dimension of its own, declared as [n-1+off:off] or [off:off+n-1].</summary>
public abstract class Ranged : Ty
{
    public int Off; public bool Asc, Short = true;
    protected string Rng(int n) => Asc ? $"[{Off}:{Off + n - 1}]" : $"[{Off + n - 1}:{Off}]";
    public string Bounds(int n) => Rng(n);

    /// <summary>The declared index of position i, a number or an expression.</summary>
    public string At(string i) => Off == 0 ? i : i.All(char.IsAsciiDigit) ? (int.Parse(i) + Off).ToString() : $"({i} + {Off})";
    public string At(int i) => (i + Off).ToString();
    public string Part(int hi, int lo) => Asc ? $"[{lo + Off}:{hi + Off}]" : $"[{hi + Off}:{lo + Off}]";
}

public class Vec : Ranged
{
    public readonly bool Param; public readonly string? Word;   // width W of the module; name of the type
    public Vec(int w, bool signed = false, bool param = false, string? word = null) { W = w; Signed = signed; Param = param; Word = word; }
    public override string Decl() =>
        Word ?? (Param ? $"logic {(Signed ? "signed " : "")}[W-1:0]" : W == 1 && !Signed ? "logic" : $"logic {(Signed ? "signed " : "")}{Rng(W)}");
}

public sealed class En(string name, int w, List<(string Name, System.Numerics.BigInteger Value)> labels, bool signed) : Vec(w, signed, word: name)
{
    public readonly List<(string Name, System.Numerics.BigInteger Value)> Labels = labels;
}

/// <summary>A type of n elements: packed vectors, packed structures or, unpacked, anything.</summary>
public abstract class Several : Ranged { public int N; public Ty E = null!; }

public sealed class Pk : Several
{
    // An element of a named type keeps its sign.
    public Pk(int n, int ew, Vec? e = null) { N = n; E = e ?? new Vec(ew); W = n * E.W; }
    public override string Decl() => ((Vec)E).Word is { } word ? $"{word} {Rng(N)}" : $"logic {Rng(N)}[{E.W - 1}:0]";
}

public sealed class PkSt : Several
{
    public PkSt(int n, St e) { N = n; E = e; W = n * e.W; }
    public override string Decl() => $"{E.Decl()} {Rng(N)}";
}

public sealed class Ua : Several
{
    public Ua(int n, Ty e) { N = n; E = e; }
    public override string Decl() => E.Decl();
}

/// <summary>A named type with fields: a packed structure, a packed union or an unpacked structure.</summary>
public abstract class Fielded(string name, List<(string Name, Ty Type)> fields) : Ty
{
    public readonly List<(string Name, Ty Type)> Fields = fields;
    public override string Decl() => name;
}

public sealed class St : Fielded { public St(string name, List<(string, Ty)> fields) : base(name, fields) => W = Fields.Sum(f => f.Type.W); }
public sealed class Un : Fielded { public Un(string name, List<(string, Ty)> fields) : base(name, fields) => W = Fields[0].Type.W; }
public sealed class Us(string name, List<(string, Ty)> fields) : Fielded(name, fields);

public sealed class Sig(string name, Ty t, Edges src = Edges.None, string kind = "comb")
{
    public string Name = name; public readonly Ty T = t; public Edges Src = src; public readonly string Kind = kind;
    public bool Free; public bool? Started;          // of a signal that nothing in its module writes
    public (string Kind, char Last, string? Tail) Wait;
    public string Decl() => $"{T.Decl()} {Name}" + (T is Ua u ? u is { Off: 0, Asc: false, Short: true } ? $" [{u.N}]" : $" {u.Bounds(u.N)}" : "");
}

/// <summary>A function or, with Out, one that writes its last argument.</summary>
public sealed record Fn(string Name, List<Ty> Args, Ty? Ret, Ty? Out = null) { public List<Sig> Reads = []; }

/// <summary>What the parent of a module has to know about it.</summary>
public sealed class Mod(string name)
{
    public readonly string Name = name; public int W = 8;
    public readonly List<Fn> Funcs = []; public List<Fn> Own = [];
    public List<(string Name, int W, bool Signed)> Params = []; public List<(string Name, int W)> Masks = [];
    public List<Sig> Ins = [], Outs = [], Ties = [], Inner = []; public string? Port;
    public bool Latch, Late, Up, Inverts, Low, Reset, Inverted;
    public Clocks Clocks = new();
}

/// <summary>Names for the clocks of a module. P ticks with clk, G sometimes, D is divided. All: vectors of P and G clocks.</summary>
public sealed class Clocks
{
    public List<string> P = ["clk"], G = [], D = []; public List<(string Name, int N)> All = []; public List<Sig> Data = [];
    public List<Action<Ctx, Ctx>> Make = [];         // conditions, written when all signals are known
}

/// <summary>What an expression may read, and what it did read, in that order.</summary>
public sealed class Ctx(IEnumerable<Sig> sigs, List<Fn>? funcs = null, List<(string Name, Ty Type)>? locals = null, List<(string Name, int N)>? loops = null)
{
    public List<Sig> Sigs = [.. sigs]; public List<Fn> Funcs = funcs ?? []; public List<(string Name, Ty Type)> Locals = locals ?? []; public List<(string Name, int N)> Loops = loops ?? [];
    public OrderedDictionary<string, Sig> Read = [];
    public Ctx With(IEnumerable<Sig>? sigs = null, List<(string, Ty)>? locals = null, List<(string, int)>? loops = null) =>
        new(sigs ?? Sigs, Funcs, locals ?? [.. Locals], loops ?? [.. Loops]) { Read = Read };
    public Edges Sources() => Read.Values.Aggregate(Edges.None, (e, s) => e | s.Src);
}

public static partial class Ask
{
    public static bool Packed(this Ty t) => t is not (Ua or Us);
    /// <summary>A vector that isn't an enumeration.</summary>
    public static bool Number(this Ty t) => t is Vec and not En;
    public static bool Param(this Ty t) => t is Vec { Param: true };
    public static string? Word(this Ty t) => (t as Vec)?.Word;
    /// <summary>A vector of which bits can be selected.</summary>
    public static bool Bits(this Ty t) => t is Vec { Param: false, Word: null, W: > 1 } and not En;
    /// <summary>A default of another type is applied to each enumeration inside, which needs a cast then.</summary>
    public static bool HoldsEnum(this Ty t) => t switch { En => true, Several s => s.E.HoldsEnum(), Fielded f => f.Fields.Any(x => x.Type.HoldsEnum()), _ => false };
    public static bool Within(this Edges e, Edges all) => (e & ~all) == 0;
    /// <summary>A range, of which nothing can be selected.</summary>
    public static bool IsPart(string name) => PartAtEnd().IsMatch(name);
    public static bool IsName(string x) => Name().IsMatch(x);
    public static IEnumerable<string> In(this IEnumerable<string> lines, int by = 2) => lines.Select(l => new string(' ', by) + l);
    [GeneratedRegex(@":[^\[\]]*\]\z")] private static partial Regex PartAtEnd();
    [GeneratedRegex(@"\A[A-Za-z_][A-Za-z_0-9]*\z")] private static partial Regex Name();
}
