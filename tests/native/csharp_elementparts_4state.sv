// Four-state model: nonblocking writes to parts of one array element in the same step must all arrive.
module t(input clk);
    logic [15:0] narrow[0:3];
    logic [99:0] wide[0:3];
    logic [2:0] n = 3'd2;
    logic unknown;
    logic done = 1'b0;
    initial begin
        narrow[2] = 16'h1234;
        wide[n] = {25{4'h5}};
    end
    always @(posedge clk) if (!done) begin
        narrow[n][3:0] <= 4'h9; narrow[2][15:12] <= 4'bz01x; narrow[n][7] <= 1'b1;
        wide[2][7:0] <= 8'hab; wide[n][99:92] <= 8'hx3; wide[2][64] <= 1'bz; wide[n][n + 60 +: 4] <= 4'h8;
        wide[2][unknown] <= 1'b0; wide[n][98 +: 4] <= 4'h7;
        narrow[1][3:0] <= 4'h1; narrow[1] <= 16'habcd; narrow[1][11:8] <= 4'h2;
        wide[1] <= 100'h7; wide[1][90] <= 1'b1; wide[3][5] <= 1'b1; wide[1][1] <= 1'b0; wide[3] <= '0;
        done <= 1'b1;
    end else begin
        if (narrow[2] !== 16'bz01x_0010_1011_1001) $fatal(1, "narrow %b", narrow[2]);
        if (wide[2] !== {8'b11xx_0011, {6{4'h5}}, 8'b0110_0001, {13{4'h5}}, 8'hab}) $fatal(1, "wide %b", wide[2]);
        if (narrow[1] !== 16'ha2cd) $fatal(1, "whole, then part %h", narrow[1]);
        if (wide[1] !== {9'd0, 1'b1, 90'd5}) $fatal(1, "wide whole, then part %h", wide[1]);
        if (wide[3] !== 100'd0) $fatal(1, "part, then whole %h", wide[3]);
        $display("ELEMENTPARTS_4STATE_OK");
        $finish;
    end
endmodule
