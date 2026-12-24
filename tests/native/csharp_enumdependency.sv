// A dependent label must follow the instance override and the earlier
// parameter, including the implicit successor and an unbased fill.
module dependent #(parameter int SHIFT=2);
  localparam logic [7:0] A=(1<<SHIFT), B=(A<<1);
  typedef enum logic [7:0] {Zero='0, Low=A, Both=A|B, Next} flags_t;
  localparam flags_t DEFAULT_VALUE=Both;
  typedef enum int {FromType=int'(DEFAULT_VALUE)+5, Successor} counter_t;
  typedef enum logic [3:0] {Packed={2'b01,2'b10}, All='1} packed_t;
  initial begin
    if (Zero!=0 || Low!=8 || Both!=24 || Next!=25) $stop;
    if (DEFAULT_VALUE!=24 || FromType!=29 || Successor!=30) $stop;
    if (Packed!=6 || All!=15) $stop;
    $display("ENUM_DEPENDENCY_OK");
    $finish;
  end
endmodule
module t;
  dependent #(.SHIFT(3)) u();
endmodule
