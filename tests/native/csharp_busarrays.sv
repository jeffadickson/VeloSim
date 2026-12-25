// Modules write arrays of an interface through interface ports, whole and by element.
interface store_if #(parameter N = 4) (input logic clk);
    logic [9:0] mem [N];
    logic [1:0][9:0] rows [2];
    logic [3:0] grid [2][3];
    logic [99:0] wide [2:1];
    logic [9:0] sum;
    modport writer(output mem, rows, wide, inout grid, input clk);
    modport reader(input mem, rows, grid, wide, output sum);
endinterface

module fill #(parameter N = 4) (store_if b, input logic [7:0] x);
    always @(posedge b.clk) begin
        b.mem[x[1:0]] <= 10'(x);
        b.rows[x[0]][1] <= {x, 2'b10};
        b.wide[1][70:63] <= x;
    end
    always_comb begin
        b.grid[1][2] = x[3:0];
        b.grid[0][1] = x[7:4];
    end
    assign b.grid[0][0] = 4'd9;
    initial begin
        b.mem = '{1, 2, 3, 4};
        b.rows = '{2{20'h0}};
        b.wide = '{100'h1, 100'h2};
    end
endmodule

module total (store_if.reader b);
    always_comb b.sum = b.mem[0] + b.mem[1] + b.mem[2] + b.mem[3] + b.rows[1][1] + 10'(b.grid[1][2]) + 10'(b.wide[1][66:60]);
endmodule

module outer (store_if b, input logic [7:0] x);
    fill inner(.b(b), .x(x));
endmodule

module change (store_if.writer b, input logic [7:0] x);
    always_comb begin
        b.grid[1][0] = ~x[3:0];
        b.grid[1][1] = 4'd6;
        b.grid[0][2] = 4'd7;
    end
endmodule

module csharp_busarrays_top;
    logic clk = 0;
    logic [7:0] x = 8'h35;
    store_if b(clk);
    store_if c[2](clk);
    fill f(b, x);
    change g(b, x);
    total t(b);
    for (genvar i = 0; i < 2; i++) begin : each
        outer o(c[i], x + 8'(i));
        change h(c[i], x);
        total s(c[i]);
    end
    task automatic show;
        $display("%0d %0d %0d %0d, %h %h, %h %h, %h", b.mem[0], b.mem[1], b.mem[2], b.mem[3], b.rows[0], b.rows[1], b.wide[1], b.wide[2], b.sum);
        $display("%h %h %h %h %h %h", b.grid[0][0], b.grid[0][1], b.grid[0][2], b.grid[1][0], b.grid[1][1], b.grid[1][2]);
        $display("%0d %0d, %h %h, %h %h", c[0].mem[1], c[1].mem[2], c[0].rows[1], c[1].rows[0], c[0].sum, c[1].sum);
        $display("%h %h", c[0].grid[1][2], c[1].grid[1][2]);
    endtask
    initial begin
        #1 show;
        #1 clk = 1;
        #1 show;
        x = 8'hc6; clk = 0;
        #1 clk = 1;
        #1 show;
        $finish;
    end
endmodule
