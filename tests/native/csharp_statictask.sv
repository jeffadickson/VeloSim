// Static formals keep their storage across calls and concurrent forks.
module sub (input clk, ref int vr, ref int va[2]);
  always @(posedge clk) begin vr <= 32'h987; va[0] <= 32'ha98; va[1] <= 32'ha9b; end
endmodule
module t;
  bit clk;
  int vr, va[2];
  sub s (.clk, .vr, .va);
  task t1(output int x);
    x = #1 x + 1;
  endtask
  int expected;
  task t2(inout int x);
    #5 if (x !== expected) $stop;
  endtask
  task factorial1(input [31:0] x, output [31:0] out);
    if (x >= 2) begin factorial1(x - 1, out); out = out * x; end
    else out = 1;
  endtask
  function int factorial2(input int x);
    if (x >= 2) factorial2 = factorial2(x - 1) * x;
    else factorial2 = 1;
  endfunction
  task copy(ref int to[2], const ref int from[2]);
    to[0] = from[0] + 1;
    to[1] = from[1] + 1;
  endtask
  int result, from[2], to[2];
  initial begin
    result = 0;
    t1(result); if (result !== 1) $stop;
    t1(result); if (result !== 2) $stop;
    // Verilator gives each recursive activation its own formals.
    // Strictly shared static storage would return 1 here.
    factorial1(5, result); if (result !== 120) $stop;
    if (factorial2(5) !== 120) $stop;
    expected = 3;
    fork begin static int x1 = 1; t2(x1); if (x1 !== 3) $stop; end join_none
    #2 fork begin static int x2 = 3; t2(x2); if (x2 !== 3) $stop; end join_none
    #10;
    from[0] = 1; from[1] = 2;
    copy(to, from);
    if (to[0] != 2 || to[1] != 3) $stop;
    clk = 1;
    #1;
    if (vr != 32'h987 || va[0] != 32'ha98 || va[1] != 32'ha9b) $stop;
    $display("STATICTASK_OK");
    $finish;
  end
endmodule
