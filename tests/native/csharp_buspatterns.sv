// Assignment patterns written to elements of an interface, from inside and through a port.
typedef struct packed {logic [3:0] a; logic f; logic signed [4:0] g;} item_t;

interface bus_if (input logic clk);
    item_t p, q;
    item_t [2:0] r, s;
    item_t u [2], v [2];
    logic [1:0][7:0] k, m;
    item_t [1:0] w [2];
    item_t [1:0] y [2][2];
endinterface

module drive (bus_if b, input logic [7:0] x);
    always_comb begin
        b.p = '{a: x, f: 1, g: 3};
        b.r[1] = '{a: x, f: 1, g: 3};
        b.r[0] = '{x, 1, 3};
        b.r[2] = '{default: x};
        b.k[1] = '{default: x[0]};
        b.k[0] = 1;
        b.w[1][0] = '{g: x, default: 1};
        b.w[0][1] = '{x, 1, 3};
    end
    assign b.q = '{x, 1, 3};
    assign b.u[1] = '{a: x, f: 1, g: 3};
    assign b.u[0] = '{x, 1, 3};
endmodule

module csharp_buspatterns_top;
    logic clk = 0;
    logic [7:0] x = 8'h35;
    item_t field;
    item_t [1:0] own [2];
    bus_if b(clk);
    drive d(b, x);
    always @(posedge clk) begin
        b.s[1] <= '{a: x, f: 1, g: 3};
        b.s[2] <= '{x, 1, 3};
        b.v[1] <= '{x, 1, 3};
        b.v[0] <= '{a: x, f: 1, g: 3};
        b.m <= '{x, 3'd1};
        own[0][1] <= '{x, 1, 3};
        own[1] <= b.w[1];
    end
    initial begin
        b.y[1][0][1] = '{x, 1, 3};
        b.y[1][0][0] = '{a: x, f: 1, g: 3};
        field = b.y[1][0][0];
        b.y[0][1] = '{default: field.g};
        #1 clk = 1;
        #1 $display("%h %h", b.p, b.q);
        $display("%h %h %h, %h", b.r[0], b.r[1], b.r[2], b.k);
        $display("%h %h, %h %h", b.w[1][0], b.w[0][1], b.u[0], b.u[1]);
        $display("%h %h, %h %h, %h", b.s[1], b.s[2], b.v[0], b.v[1], b.m);
        $display("%h %h, %h %h", b.y[1][0], b.y[0][1], own[0][1], own[1][0]);
        $finish;
    end
endmodule
