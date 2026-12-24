// FFTs for the speed benchmark, 16-bit input, two-state and synthesizable apart from the twiddle set-up.
//
// fft_stream:   1024 points, one sample per clock. Ten radix-2 stages, each with a delay line in feedback.
// fft_parallel: 64 points, one whole block per clock. 6 pipelined ranks of 32 butterflies.
// Both are decimation in frequency: the results come out in bit-reversed order, scaled by 1/N (each stage halves).
// The testbenches print a checksum over every output at the end. +show prints the outputs themselves.

// Radix-2 butterfly: sum/2, and difference/2 turned by the twiddle factor (cos, sin; 14 fraction bits).
module butterfly (
    input  logic signed [17:0] ar, ai, br, bi,
    input  logic signed [15:0] wr, wi,
    output logic signed [17:0] sr, si, dr, di
);
    logic signed [18:0] xr, xi;
    logic signed [35:0] pr, pi;
    assign sr = 18'((19'(ar) + 19'(br)) >>> 1);
    assign si = 18'((19'(ai) + 19'(bi)) >>> 1);
    assign xr = 19'(ar) - 19'(br);
    assign xi = 19'(ai) - 19'(bi);
    // Multiply by cos - j sin. 15 bits: 14 of the twiddle factor, 1 to halve.
    assign pr = 36'(xr) * 36'(wr) + 36'(xi) * 36'(wi) + 36'sd16384;
    assign pi = 36'(xi) * 36'(wr) - 36'(xr) * 36'(wi) + 36'sd16384;
    assign dr = 18'(pr >>> 15);
    assign di = 18'(pi >>> 15);
endmodule

// One streaming stage. The first half of a block fills the delay line. The second half meets it in the
// butterfly: the sum leaves at once, the difference waits in the delay line for the next half block.
module fft_stage #(parameter int DEPTH = 512) (
    input  logic               clk, rst, valid,
    input  logic signed [17:0] ir, ii,
    output logic               out_valid,
    output logic signed [17:0] outr, outi
);
    localparam int BITS = DEPTH > 1 ? $clog2(DEPTH) : 1;
    logic signed [17:0] delay_r [0:DEPTH-1], delay_i [0:DEPTH-1];
    logic signed [15:0] cosine [0:DEPTH-1], sine [0:DEPTH-1];
    logic signed [17:0] sr, si, dr, di;
    logic [BITS-1:0] place;
    logic half, full;

    initial for (int i = 0; i < DEPTH; i++) begin
        cosine[i] = 16'($rtoi($floor($cos(3.14159265358979 * real'(i) / real'(DEPTH)) * 16384.0 + 0.5)));
        sine[i]   = 16'($rtoi($floor($sin(3.14159265358979 * real'(i) / real'(DEPTH)) * 16384.0 + 0.5)));
    end

    butterfly unit(.ar(delay_r[place]), .ai(delay_i[place]), .br(ir), .bi(ii),
                   .wr(cosine[place]), .wi(sine[place]), .sr, .si, .dr, .di);

    always_ff @(posedge clk) begin
        if (rst) begin
            place <= '0;
            half <= 1'b0;
            full <= 1'b0;
            out_valid <= 1'b0;
        end else begin
            out_valid <= valid && (half || full);
            if (valid) begin
                if (place == BITS'(DEPTH - 1)) begin
                    place <= '0;
                    half <= !half;
                    if (half) full <= 1'b1;
                end else place <= place + 1'b1;
                delay_r[place] <= half ? dr : ir;
                delay_i[place] <= half ? di : ii;
                outr <= half ? sr : delay_r[place];
                outi <= half ? si : delay_i[place];
            end
        end
    end
endmodule

module fft_stream #(parameter int LOG = 10) (
    input  logic               clk, rst, valid,
    input  logic signed [15:0] ir, ii,
    output logic               out_valid,
    output logic signed [17:0] outr, outi
);
    logic               v [0:LOG];
    logic signed [17:0] r [0:LOG], i [0:LOG];
    assign v[0] = valid;
    assign r[0] = 18'(ir);
    assign i[0] = 18'(ii);
    for (genvar s = 0; s < LOG; s++) begin : stage
        fft_stage #(.DEPTH(1 << (LOG - 1 - s))) unit(.clk, .rst, .valid(v[s]), .ir(r[s]), .ii(i[s]),
                                                     .out_valid(v[s+1]), .outr(r[s+1]), .outi(i[s+1]));
    end
    assign out_valid = v[LOG];
    assign outr = r[LOG];
    assign outi = i[LOG];
endmodule

module fft_parallel #(parameter int LOG = 6) (
    input  logic               clk,
    input  logic signed [17:0] ir [0:(1<<LOG)-1], ii [0:(1<<LOG)-1],
    output logic signed [17:0] outr [0:(1<<LOG)-1], outi [0:(1<<LOG)-1]
);
    localparam int N = 1 << LOG;
    logic signed [17:0] r [0:LOG][0:N-1], i [0:LOG][0:N-1];
    logic signed [15:0] cosine [0:N/2-1], sine [0:N/2-1];

    initial for (int k = 0; k < N / 2; k++) begin
        cosine[k] = 16'($rtoi($floor($cos(2.0 * 3.14159265358979 * real'(k) / real'(N)) * 16384.0 + 0.5)));
        sine[k]   = 16'($rtoi($floor($sin(2.0 * 3.14159265358979 * real'(k) / real'(N)) * 16384.0 + 0.5)));
    end

    for (genvar k = 0; k < N; k++) begin : port
        assign r[0][k] = ir[k];
        assign i[0][k] = ii[k];
        assign outr[k] = r[LOG][k];
        assign outi[k] = i[LOG][k];
    end
    for (genvar s = 0; s < LOG; s++) begin : rank
        for (genvar b = 0; b < N / 2; b++) begin : unit
            localparam int SPAN = N >> (s + 1);
            localparam int TOP = (b / SPAN) * 2 * SPAN + b % SPAN;
            logic signed [17:0] sr, si, dr, di;
            butterfly cell_(.ar(r[s][TOP]), .ai(i[s][TOP]), .br(r[s][TOP+SPAN]), .bi(i[s][TOP+SPAN]),
                            .wr(cosine[(b % SPAN) << s]), .wi(sine[(b % SPAN) << s]), .sr, .si, .dr, .di);
            always_ff @(posedge clk) begin
                r[s+1][TOP] <= sr;
                i[s+1][TOP] <= si;
                r[s+1][TOP+SPAN] <= dr;
                i[s+1][TOP+SPAN] <= di;
            end
        end
    end
endmodule

module fft_stream_tb;
    logic clk = 0, rst = 1, valid = 0, out_valid;
    logic signed [15:0] ir = '0, ii = '0;
    logic signed [17:0] outr, outi;
    logic [31:0] random = 32'h1357_9bdf, count = 0;
    logic [63:0] checksum = 64'hcbf2_9ce4_8422_2325;
    longint samples = 1_000_000_000;
    bit show;

    fft_stream dut(.clk, .rst, .valid, .ir, .ii, .out_valid, .outr, .outi);
    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("samples=%d", samples));
        show = $test$plusargs("show") != 0;
    end

    always_ff @(posedge clk) begin
        logic [31:0] s;
        count <= count + 1;
        rst <= count < 4;
        s = random ^ (random << 13);
        s ^= s >> 17;
        s ^= s << 5;
        random <= s;
        valid <= count >= 8;
        // A square wave with 16 samples per period, and noise on both parts.
        ir <= (count[3] ? 16'sd12000 : -16'sd12000) + 16'(signed'(random[12:0]));
        ii <= 16'(signed'(random[28:16]));
        if (show && valid) $display("in %0d %0d", ir, ii);
        if (out_valid) begin
            checksum <= {checksum[62:0], checksum[63]} ^ {28'd0, outr, outi};
            if (show) $display("out %0d %0d", outr, outi);
        end
        if (64'(count) >= samples) $finish;
    end
    final $display("checksum %h after %0d samples", checksum, count);
`include "__rtlmeter_top_include.vh"
endmodule

module fft_parallel_tb;
    localparam int N = 64;
    logic clk = 0;
    logic signed [17:0] ir [0:N-1], ii [0:N-1], outr [0:N-1], outi [0:N-1];
    logic [31:0] random = 32'h2468_ace1, count = 0;
    logic [35:0] mix;
    logic [63:0] checksum = 64'hcbf2_9ce4_8422_2325;
    longint samples = 1_000_000_000;
    bit show;

    fft_parallel dut(.clk, .ir, .ii, .outr, .outi);
    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("samples=%d", samples));
        show = $test$plusargs("show") != 0;
    end

    always_comb begin
        mix = '0;
        for (int k = 0; k < N; k++) mix = {mix[34:0], mix[35]} ^ {outr[k], outi[k]};
    end
    always_ff @(posedge clk) begin
        logic [31:0] s;
        count <= count + 1;
        s = random;
        for (int k = 0; k < N; k++) begin
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            ir[k] <= 18'(signed'(s[15:0]));
            ii[k] <= 18'(signed'(s[31:16]));
        end
        random <= s;
        if (count >= 8) checksum <= {checksum[62:0], checksum[63]} ^ 64'(mix);
        if (show && count >= 1) for (int k = 0; k < N; k++) $display("%0d %0d %0d %0d", ir[k], ii[k], outr[k], outi[k]);
        if (64'(count) >= samples) $finish;
    end
    final $display("checksum %h after %0d samples", checksum, count);
`include "__rtlmeter_top_include.vh"
endmodule
