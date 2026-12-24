// Forces and imported functions in a design whose unchanged logic is skipped. Every signal the
// logic reads must wake it: a force, its release, a force that follows an expression and an
// output argument of a C function.
module t;
    import "DPI-C" function real frexp(input real value, output int exponent);
    reg clk = 0;
    reg [7:0] count = 0, other = 0;
    int exponent = 0;
    wire [7:0] sum = count + 8'd3;
    wire [7:0] twice = {sum[6:0], 1'b0};
    wire [7:0] apart = other ^ 8'h55;
    wire [15:0] power = 16'd1 << exponent[3:0];
    reg [7:0] seen = 0;
    reg [31:0] total = 0;
    always #5 clk = ~clk;
    always @(posedge clk) begin
        count <= count + 1;
        if (count[1:0] == 0) other <= other + 7;
        seen <= twice;
        total <= {total[26:0], total[31:27]} ^ {power, seen, apart};
    end
    always @(negedge clk) if (count[0]) void'(frexp($itor(count), exponent));
    initial begin
        repeat (4) @(negedge clk);
        #1 force sum = 8'h20;
        #1 $display("forced %h %h", sum, twice);
        repeat (3) @(negedge clk);
        #1 $display("held %h %h %h", sum, twice, count);
        release sum;
        #1 $display("released %h %h", sum, twice);
        force sum = other + 8'd1;
        #1 $display("follows %h %h", sum, twice);
        repeat (6) @(negedge clk);
        #1 $display("followed %h %h %h", sum, twice, other);
        release sum;
        force other = 8'hf0;
        repeat (2) @(negedge clk);
        #1 $display("register %h %h", other, apart);
        release other;
        repeat (7) @(negedge clk);
        #1 $display("free %h %h %h %h", other, apart, power, sum);
        force sum[3:0] = count[7:4];
        repeat (9) @(negedge clk);
        #1 $display("part %h %h %h", sum, twice, count);
        release sum;
        repeat (40) @(negedge clk);
        $display("TOTAL %h", total);
        $finish;
    end
endmodule
