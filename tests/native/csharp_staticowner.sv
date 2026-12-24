// Both name lookup and storage must use the selected class definition.
class codec #(parameter int W=3);
  typedef struct packed {logic [W-1:0] data;} word_t;
  static int count;
  static function word_t pack(input logic [W-1:0] value);
    pack.data=value;
  endfunction
  static function int bump();
    count=count+1;
    return count;
  endfunction
endclass
module t;
  localparam int N=5;
  typedef codec#(N) middle;
  codec#(N)::word_t small_word;
  codec#(9)::word_t large_word;
  initial begin
    small_word=codec#(N)::pack(31);
    large_word=codec#(9)::pack(257);
    if (small_word.data!=31 || large_word.data!=257) $stop;
    if (codec#(N)::bump()!=1) $stop;
    if (middle::bump()!=2) $stop;
    if (codec#(9)::bump()!=1) $stop;
    if (codec#(5)::count!=2 || codec#(9)::count!=1) $stop;
    $display("STATIC_OWNER_OK");
    $finish;
  end
endmodule
