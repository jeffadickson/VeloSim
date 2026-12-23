// Bind the actual in the caller, then resolve fields in the template.
class lane #(parameter int W=4);
  typedef logic [W-1:0] data_t;
endclass
class bank #(parameter type Word=logic);
  typedef struct packed {Word data; bit valid;} entry_t;
endclass
module t;
  localparam int W=3+4;
  typedef logic [7:0] byte_t;
  typedef logic [0:10] index_t;
  typedef bank#(byte_t)::entry_t byte_entry;
  typedef bank#(index_t)::entry_t index_entry;
  typedef bank#(logic)::entry_t default_entry;
  typedef lane#(.W(W))::data_t payload;
  lane#(W) a;
  lane#(7) b;
  initial begin
    a=new;
    b=a;
    if (a!=b || b==null) $stop;
    if ($bits(payload)!=7 || $bits(default_entry)!=2) $stop;
    if ($bits(byte_entry)!=9 || $bits(index_entry)!=12) $stop;
    $display("CLASS_ACTUALS_OK");
    $finish;
  end
endmodule
