// A genvar is a signed integer.
module t;
    int a=-5;
    logic [3:0] r, q, p;
    logic [31:0] u[4];
    genvar g;
    for (g=0; g<4; g++) begin
        : b assign r[g] = g <= a;
        assign q[g] = (a < g) ;
        localparam int L=g;
        assign p[g] = L<=a;
        assign u[g] = (a + g) >>> 1;
    end
    for (genvar h=3; h>=-1; h=h-2) begin
        : c wire x = h > a;
        initial #2 $display("%0d %0d %b %h", h, -h/2, x, 64'(h));
    end
    initial #1 $display("%b %b %b %h %h", r,q,p,u[0],u[3]);
    initial #100 $finish;
endmodule
