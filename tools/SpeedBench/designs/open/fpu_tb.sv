// Sends a random mix of single and double precision operations to the CVFPU, one per clock when it accepts them.
// Mostly multiply-add, add and multiply, with compares, conversions, and one divide or square root in 64.
// +ops sets the number of operations.
module fpu_tb;
    import fpnew_pkg::*;
    localparam fpu_implementation_t IMPL = '{
        PipeRegs: '{default: 32'd3},
        UnitTypes: '{'{default: PARALLEL}, '{default: MERGED}, '{default: PARALLEL}, '{default: MERGED}},
        PipeConfig: DISTRIBUTED};
    logic clk = 0, rst_n = 0;
    longint unsigned ops = 64'd1_000_000_000_000, sent = 0, received = 0;
    logic [63:0] a = 64'h9e3779b97f4a7c15, b = 64'hd1b54a32d192ed03, c = 64'h2545f4914f6cdd1d;
    logic [2:0][63:0] operands;
    operation_e op;
    fp_format_e fmt;
    logic op_mod, in_valid, in_ready, out_valid, busy, early;
    logic [63:0] result, sum = '0;
    status_t status;
    status_t flags = '0;
    logic [7:0] tag;
    logic [5:0] pick;

    function automatic logic [63:0] step(input logic [63:0] x);
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;
        return x;
    endfunction
    // Keeps exponents near 1.0 most of the time, so that additions and normalizations have work to do.
    function automatic logic [63:0] operand(input logic [63:0] x, input logic double, input logic wild);
        if (double) return wild ? x : {x[63], 7'b0111111, x[56] ^ 1'b1, x[54:0]};
        return {32'hffff_ffff, wild ? x[31:0] : {x[31], 4'b0111, x[26:0]}};
    endfunction

    assign pick = a[40:35];
    assign fmt = b[50] ? FP64 : FP32;
    always_comb begin
        op_mod = c[33];
        if (pick < 20) op = FMADD;
        else if (pick < 26) op = FNMSUB;
        else if (pick < 38) begin op = ADD; end
        else if (pick < 50) begin op = MUL; op_mod = 0; end
        else if (pick < 53) begin op = MINMAX; op_mod = 0; end
        else if (pick < 56) begin op = CMP; op_mod = 0; end
        else if (pick < 57) begin op = CLASSIFY; op_mod = 0; end
        else if (pick < 59) op = F2I;
        else if (pick < 61) op = I2F;
        else if (pick < 63) begin op = F2F; op_mod = 0; end
        else begin op = c[34] ? DIV : SQRT; op_mod = 0; end
        operands[0] = operand(a, fmt == FP64, c[63:59] == 0);
        operands[1] = operand(b, fmt == FP64, a[63:59] == 0);
        operands[2] = operand(c, fmt == FP64, b[63:59] == 0);
    end
    roundmode_e rounding;
    assign rounding = (op == MINMAX || op == CMP) ? RTZ : op == CLASSIFY ? RNE : sent[8] ? RUP : RNE;
    assign in_valid = rst_n && sent < ops;

    fpnew_top #(.Features(RV64D), .Implementation(IMPL), .DivSqrtSel(THMULTI), .TagType(logic [7:0])) dut (
        .clk_i(clk), .rst_ni(rst_n), .operands_i(operands), .rnd_mode_i(rounding), .op_i(op), .op_mod_i(op_mod),
        .src_fmt_i(fmt), .dst_fmt_i(op == F2F ? (fmt == FP64 ? FP32 : FP64) : fmt), .int_fmt_i(c[35] ? INT64 : INT32),
        .vectorial_op_i(1'b0), .tag_i(sent[7:0]), .simd_mask_i('1), .in_valid_i(in_valid), .in_ready_o(in_ready),
        .flush_i(1'b0), .result_o(result), .status_o(status), .tag_o(tag), .out_valid_o(out_valid),
        .out_ready_i(1'b1), .busy_o(busy), .early_valid_o(early));

    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("ops=%d", ops));
        repeat (4) @(negedge clk);
        rst_n = 1;
    end
    always_ff @(posedge clk) if (rst_n) begin
        if (in_valid && in_ready) begin
            a <= step(a); b <= step(b); c <= step(c);
            sent <= sent + 1;
        end
        if (out_valid) begin
            sum <= {sum[62:0], sum[63]} ^ result ^ {56'd0, tag};
            flags <= flags | status;
            received <= received + 1;
            if (received + 1 == ops) begin
                $display("%0d operations, checksum %h, flags %b", received + 1, sum ^ result, flags);
                $finish;
            end
        end
    end
`include "__rtlmeter_top_include.vh"
endmodule
