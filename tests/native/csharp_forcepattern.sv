// The items of a pattern have the widths of the fields or elements that a force stores them in.
typedef struct packed { logic [3:0] a; logic [26:0] b; logic [30:0] c; logic [15:0] d; } s_t;
typedef struct packed { s_t [1:0] s; logic [2:0][4:0] e; logic f; } r_t;
module unit; s_t k = '0; r_t r = '0; logic [3:0][7:0] p = '0; s_t [1:0] q = '0; endmodule
module t;
  s_t x, v = '0; logic [3:0][7:0] w; unit u();
  initial begin
    force u.k = '{a: '0, b: 27'h4c5600e, c: 31'd2147483647, d: '0};
    force $root.t.u.r = '{s: '{'{a: '1, default: '0}, '{d: 3'd5, default: 1}}, e: '{1, 2, 5'd3}, f: '1};
    force u.p = '{3: 8'h12, default: '1};
    force u.q[1] = '{4'd1, 5'd2, 6'd3, 7'd4};
    force x = '{a: '1, b: 27'h1, c: 31'd1, d: '1};
    force v = '{a: 4'd1, b: 27'h1, c: 31'd1, d: 3'd7};
    force w = '{1, 2, 3, 4};
    #1 $display("%h %h %h %h", u.k, u.r, u.p, u.q);
    $display("%h %h %h", x, v, w);
    force v = '{default: '1}; force w = '{default: 4'd3};
    #1 $display("%h %h", v, w);
    $finish;
  end
endmodule
