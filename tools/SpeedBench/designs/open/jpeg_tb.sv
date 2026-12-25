// Decodes the same picture again and again with ultraembedded's JPEG decoder. picture.hex holds the file as 32-bit
// words, first byte lowest, and one more word that the decoder needs behind the last block. +pictures sets the number of passes. The output side stalls now and then.
module jpeg_tb;
    logic clk = 0, rst = 1;
    logic [31:0] words [0:16383];
    int pictures = 1_000_000, picture = 0, length, index = 0;
    logic valid, accept, out_valid, out_accept, idle;
    logic [15:0] width, height, x, y;
    logic [7:0] r, g, b;
    logic [31:0] sum = '0, lfsr = 32'hace1_2357;
    int pixels = 0;

    jpeg_core dut(.clk_i(clk), .rst_i(rst), .inport_valid_i(valid), .inport_data_i(words[index[13:0]]), .inport_strb_i(4'hf),
        .inport_last_i(index == length - 1), .outport_accept_i(out_accept), .inport_accept_o(accept),
        .outport_valid_o(out_valid), .outport_width_o(width), .outport_height_o(height), .outport_pixel_x_o(x),
        .outport_pixel_y_o(y), .outport_pixel_r_o(r), .outport_pixel_g_o(g), .outport_pixel_b_o(b), .idle_o(idle));
    assign valid = !rst && index < length;
    assign out_accept = lfsr[3:0] != 0;

    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("pictures=%d", pictures));
        $readmemh("picture.hex", words);
        length = words[0];
        for (int i = 0; i < length; i++) words[i] = words[i + 1];
        repeat (4) @(negedge clk);
        rst = 0;
    end
    always_ff @(posedge clk) if (!rst) begin
        lfsr <= {lfsr[30:0], lfsr[31] ^ lfsr[21] ^ lfsr[1] ^ lfsr[0]};
        if (valid && accept) index <= index + 1;
        if (out_valid && out_accept) begin
            sum <= {sum[30:0], sum[31]} ^ {r, g, b, x[3:0], y[3:0]};
            pixels <= pixels + 1;
            if (pixels + 1 == width * height) begin
                if (picture == 0) $display("%0d x %0d pixels, checksum %h", width, height, sum);
                pixels <= 0;
                index <= 0;
                picture <= picture + 1;
                if (picture + 1 == pictures) begin
                    $display("%0d pictures, checksum %h", picture + 1, sum);
                    $finish;
                end
            end
        end
    end
`include "__rtlmeter_top_include.vh"
endmodule
