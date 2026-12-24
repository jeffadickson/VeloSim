namespace VeloSim;

public static class FourStateArithmetic
{
    public static FourStateWord Increment(FourStateWord operand, int width, bool strictSystemVerilog = false)
    {
        if (operand.Width is < 1 or > 64 || width is < 1 or > 64) throw new ArgumentException("Invalid arithmetic word width.");
        var mask = width == 64 ? ulong.MaxValue : (1UL << width) - 1;
        if (strictSystemVerilog && !operand.IsKnown) return new(width, 0, mask);
        var source = FourStateCodec.Resize(operand, width); ulong value = 0, x = 0;
        // Sets of possible binary carries and input bits; this oracle never calls native arithmetic.
        // A set of binary digits is a two-bit mask: bit 0 when it holds 0, bit 1 when it holds 1.
        const int hasZero = 1, hasOne = 2, hasBoth = hasZero | hasOne;
        int carries = hasOne;
        for (int bit = 0; bit < width; bit++)
        {
            int inputs = FourStateCodec.BitAt(source, bit) switch { ScalarValue.Zero => hasZero, ScalarValue.One => hasOne, _ => hasBoth };
            int sums = 0, nextCarries = 0;
            for (int a = 0; a <= 1; a++)
                for (int carry = 0; carry <= 1; carry++)
                    if ((inputs & (1 << a)) != 0 && (carries & (1 << carry)) != 0) { sums |= 1 << ((a + carry) % 2); nextCarries |= 1 << ((a + carry) / 2); }
            if (sums == hasBoth) x |= 1UL << bit; else if (sums == hasOne) value |= 1UL << bit;
            carries = nextCarries;
        }
        return new(width, value, x);
    }
    public static FourStateWord ResetIncrement(FourStateWord operand, FourStateWord activeLowReset, int width, bool proceduralIf, bool strictSystemVerilog)
    {
        if (activeLowReset.Width != 1) throw new ArgumentException("Reset must be scalar.");
        var next = Increment(operand, width, strictSystemVerilog); var reset = FourStateCodec.BitAt(activeLowReset, 0);
        if (reset == ScalarValue.Zero) return new(width);
        if (reset == ScalarValue.One || proceduralIf) return next;
        return new(width, 0, next.Value | next.XMask | next.ZMask);
    }
}
