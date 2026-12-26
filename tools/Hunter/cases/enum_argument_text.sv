// %p of an enumeration is its name, also for an argument of a function. VeloSim printed the number.
typedef enum logic [1:0] {A = 2'h3, B = 2'h1, C = 2'h2} e_t;
module t;
  function automatic int f(input e_t a);
    $display("argument %p, text %s", a, $sformatf("%p", a));
    return 0;
  endfunction
  task automatic k(input e_t a, inout e_t b);
    $display("task %p %p", a, b);
  endtask
  e_t v = B;
  initial begin
    e_t l = C;
    $display("%p %p %0d", v, l, f(C)); k(A, v); $finish;
  end
endmodule
