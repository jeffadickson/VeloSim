// What a clocked process changes at once, before the commit, wakes its readers right away. What it schedules doesn't, also
// when an initial block sets the same register or the process calls a C function.
import "DPI-C" function real frexp(input real x, output int e);
import "DPI-C" function int abs(input int x);
module cell_ #(parameter int N = 0) (input logic clk, reset, input logic [31:0] d, output logic [31:0] y);
    logic [31:0] a, b;
    logic full;
    always_ff @(posedge clk or posedge reset)
        if (reset) begin a <= 0; b <= 0; full <= 0; end
        else begin a <= d + N; b <= a ^ {d[15:0], d[31:16]}; full <= ~full; end
    initial if (reset) begin a = 0; b = 0; full = 0; end else begin a = N; b = ~N; full = 1; end
    always_comb y = full ? a * 3 + b : a - b;
endmodule
module t(input logic clk, input logic [31:0] s, input logic hold);
    logic [31:0] y [8], sum, count = 0;
    for (genvar i = 0; i < 8; ++i) cell_ #(i * 77) c(clk, hold & s[i], s ^ i, y[i]);
    always_comb begin
        sum = 0;
        for (int i = 0; i < 8; ++i) sum = {sum[30:0], sum[31]} ^ y[i];
    end
    // The arguments of a C function
    int e, twice;
    always_ff @(posedge clk) void'(frexp(real'(s[19:0]), e));
    always_comb twice = e * 2 + 1;
    // A C function that changes nothing here
    logic [31:0] n, m;
    always_ff @(posedge clk) begin
        if (s[3:0] == 0) $display("abs %0d", abs(-int'(s[9:4])));
        n <= n + s;
    end
    initial n = 5;
    always_comb m = n ^ 32'h5a5a5a5a;
    // Stored at once in a clocked process that also schedules something
    logic [31:0] at_once, scheduled, both;
    always @(posedge clk) begin
        at_once = s + 9;
        scheduled <= at_once ^ both;
    end
    always_comb both = at_once + scheduled;
    // An initial block that waits, and then stores a register that a process only sets later
    logic [31:0] late, seen;
    initial begin
        late = 1;
        repeat (30) @(posedge clk);
        late = 32'h1234;
    end
    always_ff @(posedge clk) if (count > 60 && s[5]) late <= late + s;
    always_comb seen = late * 7;
    // A task that an initial block and a process call
    logic [31:0] stored, shown;
    task automatic store(input logic [31:0] v); stored = v; endtask
    initial store(3);
    always @(posedge clk) if (s[1]) store(s); else if (s[2]) stored <= s + 1;
    always_comb shown = ~stored;
    always_ff @(negedge clk) begin
        count <= count + 1;
        $display("%0d %h %0d %h %h %h %h", count, sum, twice, m, both, seen, shown);
        if (count == 300) $finish;
    end
endmodule
