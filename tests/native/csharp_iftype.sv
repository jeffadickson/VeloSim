// Siblings have the same declaration but different actual widths. The nested
// field and the formal must both refer to the selected instance.
interface leaf_if #(parameter int N = 3) ();
  typedef struct packed { logic [N-1:0] data; logic tag; } word_t;
endinterface
interface host_if #(parameter int K = 2) ();
  leaf_if #(.N(K+1)) lanes[2] ();
endinterface
module consumer #(parameter int W = 1) (leaf_if bus);
  localparam type a_t = bus.word_t;
  a_t addr;
  initial begin
    addr = '1;
    if ($bits(addr) != W || addr != (1 << W)-1) $stop;
  end
endmodule
module t;
  host_if #(.K(5)) a ();
  host_if #(.K(11)) b ();
  localparam type x_t = a.lanes[1].word_t;
  localparam type y_t = b.lanes[0].word_t;
  x_t x;
  y_t y;
  leaf_if #(.N(4)) c ();
  leaf_if #(.N(10)) d ();
  consumer #(.W(5)) u(c);
  consumer #(.W(11)) v(d);
  initial begin
    x = {6'h2d,1'b1};
    y = {12'hac7,1'b0};
    #1;
    if ($bits(x) != 7 || $bits(y) != 13) $stop;
    if (x.data != 6'h2d || !x.tag || y.data != 12'hac7 || y.tag) $stop;
    $display("IF_TYPE_OK");
    $finish;
  end
endmodule
