// These functions and methods return an int, so a comparison with another int is signed. Verilator 5.050 prints the same lines.
module t;
  int m = -5, dyn[], queue[$], map[string], k;
  logic [3:0] a = 4'hf;
  logic [15:0] x;
  bit two;
  class item; rand int v; endclass
  item c = new;
  initial begin
    dyn = new[2];
    queue.push_back(1);
    map["x"] = 1;
    #1 $display("counts %b %b %b %b", $countones(a) > m, $clog2(a) > m, $countbits(a, 1'b1) > m, $bits(a) > m);
    $display("sizes %b %b %b %b", dyn.size() > m, queue.size() > m, map.num() > m, map.exists("x") > m);
    $display("less %b %b %b %b", dyn.size() - 3 < 0, queue.size() - 3 < 0, map.num() - 3 < 0, $countones(a) - 5 < 0);
    $display("status %b %b %b %b", $cast(two, 1) > m, c.randomize() > m, $test$plusargs("none") > m, $value$plusargs("none=%d", k) > m);
    x = 2'($countones(a[1:0]) ^ 9'(m));
    $display("extended %h, unsigned %b", x, $shortrealtobits(-1.0) > 0);
    $finish;
  end
endmodule
