// Steps in which only a clock moves take a short path. Clocks here have a computed period, schedule their edge with
// `<=`, or coincide with another clock, a delay, a wait or a process that waits for an edge.
module t;
    parameter PERIOD = 10;
    localparam [3:0] NARROW = 4'd9;
    reg clk = 0, late_clk = 0, wrapped = 0;
    reg [7:0] count = 0, late_count = 0, copied = 0, wraps = 0, edges = 0;
    wire odd = count[0] ^ late_clk;
    integer fell = 0, i;
    always #(PERIOD / 2) clk = ~clk;
    always #(PERIOD - 3) late_clk <= !late_clk;
    // 9 + 9 has 4 bits here, so this waits 2 and not 18.
    always #(NARROW + 4'd9) wrapped = ~wrapped;
    always @(posedge clk) count <= count + 1;
    always @(posedge late_clk) begin
        late_count <= late_count + 1;
        copied <= count;
    end
    always @(posedge wrapped) wraps <= wraps + 1;
    always @(odd) edges = edges + 1;
    always begin
        @(negedge clk);
        fell = fell + 1;
        if (fell % 4 == 0) #(PERIOD / 2) $display("%0t: same time as an edge, clk %b count %0d", $time, clk, count);
    end
    initial begin
        wait (count == 3) $display("%0t: count is 3, late %0d copied %0d", $time, late_count, copied);
        @(posedge late_clk) $display("%0t: late edge, late %0d copied %0d count %0d", $time, late_count, copied, count);
        #35 $display("%0t: both clocks %b %b", $time, clk, late_clk);
        for (i = 0; i < 3; i = i + 1) @(posedge clk or negedge late_clk)
            $display("%0t: either, clk %b late %b count %0d late %0d", $time, clk, late_clk, count, late_count);
        wait (count == 40);
        #0 $display("%0t: end %0d %0d %0d %0d %0d %0d", $time, count, late_count, copied, wraps, edges, fell);
        $finish;
    end
endmodule
