// Constants and types of a class used by the module that declares it: as parameters, vector
// sizes, array sizes, loop limits and instance parameters (IEEE 1800-2023 6.20, 8.23).
class unit_limits;
  localparam int U = 7;
endclass

package limits;
  class wide;
    localparam BITS = 40'hff_0000_0001;
    localparam NARROW = 4'd9;
  endclass
endpackage

module child #(parameter int W = 1)(output int o);
  assign o = W;
endmodule

module csharp_classconstants #(parameter int G = 2);
  localparam int M = 3;
  typedef logic [M:0] own_type;
  int used = 10, counter = 0;

  virtual class base #(int N = 2);
    localparam int TWICE = N * 2;
    typedef logic [N:0] vec;
    pure virtual function int get();
  endclass

  class conf extends base#(M);
    typedef enum {RED = 5, BLUE = 9} color;
    localparam WIDE = 40'hff_0000_0001;
    localparam string NAME = "abc";
    localparam int HALF = later(8);
    own_type field;
    static int made;
    function new();
      field = M;
      made++;
      counter += used;
    endfunction
    function int get();
      return helper(field) + G;
    endfunction
  endclass

  function automatic int later(int x);
    return x / 2;
  endfunction
  function automatic int helper(int x);
    return x + used;
  endfunction

  localparam int A = conf::TWICE, B = conf::BLUE, H = conf::HALF, U = unit_limits::U + G;
  localparam int S4 = base#(4)::TWICE;
  localparam logic [39:0] C = conf::WIDE, P = limits::wide::BITS;
  localparam string S = conf::NAME;
  logic [conf::TWICE-1:0] vec = '1;
  logic arr [conf::HALF];
  conf::color col = conf::BLUE;
  int o;
  child #(.W(conf::TWICE + 1)) c(o);
  for (genvar i = 0; i < conf::HALF; i++) begin : g
    int z = i;
  end

  initial begin
    conf x;
    x = new;
    #1;
    if (A != 6 || B != 9 || H != 4 || U != 9 || S4 != 8) $fatal(1, "parameters %0d %0d %0d %0d %0d", A, B, H, U, S4);
    if (C != 40'hff_0000_0001 || P != 40'hff_0000_0001 || S != "abc") $fatal(1, "wide %h %h %s", C, P, S);
    if ($bits(limits::wide::BITS) != 40 || $bits(limits::wide::NARROW) != 4) $fatal(1, "widths");
    if ($bits(vec) != 6 || vec != 63 || $size(arr) != 4 || $bits(base#(4)::vec) != 5) $fatal(1, "sizes %0d", $bits(vec));
    if (col != 9 || o != 7 || g[3].z != 3) $fatal(1, "uses %0d %0d", col, o);
    if (x.get() != 15 || conf::made != 1 || counter != 10) $fatal(1, "object %0d %0d", x.get(), counter);
    $display("CLASS_CONSTANTS_OK");
    $finish;
  end
endmodule
