// Enables that look constant inside their module, while other code stores into them: through a hierarchical name, a
// task's output, a reference, an imported C function, a system function and a loop over an array.
import "DPI-C" context function void c_enable(input int n, output bit on);
module unit(input logic clk, input logic [7:0] d, output logic [7:0] q[6]);
    bit en[6];                        // Nothing here changes them
    bit by_name, by_task, by_c, by_ref, by_system;
    wire really_off = 1'b0;           // This one is constant
    always @(posedge clk) begin
        if (by_name) q[0] <= d;
        if (by_task) q[1] <= d;
        if (by_c) q[2] <= d;
        if (by_ref) q[3] <= d;
        if (by_system) q[4] <= d;
        if (en[3]) q[5] <= d;
        if (really_off) q[0] <= 8'hff;
    end
endmodule
module t(input logic clk, input logic [31:0] s, input logic hold);
    int n = 0;
    logic [7:0] q[6];
    unit u(clk, s[7:0], q);
    task automatic turn_on(input int at, output bit on); on = n >= at; endtask
    function automatic void turn(ref bit on); on = n > 9; endfunction
    always @(negedge clk) begin
        if (n == 4) u.by_name = 1;
        turn_on(6, u.by_task);
        c_enable(n, u.by_c);
        turn(u.by_ref);
        if (n == 12) void'($sscanf("1", "%b", u.by_system));
        for (int i = 0; i < 6; ++i) u.en[i] = n == 14 + i;
    end
    always @(posedge clk) begin
        n <= n + 1;
        $display("%0d %h %h %h %h %h %h", n, q[0], q[1], q[2], q[3], q[4], q[5]);
        if (n == 30) $finish;
    end
endmodule
