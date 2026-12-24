// Processes on one clock: one writes a variable at once, another one samples it through a port.
// $past is the value before the clock edge. A system task that stores into a string counts as a write.
module watcher(input logic clk, input logic [3:0] a, b);
  always @(posedge clk) begin
    if (a < 4) $strobe("%0d %0d, before %0d %0d", a, b, $past(a), $past(b));
  end
endmodule
// The same one level deeper.
module nested(input logic clk, input logic [3:0] a, b);
  watcher inner(.clk, .a, .b);
endmodule
module t;
  logic clk = 0;
  logic [3:0] a = 0, b = 0;
  int cycle = 0, odd = 0;
  string text = "0";
  always #5 clk = ~clk;
  watcher direct(.clk, .a, .b);
  nested outer(.clk, .a(a + 4'd4), .b);
  always @(posedge clk) begin
    a <= a + 1;
    b = b + 1;
    $sformat(text, "%0d", b);
  end
  // Hangs on the string alone.
  logic is_odd;
  always_comb begin
    is_odd = 0;
    case (text)
      "1", "3", "5", "7": is_odd = 1;
      default: ;
    endcase
  end
  always @(negedge clk) begin
    odd = odd + 32'(is_odd);
    cycle = cycle + 1;
    if (cycle == 7) begin
      $display("PORTS %0d", odd);
      $finish;
    end
  end
endmodule
