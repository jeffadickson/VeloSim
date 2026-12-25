// Clocking blocks and unpacked arrays of the interface that a virtual interface holds (IEEE 1800-2023 25.9), with two
// instances whose clocks differ, and strings read through the name of an instance (23.6).
// The simulator Verilator 5.050 prints the same lines.
interface bus(input logic clk);
  logic [7:0] d = 0, m[4], g[2][3];
  logic en = 1;
  string name = "bus";
  clocking cb @(posedge clk iff en); input d; output #1 en; endclocking
  initial begin foreach (m[i]) m[i] = 8'(i); foreach (g[i, j]) g[i][j] = 0; end
endinterface

module t;
  logic c0 = 0, c1 = 0;
  always #5 c0 = ~c0;
  always #7 c1 = ~c1;
  bus b0(c0), b1(c1);
  virtual bus v[2];
  int one = 1, two = 2;
  string text;

  class Mon;
    virtual bus v;
    int id;
    task run();
      repeat (3) begin
        @(v.cb);
        $display("%0t mon%0d d=%0d now %0d", $time, id, v.cb.d, v.d);
        v.m[id] = v.m[id] + 5;
        v.g[id][2] <= v.m[id];
      end
    endtask
  endclass

  always @(posedge c0) b0.d <= b0.d + 1;
  always @(posedge c1) b1.d <= b1.d + 10;
  Mon m0, m1;

  initial begin
    m0 = new; m1 = new;
    m0.v = b0; m1.v = b1;
    m0.id = 0; m1.id = 1;
    v[0] = b0; v[1] = b1;
    fork m0.run(); m1.run(); join
    #1 $display("%p %p", b0.m, b1.m);
    $display("%p %p", b0.g, b1.g);
    v[one].m[two] = 99;
    v[1].m[b1.m[0]] <= 77;
    v[1].g[one][0] = 3;
    #1 $display("%p %p %0d %0d", b0.m, b1.m, v[1].m[two], v[one].g[1][0]);
    v[0].m = v[1].m;
    $display("%p %0d", b0.m, v[0].m == v[1].m);
    b1.name = {b1.name, "1"};
    text = {b0.name, ",", b1.name};
    $display("%s %0d %0d", text, b1.name.len(), b1.name == "bus1");
    $finish;
  end
endmodule
