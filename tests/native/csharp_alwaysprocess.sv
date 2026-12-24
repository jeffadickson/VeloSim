// An always block that gives away its process in a function, beside blocks that never use theirs.
module t;
  import std::*;
  process p;
  logic clk = 0;
  int a = 0, b = 0, c = 0;
  function void grab();
    p = process::self();
  endfunction
  always @(posedge clk) a <= a + 1;
  always @(posedge clk) begin
    if (c == 0) grab();
    c <= c + 1;
  end
  always @(posedge clk) begin
    fork b = b + 1; join_none
  end
  initial begin
    repeat (3) begin #1 clk = 1; #1 clk = 0; end
    p.kill();
    repeat (2) begin #1 clk = 1; #1 clk = 0; end
    $display("%0d %0d %0d", a, b, c);
    $display("ALWAYSPROCESS_OK");
    $finish;
  end
endmodule
