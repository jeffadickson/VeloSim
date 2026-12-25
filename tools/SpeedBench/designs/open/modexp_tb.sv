// Modular exponentiation with 1,024-bit numbers, one bit of the Montgomery product per clock. Wide adders and shifts
// all the time. +runs sets the number of exponentiations with a 16-bit exponent.
module montgomery #(parameter int W = 1024) (
    input logic clk, start, input logic [W-1:0] a, b, n, output logic [W-1:0] p, output logic done);
    logic [W+1:0] acc, plus_b, plus_n;
    logic [W-1:0] shift;
    logic [$clog2(W):0] count = '0;
    logic busy = 0;
    assign plus_b = acc + (shift[0] ? {2'b0, b} : '0);
    assign plus_n = plus_b + (plus_b[0] ? {2'b0, n} : '0);
    assign p = acc >= {2'b0, n} ? W'(acc - {2'b0, n}) : acc[W-1:0];
    always_ff @(posedge clk) begin
        done <= 0;
        if (start) begin
            acc <= '0; shift <= a; count <= '0; busy <= 1;
        end else if (busy) begin
            acc <= plus_n >> 1;
            shift <= shift >> 1;
            count <= count + 1;
            if (count == ($clog2(W) + 1)'(W - 1)) begin busy <= 0; done <= 1; end
        end
    end
endmodule

module modexp_tb;
    localparam int W = 1024;
    logic clk = 0, start = 0, done, running = 0, multiply = 0;
    logic [W-1:0] n, x, y, a, b, p, r2;
    logic [15:0] exponent = 16'hc0de;
    logic [4:0] bit_ = 5'd16;
    int runs = 100_000_000, run_ = 0;
    logic ready = 0;

    montgomery #(W) dut(.clk, .start, .a, .b, .n, .p, .done);
    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("runs=%d", runs));
        for (int i = 0; i < W / 32; i++) begin
            n[32*i +: 32] = 32'h9e37_79b9 * 32'(i + 1) ^ 32'hdead_beef;
            x[32*i +: 32] = 32'h85eb_ca6b * 32'(i + 7);
        end
        n[0] = 1; n[W-1] = 1; x[W-1] = 0;
        y = x;
        @(negedge clk) ready = 1;
    end
    always_ff @(posedge clk) if (ready) begin
        start <= 0;
        if (!running) begin
            a <= y; b <= y; start <= 1; running <= 1; multiply <= 0; bit_ <= 15;
        end else if (done) begin
            if (!multiply && exponent[bit_[3:0]]) begin
                a <= p; b <= x; start <= 1; multiply <= 1;
            end else if (bit_ == 0) begin
                run_ <= run_ + 1;
                y <= p; running <= 0;
                exponent <= {exponent[14:0], exponent[15] ^ p[3]};
                if (run_ + 1 == runs) begin
                    $display("%0d exponentiations, result %h", run_ + 1, p);
                    $finish;
                end
            end else begin
                a <= p; b <= p; start <= 1; multiply <= 0; bit_ <= bit_ - 1;
            end
        end
    end
`include "__rtlmeter_top_include.vh"
endmodule
