// Class parameters that are arrays, reals or wide values (IEEE 1800-2023 8.25).
module csharp_classparameterarrays;
  typedef enum {RED, GREEN, BLUE} color;
  localparam int LIST[2] = '{1, 2};

  class table_of #(int N = 2, int K[N] = '{4, 5});
    static int calls = 0;
    static function int at(int i);
      calls++;
      return K[i];
    endfunction
  endclass
  class grid #(parameter int K[2][3] = '{'{1, 2, 3}, '{4, 5, 6}});
    function void show();
      foreach (K[i, j]) $write("%0d ", K[i][j]);
      $display("%p", K);
    endfunction
  endclass
  class mixed #(real R = 1.5, real Q[2] = '{0.5, 2.5}, string S[2] = '{"a", "b"}, color C[2] = '{BLUE, RED});
    function void show();
      $display("%f %f %s %s", R * 2, Q[1], S[1], C[0].name());
    endfunction
  endclass
  class wide #(bit [99:0] W = 100'h5, int list[$] = '{1, 2}, int map[string] = '{"a": 1}, localparam int D = $bits(W) / 10);
    function void show();
      $display("%h %0d %p %p", W, D, list, map);
    endfunction
  endclass
  class typed #(type T = int, T V = 3, T A[2] = '{4, 5});
    function void show();
      $display("%p %p", V, A);
    endfunction
  endclass
  class base #(int K[2] = '{1, 2});
    int sum;
    function new();
      sum = K.sum();
    endfunction
  endclass
  class derived #(int M[2] = '{5, 6}) extends base #(M);
  endclass

  grid #() g1;
  grid #('{'{7, 8, 9}, '{1, 1, 1}}) g2;
  mixed #() m1;
  mixed #(2.25, '{1, 2}, '{"x", "y"}, '{GREEN, GREEN}) m2;
  wide #() w1;
  wide #(100'hf_0000_0000_0000_0000_0000_0000, '{4, 5, 6}, '{"z": 9}) w2;
  typed #() t1;
  typed #(real, 1.5, '{2.5, 3.5}) t2;
  typed #(string, "x", '{"y", "z"}) t3;
  derived #() d1;
  derived #('{10, 20}) d2;

  initial begin
    $display("%0d %0d", table_of#()::at(1), table_of#(3, '{7, 8, 9})::at(2));
    // The same values name the same class.
    void'(table_of#(2, LIST)::at(0));
    void'(table_of#(2, '{1, 2})::at(0));
    $display("%0d %0d", table_of#(2, LIST)::calls, table_of#(2, '{2, 1})::calls);
    g1 = new; g2 = new; g1.show(); g2.show();
    m1 = new; m2 = new; m1.show(); m2.show();
    w1 = new; w2 = new; w1.show(); w2.show();
    t1 = new; t2 = new; t3 = new; t1.show(); t2.show(); t3.show();
    d1 = new; d2 = new;
    $display("%0d %0d", d1.sum, d2.sum);
    $finish;
  end
endmodule
