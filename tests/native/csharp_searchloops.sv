// Loops that look for the first hit, and short assignments under a condition inside loops.
module arbiter (input logic [4:0] empty, ready, input logic [4:0][2:0] want, last, output logic [4:0] granted, get,
                output logic [4:0][2:0] grant);
  always_comb begin
    get = '0;
    for (int o = 0; o < 5; o++) begin
      granted[o] = 0;
      grant[o] = '0;
      for (int k = 1; k <= 5; k++) begin
        automatic int i = (int'(last[o]) + k) % 5;
        if (!granted[o] && !empty[i] && int'(want[i]) == o) begin granted[o] = 1; grant[o] = 3'(i); end
      end
      if (granted[o] && ready[o]) get[grant[o]] = 1;
    end
  end
endmodule

module searches (input logic [31:0] r, output logic [31:0] seen);
  logic found, other, late;
  logic [5:0] first, hits, turns;
  logic [3:0] a, b, marks;
  logic [7:0] each;
  always_comb begin
    // Something else happens on every turn, so the loop has to go on after the hit.
    found = 0; first = '0; turns = '0;
    for (int i = 0; i < 32; i++) begin
      turns = turns + 6'(r[i]);
      if (!found && r[i]) begin found = 1; first = 6'(i); end
    end
    // The flag is set only for some hits, and can be cleared again.
    other = 0; hits = '0;
    for (int i = 0; i < 16; i++)
      if (!other && r[i]) begin
        hits = hits + 1;
        if (r[i + 16]) other = 1;
      end
    // Each turn has another flag.
    each = r[7:0];
    for (int i = 0; i < 8; i++) if (!each[i] && r[i + 8]) each[i] = 1;
    // The flag that a hit sets says where the next flag is.
    marks = r[3:0];
    late = 0;
    for (int i = 0; i < 4; i++) if (!marks[r[5:4]] && r[i + 6]) begin marks[r[5:4]] = r[i + 10]; late = !late; end
    // Later assignments use what earlier ones set.
    a = r[3:0]; b = r[7:4];
    for (int i = 0; i < 6; i++) begin
      if (r[i] && !r[i + 8]) begin a = b; b = a ^ 4'(i); end
      if (r[i + 3] || r[i + 9]) a[r[i +: 2]] = b[i & 3];
    end
  end
  assign seen = {found, other, late, first, 6'(hits), each, marks, a, b} ^ 32'(turns);
endmodule

module csharp_searchloops;
  logic clk = 0;
  always #1 clk = ~clk;
  int cycle = 0;
  logic [63:0] r = 64'h9e37_79b9_7f4a_7c15;
  logic [4:0] granted, get;
  logic [4:0][2:0] grant, last = '0;
  logic [31:0] seen, one = '0, two = '0;
  arbiter arb(.empty(r[4:0] & r[9:5]), .ready(r[14:10] | r[19:15]), .want(r[34:20]), .last, .granted, .get, .grant);
  searches search(.r(cycle[0] ? r[31:0] : r[31:0] & r[63:32]), .seen);
  always_ff @(posedge clk) begin
    cycle <= cycle + 1;
    r <= {r[62:0], r[63] ^ r[62] ^ r[60] ^ r[59]} ^ (cycle % 7 == 0 ? 64'h1234_5678_9abc_def1 : '0);
    for (int o = 0; o < 5; o++) if (granted[o] && r[10 + o]) last[o] <= grant[o];
    one <= {one[30:0], one[31]} ^ 32'({granted, get, grant});
    two <= {two[30:0], two[31]} ^ seen;
    if (cycle == 3000) begin
      $display("SEARCH %h %h %h", one, two, last);
      $finish;
    end
  end
endmodule
