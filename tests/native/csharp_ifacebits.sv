// Query the actual type through a concrete array element, a nested
// receiver and a formal. A caller typedef with the same name is unrelated.
interface word_if #(parameter int W=2) ();
  typedef logic [W-1:0] word_t;
  typedef struct packed { word_t d; bit valid; } msg_t;
  msg_t payload;
endinterface
interface vector_if #(parameter int W=1) ();
  logic [W-1:0] lanes[3];
endinterface
interface rack_if #(parameter int P=4) ();
  word_if #(P+1) row[2] ();
endinterface
module receiver(word_if bus);
  localparam int S=$bits(bus.msg_t);
  initial if (S!=14 || $bits(bus.word_t)!=13) $stop;
endmodule
module t;
  typedef bit [1:0] word_t;
  vector_if #(7) v();
  word_if #(13) a();
  word_if #(7) b[2]();
  rack_if #(10) c();
  localparam int A=$bits(a.word_t);
  localparam int B=$bits(b[1].msg_t);
  localparam int C=$bits(c.row[0].word_t);
  localparam int D=$bits(c.row[0].payload);
  receiver rx(a);
  initial begin
    #1;
    if (A!=13 || B!=8 || C!=11) $stop;
    if ($bits(a.msg_t)!=14 || $bits(b[0].word_t)!=7) $stop;
    if ($bits(c.row[1].msg_t)!=12 || $bits(word_t)!=2) $stop;
    // Compare the early value to the specialized signal. Verilator
    // 5.050 uses the default W=2 for D, unlike its inline query.
    if (D!=12 || $bits(c.row[1].payload)!=12 || $bits(v.lanes)!=21) $stop;
    $display("INTERFACE_BITS_OK");
    $finish;
  end
endmodule
