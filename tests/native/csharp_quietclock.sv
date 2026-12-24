// Clocks that run without a process, next to processes that wait for the same times and edges.
// Registers may be stored without going back to the scheduler only when no process still has to
// run and see the old values. Logic that nothing reads is dropped, what prints is not.
module counter #(parameter STEP = 1) (input clk, input rst, input [15:0] add, output reg [15:0] value, output [15:0] next);
    wire [15:0] unread = value * 16'd3;   // Nothing reads it
    reg [15:0] unread_too;                // Only itself
    assign next = value + add + STEP;
    always @(posedge clk) value <= rst ? 16'd0 : next;
    always @(posedge clk) unread_too <= unread_too + unread;
endmodule
module t;
    reg fast = 0, slow = 0, rst = 1, gate = 0;
    wire gated = fast & gate;
    wire [15:0] a, b, c, na, nb, nc;
    reg [15:0] seen_a = 0, seen_b = 0, swap_x = 1, swap_y = 2, late = 0;
    reg [31:0] sum = 0;
    event done;
    counter #(1) ca(fast, rst, 16'd2, a, na);
    counter #(5) cb(slow, rst, a, b, nb);
    counter #(3) cc(gated, rst, b, c, nc);
    always #5 fast = ~fast;
    always #15 slow = ~slow;
    always @(negedge fast) gate <= a[1];
    always @(posedge fast) begin
        swap_x <= swap_y;
        swap_y <= swap_x + a;
        sum <= {sum[30:0], sum[31]} ^ {na, nb} ^ {16'd0, late};
    end
    // Reads the registers at the edge, before they change, and schedules one of its own.
    always begin
        @(posedge fast);
        seen_a <= a;
        #2 late <= late + seen_a;
        #3 if (late[3:0] == 4) -> done;
    end
    always @(done) $display("done at %0t: a %0d late %0d", $time, a, late);
    initial begin
        #15 $display("at 15: %b %b", fast, slow);
        #7 rst <= 0;
        repeat (3) @(posedge slow) seen_b <= b;
        $display("slow %0t: a %0d b %0d c %0d seen %0d %0d", $time, a, b, c, seen_a, seen_b);
        @(posedge fast) $display("edge %0t: a %0d swap %0d %0d", $time, a, swap_x, swap_y);
        @(negedge fast) $display("after %0t: a %0d swap %0d %0d", $time, a, swap_x, swap_y);
        repeat (60) @(posedge fast);
        #1 $display("end %0t: %0d %0d %0d %0d %0d %0d %0d %h", $time, a, b, c, seen_a, swap_x, swap_y, late, sum);
        $finish;
    end
endmodule
