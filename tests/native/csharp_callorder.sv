// The order in which functions with side effects are called.
// A blocking assignment computes its right side first and then determines the target (IEEE 1800-2023 4.9.3), so in
// m[i] = f() a new value of i that f sets is used. The standard leaves the order inside an expression open. It is from
// left to right here, as in the simulator Verilator 5.050, which prints the same lines.
module t;
  typedef struct packed {logic [7:0] a, b, c;} fields;
  int n = 0, i, x, m[8], q[$], mm[4][4], aa[int];
  logic [31:0] b;
  logic [99:0] w;
  logic [299:0] www;
  logic [7:0] b1, b2;
  struct packed {logic [3:0][7:0] v;} p;
  fields s;
  string text, log = "";
  real r[4];

  function automatic int f(int k); log = {log, $sformatf("%0d ", k)}; return k; endfunction
  function automatic logic [99:0] g(int k); log = {log, $sformatf("%0d ", k)}; return k; endfunction
  function int bump(int v); i++; return v; endfunction
  function string bump_text(string v); i++; return v; endfunction
  function real bump_real(real v); i++; return v; endfunction
  task show(string what); $display("%s: %s", what, log); log = ""; endtask

  class Node;
    int m[4], k = 0;
    Node next[4];
    function int step(int v); k++; return v; endfunction
    function Node make(); k++; make = new; endfunction
    function void run(); m[k] = step(5); next[k] = make(); endfunction
  endclass
  Node c;
  int d[4][];
  function int size(); i++; return 3; endfunction

  initial begin
    b1 = {4'(f(1)), 4'(f(2))}; show("concatenation");
    w = {g(1), 8'(f(2)), 20'(g(3))}; show("wide concatenation");
    www = {g(1), g(2), g(3)}; show("three wide parts");
    x = {<<8{8'(f(1)), 8'(f(2))}}; show("stream from the right");
    x = {>>{8'(f(1)), 8'(f(2))}}; show("stream from the left");
    {b1, b2} = {8'(f(1)), 8'(f(2))}; show("two targets");
    s = '{f(1), f(2), f(3)}; show("packed structure");
    s = '{c: f(1), a: f(2), b: f(3)}; show("named fields");
    x = f(1) - f(2) * f(3); show("operators");
    m[f(1)] = f(2); show("array element");
    m[f(1)] += f(2); show("added to an element");
    m[f(1)] <= f(2); show("nonblocking");
    mm[f(1)][f(2)] = f(3); show("two indices");
    b[f(1)] = f(2); show("bit");
    b[f(1) +: 4] = f(2); show("part");
    {m[f(1)], m[f(2)]} = {f(3), f(4)}; show("two elements");
    $display("%0d %0d %0d", f(1), f(2), f(3)); show("arguments");
    $display("%0d %h %0d", f(1), g(2), g(3)); show("wide arguments");
    #1;

    foreach (m[j]) m[j] = 0;
    foreach (mm[j, k]) mm[j][k] = 0;
    foreach (r[j]) r[j] = 0;
    q = '{0, 0, 0, 0}; b = 0; w = 0; p = 0; text = "abcd";
    i = 0; m[i] = bump(7); $display("element %p", m);
    i = 0; b[i] = bump(1); $display("bit %b", b);
    i = 0; b[i * 4 +: 4] = bump(9); $display("part %h", b);
    i = 0; w[i * 4 +: 4] = bump(9); $display("wide part %h", w);
    i = 0; q[i] = bump(7); $display("queue %p", q);
    i = 0; aa[i] = bump(7); $display("associative %p", aa);
    i = 0; mm[i][i] = bump(7); $display("two dimensions %p", mm);
    i = 0; p.v[i] = bump(7); $display("field %h", p);
    i = 0; r[i] = bump_real(1.5); $display("real %f %f", r[0], r[1]);
    i = 0; text[i] = bump("Q"); $display("character %s", text);
    i = 0; m[i] <= bump(3); #1 $display("nonblocking %p", m);
    i = 0; {m[i], x} = {bump(3), bump(4)}; $display("two targets %p %0d", m, x);
    i = 0; {i, m[i]} = {32'd5, 32'd6}; $display("index first %p %0d", m, i);
    c = new; c.run(); $display("object %p %0d %0d", c.m, c.next[1] == null, c.next[2] == null);
    i = 0; d[i] = new[size()]; $display("dynamic array %0d %0d", d[0].size(), d[1].size());
    $finish;
  end
endmodule
