// Expressions connected to arrays of instances are divided between them.
module w(input logic [3:0] a, input logic signed [6:0] b, input logic c, output logic [11:0] y);
    assign y = {a, b, c};
endmodule
module t;
    logic [7:0] x = 8'h9c, z = 8'h13;
    logic [35:0] y0, y1, y2, y3;
    logic [1:0] s = 2;
    w u0 [2:0] (12'(x + z), 21'(x * z), x[2:0] ^ 3'h5, y0);
    w u1 [0:2] (.a({x, z[3:0]}), .b({3{z[6:0]}}), .c(&x), .y(y1));
    w u2 [2:0] ({x[1:0], z, s}, s ? 21'h155555 : 21'd5, ~s[0], y2);
    w u3 [2:0] (.a(x[3:0] + z[3:0]), .b(-(7'(x))), .c(3'(x >> s)), .y(y3));
    initial begin
        #1 $display("%h %h %h %h", y0, y1, y2, y3);
        x = 8'h77;
        s = 1;
        #1 $display("%h %h %h %h", y0, y1, y2, y3);
        $finish;
    end
endmodule
