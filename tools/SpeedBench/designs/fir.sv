// FIR filters for the speed benchmark, two-state and synthesizable apart from the coefficient set-up.
//
// fir_direct:    one channel, direct form. A delay line and one long sum of products per sample.
// fir_bank:      many channels, transposed form. Every channel updates all of its taps on each clock.
// The testbenches stream a two-tone signal with noise. A checksum over every output is printed at the end,
// so two simulators can be compared after any number of cycles. +show prints the outputs themselves.

// Low-pass coefficients: a sinc with a Hamming window, scaled to 15 fraction bits.
package fir_pkg;
    function automatic logic signed [15:0] lowpass(input int index, input int taps, input real cutoff);
        real position, value;
        position = real'(index) - real'(taps - 1) / 2.0;
        value = position == 0.0 ? 2.0 * cutoff
                                : $sin(2.0 * 3.14159265358979 * cutoff * position) / (3.14159265358979 * position);
        value = value * (0.54 - 0.46 * $cos(2.0 * 3.14159265358979 * real'(index) / real'(taps - 1)));
        return 16'($rtoi($floor(value * 32768.0 + 0.5)));
    endfunction

    // One step of a 32-bit xorshift generator.
    function automatic logic [31:0] noise(input logic [31:0] state);
        logic [31:0] s;
        s = state;
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    endfunction
endpackage

module fir_direct #(parameter int TAPS = 64) (
    input  logic               clk,
    input  logic               rst,
    input  logic signed [15:0] x,
    output logic signed [39:0] y
);
    logic signed [15:0] coefficient [0:TAPS-1];
    logic signed [15:0] line [0:TAPS-1];
    logic signed [39:0] sum;

    initial for (int i = 0; i < TAPS; i++) coefficient[i] = fir_pkg::lowpass(i, TAPS, 0.1);

    always_comb begin
        sum = '0;
        for (int i = 0; i < TAPS; i++) sum += 40'(line[i]) * 40'(coefficient[i]);
    end

    always_ff @(posedge clk) begin
        if (rst) begin
            for (int i = 0; i < TAPS; i++) line[i] <= '0;
            y <= '0;
        end else begin
            line[0] <= x;
            for (int i = 1; i < TAPS; i++) line[i] <= line[i-1];
            y <= sum;
        end
    end
endmodule

module fir_transposed #(parameter int TAPS = 32, parameter real CUTOFF = 0.1) (
    input  logic               clk,
    input  logic               rst,
    input  logic signed [15:0] x,
    output logic signed [31:0] y
);
    logic signed [15:0] coefficient [0:TAPS-1];
    logic signed [31:0] state [0:TAPS-1];

    initial for (int i = 0; i < TAPS; i++) coefficient[i] = fir_pkg::lowpass(i, TAPS, CUTOFF);

    always_ff @(posedge clk) begin
        if (rst) for (int i = 0; i < TAPS; i++) state[i] <= '0;
        else begin
            state[TAPS-1] <= 32'(x) * 32'(coefficient[TAPS-1]);
            for (int i = 0; i < TAPS - 1; i++) state[i] <= state[i+1] + 32'(x) * 32'(coefficient[i]);
        end
    end
    assign y = state[0];
endmodule

module fir_direct_tb;
    logic clk = 0, rst = 1;
    logic signed [15:0] x = '0;
    logic signed [39:0] y;
    logic [31:0] random = 32'h1234_5678, count = 0;
    logic [63:0] checksum = 64'hcbf2_9ce4_8422_2325;
    longint samples = 1_000_000_000;
    bit show;

    fir_direct dut(.clk, .rst, .x, .y);
    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("samples=%d", samples));
        show = $test$plusargs("show") != 0;
    end

    always_ff @(posedge clk) begin
        count <= count + 1;
        rst <= count < 4;
        random <= fir_pkg::noise(random);
        // A slow ramp (kept by the filter), a fast square wave (removed) and noise.
        x <= 16'(signed'({count[7:0], 5'd0})) + (count[1] ? 16'sd6000 : -16'sd6000) + 16'(signed'(random[11:0]));
        if (!rst) begin
            checksum <= {checksum[62:0], checksum[63]} ^ 64'(y);
            if (show) $display("%0d %0d", x, y);
            if (64'(count) >= samples) $finish;
        end
    end
    final $display("checksum %h after %0d samples", checksum, count);
`include "__rtlmeter_top_include.vh"
endmodule

module fir_bank_tb;
    localparam int CHANNELS = 16;
    logic clk = 0, rst = 1;
    logic signed [15:0] x [0:CHANNELS-1];
    logic signed [31:0] y [0:CHANNELS-1];
    logic [31:0] random = 32'h8765_4321, count = 0, mix;
    logic [63:0] checksum = 64'hcbf2_9ce4_8422_2325;
    longint samples = 1_000_000_000;
    bit show;

    for (genvar c = 0; c < CHANNELS; c++) begin : channel
        fir_transposed dut(.clk, .rst, .x(x[c]), .y(y[c]));
    end
    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("samples=%d", samples));
        show = $test$plusargs("show") != 0;
    end

    always_comb begin
        mix = '0;
        for (int c = 0; c < CHANNELS; c++) mix = {mix[30:0], mix[31]} ^ y[c];
    end
    always_ff @(posedge clk) begin
        count <= count + 1;
        rst <= count < 4;
        random <= fir_pkg::noise(random);
        for (int c = 0; c < CHANNELS; c++)
            x[c] <= 16'(random >> c) >>> 2;
        if (!rst) begin
            checksum <= {checksum[62:0], checksum[63]} ^ 64'(mix);
            if (show) $display("%0d %0d", x[3], y[3]);
            if (64'(count) >= samples) $finish;
        end
    end
    final $display("checksum %h after %0d samples", checksum, count);
`include "__rtlmeter_top_include.vh"
endmodule
