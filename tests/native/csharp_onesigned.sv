// {x} is unsigned, also when x is signed and alone (IEEE 1800-2023 11.8.1).
module t;
  typedef enum int {A = -1, B} e_t;
  logic signed [7:0] r = -1; int i = -1; byte b = -1; e_t e = A; logic signed [70:0] w = -2;
  logic signed [7:0] a [2] = '{-3, -4}; logic signed [7:0] one [1]; int q[$], q2[$]; string s = "xy";
  logic signed [15:0] x, y, z; logic signed [39:0] k; logic up, down, wide;
  assign x = {r}; assign y = {r} * 16'sd2; assign k = {i};
  assign up = {r} > 5; assign down = {r} < 0; assign wide = {w} > 0;
  assign z = {r} >>> 1;
  function automatic logic signed [15:0] f(input logic signed [15:0] v); return v; endfunction
  initial begin
    #1 $display("wires %h %h %h %h %b%b%b", x, y, z, k, up, down, wide);
    $display("text %0d %0d %0d %0d %0d %0d %0d", {r}, {i}, {b}, {e}, {w}, {a[1]}, {{r}});
    $display("call %h, cast %h, signed %0d", f({r}), 16'({r}), $signed({r}));
    one = {r}; q = {i}; q2 = {q};   // Here {} makes an array.
    $display("arrays %0d %0d %0d %s", one[0], q[0], q2.size(), {s});
    $finish;
  end
endmodule
