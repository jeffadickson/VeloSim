// An enable that only C code changes, by calling an exported function.
import "DPI-C" context function void c_step(input int n);
export "DPI-C" function set_enable;
bit c_enabled;
function void set_enable(input bit on); c_enabled = on; endfunction
module t(input logic clk, input logic [31:0] s, input logic hold);
    int n = 0;
    logic [7:0] q = 0;
    wire gated = clk & c_enabled;
    always @(posedge gated) q <= s[7:0];
    always @(negedge clk) c_step(n);
    always @(posedge clk) begin
        n <= n + 1;
        $display("%0d %h %b", n, q, c_enabled);
        if (n == 30) $finish;
    end
endmodule
