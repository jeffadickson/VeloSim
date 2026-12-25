// A clock whose only step schedules its next level. Processes that wake at the same time still see the old level.
module t;
    parameter PERIOD = 10;
    reg clk = 0;
    reg [7:0] count = 0, seen = 0;
    integer early = 0, rose = 0;
    always #(PERIOD / 2) clk <= !clk;
    always @(posedge clk) count <= count + 1;
    always @(negedge clk) seen <= count;
    always begin
        #15 if (!clk) early = early + 1; // Runs before the edge at 15, 45, 75 and so on
        #0 if (clk) rose = rose + 1;
    end
    initial begin
        #5 $display("%0t: clk %b count %0d", $time, clk, count);
        @(posedge clk) $display("%0t: clk %b count %0d", $time, clk, count);
        #1 $display("%0t: clk %b count %0d seen %0d", $time, clk, count, seen);
        wait (seen == 5) $display("%0t: clk %b count %0d", $time, clk, count);
        #5 $display("%0t: clk %b count %0d", $time, clk, count);
        repeat (20) @(negedge clk);
        $display("%0t: end %0d %0d %0d %0d", $time, count, seen, early, rose);
        $finish;
    end
endmodule
