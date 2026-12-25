// A port may number the elements of the array connected to it differently: element 0 of `o` in `stage` is element 10
// outside. What reads an element must run after what writes it, whatever the numbers are.
// The simulator Verilator 5.050 prints the same lines.
module adder(input logic [7:0] i, a, output logic [7:0] o);
  assign o = i + a;
endmodule

module stage(output logic [7:0] o[3:0], input logic [7:0] i);
  logic [7:0] a[3:0];
  initial a = '{8'h10, 8'h21, 8'h32, 8'h43};
  adder adders[3:0](.o(o), .a(a), .i(i));
endmodule

module relay(output logic [7:0] o[5:8], input logic [7:0] i[20:23]);
  assign o[5] = i[20] + 1;
  assign o[6] = i[21] + o[5];
  assign o[7] = i[22] + o[6];
  assign o[8] = i[23] + o[7];
endmodule

module printed(input logic [7:0] i);
  logic [7:0] all[7:4], pairs[2][3:2];
  assign all[4] = i, all[5] = i + 1, all[6] = all[5] + 1, all[7] = all[6] + 1;
  assign pairs[0][2] = i, pairs[0][3] = i + 1, pairs[1][2] = i + 2, pairs[1][3] = i + 3;
  always @(negedge t.clk) $display("%p %p", all, pairs);
endmodule

module t;
  logic clk = 0;
  logic [7:0] i = 0;
  int cycles = 0;
  logic [7:0] o[13:10], r[1:4], ring[13:11];
  wire [31:0] all = {o[13], o[12], o[11], o[10]};
  wire [31:0] relayed = {r[1], r[2], r[3], r[4]};
  logic [31:0] seen = 0, relay_seen = 0;
  logic [7:0] ring_seen = 0;

  stage s(.o(o), .i(i));
  relay e(.o(r), .i(o));
  printed p(.i(i));

  assign ring[13] = ring[12] ^ 8'h55;
  assign ring[12] = ring[11] + 3;
  assign ring[11] = i;

  always #5 clk = !clk;
  always @(posedge clk) begin
    i <= i + 7;
    seen <= all;
    relay_seen <= relayed;
    ring_seen <= ring[13];
    cycles <= cycles + 1;
    $display("%0d %h %h %h", cycles, seen, relay_seen, ring_seen);
    if (cycles == 5) $finish;
  end
endmodule
