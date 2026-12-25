// Random samples with starts, stops, guards and reads in between. A checksum covers every number of bins that were
// hit often enough. It comes from the implementation that searched all bins at each sample.
module t;
  int unsigned sum = 0; function automatic void add(int n, int m); sum = {sum[30:0], sum[31]} ^ (n * 65599 + m); endfunction
  logic clk = 0; always #5 clk = ~clk;
  int cyc = 0; bit [31:0] seed = 32'h9e3779b7;
  logic [3:0] a = 0; logic signed [4:0] b = 0; logic [11:0] w = 0; logic [2:0] s = 0; bit g = 1, h = 1; logic [1:0] x4 = 0;
  function automatic bit [31:0] next(); seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; endfunction
  covergroup cg @(posedge clk);
    option.per_instance = 1; option.at_least = 17;
    plain: coverpoint a;
    guarded: coverpoint a iff (g) { bins lo = {[0:3]}; bins mid[] = {[4:7]}; bins hi[2] = {[8:12]} iff (h); bins rest = default; }
    overlap: coverpoint a { bins e = {0,2,4,6,8}; bins q[] = {[0:4]}; bins r = {[3:9]} iff (h); ignore_bins no = {5}; }
    neg: coverpoint b { bins n[4] = {[-16:-1]}; bins z = {0}; bins p = {[1:15]}; ignore_bins gone = {[-4:-2]}; }
    wide: coverpoint w { bins low[4] = {[0:99]}; bins one = {100}; bins big[8] = {[101:4095]}; }
    autow: coverpoint w;
    moves: coverpoint s { bins up = (0 => 1 => 2); bins any[] = (1,2 => 3,4); bins rep = (5 [*2]); bins st[] = {[0:3]}; bins o = default sequence; }
    unk: coverpoint x4;
    c1: cross plain, guarded;
    c2: cross overlap, neg iff (h);
    c3: cross wide, moves;
    c4: cross plain, wide, neg;
    c5: cross plain, unk { bins some = binsof(plain) intersect {[0:5]} iff (g); ignore_bins skip = binsof(unk) intersect {2}; }
    c6: cross a, x4;
  endgroup
  cg c[2];
  covergroup hand with function sample(int v, bit ok); option.at_least = 5; p: coverpoint v[4:0] iff (ok); q: coverpoint v[9:0] { bins k[16] = {[0:1023]}; } pq: cross p, q; endgroup
  hand d = new;
  initial begin c[0] = new; c[1] = new; end
  task automatic show();
    int n, m;
    for (int i = 0; i < 2; i++) begin
      void'(c[i].get_inst_coverage(n, m)); add(n, m);
      `define P(X) void'(c[i].X.get_inst_coverage(n, m)); add(n, m);
      `P(plain) `P(guarded) `P(overlap) `P(neg) `P(wide) `P(autow) `P(moves) `P(unk) `P(c1) `P(c2) `P(c3) `P(c4) `P(c5) `P(c6)
    end
    void'(d.get_inst_coverage(n, m)); add(n, m);
  endtask
  always @(negedge clk) begin
    bit [31:0] r; r = next(); cyc++;
    if (r[1:0] == 0) a = r[7:4]; if (r[9:8] == 0) b = r[14:10]; if (r[17:16] == 0) w = r[18] ? 12'(r[30:24]) : r[31:20];
    r = next();
    if (r[0]) s = r[3:1]; if (r[7:5] == 0) g = r[8]; if (r[11:9] == 0) h = r[12];
    if (r[15:14] == 0) x4 = r[16] ? 2'bx : r[18:17];
    if (r[23:19] == 0) c[r[24]].stop(); if (r[23:19] == 1) c[r[24]].start();
    if (r[23:19] == 2) c[r[24]].overlap.stop(); if (r[23:19] == 3) c[r[24]].overlap.start();
    if (r[23:19] == 4) c[0].c1.stop(); if (r[23:19] == 5) c[0].c1.start();
    if (r[28:26] == 0) begin d.sample(int'(r[31:20]), r[1]); d.sample(int'(r[31:20]), r[2]); end
    if (cyc % 5 == 0) show();
    if (cyc == 4000) begin
      show(); $display("COVERGROUP_COUNTS %h", sum); $finish;
    end
  end
endmodule
