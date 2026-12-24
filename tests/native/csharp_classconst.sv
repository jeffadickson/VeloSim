// Constant evaluation must use the lexical owner of each class member.
virtual class Recipe #(int N = 1);
  localparam int K = N;
  static function int size();
    return K;
  endfunction
  typedef enum { Low = 15, High = 21 } Label;
endclass
class Buffer #(int Length = Recipe#(11)::K);
  static function int capacity();
    return Length;
  endfunction
endclass
module t;
  localparam int K = 99;
  typedef Recipe#(7) First;
  typedef First Alias;
  localparam int A = Alias::K;
  localparam int B = Recipe#(2 + 3)::K;
  localparam int C = Buffer#(First::K)::capacity();
  localparam int D = Buffer#()::capacity();
  localparam int E = int'(Recipe#(3)::High);
  localparam int F = Buffer#(Buffer#(Recipe#(6)::K)::Length)::capacity();
  localparam int G = A + B + C + D + E + F;
  bit [G-1:0] storage;
  initial begin
    if (A != 7 || B != 5 || C != 7 || D != 11 || E != 21 || F != 6) $fatal(1, "binding");
    if ($bits(storage) != 57) $fatal(1, "layout");
    $display("CLASS_CONSTANTS_OK");
    $finish;
  end
endmodule
