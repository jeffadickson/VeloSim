// Logic behind a constant is removed in a design with assertions too. What an assertion reads, or what its action
// block or its process stores, has to stay.
module gated #(parameter bit ON = 0) (input logic clk, input logic [7:0] d, output logic [7:0] q, r);
    wire dead_en = ON & d[0];
    wire dead_g = clk & dead_en;
    always @(posedge dead_g) r <= d;
    always @(posedge clk) if (dead_en) q <= d;
endmodule
module t(input logic clk, input logic [31:0] s, input logic hold);
    logic [7:0] q0, r0, q1, r1;
    gated #(0) a(clk, s[7:0], q0, r0);
    gated #(1) b(clk, s[7:0], q1, r1);
    int n = 0, misses = 0, starts = 0, slow = 0, equal = 0;
    wire read_off = &{1'b0, s[3:0]}; // Constants that only assertions read
    wire read_on = ~read_off;
    wire reset = read_off & s[4];
    logic fired = 0; // Only an action block sets it
    logic marked = 0; // Only a process with an assertion sets it
    wire after_fired = fired & s[1];
    logic [3:0] late;
    always @(posedge clk) if (fired) late <= late + 1;
    checks: assert property (@(posedge clk) disable iff (reset) read_on |-> ##1 $past(s[7:0]) != 8'h07 || !read_on)
        else begin misses++; fired <= 1; end
    rises: cover property (@(posedge clk) $rose(s[2]) ##1 read_on) starts++;
    edges: assert property (@(posedge clk) !$changed(read_off) and $stable(q0) and r0 == 0);
    falls: cover property (@(posedge b.dead_g) 1) slow++;
    never: cover property (@(posedge a.dead_g) 1) $display("a stopped clock ticked");
    always @(posedge clk) if (n > 4) begin
        marked <= 1;
        same: assert property (q1 == r1) equal++; else equal--;
    end
    wire after_marked = marked & s[0];
    always @(posedge clk) begin
        n <= n + 1;
        $display("%0d %h %h %h %h %b %b %b %b %0d", n, q0, r0, q1, r1, fired, after_fired, marked, after_marked, late);
    end
    always @(negedge clk) if (n == 40) begin
        $display("%0d %0d %0d %0d", misses, starts, slow, equal);
        $write("*-* All Finished *-*\n");
        $finish;
    end
endmodule
