// Values change through clocks, force and VPI while a waveform starts late, stops and starts again.
module t(input logic clk, output logic [7:0] sum);
    reg [7:0]  count = 0 /*verilator public_flat_rd*/;
    reg [7:0]  loose = 1 /*verilator public_flat_rw*/;     // Only VPI writes it
    reg [15:0] held = 2 /*verilator public_flat_rw*/;      // Clocked, and written through VPI
    reg [99:0] wide = 3 /*verilator public_flat_rw*/;
    reg [7:0]  rows [0:3] /*verilator public_flat_rw*/;
    reg [7:0]  kept = 4 /*verilator public_flat_rd*/;      // Forced and released
    wire [7:0] net /*verilator public_flat_rd*/;           // Forced and released
    wire [15:0] mixed /*verilator public_flat_rd*/;
    assign net = loose ^ count;
    assign mixed = held + {8'd0, net} + {8'd0, rows[count[1:0]]};
    assign sum = mixed[7:0] ^ kept;
    initial for (int i = 0; i < 4; i++) rows[i] = 8'(i * 16);
    always @(posedge clk) begin
        count <= count + 1;
        held <= held + 16'd257;
        if (count[2:0] == 0) wide <= {wide[98:0], wide[99]};
        if (count[1:0] == 1) rows[count[3:2]] <= count;
        if (count[4:0] == 3) kept <= count;
        if (count % 24 == 5) force net = count;
        if (count % 24 == 9) release net;
        if (count % 24 == 11) force kept = 8'hc3;
        if (count % 24 == 14) release kept;
    end
endmodule
