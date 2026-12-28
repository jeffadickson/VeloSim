namespace RandomDesigns;

/// <summary>Queues within one clock or between two, and caches in front of a slow memory.</summary>
public sealed partial class Hardware
{
    /// <summary>A memory that answers after WAIT clocks and starts with numbers that a formula gives.</summary>
    void Ram(ulong mulk, ulong addk, int async) => Line($$"""
        module ram #(parameter int BUS = 8, parameter int AW = 4, parameter int WAIT = 0)
          (input logic clk, input logic rst, input logic req, input logic we, input logic [AW-1:0] addr, input logic [BUS-1:0] d, output logic ack, output logic [BUS-1:0] q);
          logic [BUS-1:0] mem [0:(1<<AW)-1];
          logic [2:0] slow;
          initial for (int i = 0; i < (1 << AW); i++) mem[i] = BUS'((64'(i) * {{Hex(64, mulk)}} + {{Hex(64, addk)}}) >> 7);
          {{Ff()}} @({{Edge(async)}})
            if (rst) begin ack <= 1'b0; slow <= '0; end
            else begin
              ack <= 1'b0;
              if (req && !ack) begin
                if (slow == WAIT) begin ack <= 1'b1; slow <= '0; end
                else slow <= slow + 1'b1;
              end
            end
          {{Ff()}} @(posedge clk) if (req && !ack && slow == WAIT) begin
            q <= mem[addr];
            if (we) mem[addr] <= d;
          end
        endmodule
        """);
    static ulong Start(int i, int w, ulong mulk, ulong addk) => ((ulong)i * mulk + addk) >> 7 & Mask(w);

    // ---------------------------------------------------------------- queues

    /// <summary>A queue whose ends have one clock or two of any speeds. Everything must come out once and in order, and it may never hold too much.</summary>
    void Fifo()
    {
        int width = Size("WIDTH", 1, 2, 7, 8, 9, 16, 31, 32, 33, 48, 63, 64, 65, 100, 128), depth = Size("DEPTHBITS", 1, 2, 3, 4, 5, 6), cross = Size("CROSS", 0, 1, 1, 1), stages = Size("STAGES", 2, 3, 4), ahead = Size("AHEAD", 0, 1);
        int wh = Size("WRITECLOCK", Range(2, 17)), rh = Size("READCLOCK", Range(2, 17)), phase = Size("PHASE", Range(0, 9)), fast = Size("PUTS", 1, 4, 8, 12, 15, 16), eager = Size("GETS", 1, 4, 8, 12, 15, 16), async = Size("ASYNC", 0, 1), words = Size("WORDS", Range(1, 400));
        if (cross == 0) { rh = wh; phase = 0; }
        ulong key = body.Next() | 1, more = body.Next();
        Queue(async);
        Line($$"""
            module t;
              localparam int WIDTH = {{width}}, DB = {{depth}}, CROSS = {{cross}}, STAGES = {{stages}}, AHEAD = {{ahead}}, WORDS = {{words}};
            """);
        Bench((words + 20) * Math.Max(wh, rh) * 10 + 200);
        Line($$"""
              logic wclk = 0, rclk = 0;
              always #{{wh}} wclk = ~wclk;
              {{(cross == 0 ? "always @(wclk) rclk = wclk;" : $"initial begin #{phase}; forever #{rh} rclk = ~rclk; end")}}
              function automatic logic [WIDTH-1:0] word(input int k);
                logic [63:0] v;
                v = 64'(k) * {{Hex(64, key)}} + {{Hex(64, more)}};
                v = v ^ (v >> 29);
                return WIDTH'({v * 64'd{{body.Below(1000) * 2 + 3}}, v});
              endfunction
              logic put = 0, get = 0, late = 0;
              logic [WIDTH-1:0] d = '0;
              wire [WIDTH-1:0] q;
              wire full, empty;
              wire [DB:0] room;
              logic [31:0] a = 32'h{{(uint)body.Next() | 1:x}}, b = 32'h{{(uint)body.Next() | 1:x}};
              int sent = 0, taken = 0;
              queue #(.WIDTH(WIDTH), .DB(DB), .CROSS(CROSS), .STAGES(STAGES), .AHEAD(AHEAD)) u (.wclk(wclk), .rclk({{(cross == 0 ? "wclk" : "rclk")}}), .rst(rst), .put(put), .d(d), .full(full), .room(room), .get(get), .empty(empty), .q(q));
              always @(negedge wclk) begin
                a = a ^ (a << 13); a = a ^ (a >> 17); a = a ^ (a << 5);
                put = 0;
                if (!rst && !full && sent < WORDS && a[7:4] < {{fast}}) begin put = 1; d = word(sent); sent = sent + 1; end
              end
              always @(negedge wclk) if (!rst) check(200000 + sent, 64'(full), 64'(room == 0));
              task take(input int k);
                check(k, 64'(q), 64'(word(k)));
                check(100000 + k, 64'(q >> (WIDTH > 64 ? 64 : 0)), 64'(word(k) >> (WIDTH > 64 ? 64 : 0)));
                if (k % 16 == 2) $display("%0d %h", k, q);
              endtask
              always @(negedge rclk) begin
                b = b ^ (b << 13); b = b ^ (b >> 17); b = b ^ (b << 5);
                if (late) take(taken - 1);
                late = 0;
                get = 0;
                if (!rst && !empty && b[7:4] < {{eager}}) begin
                  get = 1;
                  if (AHEAD != 0) take(taken); else late = 1;
                  taken = taken + 1;
                end
              end
              initial begin
                #{{Math.Max(wh, rh) * 6 + 1}} rst = 0;
                wait (taken == WORDS);
                #{{Math.Max(wh, rh) * 14}};
                check(300000, 64'(empty), 64'd1);
                check(300001, 64'(room), 64'd1 << DB);
                check(300002, 64'(sent), 64'(WORDS));
            """);
        Finish(); Line("  end\nendmodule");
    }

    // ---------------------------------------------------------------- caches

    /// <summary>A cache with one or more ways. Each read must give what a plain memory would, and the number of hits must be right too.</summary>
    void Cache()
    {
        int xlen = Size("XLEN", 8, 16, 24, 32, 64), sets = Size("SETBITS", 0, 1, 2, 3, 4), ways = 1 << Size("WAYBITS", 0, 1, 1, 2, 3), line = Size("LINEBITS", 0, 1, 2, 3), tag = Size("TAGBITS", 1, 2, 3, 4), back = Size("BACK", 0, 1), policy = Size("POLICY", 0, 1), wait = Size("WAIT", 0, 1, 2, 5), async = Size("ASYNC", 0, 1), count = Size("OPS", Range(1, 500)), style = Size("STYLE", 0, 1);
        int aw = sets + line + tag, lanes = xlen / 8; ulong mulk = body.Next() | 1, addk = body.Next();
        var plain = Enumerable.Range(0, 1 << aw).Select(i => Start(i, xlen, mulk, addk)).ToArray(); List<ulong> what = [], data = [], want = []; int hits = 0, evicted = 0;
        var held = new int[1 << sets, ways]; var dirty = new bool[1 << sets, ways]; var order = new List<int>[1 << sets]; var turn = new int[1 << sets];
        for (var s = 0; s < 1 << sets; s++) { order[s] = [.. Enumerable.Range(0, ways)]; for (var w = 0; w < ways; w++) held[s, w] = -1; }
        void Use(int a, bool we, ulong strobe, ulong d)
        {
            int s = a >> line & (1 << sets) - 1, t = a >> (line + sets), w = Enumerable.Range(0, ways).FirstOrDefault(w => held[s, w] == t, -1);
            if (w >= 0) hits++;
            else
            {
                w = policy == 0 ? order[s][^1] : turn[s]; if (policy == 1) turn[s] = (turn[s] + 1) % ways;
                if (dirty[s, w]) evicted++;
                (held[s, w], dirty[s, w]) = (t, false);
            }
            order[s].Remove(w); order[s].Insert(0, w);
            if (we) { for (var l = 0; l < lanes; l++) if ((strobe >> l & 1) != 0) plain[a] = (plain[a] & ~(0xFFUL << (8 * l))) | (d & (0xFFUL << (8 * l))); if (back == 1) dirty[s, w] = true; }
            what.Add((we ? 1UL : 0) << (aw + lanes) | strobe << aw | (uint)a); data.Add(d); want.Add(we ? 0 : plain[a]);
        }
        var near = 0;
        for (var i = 0; i < count; i++) { near = body.P(0.6) ? (near + body.Between(-2, 3)) & (1 << aw) - 1 : body.Below(1 << aw); Use(near, body.P(0.45), body.P(0.6) ? Mask(lanes) : body.Next() & Mask(lanes), body.Next() & Mask(xlen)); }
        for (var i = 0; i < Math.Min(1 << aw, 256); i++) Use(i, false, 0, 0);
        Ram(mulk, addk, async);
        CacheUnit(style, async);
        Line($$"""
            module t;
              localparam int XLEN = {{xlen}}, SB = {{sets}}, WAYS = {{ways}}, LB = {{line}}, TB = {{tag}}, BACK = {{back}}, POLICY = {{policy}}, WAIT = {{wait}}, OPS = {{what.Count}};
              localparam int AW = SB + LB + TB;
            """);
        Bench(what.Count * (10 + (2 << line) * (wait + 3)) + 100);
        Line("""
              logic go = 0, we = 0;
              logic [XLEN/8-1:0] strobe = '0;
              logic [AW-1:0] addr = '0;
              logic [XLEN-1:0] d = '0;
              wire done, req, put, ack;
              wire [XLEN-1:0] q, give, back;
              wire [AW-1:0] at;
              wire [31:0] hits, evicted;
              logic [XLEN/8+AW:0] what [0:OPS-1];
              logic [XLEN-1:0] data [0:OPS-1];
              logic [XLEN-1:0] want [0:OPS-1];
              cache #(.XLEN(XLEN), .SB(SB), .WAYS(WAYS), .LB(LB), .TB(TB), .BACK(BACK), .POLICY(POLICY)) c (.clk(clk), .rst(rst), .go(go), .we(we), .strobe(strobe), .addr(addr), .d(d), .done(done), .q(q),
                .req(req), .put(put), .at(at), .give(give), .ack(ack), .back(back), .hits(hits), .evicted(evicted));
              ram #(.BUS(XLEN), .AW(AW), .WAIT(WAIT)) m (.clk(clk), .rst(rst), .req(req), .we(put), .addr(at), .d(give), .ack(ack), .q(back));
            """);
        Fill("what", 1 + lanes + aw, what); Fill("data", xlen, data); Fill("want", xlen, want);
        Line($$"""
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                for (int i = 0; i < OPS; i++) begin
                  {we, strobe, addr} = what[i];
                  d = data[i];
                  go = 1;
                  do @(negedge clk); while (!done);
                  if (!we) check(i, 64'(q), 64'(want[i]));
                  if (i % 16 == 9) $display("%0d %h %0d", i, q, hits);
                  go = 0;
                  if (i % 3 == 1) @(negedge clk);
                end
                @(negedge clk);
                check(900001, 64'(hits), 64'd{{hits}});
                check(900002, 64'(evicted), 64'd{{evicted}});
            """);
        Finish(); Line("  end\nendmodule");
    }

    /// <summary>The queue itself. With CROSS each end has its own clock.</summary>
    void Queue(int async)
    {
        string Rst(string clk) => async == 1 ? $"posedge {clk} or posedge rst" : $"posedge {clk}";
        Line($$"""
            module queue #(parameter int WIDTH = 8, parameter int DB = 2, parameter int CROSS = 0, parameter int STAGES = 2, parameter int AHEAD = 0)
              (input logic wclk, input logic rclk, input logic rst, input logic put, input logic [WIDTH-1:0] d, output logic full, output logic [DB:0] room,
              input logic get, output logic empty, output logic [WIDTH-1:0] q);
              logic [WIDTH-1:0] mem [0:(1<<DB)-1];
              logic [DB:0] head, tail, headseen, tailseen;
              function automatic logic [DB:0] gray(input logic [DB:0] v);
                return v ^ (v >> 1);
              endfunction
              function automatic logic [DB:0] back(input logic [DB:0] v);
                for (int i = 0; i <= DB; i++) back[i] = ^(v >> i);
              endfunction
              generate
                if (CROSS != 0) begin : two
                  // Only one bit of a Gray number changes, so the other side sees the old number or the new one.
                  logic [DB:0] headgray, tailgray;
                  logic [STAGES-1:0][DB:0] toread, towrite;
                  {{Ff()}} @({{Rst("wclk")}}) if (rst) headgray <= '0; else if (put && !full) headgray <= gray(head + 1'b1);
                  {{Ff()}} @({{Rst("rclk")}}) if (rst) tailgray <= '0; else if (get && !empty) tailgray <= gray(tail + 1'b1);
                  {{Ff()}} @({{Rst("rclk")}}) if (rst) toread <= '0; else toread <= {toread[STAGES-2:0], headgray};
                  {{Ff()}} @({{Rst("wclk")}}) if (rst) towrite <= '0; else towrite <= {towrite[STAGES-2:0], tailgray};
                  assign headseen = back(toread[STAGES-1]);
                  assign tailseen = back(towrite[STAGES-1]);
                end else begin : one
                  assign headseen = head;
                  assign tailseen = tail;
                end
              endgenerate
              wire [DB:0] used = head - tailseen;
              assign full = used[DB];
              assign room = (DB+1)'(1 << DB) - used;
              assign empty = headseen == tail;
              {{Ff()}} @(posedge wclk) if (put && !full) mem[head[DB-1:0]] <= d;
              {{Ff()}} @({{Rst("wclk")}}) if (rst) head <= '0; else if (put && !full) head <= head + 1'b1;
              {{Ff()}} @({{Rst("rclk")}}) if (rst) tail <= '0; else if (get && !empty) tail <= tail + 1'b1;
              generate
                if (AHEAD != 0) begin : ahead
                  assign q = mem[tail[DB-1:0]];
                end else begin : later
                  {{Ff()}} @(posedge rclk) if (get && !empty) q <= mem[tail[DB-1:0]];
                end
              endgenerate
            endmodule
            """);
    }

    /// <summary>The cache itself. go stays until done, and req until ack.</summary>
    void CacheUnit(int style, int async)
    {
        string Of(string field, string way) => style == 1 ? $"lines[set][{way}].{field}" : $"{field}s[int'(set) * WAYS + int'({way})]";   // Icarus can't read the first
        Line($$"""
            module cache #(parameter int XLEN = 32, parameter int SB = 2, parameter int WAYS = 2, parameter int LB = 1, parameter int TB = 2, parameter int BACK = 0, parameter int POLICY = 0)
              (input logic clk, input logic rst, input logic go, input logic we, input logic [XLEN/8-1:0] strobe, input logic [SB+LB+TB-1:0] addr, input logic [XLEN-1:0] d, output logic done, output logic [XLEN-1:0] q,
              output logic req, output logic put, output logic [SB+LB+TB-1:0] at, output logic [XLEN-1:0] give, input logic ack, input logic [XLEN-1:0] back, output int hits, output int evicted);
              localparam int AW = SB + LB + TB;
              localparam int SETS = 1 << SB;
              localparam int WORDS = 1 << LB;
              typedef enum logic [1:0] {LOOK, EVICT, FILL, THROUGH} state_t;
                      state_t s;
              {{(style == 1 ? "typedef struct packed {logic valid; logic dirty; logic [TB-1:0] tag; logic [2:0] age;} line_t;\n      line_t lines [0:SETS-1][0:WAYS-1];" : "logic valids [0:SETS*WAYS-1];\n      logic dirtys [0:SETS*WAYS-1];\n      logic [TB-1:0] tags [0:SETS*WAYS-1];\n      logic [2:0] ages [0:SETS*WAYS-1];")}}
              logic [XLEN-1:0] data [0:SETS*WAYS*WORDS-1];
              logic [2:0] turn [0:SETS-1];
              logic [LB:0] word;
              logic [2:0] victim, way, oldest;
              logic hit, filled;
              wire [SB:0] set = (SB+1)'((addr >> LB) & AW'(SETS - 1));
              wire [LB:0] which = (LB+1)'(addr & AW'(WORDS - 1));
              wire [TB-1:0] tag = addr[AW-1 -: TB];
              function automatic int place(input logic [SB:0] set, input logic [2:0] way, input logic [LB:0] word);
                return (int'(set) * WAYS + int'(way)) * WORDS + int'(word);
              endfunction
              {{body.Pick("always_comb", "always @*")}} begin
                hit = 1'b0;
                way = '0;
                oldest = '0;
                for (int w = 0; w < WAYS; w++) begin
                  if ({{Of("valid", "w")}} && {{Of("tag", "w")}} == tag) begin hit = 1'b1; way = 3'(w); end
                  if ({{Of("age", "w")}} == 3'(WAYS - 1)) oldest = 3'(w);
                end
              end
              wire [XLEN-1:0] now = data[place(set, way, which)];
              wire [2:0] next = POLICY == 0 ? oldest : turn[set];
              logic [XLEN-1:0] merged;
              {{body.Pick("always_comb", "always @*")}}
                for (int i = 0; i < XLEN / 8; i++) merged[8*i +: 8] = strobe[i] ? d[8*i +: 8] : now[8*i +: 8];
              assign req = s != LOOK;
              assign put = s == EVICT || s == THROUGH;
              assign at = s == THROUGH ? addr : (AW'(s == EVICT ? {{Of("tag", "victim")}} : tag) << (SB + LB)) | (AW'(set) << LB) | AW'(word);
              assign give = data[place(set, s == THROUGH ? way : victim, s == THROUGH ? which : word)];
              {{Ff()}} @(posedge clk)
                if (s == LOOK && go && !done && hit && we) data[place(set, way, which)] <= merged;
                else if (s == FILL && ack) data[place(set, victim, word)] <= back;
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin
                  s <= LOOK; done <= 1'b0; q <= '0; word <= '0; victim <= '0; filled <= 1'b0; hits <= 0; evicted <= 0;
                  for (int i = 0; i < SETS; i++) begin
                    turn[i] <= '0;
                    for (int w = 0; w < WAYS; w++) {{(style == 1 ? "lines[i][w] <= {1'b0, 1'b0, TB'(0), 3'(w)};" : "begin valids[i*WAYS+w] <= 1'b0; dirtys[i*WAYS+w] <= 1'b0; tags[i*WAYS+w] <= '0; ages[i*WAYS+w] <= 3'(w); end")}}
                  end
                end else begin
                  done <= 1'b0;
                  case (s)
                    LOOK: if (go && !done) begin
                      if (hit) begin
                        if (!filled) hits <= hits + 1;
                        filled <= 1'b0;
                        for (int w = 0; w < WAYS; w++) if ({{Of("age", "w")}} < {{Of("age", "way")}}) {{Of("age", "w")}} <= {{Of("age", "w")}} + 1'b1;
                        {{Of("age", "way")}} <= '0;
                        if (we && BACK != 0) {{Of("dirty", "way")}} <= 1'b1;
                        q <= now;
                        if (we && BACK == 0) s <= THROUGH; else done <= 1'b1;
                      end else begin
                        victim <= next;
                        turn[set] <= turn[set] == 3'(WAYS - 1) ? '0 : turn[set] + 1'b1;
                        word <= '0;
                        if ({{Of("valid", "next")}} && {{Of("dirty", "next")}}) begin s <= EVICT; evicted <= evicted + 1; end
                        else s <= FILL;
                      end
                    end
                    EVICT: if (ack) begin
                      if (word == WORDS - 1) begin word <= '0; s <= FILL; end else word <= word + 1'b1;
                    end
                    FILL: if (ack) begin
                      if (word == WORDS - 1) begin
                        word <= '0; s <= LOOK; filled <= 1'b1;
                        {{Of("valid", "victim")}} <= 1'b1;
                        {{Of("dirty", "victim")}} <= 1'b0;
                        {{Of("tag", "victim")}} <= tag;
                      end else word <= word + 1'b1;
                    end
                    THROUGH: if (ack) begin s <= LOOK; done <= 1'b1; end
                  endcase
                end
            endmodule
            """);
    }
}
