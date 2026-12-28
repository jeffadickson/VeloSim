namespace RandomDesigns;

/// <summary>Arbiters, crossbars and networks on a chip: every packet has to arrive once, at the right place, and in order.</summary>
public sealed partial class Hardware
{
    /// <summary>Arbiters that share one thing among many. The same requests go through a model here, which gives every grant.</summary>
    void Arbiter()
    {
        int n = Size("PORTS", Range(1, 40)), policy = Size("POLICY", 0, 1, 1, 2, 3), hold = Size("HOLD", 0, 0, 1), busy = Size("BUSY", 1, 3, 8, 13, 15), async = Size("ASYNC", 0, 1), cycles = Size("CYCLES", Range(10, 400)), iw = Math.Max(1, Log2(n));   // 0: the lowest port, 1: in turns, 2: the one that waited longest, 3: by weight
        var weights = Enumerable.Range(0, n).Select(_ => (ulong)body.Between(1, 7)).ToArray(); int last = n - 1, owner = -1, left = 0; var order = Enumerable.Range(0, n).ToList(); var wait = 0UL; List<ulong> stim = [], want = [];
        for (var c = 0; c < cycles; c++)
        {
            for (var i = 0; i < n; i++) if (body.Below(16) < busy) wait |= 1UL << i;
            if (body.P(0.2)) wait &= body.Next();   // some give up
            if (c == 0 || body.P(0.01)) wait = 0;
            stim.Add(wait); var g = -1;
            if (hold == 1 && owner >= 0 && (wait >> owner & 1) != 0) g = owner;
            else if (wait != 0)
                g = policy switch { 0 => Enumerable.Range(0, n).First(i => (wait >> i & 1) != 0), 2 => order.First(i => (wait >> i & 1) != 0), 3 when left > 0 && (wait >> last & 1) != 0 => last, _ => Enumerable.Range(1, n).Select(k => (last + k) % n).First(i => (wait >> i & 1) != 0) };
            want.Add(g < 0 ? 0 : 1UL << iw | (uint)g); owner = g;
            if (g >= 0) { left = g == last && left > 0 ? left - 1 : (int)weights[g] - 1; last = g; order.Remove(g); order.Add(g); if (hold == 0 || body.P(0.4)) wait &= ~(1UL << g); }
        }
        // The one that waited longest is known from a matrix: older[i][j] says that i comes before j.
        Line($$"""
            module arbiter #(parameter int N = 4, parameter int POLICY = 0, parameter int HOLD = 0, parameter int IW = 2, parameter logic [N*3-1:0] WEIGHTS = '0)
              (input logic clk, input logic rst, input logic [N-1:0] req, output logic [N-1:0] grant, output logic valid, output logic [IW-1:0] index);
              logic [N-1:0] owner, pick, mask;
              logic [IW-1:0] last;
              logic [2:0] left;
              wire [N-1:0] above = req & mask;
              wire keep = HOLD != 0 && (owner & req) != '0;
              genvar i, j;
              generate
                if (POLICY == 0) begin : low
                  assign pick = req & (~req + 1'b1);
                end else if (POLICY == 2) begin : old
                  logic [N-1:0] older [0:N-1];
                  for (i = 0; i < N; i = i + 1) begin : row
                    wire [N-1:0] earlier;
                    for (j = 0; j < N; j = j + 1) begin : col
                      assign earlier[j] = j != i && req[j] && older[j][i];
                      {{Ff()}} @({{Edge(async)}})
                        if (rst) older[i][j] <= i < j;
                        else if (grant[i]) older[i][j] <= 1'b0;
                        else if (grant[j]) older[i][j] <= i != j;
                    end
                    assign pick[i] = req[i] && earlier == '0;
                  end
                end else begin : turns
                  wire stay = POLICY == 3 && left != 0 && req[last];
                  assign pick = stay ? N'(1) << last : above != '0 ? above & (~above + 1'b1) : req & (~req + 1'b1);
                end
              endgenerate
              assign grant = keep ? owner : pick;
              assign valid = |req;
              always_comb begin
                index = '0;
                for (int k = 0; k < N; k++) if (grant[k]) index = index | IW'(k);
              end
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin owner <= '0; mask <= '0; last <= IW'(N - 1); left <= '0; end
                else begin
                  owner <= grant;
                  if (valid) begin
                    for (int k = 0; k < N; k++) mask[k] <= k > index;
                    last <= index;
                    left <= index == last && left != 0 ? left - 1'b1 : WEIGHTS[index*3 +: 3] - 1'b1;
                  end
                end
            endmodule
            module t;
              localparam int N = {{n}}, IW = {{iw}}, CYCLES = {{cycles}};
              localparam logic [N*3-1:0] WEIGHTS = {{{string.Join(", ", weights.Reverse().Select(w => $"3'd{w}"))}}};
            """);
        Bench(cycles + 20);
        Line($"  logic [N-1:0] req = '0;\n  wire [N-1:0] grant;\n  wire valid;\n  wire [IW-1:0] index;\n  logic [N-1:0] stim [0:CYCLES-1];\n  logic [IW:0] want [0:CYCLES-1];\n  arbiter #(.N(N), .POLICY({policy}), .HOLD({hold}), .IW(IW), .WEIGHTS(WEIGHTS)) u (.clk(clk), .rst(rst), .req(req), .grant(grant), .valid(valid), .index(index));");
        Fill("stim", n, stim); Fill("want", iw + 1, want);
        Line("""
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                for (int i = 0; i < CYCLES; i++) begin
                  req = stim[i];
                  #4;
                  check(i, 64'({valid, index}), 64'(want[i]));
                  check(1000 + i, 64'(grant), want[i][IW] ? 64'd1 << want[i][IW-1:0] : 64'd0);
                  if (i % 16 == 3) $display("%0d %h %0d", i, req, index);
                  @(negedge clk);
                end
            """);
        Finish(); Line("  end\nendmodule");
    }

    /// <summary>The parts that switches have in common: a small queue and an arbiter that takes turns.</summary>
    void Switching(int async) => Line($$"""
        module buffer #(parameter int W = 8, parameter int DB = 1)
          (input logic clk, input logic rst, input logic put, input logic [W-1:0] d, output logic ready, output logic valid, output logic [W-1:0] q, input logic get);
          logic [W-1:0] mem [0:(1<<DB)-1];
          logic [DB:0] head, tail;
          assign valid = head != tail;
          assign ready = (head - tail) != (DB+1)'(1 << DB);
          assign q = mem[tail[DB-1:0]];
          {{Ff()}} @(posedge clk) if (put && ready) mem[head[DB-1:0]] <= d;
          {{Ff()}} @({{Edge(async)}})
            if (rst) begin head <= '0; tail <= '0; end
            else begin
              if (put && ready) head <= head + 1'b1;
              if (get && valid) tail <= tail + 1'b1;
            end
        endmodule
        module turns #(parameter int N = 4)
          (input logic clk, input logic rst, input logic [N-1:0] req, input logic taken, output logic [N-1:0] grant);
          logic [N-1:0] mask;
          wire [N-1:0] above = req & mask;
          assign grant = above != '0 ? above & (~above + 1'b1) : req & (~req + 1'b1);
          {{Ff()}} @({{Edge(async)}})
            if (rst) mask <= '0;
            else if (taken && req != '0) mask <= ~(grant | (grant - 1'b1));
        endmodule
        """);

    /// <summary>
    /// The testbench of a crossbar or a network. Each port sends packets to random ports. A packet carries where it is from and its number, so the
    /// receiver knows what it must be: the next of that sender to this port. At the end each must have come.
    /// </summary>
    void Packets(string design, int ports, int data, int each, int busy, int stall, int latency)
    {
        int pb = Math.Max(1, Log2(ports)), nb = Log2(each + 1); var to = Enumerable.Range(0, ports * each).Select(_ => (ulong)body.Below(ports)).ToArray();
        if (body.P(0.3)) { var hot = (ulong)body.Below(ports); for (var i = 0; i < to.Length; i++) if (body.P(0.7)) to[i] = hot; }   // all to one
        var due = new ulong[ports]; foreach (var t in to) due[t]++;
        Bench(ports * each * latency * 4 + 400 + each * 80);
        Line($$"""
              localparam int EACH = {{each}}, NB = {{nb}};
              function automatic logic [DATA-1:0] load(input int from, input int k);
                logic [63:0] v;
                v = (64'(from) * 64'd1000 + 64'(k)) * {{Hex(64, body.Next() | 1)}};
                return DATA'(v ^ (v >> 31));
              endfunction
              // From left to right: where to, where from, the number, and the data.
              localparam int W = 2 * PB + NB + DATA;
              logic [PORTS-1:0] put = '0, get = '0;
              wire [PORTS-1:0] ready, valid;
              logic [PORTS*W-1:0] d = '0;
              wire [PORTS*W-1:0] q;
              logic [PB-1:0] to [0:PORTS*EACH-1];
              logic [NB-1:0] due [0:PORTS*PORTS-1];
              logic [31:0] v = 32'h{{(uint)body.Next() | 1:x}};
              int sent [0:PORTS-1];
              int taken = 0;
              logic [PORTS-1:0] going = '0;
              {{design}}
              initial begin
                for (int i = 0; i < PORTS; i++) sent[i] = 0;
                for (int i = 0; i < PORTS * PORTS; i++) due[i] = '0;
              end
            """);
        Fill("to", pb, to);
        Line($$"""
              // Which packet of a sender is the next one for a port.
              function automatic int next(input int from, input int port, input int start);
                next = start;
                while (next < EACH && to[from*EACH+next] != PB'(port)) next = next + 1;
              endfunction
              always @(posedge clk) going <= put & ready;
              always @(negedge clk) if (!rst) begin
                for (int i = 0; i < PORTS; i++) begin
                  v = v ^ (v << 13); v = v ^ (v >> 17); v = v ^ (v << 5);
                  if (put[i] && going[i]) begin put[i] = 1'b0; sent[i] = sent[i] + 1; end
                  if (!put[i] && sent[i] < EACH && v[7:4] < {{busy}}) begin
                    put[i] = 1'b1;
                    d[i*W +: W] = {to[i*EACH+sent[i]], PB'(i), NB'(sent[i]), load(i, sent[i])};
                  end
                  get[i] = v[11:8] >= {{stall}};
                end
              end
              always @(posedge clk) if (!rst) begin
                for (int i = 0; i < PORTS; i++) if (valid[i] && get[i]) begin : arrive
                  logic [PB-1:0] where, from;
                  logic [NB-1:0] number;
                  logic [DATA-1:0] text;
                  int right;
                  {where, from, number, text} = q[i*W +: W];
                  right = next(int'(from), i, int'(due[int'(from)*PORTS+i]));
                  check(i * 1000, 64'(where), 64'(i));
                  check(i * 1000 + 1, 64'(number), 64'(right));
                  check(i * 1000 + 2, 64'(text), 64'(load(int'(from), int'(number))));
                  if (taken % 16 == 3) $display("%0d: %0d from %0d %h", i, number, from, text);
                  due[int'(from)*PORTS+i] = NB'(right + 1);
                  taken = taken + 1;
                end
              end
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                wait (taken == PORTS * EACH);
                repeat (20) @(negedge clk);
                check(900000, 64'(taken), 64'(PORTS * EACH));
                check(900001, 64'(valid), 64'd0);
            """);
        Finish(); Line("  end\nendmodule");
    }

    /// <summary>A crossbar: each input has a queue, and each output takes turns among the inputs that want it.</summary>
    void Crossbar()
    {
        int ports = Size("PORTS", Range(2, 12)), data = Size("DATA", 1, 8, 13, 32, 50, 64), depth = Size("DEPTHBITS", 1, 2, 3), each = Size("PACKETS", Range(1, 40)), busy = Size("BUSY", 2, 6, 12, 16), stall = Size("STALL", 0, 0, 4, 10), async = Size("ASYNC", 0, 1), pb = Math.Max(1, Log2(ports));
        Switching(async);
        Line($$"""
            module crossbar #(parameter int PORTS = 4, parameter int W = 8, parameter int PB = 2, parameter int DB = 1)
              (input logic clk, input logic rst, input logic [PORTS-1:0] put, input logic [PORTS*W-1:0] d, output logic [PORTS-1:0] ready, output logic [PORTS-1:0] valid, output logic [PORTS*W-1:0] q, input logic [PORTS-1:0] get);
              wire [PORTS-1:0] has, take;
              wire [W-1:0] front [0:PORTS-1];
              wire [PORTS-1:0] want [0:PORTS-1];
              wire [PORTS-1:0] grant [0:PORTS-1];
              genvar i, o;
              generate
                for (i = 0; i < PORTS; i = i + 1) begin : in
                  wire [PORTS-1:0] mine;
                  buffer #(.W(W), .DB(DB)) b (.clk(clk), .rst(rst), .put(put[i]), .d(d[i*W +: W]), .ready(ready[i]), .valid(has[i]), .q(front[i]), .get(take[i]));
                  for (o = 0; o < PORTS; o = o + 1) begin : from
                    assign mine[o] = grant[o][i] && get[o];
                  end
                  assign take[i] = |mine;
                end
                for (o = 0; o < PORTS; o = o + 1) begin : out
                  logic [W-1:0] one;
                  for (i = 0; i < PORTS; i = i + 1) begin : by
                    assign want[o][i] = has[i] && front[i][W-1 -: PB] == PB'(o);
                  end
                  turns #(.N(PORTS)) a (.clk(clk), .rst(rst), .req(want[o]), .taken(get[o]), .grant(grant[o]));
                  assign valid[o] = |want[o];
                  {{(body.P(0.5) ? "always_comb" : "always @*")}} begin
                    one = '0;
                    for (int k = 0; k < PORTS; k++) one = one | (front[k] & {W{grant[o][k]} });
                  end
                  assign q[o*W +: W] = one;
                end
              endgenerate
            endmodule
            module t;
              localparam int PORTS = {{ports}}, DATA = {{data}}, PB = {{pb}}, DB = {{depth}};
            """);
        Packets("crossbar #(.PORTS(PORTS), .W(W), .PB(PB), .DB(DB)) u (.clk(clk), .rst(rst), .put(put), .d(d), .ready(ready), .valid(valid), .q(q), .get(get));", ports, data, each, busy, stall, 2);
    }

    /// <summary>A network: a grid of switches, each with a queue for each side. A packet goes along the row first and then along the column, so it can't block itself.</summary>
    void Network()
    {
        int xs = Size("COLUMNS", Range(1, 5)), ys = Size("ROWS", Range(2, 5)), data = Size("DATA", 1, 8, 13, 32, 50, 64), depth = Size("DEPTHBITS", 1, 2, 3), each = Size("PACKETS", Range(1, 25)), busy = Size("BUSY", 2, 6, 12, 16), stall = Size("STALL", 0, 0, 4, 10), async = Size("ASYNC", 0, 1), links = Size("LINKS", 0, 0, 1), ports = xs * ys, pb = Math.Max(1, Log2(ports));
        string At(string y, string x, string wire, string bits) => links == 1 ? $"row[{y}].col[{x}].{wire}[{bits}]" : $"{wire}[({y})*COLUMNS+{x}][{bits}]";   // reads the wires of the neighbour, or all are in one array
        const string Wires = "wire [4:0] ip, ir, ov, og;\n        wire [5*W-1:0] id, oq;", All = "wire [4:0] ir [0:COLUMNS*ROWS-1];\n  wire [4:0] ov [0:COLUMNS*ROWS-1];\n  wire [5*W-1:0] oq [0:COLUMNS*ROWS-1];";
        string mine = links == 1 ? "" : "[ME]";
        Switching(async);
        Line($$"""
            // Sides: 0 is the port here, 1 left, 2 right, 3 up, 4 down.
            module node #(parameter int W = 8, parameter int PB = 2, parameter int DB = 1, parameter int COLUMNS = 2, parameter int X = 0, parameter int Y = 0)
              (input logic clk, input logic rst, input logic [4:0] put, input logic [5*W-1:0] d, output logic [4:0] ready, output logic [4:0] valid, output logic [5*W-1:0] q, input logic [4:0] get);
              wire [4:0] has;
              wire [W-1:0] front [0:4];
              wire [4:0] side [0:4];
              wire [4:0] grant [0:4];
              function automatic logic [4:0] way(input logic [PB-1:0] to);
                int x, y;
                x = int'(to) % COLUMNS;
                y = int'(to) / COLUMNS;
                if (x < X) return 5'b00010;
                if (x > X) return 5'b00100;
                if (y < Y) return 5'b01000;
                if (y > Y) return 5'b10000;
                return 5'b00001;
              endfunction
              genvar i, o;
              generate
                for (i = 0; i < 5; i = i + 1) begin : in
                  wire [4:0] mine;
                  buffer #(.W(W), .DB(DB)) b (.clk(clk), .rst(rst), .put(put[i]), .d(d[i*W +: W]), .ready(ready[i]), .valid(has[i]), .q(front[i]), .get(|mine));
                  assign side[i] = has[i] ? way(front[i][W-1 -: PB]) : 5'b0;
                  for (o = 0; o < 5; o = o + 1) begin : from
                    assign mine[o] = grant[o][i] && get[o];
                  end
                end
                for (o = 0; o < 5; o = o + 1) begin : out
                  wire [4:0] want;
                  logic [W-1:0] one;
                  for (i = 0; i < 5; i = i + 1) begin : by
                    assign want[i] = side[i][o];
                  end
                  turns #(.N(5)) a (.clk(clk), .rst(rst), .req(want), .taken(get[o]), .grant(grant[o]));
                  assign valid[o] = |want;
                  {{(body.P(0.5) ? "always_comb" : "always @*")}} begin
                    one = '0;
                    for (int k = 0; k < 5; k++) if (grant[o][k]) one = front[k];
                  end
                  assign q[o*W +: W] = one;
                end
              endgenerate
            endmodule
            module network #(parameter int COLUMNS = 2, parameter int ROWS = 2, parameter int W = 8, parameter int PB = 2, parameter int DB = 1)
              (input logic clk, input logic rst, input logic [COLUMNS*ROWS-1:0] put, input logic [COLUMNS*ROWS*W-1:0] d, output logic [COLUMNS*ROWS-1:0] ready, output logic [COLUMNS*ROWS-1:0] valid, output logic [COLUMNS*ROWS*W-1:0] q, input logic [COLUMNS*ROWS-1:0] get);
              {{(links == 1 ? "" : All)}}
              genvar x, y;
              generate
                for (y = 0; y < ROWS; y = y + 1) begin : row
                  for (x = 0; x < COLUMNS; x = x + 1) begin : col
                    localparam int ME = y * COLUMNS + x;
                    {{(links == 1 ? Wires : "wire [4:0] ip, og;\n        wire [5*W-1:0] id;")}}
                    node #(.W(W), .PB(PB), .DB(DB), .COLUMNS(COLUMNS), .X(x), .Y(y)) n (.clk(clk), .rst(rst), .put(ip), .d(id), .ready(ir{{mine}}), .valid(ov{{mine}}), .q(oq{{mine}}), .get(og));
                    assign ip[0] = put[ME];
                    assign id[W-1:0] = d[ME*W +: W];
                    assign ready[ME] = ir{{mine}}[0];
                    assign valid[ME] = ov{{mine}}[0];
                    assign q[ME*W +: W] = oq{{mine}}[W-1:0];
                    assign og[0] = get[ME];
                    if (x > 0) begin : left
                      assign ip[1] = {{At("y", "x-1", "ov", "2")}};
                      assign id[W +: W] = {{At("y", "x-1", "oq", "2*W +: W")}};
                      assign og[1] = {{At("y", "x-1", "ir", "2")}};
                    end else begin : leftend
                      assign ip[1] = 1'b0; assign id[W +: W] = '0; assign og[1] = 1'b0;
                    end
                    if (x < COLUMNS - 1) begin : right
                      assign ip[2] = {{At("y", "x+1", "ov", "1")}};
                      assign id[2*W +: W] = {{At("y", "x+1", "oq", "W +: W")}};
                      assign og[2] = {{At("y", "x+1", "ir", "1")}};
                    end else begin : rightend
                      assign ip[2] = 1'b0; assign id[2*W +: W] = '0; assign og[2] = 1'b0;
                    end
                    if (y > 0) begin : up
                      assign ip[3] = {{At("y-1", "x", "ov", "4")}};
                      assign id[3*W +: W] = {{At("y-1", "x", "oq", "4*W +: W")}};
                      assign og[3] = {{At("y-1", "x", "ir", "4")}};
                    end else begin : upend
                      assign ip[3] = 1'b0; assign id[3*W +: W] = '0; assign og[3] = 1'b0;
                    end
                    if (y < ROWS - 1) begin : down
                      assign ip[4] = {{At("y+1", "x", "ov", "3")}};
                      assign id[4*W +: W] = {{At("y+1", "x", "oq", "3*W +: W")}};
                      assign og[4] = {{At("y+1", "x", "ir", "3")}};
                    end else begin : downend
                      assign ip[4] = 1'b0; assign id[4*W +: W] = '0; assign og[4] = 1'b0;
                    end
                  end
                end
              endgenerate
            endmodule
            module t;
              localparam int COLUMNS = {{xs}}, ROWS = {{ys}}, PORTS = COLUMNS * ROWS, DATA = {{data}}, PB = {{pb}}, DB = {{depth}};
            """);
        Packets("network #(.COLUMNS(COLUMNS), .ROWS(ROWS), .W(W), .PB(PB), .DB(DB)) u (.clk(clk), .rst(rst), .put(put), .d(d), .ready(ready), .valid(valid), .q(q), .get(get));", ports, data, each, busy, stall, 6);
    }
}
