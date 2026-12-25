// A waveform shows constants, the logic behind them and the clock that never ticks.
module unit(input logic clk, tie, output logic [3:0] mode, output logic [7:0] q);
    wire en = tie & 1'b0;
    wire gated = clk & en;
    logic [7:0] fixed = 8'ha5;
    always_comb mode = {3'b101, en};
    always @(posedge gated) q <= fixed;
endmodule
module t(input logic clk);
    int n = 0;
    logic [3:0] mode;
    logic [7:0] q;
    unit u(clk, 1'b1, mode, q);
    initial begin $dumpfile("tiedtrace.vcd"); $dumpvars; end
    always @(posedge clk) begin
        n <= n + 1;
        if (n == 5) begin $display("TIEDTRACE_OK"); $finish; end
    end
endmodule
