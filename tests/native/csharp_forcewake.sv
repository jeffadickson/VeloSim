// A force or release concerns only the logic around the signal it names.
module leaf(input logic clk, input logic [3:0] d, output logic [3:0] q, output logic r);
  always_ff @(posedge clk) q <= d + 4'd1;
  assign r = q[0] ^ d[1];
endmodule
module t;
  logic clk = 0;
  logic [3:0] d = 0, q; logic r;
  logic [7:0] v, held = 8'h11; wire [7:0] n, fixed = 8'h5a;
  logic [99:0] wide; wire [99:0] widen; logic [7:0] follow, src = 3, viaq;
  logic [7:0] seen_v, seen_n, seen_fixed, seen_follow, seen_viaq; logic [99:0] seen_wide;
  int cyc = 0; int unsigned sum = 0;
  leaf u(.*);
  assign n = {q, d}; always_comb v = n + 8'd3;
  assign widen = {25{q}}; always_comb wide = widen ^ 100'(d);
  assign viaq = {4'd0, q} + 8'd7;
  always_comb follow = src ^ 8'h80;
  assign seen_v = v + 1, seen_n = ~n, seen_fixed = fixed + 8'd2, seen_follow = follow + 8'd1, seen_viaq = viaq * 3;
  assign seen_wide = {wide[49:0], wide[99:50]};
  task show(string at);
    $display("%0d %s v=%h/%h n=%h/%h fixed=%h/%h wide=%h/%h follow=%h/%h viaq=%h/%h held=%h r=%b", cyc, at, v, seen_v, n, seen_n,
             fixed, seen_fixed, wide, seen_wide, follow, seen_follow, viaq, seen_viaq, held, r);
  endtask
  initial begin
    repeat (40) begin
      #5 clk = 1; #5 clk = 0;
      d = d + 4'd3; src = src + 8'd5;
      cyc++;
      #1;
      release u.r; // Never forced
      case (cyc)
        2: force v = 8'h77;
        4: release v;
        5: force n = 8'h0f;
        7: release n;
        8: force fixed[3:0] = 4'h1;
        10: release fixed[1:0];
        11: release fixed;
        12: force wide[70:3] = 68'h5_1234_5678_9abc_def0;
        14: release wide[40:20];
        16: release wide;
        17: force follow = viaq; // Follows logic
        21: release follow;
        22: force viaq[5:2] = src[3:0]; // A part that follows
        25: release viaq;
        26: force held = 8'h99;
        27: release held; // A variable keeps the value
        28: held = 8'h22;
        29: begin force follow = viaq; force viaq = src; end // One follows the other
        33: begin release viaq; end
        35: release follow;
        default: ;
      endcase
      #1 show("after");
    end
    $display("%0d", sum);
    $finish;
  end
  always @(negedge clk) begin // A clocked process that forces
    if (cyc % 7 == 3) force d[0] = 1'b1;
    else if (cyc % 7 == 5) release d[0];
    sum <= sum * 3 + 32'(seen_v) + 32'(seen_n);
  end
endmodule
