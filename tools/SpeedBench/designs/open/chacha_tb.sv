// Encrypts a stream with secworks' ChaCha20 core, 512 bits at a time, and feeds the output back in.
// +blocks sets the number of 512-bit blocks.
module chacha_tb;
    logic clk = 0, reset_n = 0, init = 0, next = 0, keylen = 1;
    logic ready, data_out_valid;
    logic [255:0] key = 256'h000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f;
    logic [63:0] iv = 64'h0001020304050607, ctr = '0;
    logic [4:0] rounds = 5'd20;
    logic [511:0] data_in = '0, data_out;
    int blocks = 100_000_000, done = 0;
    logic [1:0] wait_ = 0;
    logic busy = 0;

    chacha_core dut(.*);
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
            if (done[5:0] == 0) begin init <= 1; iv <= iv + 64'(done); end else next <= 1;
            busy <= 1;
            wait_ <= 2;
        end else if (ready && busy) begin
            busy <= 0;
            done <= done + 1;
            if (done == 0) $display("First key stream block: %h", data_out);
            data_in <= data_out;
            if (done + 1 == blocks) begin
                $display("%0d blocks, last %h", done + 1, data_out);
                $finish;
            end
        end
    end
`include "__rtlmeter_top_include.vh"
endmodule
