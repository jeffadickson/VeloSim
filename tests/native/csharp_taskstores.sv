// A process that reads a variable starts a task that waits and then stores to it. What follows from the variable has to
// change at once, with nothing else going on.
`timescale 1ns/1ps
module c_taskarr (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  logic [15:0] mem [4]; wire [15:0] first = mem[1]; initial begin @(posedge go); #40.5 if (first !== V) $display("STALE taskarr %h", first); end task automatic T(input logic [15:0] a); #1 mem[1] = a; endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    if (mem[2] === 1) $display("odd"); T(V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE taskarr %h %h", z, oh);
    end
endmodule
module c_taskrecd (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  struct packed {logic [7:0] a, b;} rec; wire [7:0] first = rec.a; initial begin @(posedge go); #40.5 if (first !== 8'h12) $display("STALE taskrecd %h", first); end task automatic T(input logic [15:0] a); #1 rec.a = a[15:8]; endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    if (rec.b === 1) $display("odd"); T(V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE taskrecd %h %h", z, oh);
    end
endmodule
module c_task (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(input logic [15:0] a); #2 z = a; endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    T(V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE task %h %h", z, oh);
    end
endmodule
module c_taskrec (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(int k, input logic [15:0] a); if (k > 0) U(k - 1, a); else #1 ; if (k == 2) z = a; endtask task automatic U(int k, input logic [15:0] a); if (k > 0) T(k - 1, a); else #1 ; endtask int kk;
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    kk = 2; T(2, V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE taskrec %h %h", z, oh);
    end
endmodule
module c_taskrec2 (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(int k, input logic [15:0] a); #1 ; if (k > 0) U(k - 1, a); if (k == 0) z = a; endtask task automatic U(int k, input logic [15:0] a); #1 ; if (k > 0) T(k - 1, a); endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    U(3, V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE taskrec2 %h %h", z, oh);
    end
endmodule
module c_funcrec (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  function automatic int F(int k, input logic [15:0] a); if (k > 0) return G(k - 1, a); z = a; return 1; endfunction function automatic int G(int k, input logic [15:0] a); if (k > 0) return F(k - 1, a); return 2; endfunction
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    void'(G(3, V));
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE funcrec %h %h", z, oh);
    end
endmodule
module c_outarg (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(output logic [15:0] o, input logic [15:0] a); #2 o = a; endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    T(z, V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE outarg %h %h", z, oh);
    end
endmodule
module c_refarg (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(ref logic [15:0] o, input logic [15:0] a); #2 o = a; endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    T(z, V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE refarg %h %h", z, oh);
    end
endmodule
module c_methodw (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  class C; task f(logic [15:0] a); #1 z = a; endtask endclass C c = new;
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    c.f(V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE methodw %h %h", z, oh);
    end
endmodule
module c_forkin (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(input logic [15:0] a); fork #2 z = a; join endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    T(V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE forkin %h %h", z, oh);
    end
endmodule
module c_forkcall (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(input logic [15:0] a); #1 z = a; endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    fork T(V); join_none
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE forkcall %h %h", z, oh);
    end
endmodule
module c_tasknb (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(input logic [15:0] a); #1 z <= a; endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    T(V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE tasknb %h %h", z, oh);
    end
endmodule
module c_taskpart (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(input logic [7:0] a); #1 z[7:0] = a; endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    T(8'h35);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE taskpart %h %h", z, oh);
    end
endmodule
module c_taskinc (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(); #1 z++; endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    T();
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE taskinc %h %h", z, oh);
    end
endmodule
module c_final (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic T(input logic [15:0] a); repeat (2) @(posedge clk); z = a; endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    T(V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE final %h %h", z, oh);
    end
endmodule
module c_nested (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  task automatic U(input logic [15:0] a); #1 z = a; endtask task automatic T(input logic [15:0] a); #1 U(a); endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    T(V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE nested %h %h", z, oh);
    end
endmodule
module c_nestedf (input logic clk, input logic go, output wire [15:0] oh);
  localparam logic [15:0] V = 16'h1234;
  logic [15:0] z = 16'h0100; logic [15:0] tab [16];
  assign oh = ~z;
  function automatic void U(input logic [15:0] a); z = a; endfunction task automatic T(input logic [15:0] a); #1 U(a); endtask
  initial begin
    tab[4] = 1;
    @(posedge go); if (z[8:6] != 4 || tab[z[8:6]] != 1) $display("odd");
    T(V);
  end
  initial begin @(posedge go); #0.5 ; repeat (60) #1 if (oh !== ~z) $display("STALE nestedf %h %h", z, oh);
    end
endmodule
module t;
  logic clk = 0; always #5 clk = ~clk;
  bit [16:0] go; wire [15:0] oh [16:0];
  c_taskarr u0(clk, go[0], oh[0]);
  c_taskrecd u1(clk, go[1], oh[1]);
  c_task u2(clk, go[2], oh[2]);
  c_taskrec u3(clk, go[3], oh[3]);
  c_taskrec2 u4(clk, go[4], oh[4]);
  c_funcrec u5(clk, go[5], oh[5]);
  c_outarg u6(clk, go[6], oh[6]);
  c_refarg u7(clk, go[7], oh[7]);
  c_methodw u8(clk, go[8], oh[8]);
  c_forkin u9(clk, go[9], oh[9]);
  c_forkcall u10(clk, go[10], oh[10]);
  c_tasknb u11(clk, go[11], oh[11]);
  c_taskpart u12(clk, go[12], oh[12]);
  c_taskinc u13(clk, go[13], oh[13]);
  c_final u14(clk, go[14], oh[14]);
  c_nested u15(clk, go[15], oh[15]);
  c_nestedf u16(clk, go[16], oh[16]);
  initial begin
    for (int i = 0; i < 17; i++) begin #100 ; go[i] = 1; end
    #100 $display("updated"); $finish;
  end
endmodule
