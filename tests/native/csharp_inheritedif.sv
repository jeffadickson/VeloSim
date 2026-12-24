// Elided interface headers inherit the type but keep independent actuals.
interface data_if #(parameter int W=2, parameter int N=W+3) ();
  typedef struct packed { logic [W-1:0] addr; logic [N-1:0] payload; } msg_t;
  msg_t msg;
  logic [W-1:0] tag;
endinterface
module check_width #(parameter int WIDTH=1) ();
  initial if (WIDTH != 23) $stop;
endmodule
module receiver(data_if x, y, input logic ready);
  typedef x.msg_t first_t;
  typedef y.msg_t other_t;
  first_t a;
  other_t b;
  check_width #(.WIDTH($bits({x.tag, {y.tag, x.tag}}))) check();
  initial begin
    #1;
    if (!ready || $bits(a)!=13 || $bits(b)!=29) $stop;
    if ($bits(x.msg.addr)!=5 || $bits(y.msg.payload)!=16) $stop;
  end
endmodule
module t;
  data_if #(5) p();
  data_if #(13) q();
  localparam int Count = q.N;
  receiver r(p,q,1'b1);
  initial begin
    #2;
    if (Count!=16) $stop;
    $display("INHERITED_IF_OK");
    $finish;
  end
endmodule
