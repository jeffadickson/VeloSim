// A declaration initializer runs before every process (6.8), so it makes no
// clock edge. Attributes on a case statement don't check anything (5.12).
module startupedge_leaf;
endmodule

`timescale 1ns/1ps
module startupedge;
    reg clk = 1;
    reg other = 0;
    reg a = 0, b = 0;
    reg [1:0] y;
    int rises = 0, falls = 0, first = 0;
    startupedge_leaf leaf ();

    always #5 clk = ~clk;
    always @(posedge clk) begin
        if (rises == 0) first = int'($time);
        rises++;
    end
    always @(negedge clk or posedge other) falls++;

    always @* begin
        y = 0;
        (* parallel_case, full_case *)
        case (1'b1)
            a: y = 1;
            b: y = 2;
        endcase
    end

    initial begin
        #21;
        a = 1;
        b = 1;
        #1;
        if (rises == 2 && first == 10 && falls == 2 && y == 1) $display("STARTUP_EDGE_OK");
        else $display("rises=%0d first=%0d falls=%0d y=%0d", rises, first, falls, y);
        $finish;
    end
endmodule
