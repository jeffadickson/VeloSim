// Streams from and into rows of arrays, and nonblocking streams into arrays
module m1; int a[2][2]; logic [127:0] v; initial begin v = 128'h00000001000000020000000300000004; {>>{a}} = v; $display("%p", a); {<<32{a}} = v; $display("%p", a); v = {>>{a}}; $display("%h", v); end
endmodule
module m2; int q[$][2]; byte b[3][2]; logic [47:0] v; initial begin v = 48'h010203040506; {>>{b}} = v; $display("%p", b); {>>byte{b[1]}} = 16'haabb; $display("%p", b); v = {<<8{b}}; $display("%h", v); end
endmodule
module m3; byte b[3][2]; logic [47:0] v; initial begin v = 48'h010203040506; {>>{b}} = v; {>>{b[1]}} = 16'haabb; $display("%p", b); {<<8{b[2]}} = 16'hccdd; $display("%p", b); end
endmodule
module m4; byte b[3][2] = '{default: 0}; byte c; int i = 1; initial begin {>>{b[i], c}} = 24'haabbcc; $display("%p %h", b, c); b[2] = {>>{16'h1122}}; $display("%p", b); end
endmodule
module m5; byte b[2][2][2] = '{default: 0}; initial begin {>>{b[1]}} = 32'h11223344; $display("%p", b); {>>{b[0][1]}} = 16'h5566; $display("%p", b); end
endmodule
module m6; byte b[3][2]; logic [15:0] v, w; initial begin b = '{'{1, 2}, '{3, 4}, '{5, 6}}; v = {>>{b[1]}}; w = {<<8{b[2]}}; $display("%h %h %h", v, w, {>>{b[0], b[2]}}); end
endmodule
module m7; bit clk; byte b[3], c; logic [23:0] v = 24'h112233; always_ff @(posedge clk) begin {>>{b}} <= v; c <= b[0]; end initial begin #1 clk = 1; #1 clk = 0; $display("%p %h", b, c); #1 clk = 1; #1 $display("%p %h", b, c); end
endmodule
module m8; byte b[2][2], c[2]; logic [15:0] v; always_comb begin {>>{b[0]}} = v; {>>{b[1]}} = ~v; end always_comb c[0] = b[0][1] + b[1][0]; initial begin v = 16'h1234; #1 $display("%p %h", b, c[0]); v = 16'h0102; #1 $display("%p %h", b, c[0]); end
endmodule
module m9; int q[$][2]; logic [63:0] v = 64'h0000000100000002; initial begin q = '{'{0, 0}, '{0, 0}}; {>>{q[1]}} = v; $display("%p", q); v = {>>{q[1]}}; $display("%h", v); end
endmodule
module m10; int q[$][2]; logic [127:0] v = 128'h00000001000000020000000300000004; initial begin {>>{q}} = v; $display("%p", q); q = {<<32{v}}; $display("%p", q); v = {>>{q}}; $display("%h", v); end
endmodule
module m11; typedef struct { string s; int a; } r_t; r_t r; bit clk; byte b[2][2]; string s; logic [47:0] v = 48'h414200000005; int i = 0; logic [15:0] w = 16'h1122; always @(posedge clk) begin {>>{b[i]}} <= w; i = i + 1; #0 $display("%p", b); end initial begin #1 clk = 1; #1 clk = 0; $display("%p", b); w = 16'h3344; #1 clk = 1; #1 $display("%p", b); end
endmodule
module m12; class c; byte b[3]; endclass c o; logic [23:0] v = 24'h010203; initial begin o = new; {>>{o.b}} <= v; $display("%p", o.b); #1 $display("%p", o.b); end
endmodule
module m13; byte q[$]; bit [7:0] x; int i; logic [31:0] v = 32'h01020304; initial begin {>>{x, q}} <= v; $display("%p %h", q, x); #1 $display("%p %h", q, x); end
endmodule
module t; m1 i1(); m2 i2(); m3 i3(); m4 i4(); m5 i5(); m6 i6(); m7 i7(); m8 i8(); m9 i9(); m10 i10(); m11 i11(); m12 i12(); m13 i13();
  initial #20 $finish;
endmodule
