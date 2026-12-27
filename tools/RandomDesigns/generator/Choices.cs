using System.Numerics;

namespace RandomDesigns;

/// <summary>
/// All random choices of one design. They are those of Python's random.Random(seed), so that a seed gives the design it gave when the
/// generator was a Python program. A list of choices can be replayed instead: when it ends, or a choice doesn't fit, the first possibility counts.
/// </summary>
public sealed class Choices
{
    const int Size = 624;
    readonly uint[] state = new uint[Size];
    int next = Size;
    readonly IReadOnlyList<BigInteger>? replay;
    int at;
    readonly bool goesOn;

    /// <summary>What was chosen so far.</summary>
    public List<BigInteger> Made { get; } = [];

    public Choices(IReadOnlyList<BigInteger> replay) => this.replay = replay;

    /// <summary>Replays a list, and goes on with random choices when it ends. A choice that is too large counts modulo what is possible.</summary>
    public Choices(IReadOnlyList<BigInteger> replay, BigInteger seed) : this(seed) { this.replay = replay; goesOn = true; }

    public Choices(BigInteger seed)
    {
        var key = new List<uint>();
        for (seed = BigInteger.Abs(seed); seed > 0; seed >>= 32) key.Add((uint)(seed & uint.MaxValue));
        if (key.Count == 0) key.Add(0);
        state[0] = 19650218;
        for (var k = 1; k < Size; k++) state[k] = 1812433253u * (state[k - 1] ^ (state[k - 1] >> 30)) + (uint)k;
        int i = 1, j = 0;
        for (var k = Math.Max(Size, key.Count); k > 0; k--)
        {
            state[i] = (state[i] ^ ((state[i - 1] ^ (state[i - 1] >> 30)) * 1664525u)) + key[j] + (uint)j;
            if (++i >= Size) { state[0] = state[Size - 1]; i = 1; }
            if (++j >= key.Count) j = 0;
        }
        for (var k = Size - 1; k > 0; k--)
        {
            state[i] = (state[i] ^ ((state[i - 1] ^ (state[i - 1] >> 30)) * 1566083941u)) - (uint)i;
            if (++i >= Size) { state[0] = state[Size - 1]; i = 1; }
        }
        state[0] = 0x80000000u;
    }

    uint Word()
    {
        if (next >= Size)
        {
            for (var k = 0; k < Size; k++)
            {
                var y = (state[k] & 0x80000000u) | (state[(k + 1) % Size] & 0x7fffffffu);
                state[k] = state[(k + 397) % Size] ^ (y >> 1) ^ ((y & 1) != 0 ? 0x9908b0dfu : 0u);
            }
            next = 0;
        }
        var x = state[next++];
        x ^= x >> 11; x ^= (x << 7) & 0x9d2c5680u; x ^= (x << 15) & 0xefc60000u;
        return x ^ (x >> 18);
    }

    BigInteger Keep(BigInteger limit, Func<BigInteger> make)
    {
        var v = replay is null || (goesOn && at >= replay.Count) ? make() : at < replay.Count ? replay[at] : 0;
        at++;
        if (v >= limit) v = goesOn ? v % limit : 0;
        Made.Add(v);
        return v;
    }

    BigInteger Raw(int bits)
    {
        BigInteger v = 0;
        for (var shift = 0; bits > 0; shift += 32, bits -= 32) v |= (BigInteger)(Word() >> Math.Max(0, 32 - bits)) << shift;
        return v;
    }

    /// <summary>A number from 0 up to but not including 1.</summary>
    public double Fraction() =>
        (double)Keep(BigInteger.One << 53, () => { ulong a = Word() >> 5, b = Word() >> 6; return a * 67108864 + b; }) / 9007199254740992.0;

    public BigInteger Bits(int bits) => Keep(BigInteger.One << bits, () => Raw(bits));

    /// <summary>A number from 0 up to but not including n.</summary>
    public int Below(int n) => (int)Keep(n, () =>
    {
        var bits = 32 - int.LeadingZeroCount(n);
        BigInteger v;
        do v = Raw(bits); while (v >= n);
        return v;
    });

    public int Between(int first, int last) => first + Below(last - first + 1);
    public T One<T>(IReadOnlyList<T> of) => of[Below(of.Count)];
    public char One(string of) => of[Below(of.Length)];

    public void Shuffle<T>(List<T> x)
    {
        for (var i = x.Count - 1; i > 0; i--) { var j = Below(i + 1); (x[i], x[j]) = (x[j], x[i]); }
    }

    /// <summary>Some of the elements, each once. The two ways are Python's, which depend on the counts.</summary>
    public List<T> Some<T>(IReadOnlyList<T> of, int count)
    {
        var room = 21;
        if (count > 5) room += (int)Math.Pow(4, Math.Ceiling(Math.Log(count * 3, 4)));
        var result = new List<T>(count);
        if (of.Count <= room)
        {
            var pool = of.ToList();
            for (var i = 0; i < count; i++) { var j = Below(of.Count - i); result.Add(pool[j]); pool[j] = pool[of.Count - i - 1]; }
            return result;
        }
        var used = new HashSet<int>();
        for (var i = 0; i < count; i++)
        {
            int j;
            // A replayed list may give the same number for ever, so a used one moves on to the next free one then.
            do j = Below(of.Count); while (used.Contains(j) && (replay is null || (goesOn && at >= replay.Count)));
            while (!used.Add(j)) j = (j + 1) % of.Count;
            result.Add(of[j]);
        }
        return result;
    }
}
