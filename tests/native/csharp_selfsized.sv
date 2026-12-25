// An expression in braces has its own size, and its parts keep their signs.
module a;
    logic [2:0] v7 = 3;
    logic [39:0] w = 1;
    logic [71:0] x = 1;
    logic [99:0] a, b, c, d;
    logic [39:0] e;
    initial begin
        a = {v7 - 3'd4};
        b = {w - 40'd4};
        c = {x - 72'd4};
        d = {~x};
        e = {v7 - 3'd4};
        #1 $display("%h", a);
        $display("%h", b);
        $display("%h", c);
        $display("%h", d);
        $display("%h", e);
    end
endmodule
module b;
    logic [2:0] v7 = 3;
    logic s = 1;
    logic [39:0] w = 1;
    logic [9:0] a, b, c, d, e, f;
    localparam logic [2:0] P = 3;
    localparam logic [9:0] Q = {P - 3'd4};
    localparam R = {P - 3'd4};
    string z = "ab", y;
    int q[$];
    int k = 5;
    function automatic logic [9:0] fn(input logic [9:0] x);
        return {x[2:0] - 3'd4};
    endfunction
    localparam logic [9:0] T = fn(3);
    logic [9:0] g;
    assign g = {v7 - 3'd4};
    logic h;
    assign h = {v7 - 3'd4} == 10'd7;
    initial begin
        #1 a = {v7 - 3'd4};
        b = {s ? v7 - 3'd4 : 3'd1};
        c = {{v7 - 3'd4}};
        d = {1{v7 - 3'd4}};
        e = {2{v7 - 3'd4}};
        f = {(v7 + 3'd6) >> 1};
        y = {s ? z : "x"};
        q = {k + 1};
        q = {q, k - 1};
        #1 $display("%h %h %h %h %h %h", a, b, c, d, e, f);
        $display("%h %h %0d %h %s", P, Q, $bits(R), T, y);
        $display("%p %h %b", q, g, h);
        case ({v7 - 3'd4}) 10'd7: $display("ok");
            default: $display("bad");
        endcase
        $display("%h", {v7 - 3'd4});
    end
endmodule
typedef struct packed {logic [9:0] a; logic [19:0] b; logic [99:0] c; } s_t;
module c;
    int w7 [3] = '{1,0,3};
    int x = 0;
    logic [229:0] a;
    s_t b;
    logic [99:0] g=5;
    logic signed [8:0] s8=5;
    logic [99:0] y;
    logic [19:0] z;
    logic [131:0] c;
    assign a = {(2'sh3 + w7[1]), g};
    assign b = {(2'sh3 + x), g};
    assign y = b.c;
    assign z = b.b;
    assign c = {(2'sh3 + s8), g};
    initial begin
        #3 $display("%h", a);
        $display("%h %h %h", b, y, z);
        $display("%h", c);
    end
endmodule
module d;
    longint r8 [4];
    int k = 3;
    logic [1:0] c22 = 2;
    logic [23:0] b, c, d, e, f;
    always_comb b = (c22 - $countones(((|16'sh1) ? 9'sh100 : r8[c22])));
    always_comb c = $countones(((|16'sh1) ? 9'sh100 : k));
    always_comb d = $countones((1 ? 9'sh100 : k));
    always_comb e = ((|16'sh1) ? 9'sh100 : k) + k;
    always_comb f = $countones(((|16'sh1) ? 9'h100 : k));
    initial begin
        #4 $display("%h %h %h %h %h", b, c, d, e, f);
    end
endmodule
module t;
    a a();
    b b();
    c c();
    d d();
    initial #100 $finish;
endmodule
