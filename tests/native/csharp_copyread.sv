// A port or a wire that copies a variable changes only after the process that writes the variable
// at once has run. Until then the process itself, others at the same time and a combinational block
// that has not finished must read the old value.
module child(input wire [7:0] in, input wire clk);
    always @(posedge clk) $display("child %0d", in);
endmodule
module t;
    reg clk = 0;
    reg [7:0] v = 1, half, seen, q = 3;
    wire [7:0] w = v, settled;
    assign settled = half;
    child c(.in(v), .clk);
    always #5 clk = ~clk;
    always @(*) begin
        half = 0;
        seen = settled;
        half = q;
    end
    always @(posedge clk) q <= q + 1;
    initial begin
        v = 7;
        $display("self %0d %0d", v, w);
        repeat (3) begin
            @(posedge clk);
            v = v + 1;
            $display("self %0d %0d seen %0d", v, w, seen);
        end
        $finish;
    end
endmodule
