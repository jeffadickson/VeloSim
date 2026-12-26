// An always block that starts a task which waits looks for its event again when the task has ended.
`timescale 1ns/1ns
interface link(input logic clk);
  int sent = 0;
  task send(); repeat (2) @(posedge clk); sent = sent + 1; endtask
endinterface
module helper(output int n);
  initial n = 0;
  task run(); #10 n = n + 1; endtask
endmodule
module t;
  class C;
    int v = 0;
    virtual task w(); #22 v++; endtask
  endclass
  class D extends C;
    task w(); #32 v++; endtask
  endclass
  int a = 0, b = 0, c = 0, d = 0, e = 0, f = 0, g = 0, n;
  bit clk = 0;
  always #5 clk = ~clk;
  C o = new, p;
  D q = new;
  initial p = q;
  link bus(clk);
  helper far(n);
  task own(); #22 a = a + 1; endtask
  task automatic two(); repeat (2) @(posedge clk); b = b + 1; endtask
  task inner(); #1 ; endtask
  task outer(); inner(); #11 c = c + 1; endtask
  task quick(); d = d + 1; endtask
  task apart(); fork #30 e = e + 1; join_none endtask
  task both(); fork #12 ; #3 ; join f = f + 1; endtask
  always @(posedge clk) own();
  always @(posedge clk) begin g++; two(); end
  always @(posedge clk) begin outer(); end
  always @(posedge clk) quick();
  always @(posedge clk) apart();
  always @(clk) both();
  always @(posedge clk) o.w();
  always @(posedge clk) p.w();
  always @(posedge clk) bus.send();
  always begin far.run(); end
  initial begin
    #202 $display("%0d %0d %0d %0d %0d %0d %0d", a, b, c, d, e, f, g);
    $display("%0d %0d %0d %0d", o.v, p.v, bus.sent, n);
    $finish;
  end
endmodule
