`timescale 1ns/1ps
module top;
typedef struct packed { logic [3:0] a; logic signed [3:0] b; } pair;
pair items [2];
initial begin items[1].a = 5; items[1].b = -2;
 $display("a=%0d b=%0d bits=%0d", items[1].a, items[1].b, $bits(items[1].b)); $finish;
end
endmodule
