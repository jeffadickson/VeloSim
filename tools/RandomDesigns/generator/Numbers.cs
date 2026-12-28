using System.Numerics;

namespace RandomDesigns;

/// <summary>Multipliers, dividers and floating point numbers of any width. The right answers come from whole numbers without a limit.</summary>
public sealed partial class Hardware
{
    static string Wide(int w, BigInteger v) => $"{w}'h{(v & ((BigInteger.One << w) - 1)).ToString("x").TrimStart('0').PadLeft(1, '0')}";
    BigInteger Bits(int w) { var v = BigInteger.Zero; for (var i = 0; i < w; i += 64) v = v << 64 | body.Next(); return v & (BigInteger.One << w) - 1; }
    static BigInteger Sign(BigInteger v, int w) => v >> (w - 1) == 1 ? v - (BigInteger.One << w) : v;
    /// <summary>A number of w bits that is often one where things change: 0, 1, all ones, only the first bit, few or many zeros in front.</summary>
    BigInteger Edgy(int w) => body.Below(10) switch { 0 => 0, 1 => 1, 2 => (BigInteger.One << w) - 1, 3 => BigInteger.One << (w - 1), 4 => (BigInteger.One << (w - 1)) - 1, 5 or 6 => Bits(w) >> body.Below(w), _ => Bits(w) };

    void Store(string name, int w, IReadOnlyList<BigInteger> of)
    {
        Line("  initial begin");
        for (var i = 0; i < of.Count; i += 4) Line("    " + string.Join(" ", Enumerable.Range(i, Math.Min(4, of.Count - i)).Select(k => $"{name}[{k}] = {Wide(w, of[k])};")));
        Line("  end");
    }

    /// <summary>The testbench of a unit that gets a and b with start and answers with done: x and y.</summary>
    void Unit(string use, int wa, int wb, int wx, int wy, List<BigInteger> a, List<BigInteger> b, List<BigInteger> x, List<BigInteger> y, int clocks)
    {
        Bench(a.Count * (clocks + 4) + 50);
        Line($"  localparam int OPS = {a.Count};\n  logic start = 0;\n  logic [{wa - 1}:0] a = '0;\n  logic [{wb - 1}:0] b = '0;\n  wire done;\n  wire [{wx - 1}:0] x;\n  wire [{wy - 1}:0] y;\n  logic [{wa - 1}:0] as [0:OPS-1];\n  logic [{wb - 1}:0] bs [0:OPS-1];\n  logic [{wx - 1}:0] xs [0:OPS-1];\n  logic [{wy - 1}:0] ys [0:OPS-1];\n  {use}");
        Store("as", wa, a); Store("bs", wb, b); Store("xs", wx, x); Store("ys", wy, y);
        Line($$"""
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                for (int i = 0; i < OPS; i++) begin
                  a = as[i]; b = bs[i]; start = 1;
                  @(negedge clk);
                  start = 0;
                  {{(body.P(0.5) ? "a = '0; b = '0;" : "")}}
                  while (!done) @(negedge clk);
                  check(i * 10, 64'(x), 64'(xs[i]));
                  check(i * 10 + 1, 64'({64'd0, x} >> 64), 64'({64'd0, xs[i]} >> 64));
                  check(i * 10 + 2, 64'(y), 64'(ys[i]));
                  if (i % 8 == 1) $display("%0d %h %h", i, x, y);
                end
            """);
        Finish(); Line("  end\nendmodule");
    }

    /// <summary>A multiplier: the operator, one bit in each clock, rows of adders, or Booth's way with two bits at a time.</summary>
    void Multiplier()
    {
        int wa = Size("A", 1, 2, 3, 7, 8, 13, 16, 17, 24, 31, 32, 33, 48, 63, 64), wb = Size("B", 1, 2, 3, 7, 8, 13, 16, 17, 24, 31, 32, 33, 48, 63, 64), style = Size("STYLE", 0, 1, 2, 3), signs = Size("SIGNED", 0, 1), async = Size("ASYNC", 0, 1), count = Size("OPS", Range(1, 60));
        List<BigInteger> a = [], b = [], x = [], y = [];
        for (var i = 0; i < count; i++) { BigInteger p = Edgy(wa), q = Edgy(wb); a.Add(p); b.Add(q); var r = signs == 1 ? Sign(p, wa) * Sign(q, wb) : p * q; x.Add(r & (BigInteger.One << (wa + wb)) - 1); y.Add(r.Sign < 0 ? 1 : 0); }
        Line($$"""
            module multiplier #(parameter int A = 8, parameter int B = 8, parameter int STYLE = 0, parameter int SIGNED = 0)
              (input logic clk, input logic rst, input logic start, input logic [A-1:0] a, input logic [B-1:0] b, output logic done, output logic [A+B-1:0] x, output logic y);
              localparam int P = A + B + 2;
              wire signed [A:0] as = {SIGNED != 0 && a[A-1], a};
              wire signed [B:0] bs = {SIGNED != 0 && b[B-1], b};
              wire signed [P-1:0] wide = P'(as);
              logic signed [P-1:0] sum;
              assign x = sum[A+B-1:0];
              assign y = sum[P-1];
              genvar i;
              generate
                if (STYLE == 0) begin : direct
                  {{Ff()}} @({{Edge(async)}})
                    if (rst) begin sum <= '0; done <= 1'b0; end
                    else begin done <= start; if (start) sum <= as * bs; end
                end else if (STYLE == 1) begin : bits
                  logic signed [P-1:0] row;
                  logic [B:0] left;
                  logic [$clog2(B+2)-1:0] count;
                  logic busy;
                  {{Ff()}} @({{Edge(async)}})
                    if (rst) begin sum <= '0; done <= 1'b0; row <= '0; left <= '0; count <= '0; busy <= 1'b0; end
                    else begin
                      done <= 1'b0;
                      if (start) begin sum <= '0; row <= wide; left <= bs; count <= '0; busy <= 1'b1; end
                      else if (busy) begin
                        // The first bit of a number with a sign counts as negative.
                        if (left[0]) sum <= count == B ? sum - row : sum + row;
                        row <= row <<< 1;
                        left <= left >> 1;
                        count <= count + 1'b1;
                        if (count == B) begin busy <= 1'b0; done <= 1'b1; end
                      end
                    end
                end else if (STYLE == 2) begin : rows
                  // Each row adds without carrying: the carries go on to the next row.
                  wire [P-1:0] s [0:B+1];
                  wire [P-1:0] c [0:B+1];
                  assign s[0] = '0;
                  assign c[0] = P'(bs[B]);
                  for (i = 0; i <= B; i = i + 1) begin : row
                    wire [P-1:0] one = !bs[i] ? (i == B ? '1 : '0) : i == B ? ~(wide << i) : wide << i;
                    assign s[i+1] = s[i] ^ c[i] ^ (i == B && !bs[B] ? '0 : one);
                    assign c[i+1] = {(s[i] & c[i]) | (s[i] & (i == B && !bs[B] ? '0 : one)) | (c[i] & (i == B && !bs[B] ? '0 : one))} << 1;
                  end
                  {{Ff()}} @({{Edge(async)}})
                    if (rst) begin sum <= '0; done <= 1'b0; end
                    else begin done <= start; if (start) sum <= s[B+1] + c[B+1]; end
                end else begin : booth
                  localparam int D = B / 2 + 1;
                  wire signed [2*D:0] by = {(2*D)'(bs), 1'b0};
                  wire signed [P-1:0] part [0:D];
                  assign part[0] = '0;
                  for (i = 0; i < D; i = i + 1) begin : digit
                    logic signed [P-1:0] one;
                    always_comb
                      case (by[2*i +: 3])
                        3'b001, 3'b010: one = wide;
                        3'b011: one = wide <<< 1;
                        3'b100: one = -(wide <<< 1);
                        3'b101, 3'b110: one = -wide;
                        default: one = '0;
                      endcase
                    assign part[i+1] = part[i] + (one <<< (2 * i));
                  end
                  {{Ff()}} @({{Edge(async)}})
                    if (rst) begin sum <= '0; done <= 1'b0; end
                    else begin done <= start; if (start) sum <= part[D]; end
                end
              endgenerate
            endmodule
            module t;
            """);
        Unit($"multiplier #(.A({wa}), .B({wb}), .STYLE({style}), .SIGNED({signs})) u (.clk(clk), .rst(rst), .start(start), .a(a), .b(b), .done(done), .x(x), .y(y));", wa, wb, wa + wb, 1, a, b, x, y, wb + 3);
    }

    /// <summary>A divider that finds one or more bits in each clock. A division by zero gives all ones and leaves the number, as in RISC-V.</summary>
    void Divider()
    {
        int w = Size("WIDTH", 2, 3, 5, 8, 12, 16, 17, 24, 31, 32, 33, 48, 63, 64, 65, 100), step = Size("STEP", 1, 1, 2, 3, 4), signs = Size("SIGNED", 0, 1), async = Size("ASYNC", 0, 1), count = Size("OPS", Range(1, 60)); var full = (BigInteger.One << w) - 1;
        List<BigInteger> a = [], b = [], x = [], y = [];
        for (var i = 0; i < count; i++)
        {
            BigInteger p = Edgy(w), q = Edgy(w), m = signs == 1 ? Sign(p, w) : p, n = signs == 1 ? Sign(q, w) : q; a.Add(p); b.Add(q);
            x.Add(n == 0 ? full : BigInteger.Divide(m, n) & full); y.Add(n == 0 ? p : BigInteger.Remainder(m, n) & full);
        }
        Line($$"""
            module divider #(parameter int W = 8, parameter int STEP = 1, parameter int SIGNED = 0)
              (input logic clk, input logic rst, input logic start, input logic [W-1:0] a, input logic [W-1:0] b, output logic done, output logic [W-1:0] x, output logic [W-1:0] y);
              typedef struct packed {logic [W:0] rest; logic [W-1:0] bits;} state_t;
              state_t s, n;
              logic [W-1:0] by;
              logic [$clog2(W+1)-1:0] left;
              logic busy, minus, minusrest, zero;
              wire na = SIGNED != 0 && a[W-1], nb = SIGNED != 0 && b[W-1];
              function automatic state_t one(input state_t v, input logic [W-1:0] by);
                logic [W:0] r;
                r = {v.rest[W-1:0], v.bits[W-1]};
                if (r >= {1'b0, by}) begin one.rest = r - {1'b0, by}; one.bits = {v.bits[W-2:0], 1'b1}; end
                else begin one.rest = r; one.bits = {v.bits[W-2:0], 1'b0}; end
              endfunction
              always_comb begin
                n = s;
                for (int i = 0; i < STEP; i++) if (i < int'(left)) n = one(n, by);
              end
              assign x = zero ? '1 : minus ? -s.bits : s.bits;
              assign y = minusrest ? -s.rest[W-1:0] : s.rest[W-1:0];
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin s <= '0; by <= '0; left <= '0; busy <= 1'b0; done <= 1'b0; minus <= 1'b0; minusrest <= 1'b0; zero <= 1'b0; end
                else begin
                  done <= 1'b0;
                  if (start) begin
                    s.rest <= '0;
                    s.bits <= na ? -a : a;
                    by <= nb ? -b : b;
                    minus <= na != nb;
                    minusrest <= na;
                    zero <= b == '0;
                    left <= ($clog2(W+1))'(W);
                    busy <= 1'b1;
                  end else if (busy) begin
                    s <= n;
                    if (int'(left) <= STEP) begin left <= '0; busy <= 1'b0; done <= 1'b1; end
                    else left <= left - ($clog2(W+1))'(STEP);
                  end
                end
            endmodule
            module t;
            """);
        Unit($"divider #(.W({w}), .STEP({step}), .SIGNED({signs})) u (.clk(clk), .rst(rst), .start(start), .a(a), .b(b), .done(done), .x(x), .y(y));", w, w, w, w, a, b, x, y, w + 3);
    }

    /// <summary>A floating point number of e bits for the exponent and m for the fraction: not a number, infinite, or sign * n * 2^x.</summary>
    static (bool Nan, bool Endless, bool Minus, BigInteger N, int X) Real(BigInteger v, int e, int m)
    {
        var minus = !(v >> (e + m)).IsZero; int x = (int)(v >> m & (1 << e) - 1), all = (1 << e) - 1, bias = (1 << (e - 1)) - 1; var f = v & (BigInteger.One << m) - 1;
        return x == all ? (!f.IsZero, f.IsZero, minus, 0, 0) : x == 0 ? (false, false, minus, f, 1 - bias - m) : (false, false, minus, f | BigInteger.One << m, x - bias - m);
    }

    /// <summary>n * 2^x in this format, rounded to the nearest, and to the even one between two.</summary>
    static BigInteger Rounded(bool minus, BigInteger n, int x, int e, int m)
    {
        int bias = (1 << (e - 1)) - 1, least = 1 - bias - m; var sign = minus ? BigInteger.One << (e + m) : 0;
        if (n.IsZero) return sign;
        var unit = Math.Max((int)n.GetBitLength() + x - (m + 1), least); BigInteger q;   // what the last bit counts
        if (x >= unit) q = n << (x - unit);
        else { var by = unit - x; q = n >> by; var rest = n - (q << by); var c = rest.CompareTo(BigInteger.One << (by - 1)); if (c > 0 || c == 0 && !q.IsEven) q++; }
        var code = q + ((BigInteger)(unit - least) << m);   // an overflow of the fraction makes the exponent larger by itself
        var most = (BigInteger)((1 << e) - 1) << m; return sign | (code >= most ? most : code);
    }

    /// <summary>An adder and a multiplier for floating point numbers of any size, with tiny numbers, infinity and everything else that IEEE 754 asks for.</summary>
    void Float()
    {
        int e = Size("EXPONENT", 2, 3, 4, 5, 6, 8, 8, 11), m = Size("FRACTION", 2, 3, 4, 7, 10, 10, 16, 23, 23, 30, 52), late = Size("LATE", 0, 1), async = Size("ASYNC", 0, 1), count = Size("OPS", Range(1, 150)), w = e + m + 1;
        BigInteger nan = (BigInteger.One << (w - 1)) - 1 ^ (BigInteger.One << (m - 1)) - 1; List<BigInteger> a = [], b = [], x = [], y = [];
        BigInteger One() => body.Below(12) switch { 0 => (BigInteger)body.Below(2) << (w - 1), 1 => ((BigInteger)body.Below(2) << e | (1 << e) - 1) << m, 2 => ((BigInteger)body.Below(2) << e | (1 << e) - 1) << m | 1 + Bits(m - 1), 3 => (BigInteger)body.Below(2) << (w - 1) | Bits(m), 4 => ((BigInteger)body.Below(2) << e | (1 << e) - 2) << m | Bits(m), _ => Bits(w) };
        for (var i = 0; i < count; i++)
        {
            BigInteger p = One(), q = One();
            if (body.P(0.4)) { var near = (int)(p >> m & (1 << e) - 1) + body.Between(-m - 2, m + 2); q = ((BigInteger)body.Below(2) << e | Math.Clamp(near, 0, (1 << e) - 2)) << m | (body.P(0.3) ? p & (BigInteger.One << m) - 1 : Bits(m)); }   // near enough to matter in a sum
            a.Add(p); b.Add(q); var (A, B) = (Real(p, e, m), Real(q, e, m)); var top = (BigInteger)((1 << e) - 1) << m; BigInteger Minus(bool s) => s ? BigInteger.One << (w - 1) : 0;
            if (A.Nan || B.Nan || A.Endless && B.Endless && A.Minus != B.Minus) x.Add(nan);
            else if (A.Endless || B.Endless) x.Add(Minus(A.Endless ? A.Minus : B.Minus) | top);
            else
            {
                var low = Math.Min(A.X, B.X); var s = (A.Minus ? -A.N : A.N) * (BigInteger.One << (A.X - low)) + (B.Minus ? -B.N : B.N) * (BigInteger.One << (B.X - low));
                x.Add(Rounded(s.IsZero ? A.Minus && B.Minus : s.Sign < 0, BigInteger.Abs(s), low, e, m));
            }
            y.Add(A.Nan || B.Nan || A.Endless && B.N.IsZero && !B.Endless || B.Endless && A.N.IsZero && !A.Endless ? nan : A.Endless || B.Endless ? Minus(A.Minus != B.Minus) | top : Rounded(A.Minus != B.Minus, A.N * B.N, A.X + B.X, e, m));
        }
        Line($$"""
            // Rounds sig * 2^(exp of its first bit) to the nearest number, and to the even one if it is between two.
            module rounder #(parameter int E = 5, parameter int M = 10, parameter int W = 16)
              (input logic sign, input logic signed [E+2:0] exp, input logic [W-1:0] sig, output logic [E+M:0] q);
              logic [W-1:0] v, low;
              logic signed [E+2:0] x;
              logic [E+M+2:0] code;
              logic lost;
              int zeros, by;
              always_comb begin
                zeros = 0;
                for (int i = 0; i < W; i++) if (sig[i]) zeros = W - 1 - i;
                v = sig << zeros;
                x = exp - (E+3)'(zeros);
                by = 0;
                lost = 1'b0;
                low = '0;
                if (x < 1) begin   // too lesser for a first bit of 1
                  by = 1 - int'(x);
                  if (by > W) by = W;
                  low = v & ~('1 << by);
                  lost = |low;
                  v = v >> by;
                  x = '0;
                end
                code = {x[E+1:0], v[W-2 -: M]} + (E+M+2)'(v[W-2-M] && (v[W-1-M] || lost || (v & ((W'(1) << (W - 2 - M)) - 1'b1)) != '0));
                if (sig == '0) q = {sign, {(E+M){1'b0} } };
                else if (code[E+M+1:M] >= (E+2)'((1 << E) - 1)) q = {sign, {E{1'b1} }, {M{1'b0} } };
                else q = {sign, code[E+M-1:0]};
              end
            endmodule
            module float #(parameter int E = 5, parameter int M = 10, parameter int LATE = 0)
              (input logic clk, input logic rst, input logic start, input logic [E+M:0] a, input logic [E+M:0] b, output logic done, output logic [E+M:0] x, output logic [E+M:0] y);
              typedef struct packed {logic sign; logic [E-1:0] exp; logic [M-1:0] frac;} float_t;
              typedef logic signed [E+2:0] exp_t;
              localparam logic [E+M:0] NAN = {1'b0, {E{1'b1} }, 1'b1, {(M-1){1'b0} } };
              localparam int S = M + 5;
              float_t p, q, greater, lesser;
              logic pn, qn, pe, qe, pz, qz, minus;
              logic [M:0] pm, qm, bm, sm;
              logic [E-1:0] far;
              exp_t bx, sx, sumexp, prodexp;
              logic [S-1:0] one, two, sum;
              logic [2*M+1:0] prod;
              logic prodsign, first, r;
              wire [E+M:0] sumq, prodq;
              assign p = a;
              assign q = b;
              always_comb begin
                pn = &p.exp && p.frac != '0; qn = &q.exp && q.frac != '0;
                pe = &p.exp && p.frac == '0; qe = &q.exp && q.frac == '0;
                pz = p[E+M-1:0] == '0; qz = q[E+M-1:0] == '0;
                pm = {p.exp != '0, p.frac}; qm = {q.exp != '0, q.frac};
                if (p[E+M-1:0] >= q[E+M-1:0]) begin greater = p; lesser = q; bm = pm; sm = qm; end
                else begin greater = q; lesser = p; bm = qm; sm = pm; end
                bx = greater.exp == '0 ? exp_t'(1) : exp_t'({3'b0, greater.exp});
                sx = lesser.exp == '0 ? exp_t'(1) : exp_t'({3'b0, lesser.exp});
                far = E'(bx - sx);
                one = {1'b0, bm, 3'b0};
                two = {1'b0, sm, 3'b0};
                if (int'(far) >= S) two = S'(sm != '0);
                else two = (two >> far) | S'((two & ~({S{1'b1} } << far)) != '0);
                sum = greater.sign == lesser.sign ? one + two : one - two;
                minus = sum == '0 ? p.sign && q.sign : greater.sign;
                sumexp = bx + exp_t'(1);
                prod = (2*M+2)'(pm) * (2*M+2)'(qm);
                prodexp = (p.exp == '0 ? exp_t'(1) : exp_t'({3'b0, p.exp})) + (q.exp == '0 ? exp_t'(1) : exp_t'({3'b0, q.exp})) - exp_t'((1 << (E - 1)) - 2);
                prodsign = p.sign ^ q.sign;
              end
              rounder #(.E(E), .M(M), .W(S)) rs (.sign(minus), .exp(sumexp), .sig(sum), .q(sumq));
              rounder #(.E(E), .M(M), .W(2*M+2)) rp (.sign(prodsign), .exp(prodexp), .sig(prod), .q(prodq));
              wire [E+M:0] sumall = pn || qn || (pe && qe && p.sign != q.sign) ? NAN : pe ? a : qe ? b : sumq;
              wire [E+M:0] prodall = pn || qn || (pe && qz) || (qe && pz) ? NAN : pe || qe ? {prodsign, {E{1'b1} }, {M{1'b0} } } : prodq;
              generate
                if (LATE != 0) begin : two_clocks
                  logic [E+M:0] sx1, px1;
                  logic go;
                  {{Ff()}} @({{Edge(async)}})
                    if (rst) begin go <= 1'b0; done <= 1'b0; sx1 <= '0; px1 <= '0; x <= '0; y <= '0; end
                    else begin go <= start; done <= go; if (start) begin sx1 <= sumall; px1 <= prodall; end if (go) begin x <= sx1; y <= px1; end end
                end else begin : one_clock
                  {{Ff()}} @({{Edge(async)}})
                    if (rst) begin done <= 1'b0; x <= '0; y <= '0; end
                    else begin done <= start; if (start) begin x <= sumall; y <= prodall; end end
                end
              endgenerate
            endmodule
            module t;
            """);
        Unit($"float #(.E({e}), .M({m}), .LATE({late})) u (.clk(clk), .rst(rst), .start(start), .a(a), .b(b), .done(done), .x(x), .y(y));", w, w, w, w, a, b, x, y, 4);
    }
}
