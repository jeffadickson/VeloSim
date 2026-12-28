using System.Numerics;

namespace RandomDesigns;

/// <summary>Round trips: what is encoded and decoded again must be what it was, and what is between must be what this program calculates.</summary>
public sealed partial class Hardware
{
    /// <summary>A code that repairs one wrong bit and notices two (Hamming). Bits are turned over on the way.</summary>
    void Repair()
    {
        int k = Size("DATA", Range(1, 56)), late = Size("LATE", 0, 1, 2), async = Size("ASYNC", 0, 1), count = Size("WORDS", Range(1, 200)), r = 2; while (1 << r < k + r + 1) r++;
        var n = k + r + 1; List<ulong> data = [], flips = [], codes = [], kinds = [];
        for (var i = 0; i < count; i++)
        {
            ulong d = body.P(0.1) ? body.Pick(0UL, Mask(k)) : body.Next() & Mask(k), c = 0, f = 0; var j = 0;
            for (var p = 1; p < n; p++) if ((p & (p - 1)) != 0) c |= (d >> j++ & 1) << p;
            for (var b = 0; b < r; b++) { var odd = 0UL; for (var p = 1; p < n; p++) if ((p >> b & 1) != 0) odd ^= c >> p & 1; c |= odd << (1 << b); }
            c |= (uint)BitOperations.PopCount(c) & 1;
            var wrong = body.Below(3); while (BitOperations.PopCount(f) < wrong) f |= 1UL << body.Below(n);
            data.Add(d); flips.Add(f); codes.Add(c); kinds.Add((ulong)wrong);
        }
        Line($$"""
            module encoder #(parameter int K = 8, parameter int R = 4) (input logic [K-1:0] d, output logic [K+R:0] c);
              int j;
              always_comb begin
                j = 0;
                c = '0;
                for (int p = 1; p <= K + R; p++) if ((p & (p - 1)) != 0) begin c[p] = d[j]; j = j + 1; end
                for (int b = 0; b < R; b++)
                  for (int p = 1; p <= K + R; p++) if (p[b] && p != (1 << b)) c[1 << b] = c[1 << b] ^ c[p];
                c[0] = ^c[K+R:1];
              end
            endmodule
            module decoder #(parameter int K = 8, parameter int R = 4) (input logic [K+R:0] c, output logic [K-1:0] d, output logic [1:0] wrong);
              logic [R-1:0] place;
              logic [K+R:0] v;
              int j;
              always_comb begin
                j = 0;
                place = '0;
                for (int p = 1; p <= K + R; p++) if (c[p]) place = place ^ R'(p);
                v = c;
                wrong = 2'd0;
                if (^c) begin wrong = 2'd1; v[place] = !v[place]; end
                else if (place != '0) wrong = 2'd2;
                d = '0;
                for (int p = 1; p <= K + R; p++) if ((p & (p - 1)) != 0) begin d[j] = v[p]; j = j + 1; end
              end
            endmodule
            module delay #(parameter int W = 8, parameter int LATE = 1) (input logic clk, input logic rst, input logic [W-1:0] d, output logic [W-1:0] q);
              generate
                if (LATE == 0) begin : none
                  assign q = d;
                end else begin : some
                  logic [LATE-1:0][W-1:0] line;
                  {{Ff()}} @({{Edge(async)}})
                    if (rst) line <= '0;
                    else for (int i = 0; i < LATE; i++) line[i] <= i == 0 ? d : line[i-1];
                  assign q = line[LATE-1];
                end
              endgenerate
            endmodule
            module t;
              localparam int K = {{k}}, R = {{r}}, LATE = {{late}}, WORDS = {{count}};
            """);
        Bench(count * (2 * late + 2) + 30);
        Line("""
              logic [K-1:0] d = '0;
              logic [K+R:0] flip = '0;
              wire [K+R:0] c, sent, got;
              wire [K-1:0] q, back;
              wire [1:0] w, wrong;
              logic [K-1:0] data [0:WORDS-1];
              logic [K+R:0] flips [0:WORDS-1];
              logic [K+R:0] codes [0:WORDS-1];
              logic [1:0] kinds [0:WORDS-1];
              encoder #(.K(K), .R(R)) e (.d(d), .c(c));
              delay #(.W(K+R+1), .LATE(LATE)) one (.clk(clk), .rst(rst), .d(c), .q(sent));
              assign got = sent ^ flip;
              decoder #(.K(K), .R(R)) f (.c(got), .d(q), .wrong(w));
              delay #(.W(K+2), .LATE(LATE)) two (.clk(clk), .rst(rst), .d({w, q}), .q({wrong, back}));
            """);
        Fill("data", k, data); Fill("flips", n, flips); Fill("codes", n, codes); Fill("kinds", 2, kinds);
        Line("""
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                for (int i = 0; i < WORDS; i++) begin
                  d = data[i];
                  flip = flips[i];
                  repeat (2 * LATE + 1) @(negedge clk);
                  check(i * 10, 64'(sent), 64'(codes[i]));
                  check(i * 10 + 1, 64'(wrong), 64'(kinds[i]));
                  if (kinds[i] < 2) check(i * 10 + 2, 64'(back), 64'(data[i]));
                  if (i % 16 == 3) $display("%0d %h %h %0d", i, got, back, wrong);
                end
            """);
        Finish(); Line("  end\nendmodule");
    }

    /// <summary>A cipher (Speck): turns, sums and exclusive ors with keys that are made from a main key first. Each block goes there and back.</summary>
    void Cipher()
    {
        int n = Size("WORD", 8, 16, 24, 32, 48, 64), keys = Size("KEYWORDS", 2, 3, 4), once = Size("UNROLL", 1, 1, 2, 3, 4), turns = Size("TURNS", Range(1, 16)), async = Size("ASYNC", 0, 1), blocks = Size("BLOCKS", Range(1, 40)), rounds = once * turns, ra = n == 16 ? 7 : n == 8 ? 3 : 8, rb = n == 16 ? 2 : 3;
        var full = Mask(n); ulong Right(ulong v, int by) => (v >> by | v << (n - by)) & full; ulong Left(ulong v, int by) => (v << by | v >> (n - by)) & full;
        var main = Enumerable.Range(0, keys).Select(_ => body.Next() & full).ToArray(); var k = new ulong[rounds]; var l = main.Skip(1).ToList(); k[0] = main[0];
        for (var i = 0; i < rounds - 1; i++) { l.Add((k[i] + Right(l[i], ra) & full) ^ (uint)i); k[i + 1] = Left(k[i], rb) ^ l[^1]; }
        List<ulong> px = [], py = [], cx = [], cy = [];
        for (var i = 0; i < blocks; i++) { ulong x = body.Next() & full, y = body.Next() & full; px.Add(x); py.Add(y); foreach (var key in k) { x = (Right(x, ra) + y & full) ^ key; y = Left(y, rb) ^ x; } cx.Add(x); cy.Add(y); }
        Line($$"""
            package speck;
              localparam int N = {{n}};
              typedef logic [N-1:0] word_t;
              typedef struct packed {word_t x; word_t y;} block_t;
              function automatic word_t right(input word_t v, input int by); return (v >> by) | (v << (N - by)); endfunction
              function automatic word_t left(input word_t v, input int by); return (v << by) | (v >> (N - by)); endfunction
              function automatic block_t hide(input block_t b, input word_t k);
                block_t r;
                r.x = (right(b.x, {{ra}}) + b.y) ^ k;
                r.y = left(b.y, {{rb}}) ^ r.x;
                return r;
              endfunction
              function automatic block_t show(input block_t b, input word_t k);
                block_t r;
                r.y = right(b.y ^ b.x, {{rb}});
                r.x = left((b.x ^ k) - r.y, {{ra}});
                return r;
              endfunction
            endpackage
            module cipher import speck::*; #(parameter int KEYS = 4, parameter int UNROLL = 1, parameter int ROUNDS = 8)
              (input logic clk, input logic rst, input logic load, input logic [KEYS*N-1:0] key, output logic ready, input logic start, input logic back, input block_t d, output logic done, output block_t q);
              localparam int CW = $clog2(ROUNDS + UNROLL + 1);
              word_t k [0:ROUNDS-1];
              logic [(KEYS-1)*N-1:0] l;
              word_t now;
              logic [CW-1:0] made, at;
              logic making, busy, undo;
              block_t s, n;
              word_t next;
              assign next = (now + right(l[N-1:0], {{ra}})) ^ word_t'(made);
              assign ready = !making && !busy;
              always_comb begin
                n = s;
                for (int i = 0; i < UNROLL; i++) n = undo ? show(n, k[ROUNDS-1-int'(at)-i]) : hide(n, k[int'(at)+i]);
              end
              assign q = s;
              {{Ff()}} @(posedge clk) if (making) k[made] <= now;
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin making <= 1'b0; busy <= 1'b0; undo <= 1'b0; done <= 1'b0; made <= '0; at <= '0; now <= '0; l <= '0; s <= '0; end
                else begin
                  done <= 1'b0;
                  if (load) begin making <= 1'b1; made <= '0; {l, now} <= key; end
                  else if (making) begin
                    now <= left(now, {{rb}}) ^ next;
                    l <= ((KEYS-1)*N)'({next, l} >> N);
                    made <= made + 1'b1;
                    if (made == ROUNDS - 1) making <= 1'b0;
                  end else if (start) begin busy <= 1'b1; undo <= back; s <= d; at <= '0; end
                  else if (busy) begin
                    s <= n;
                    at <= at + CW'(UNROLL);
                    if (int'(at) + UNROLL >= ROUNDS) begin busy <= 1'b0; done <= 1'b1; end
                  end
                end
            endmodule
            module t;
              import speck::*;
              localparam int KEYS = {{keys}}, UNROLL = {{once}}, ROUNDS = {{rounds}}, BLOCKS = {{blocks}};
            """);
        Bench(rounds + blocks * (2 * turns + 8) + 50);
        Line($"  logic load = 0, start = 0, back = 0;\n  logic [KEYS*N-1:0] key = {{{string.Join(", ", main.Reverse().Select(v => Hex(n, v)))}}};\n  block_t d = '0, q;\n  wire ready, done;\n  word_t px [0:BLOCKS-1], py [0:BLOCKS-1], cx [0:BLOCKS-1], cy [0:BLOCKS-1];\n  cipher #(.KEYS(KEYS), .UNROLL(UNROLL), .ROUNDS(ROUNDS)) u (.clk(clk), .rst(rst), .load(load), .key(key), .ready(ready), .start(start), .back(back), .d(d), .done(done), .q(q));");
        Fill("px", n, px); Fill("py", n, py); Fill("cx", n, cx); Fill("cy", n, cy);
        Line("""
              task send(input block_t v, input logic undo);
                d = v; back = undo; start = 1;
                @(negedge clk);
                start = 0;
                while (!done) @(negedge clk);
              endtask
              initial begin
                block_t hidden;
                repeat (3) @(negedge clk);
                rst = 0;
                load = 1;
                @(negedge clk);
                load = 0;
                while (!ready) @(negedge clk);
                for (int i = 0; i < BLOCKS; i++) begin
                  send({px[i], py[i]}, 1'b0);
                  hidden = q;
                  check(i * 10, 64'(q.x), 64'(cx[i]));
                  check(i * 10 + 1, 64'(q.y), 64'(cy[i]));
                  send(hidden, 1'b1);
                  check(i * 10 + 2, 64'(q.x), 64'(px[i]));
                  check(i * 10 + 3, 64'(q.y), 64'(py[i]));
                  if (i % 8 == 1) $display("%0d %h %h", i, hidden, q);
                end
            """);
        Finish(); Line("  end\nendmodule");
    }

    /// <summary>Packs runs of equal words into one word and a number, and unpacks them behind a small queue. Both sides may have to wait.</summary>
    void Packer()
    {
        int w = Size("WIDTH", 1, 2, 4, 8, 13, 16, 32, 48), cb = Size("COUNTBITS", 1, 2, 3, 4, 6, 8), depth = Size("DEPTHBITS", 1, 2, 3), async = Size("ASYNC", 0, 1), busy = Size("BUSY", 3, 8, 12, 16), stall = Size("STALL", 0, 0, 5, 11), count = Size("WORDS", Range(1, 600)), most = 1 << cb;
        List<ulong> data = []; while (data.Count < count) { var v = body.Next() & Mask(w); for (var i = body.P(0.5) ? 1 : body.Between(1, 3 * most); i > 0 && data.Count < count; i--) data.Add(v); }
        var packs = 0; for (int i = 0, run = 0; i < count; i++) { run++; if (i == count - 1 || data[i + 1] != data[i] || run == most) { packs++; run = 0; } }
        Switching(async);
        Line($$"""
            module packer #(parameter int W = 8, parameter int CB = 4)
              (input logic clk, input logic rst, input logic put, input logic last, input logic [W-1:0] d, output logic ready, output logic valid, output logic [W+CB:0] q, input logic get);
              logic [W-1:0] word;
              logic [CB-1:0] more;
              logic open, ending;
              // A pack leaves when another word comes, when its number is full, or at the end.
              wire same = open && d == word && more != '1;
              assign valid = open && (ending || (put && !same));
              assign ready = !ending && (!open || same || get);
              assign q = {ending, more, word};
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin word <= '0; more <= '0; open <= 1'b0; ending <= 1'b0; end
                else if (ending) begin if (get) begin open <= 1'b0; ending <= 1'b0; end end
                else if (put && ready) begin
                  word <= d;
                  more <= same ? more + 1'b1 : '0;
                  open <= 1'b1;
                  ending <= last;
                end
            endmodule
            module unpacker #(parameter int W = 8, parameter int CB = 4)
              (input logic clk, input logic rst, input logic put, input logic [W+CB:0] d, output logic ready, output logic valid, output logic last, output logic [W-1:0] q, input logic get);
              logic [CB-1:0] given;
              wire [CB-1:0] more = d[W +: CB];
              assign valid = put;
              assign q = d[W-1:0];
              assign last = d[W+CB] && given == more;
              assign ready = get && given == more;
              {{Ff()}} @({{Edge(async)}})
                if (rst) given <= '0;
                else if (put && get) given <= given == more ? '0 : given + 1'b1;
            endmodule
            module t;
              localparam int W = {{w}}, CB = {{cb}}, DB = {{depth}}, WORDS = {{count}};
            """);
        Bench(count * 40 + 200);
        Line($$"""
              logic put = 0, get = 0, took = 0;
              logic [W-1:0] d = '0;
              wire ready, pv, pg, uv, ug, valid, last;
              wire [W+CB:0] pq, uq;
              wire [W-1:0] q;
              logic [W-1:0] data [0:WORDS-1];
              logic [31:0] v = 32'h{{(uint)body.Next() | 1:x}};
              int sent = 0, taken = 0, packs = 0;
              packer #(.W(W), .CB(CB)) p (.clk(clk), .rst(rst), .put(put), .last(sent == WORDS - 1), .d(d), .ready(ready), .valid(pv), .q(pq), .get(pg));
              buffer #(.W(W+CB+1), .DB(DB)) b (.clk(clk), .rst(rst), .put(pv), .d(pq), .ready(pg), .valid(uv), .q(uq), .get(ug));
              unpacker #(.W(W), .CB(CB)) u (.clk(clk), .rst(rst), .put(uv), .d(uq), .ready(ug), .valid(valid), .last(last), .q(q), .get(get));
            """);
        Fill("data", w, data);
        Line($$"""
              always @(posedge clk) begin
                took <= put && ready;
                if (!rst && pv && pg) packs <= packs + 1;
                if (!rst && valid && get) begin
                  check(taken, 64'(q), 64'(data[taken]));
                  check(100000 + taken, 64'(last), 64'(taken == WORDS - 1));
                  if (taken % 32 == 5) $display("%0d %h", taken, q);
                  taken <= taken + 1;
                end
              end
              always @(negedge clk) if (!rst) begin
                v = v ^ (v << 13); v = v ^ (v >> 17); v = v ^ (v << 5);
                if (took) begin put = 0; sent = sent + 1; end
                if (!put && sent < WORDS && v[7:4] < {{busy}}) begin put = 1; d = data[sent]; end
                get = v[11:8] >= {{stall}};
              end
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                wait (taken == WORDS);
                repeat (5) @(negedge clk);
                check(900000, 64'(packs), 64'd{{packs}});
                check(900001, 64'(valid), 64'd0);
            """);
        Finish(); Line("  end\nendmodule");
    }

    /// <summary>A checksum (CRC) of any width with a random polynomial, for some bits in each clock. The checksum of a text and its checksum is 0.</summary>
    void Checksum()
    {
        int c = Size("CRC", 3, 5, 8, 12, 16, 24, 32, 40, 64), w = Size("DATA", 1, 4, 8, 16, 32, 64), async = Size("ASYNC", 0, 1), texts = Size("TEXTS", Range(1, 20)), length = Size("LENGTH", Range(1, 40)); ulong poly = body.Next() & Mask(c) | 1, start = body.Next() & Mask(c);
        List<ulong> data = [], want = [];
        for (var i = 0; i < texts; i++)
        {
            var s = start; for (var j = 0; j < length; j++) { var d = body.Next() & Mask(w); data.Add(d); for (var b = w - 1; b >= 0; b--) { var top = (s >> (c - 1) ^ d >> b) & 1; s = s << 1 & Mask(c) ^ (top != 0 ? poly : 0); } }
            want.Add(s);
        }
        Line($$"""
            module checksum #(parameter int C = 8, parameter int W = 8, parameter logic [C-1:0] POLY = '0, parameter logic [C-1:0] START = '0)
              (input logic clk, input logic rst, input logic clear, input logic put, input logic [W-1:0] d, output logic [C-1:0] s);
              function automatic logic [C-1:0] step(input logic [C-1:0] v, input logic [W-1:0] d);
                step = v;
                for (int i = W - 1; i >= 0; i--) step = (step << 1) ^ (step[C-1] ^ d[i] ? POLY : '0);
              endfunction
              {{Ff()}} @({{Edge(async)}})
                if (rst) s <= START;
                else if (clear) s <= START;
                else if (put) s <= step(s, d);
            endmodule
            module t;
              localparam int C = {{c}}, W = {{w}}, TEXTS = {{texts}}, LENGTH = {{length}};
            """);
        Bench(texts * (length + c + 5 + Math.Min(400, w * length)) + 40);
        Line($$"""
              logic clear = 0, put = 0, bit1 = 0, one = 0;
              logic [W-1:0] d = '0;
              logic [W-1:0] data [0:TEXTS*LENGTH-1];
              logic [C-1:0] want [0:TEXTS-1];
              wire [C-1:0] s, z;
              checksum #(.C(C), .W(W), .POLY({{Hex(c, poly)}}), .START({{Hex(c, start)}})) u (.clk(clk), .rst(rst), .clear(clear), .put(put), .d(d), .s(s));
              // The receiver gets single bits.
              checksum #(.C(C), .W(1), .POLY({{Hex(c, poly)}}), .START({{Hex(c, start)}})) back (.clk(clk), .rst(rst), .clear(clear), .put(one), .d(bit1), .s(z));
            """);
        Fill("data", w, data); Fill("want", c, want);
        Line("""
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                for (int i = 0; i < TEXTS; i++) begin
                  clear = 1;
                  @(negedge clk);
                  clear = 0;
                  for (int j = 0; j < LENGTH; j++) begin
                    put = 1; d = data[i*LENGTH+j];
                    @(negedge clk);
                  end
                  put = 0;
                  check(i * 10, 64'(s), 64'(want[i]));
                  if (i % 4 == 0) $display("%0d %h", i, s);
                  if (i % 2 == 0 && W * LENGTH <= 400) begin
                    for (int j = 0; j < W * LENGTH + C; j++) begin
                      one = 1; bit1 = j < W * LENGTH ? data[i*LENGTH+j/W][W-1-j%W] : s[C-1-(j-W*LENGTH)];
                      @(negedge clk);
                    end
                    one = 0;
                    check(i * 10 + 1, 64'(z), 64'd0);
                  end
                end
            """);
        Finish(); Line("  end\nendmodule");
    }
}
