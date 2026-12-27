package pk;
endpackage
module dut #(parameter int W = 33) (input logic clk);
  logic [7:0] oh;
  logic [7:0] o0;
  logic [7:0] o1;
  logic clk2 = '0;
  logic in0 = '0;
  logic rst_n = '0;
  logic signed [0:0] in1 = '0;
  int r5 = 0;
  logic dclk = 0;
  logic [1:0] dcnt = 0;
  struct {logic a; int b;} x19 = '{1'd1, 0};
  int r23 = 0;
  function automatic logic signed [7:0] fn7(input logic [7:0] a0);
    return 0;
  endfunction
  always @(posedge clk) begin : b24
    automatic int n20 = r23;
    r23 <= {n20[7:0], n20[31]} ^ (x19.a);
  end
  always_ff @(posedge clk) begin
    dcnt <= dcnt + 1;
    dclk <= dcnt[1];
  end
  initial begin : pr22
    forever begin
      @(posedge clk);
      x19.a <= #14 r5;
    end
  end
  always_ff @(posedge dclk) begin
    r5 <= 1;
  end
  assign o1 = '0;
  assign oh = '0;
  assign o0 = '0;
  always @(t.clk) #3 $display("RP SIG %m %0t %h", $time, r23);
endmodule
module t;
  logic clk = 0;
  int cyc = 0;
  logic [7:0] s0 = 64'hfe728eff02c23c37, s1 = 64'hffa754f7f75bafef;
  function automatic logic [7:0] nx(input logic [7:0] v);
    return 0;
  endfunction
  logic in0 = 0;
  logic signed [0:0] in1 = 0;
  logic [7:0] o0;
  logic [7:0] o1;
  logic [7:0] oh;
  dut dut(clk);
  always @(posedge clk) begin
    s0 <= 0; s1 <= 0; cyc <= cyc + 1;
    if (cyc == 60) #1 $finish;
  end
  always #5 clk = ~clk;
endmodule
