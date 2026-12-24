// Matching packed typedefs share static storage. Reversing a range,
// changing its sign, or changing its rank creates a different type.
typedef logic signed [7:0] octet_t;
typedef logic signed [7:0] twin_t;
typedef logic signed [0:7] reversed_t;
typedef logic [7:0] unsigned_t;
typedef logic signed [1:0][3:0] matrix_t;
class Slot #(type T=int);
  static int count;
  static function int step();
    count=count+1;
    return count;
  endfunction
endclass
module t;
  initial begin
    if (Slot#(octet_t)::step()!=1) $stop;
    if (Slot#(twin_t)::step()!=2) $stop;
    if (Slot#(reversed_t)::step()!=1) $stop;
    if (Slot#(unsigned_t)::step()!=1) $stop;
    if (Slot#(matrix_t)::step()!=1) $stop;
    if (Slot#(octet_t)::step()!=3) $stop;
    $display("packed identity 6");
    $finish;
  end
endmodule
