// The leftmost array element receives the most significant lane regardless
// of its numeric index. A one-bit actual feeds both clock inputs.
interface Link(input bit clk, input bit [2:0] tag);
  wire [3:0] seen = {clk,tag};
endinterface
module t;
  bit clk;
  bit [2:0] tag;
  bit [7:2] lanes;
  bit [1:0] clocks;
  Link shared[3:2](clk, lanes);
  Link separate[0:1](.clk(clocks), .tag(lanes));
  Link copies[2](.*);
  initial begin
    lanes=6'b101_010; tag=3;
    #1;
    clk=1; clocks=2'b01;
    #1;
    if (shared[3].seen!=13 || shared[2].seen!=10) $stop;
    if (separate[0].seen!=5 || separate[1].seen!=10) $stop;
    if (copies[0].seen!=11 || copies[1].seen!=11) $stop;
    lanes=6'b001_111;
    #1;
    clocks=2'b11; clk=0;
    #1;
    if (separate[0].seen!=9 || separate[1].seen!=15) $stop;
    if (shared[3].seen!=1 || shared[2].seen!=7) $stop;
    $display("IFACELANES_OK");
    $finish;
  end
endmodule
