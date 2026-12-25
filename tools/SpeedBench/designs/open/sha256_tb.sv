// Hashes a chain of message blocks with secworks' SHA-256 core. The first digest is SHA-256("abc").
// +blocks sets the number of 512-bit blocks.
module sha256_tb;
    logic clk = 0, reset_n = 0, init = 0, next = 0, mode = 1;
    logic ready, digest_valid;
    logic [511:0] block = {24'h616263, 8'h80, 416'd0, 64'd24};
    logic [255:0] digest;
    int blocks = 100_000_000, done = 0;
    logic [1:0] wait_ = 0;
    logic busy = 0;

    sha256_core dut(.*);
    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("blocks=%d", blocks));
        repeat (4) @(negedge clk);
        reset_n = 1;
    end

    always_ff @(posedge clk) if (reset_n) begin
        init <= 0;
        next <= 0;
        if (wait_ != 0) wait_ <= wait_ - 1;
        else if (ready && !busy) begin
            if (done[2:0] == 0) init <= 1; else next <= 1;
            busy <= 1;
            wait_ <= 2;
        end else if (ready && busy) begin
            busy <= 0;
            done <= done + 1;
            if (done == 0) $display("SHA-256 of abc: %h", digest);
            block <= {block[255:0], digest ^ {224'd0, done}};
            if (done + 1 == blocks) begin
                $display("%0d blocks, digest %h", done + 1, digest);
                $finish;
            end
        end
    end
`include "__rtlmeter_top_include.vh"
endmodule
