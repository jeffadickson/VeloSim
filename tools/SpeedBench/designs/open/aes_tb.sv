// Encrypts and decrypts a chain of blocks with secworks' AES core. Key size alternates every 16 blocks.
// +blocks sets the number of blocks. Every decrypted block must equal the one that was encrypted.
module aes_tb;
    logic clk = 0, reset_n = 0, encdec = 0, init = 0, next = 0, keylen = 0;
    logic ready, result_valid;
    logic [255:0] key = 256'h603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4;
    logic [127:0] block = 128'h6bc1bee22e409f96e93d7e117393172a, plain, result, sum = '0;
    int blocks = 100_000_000, done = 0, errors = 0;
    typedef enum logic [2:0] {START, INIT, KEY, ENC, ENC_WAIT, DEC, DEC_WAIT} state_t;
    state_t state = START;
    logic settle = 0;

    aes_core dut(.*);
    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("blocks=%d", blocks));
        repeat (4) @(negedge clk);
        reset_n = 1;
    end

    always_ff @(posedge clk) if (reset_n) begin
        init <= 0;
        next <= 0;
        settle <= 0;
        case (state)
            START: if (ready) begin init <= 1; settle <= 1; state <= INIT; end
            INIT: begin settle <= 1; state <= KEY; end
            KEY: if (!settle && ready) state <= ENC;
            ENC: begin encdec <= 1; plain <= block; next <= 1; settle <= 1; state <= ENC_WAIT; end
            ENC_WAIT: if (!settle && !next && ready) begin
                encdec <= 0; block <= result; sum <= {sum[126:0], sum[127]} ^ result; next <= 1; settle <= 1;
                state <= DEC;
            end
            DEC: begin settle <= 1; state <= DEC_WAIT; end
            DEC_WAIT: if (!settle && ready) begin
                if (result != plain) errors <= errors + 1;
                block <= block ^ {96'd0, done};
                done <= done + 1;
                if (done + 1 == blocks) begin
                    $display("%0d blocks, %0d errors, checksum %h", done + 1, errors + 32'(result != plain), sum);
                    $finish;
                end
                if (done[3:0] == 15) begin keylen <= ~keylen; key <= {key[127:0], sum}; state <= START; end
                else state <= ENC;
            end
            default: state <= START;
        endcase
    end
`include "__rtlmeter_top_include.vh"
endmodule
