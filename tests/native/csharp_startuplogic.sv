// Logic that makes a signal 1 at time 0 gives a rising edge, so a reset that is high from the start resets its registers
// before the first clock. A constant, a register that is declared as 1 and what copies or inverts one have no edge.
module startuplogic_register(input clk, reset, output logic [3:0] q);
    always_ff @(posedge clk or posedge reset) if (reset) q <= 9; else q <= q + 1;
endmodule

module startuplogic;
    reg clk = 0, high = 1;
    bit [2:0] n;
    wire reset = n == 0, copied = reset, low = !(n == 0), gated = high & ~n[2];
    wire inverted = ~clk, same = high, constant = 1'b1, tied = 1'b0, open = ~tied, folded = open & constant;
    logic block;
    logic [3:0] a, b;
    int logic_rises = 0, other_edges = 0, falls = 0;
    always_comb begin block = 0; if (n < 3) block = 1; end
    startuplogic_register first(clk, reset, a);
    startuplogic_register second(clk, copied, b);

    always @(posedge clk) n <= n + 1;
    always @(posedge reset) logic_rises++;
    always @(posedge gated) logic_rises++;
    always @(posedge block) logic_rises++;
    always @(negedge low) falls++;
    always @(posedge inverted or posedge same or posedge constant or posedge folded or posedge high) other_edges++;

    initial begin
        #1;
        if (logic_rises == 3 && falls == 0 && other_edges == 0 && a == 9 && b == 9) $display("STARTUP_LOGIC_OK");
        else $display("rises=%0d falls=%0d others=%0d a=%0d b=%0d", logic_rises, falls, other_edges, a, b);
        #4 clk = 1;
        high = 0;
        #1 $finish;
    end
endmodule
