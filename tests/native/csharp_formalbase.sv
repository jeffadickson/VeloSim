// The declaring base owns a single static slot. Resolve the formal before
// installing the extends edge, independently for each specialization.
class A;
  static int count = 2;
  int value = 5;
  static function int read();
    return count;
  endfunction
endclass
class B;
  static int count = 3;
  int value = 7;
  static function int read();
    return count;
  endfunction
endclass
class Child #(type T = A) extends T;
endclass
module t;
  Child#(A) a;
  Child#(B) b;
  initial begin
    a = new;
    b = new;
    if (a.value != 5 || b.value != 7) $fatal(1,"wrong base");
    Child#(B)::count = 11;
    if (Child#(A)::read() != 2 || Child#(B)::read() != 11) $fatal(1,"method");
    if (B::count != 11 || A::count != 2) $fatal(1,"static alias");
    $display("FORMAL_BASE_OK");
    $finish;
  end
endmodule
