// Package constants, interface array ports, bounded queues and
// container selection together, with output flushed as it is written.
typedef int word_t;
class Shared;
  static int k = 5;
endclass
package p;
  int pk = Shared::k;
  int pw = $bits(word_t);
endpackage
interface bus_if #(parameter int W = 8);
  logic d;
  localparam int W2 = W * 2;
  modport mp(output d);
endinterface
module leaf (input logic clk, bus_if.mp b[1:0], output wire tie = 1'b1);
  localparam int BW = b[0].W2;
  int q[$:5];
  int d1[] = '{1, 2}, d2[] = '{3, 4}, picked[];
  logic [7:0] a[0:3], c[0:3];
  always_ff @(posedge clk) begin
    a[1:3] <= c[0:2];
    picked = clk ? d1 : d2;
  end
  initial begin
    if (p::pk != 5 || p::pw != 32 || BW != 8) $stop;
    q.push_back(1);
    if (q.size() != 1) $stop;
    foreach (c[i]) c[i] = i + 20;
  end
  assign b[1].d = 1;
endmodule
module t;
  logic clk = 0;
  bus_if #(.W(4)) ba[1:0] ();
  wire tie;
  leaf u (.clk(clk), .b(ba), .tie(tie));
  initial begin
    #1 clk = 1;
    #1;
    if (u.a[1] != 20 || u.a[3] != 22) $stop;
    if (u.picked.size() != 2 || u.picked[1] != 2) $stop;
    if (tie !== 1 || ba[1].d !== 1) $stop;
    $display("CONSOLIDATED_OK");
    $finish;
  end
endmodule
