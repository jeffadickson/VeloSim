// A block with an event list runs only when something in the list changes, also when it reads other signals
// (IEEE 1800-2023 9.4.2). So each value below may be old until the next event.
// The simulator Verilator 5.050 prints the same lines.
module t;
  logic a = 0, x = 0, b = 1, c = 1, d = 1, e = 1;
  int n = 0, k;
  logic [3:0] v = 0, w = 0, i = 0;
  logic [7:0] mem[16], q0, q1, q2, q3, q4, bus = 0, whole, part;
  struct packed {logic [3:0] f, g;} s = 0;

  function logic [7:0] read(input [3:0] at); read = mem[at]; endfunction
  function logic [7:0] next(input [3:0] at); next = at + 1; endfunction

  always @a b = x;
  always @(a) if (a) c = x; else c = !x;
  always @(a or n) d = x ^ n[0];
  always @(v) begin k = v + w; e = x; end
  always @(i) q0 = mem[i];
  always @(i or mem[i]) q1 = mem[i];
  always @(i) q2 = read(i);
  always @(i) q3 = next(i);                                  // Complete
  always @(s) q4 = {s.f, s.g};                               // Complete
  always @(bus[7:4] or bus[3] or bus[2:0]) whole = bus;      // Complete, bit by bit
  always @(bus[7:4] or bus[2:0]) part = {bus[7:4], w};       // Never names w

  task show(string what);
    #1 $display("%s: %b%b%b%b %0d, %h %h %h %h %h, %h %h", what, b, c, d, e, k, q0, q1, q2, q3, q4, whole, part);
  endtask

  initial begin
    for (int at = 0; at < 16; at++) mem[at] = at * 3;
    a = 1; v = 1; i = 1; s = 8'h12; bus = 8'h34; n = 2;
    show("all");
    x = 1; show("x");
    a = 0; show("a");
    x = 0; show("x");
    n = 3; show("n");
    w = 5; show("w");
    v = 2; show("v");
    mem[1] = 99; show("mem[1]");
    i = 2; show("i");
    s.g = 7; show("s.g");
    bus[3] = 1; show("bus[3]");
    w = 6; show("w");
    bus[0] = 1; show("bus[0]");
    $finish;
  end
endmodule
