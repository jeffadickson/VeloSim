// The storage limit applies before multiplying by additional dimensions.
module t;
  typedef struct packed { logic [65536:0] data; } S;
  S obj;
  initial begin obj.data='0; $display("%d", $bits(obj.data)); $finish; end
endmodule
