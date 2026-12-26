// A queue or text that is the target of a stream leaves the bits of the fixed ones after it, and streams that read texts.
module t; string str, u; bit [7:0] bytes[$]; bit [15:0] h[]; bit [63:0] w; logic [7:0] c; bit [3:0] q[$]; bit a; bit [1:0] f[2]; bit [7:0] d[]; bit [3:0] p[$]; logic [23:0] v = 24'h123457; typedef struct {bit [3:0] x[$]; bit [7:0] y;} s_t; s_t s;
 initial begin {>>{q, d, a}} = {v, 1'b1}; $display("%p %p %b", q, d, a); {>>{q, f}} = v; $display("%p %p", q, f);  {<<4{q, f}} = v; $display("%p %p", q, f); {<<8{f, q}} = v; $display("%p %p", q, f); {<<8{f, q, p}} = v; $display("%p %p %0d", q, f, p.size());
  {<<{q, a}} = {v, 1'b1}; $display("%p %b", q, a);  {>>{s}} = v; $display("%p", s); {>>{s, a}} = {v, 1'b1}; $display("%p %b", s, a);
  str = "Stream"; bytes = {<<8{str}}; $display("%p", bytes); bytes = {>>{str, 8'h41}}; $display("%p", bytes); h = {<<16{str}}; $display("%p", h);
  w = {>>{str}}; $display("%h", w); u = {<<8{str}}; $display("%s", u); u = string'({<<8{str}}); $display("%s", u);
  c = 8'h48; bytes = {<<4{{<<8{str}}, c}}; $display("%p", bytes); {>>{u, c}} = {str, "ing"}; $display("%s %h", u, c);
  {<<8{c, u}} = {str, "s"}; $display("%s %h", u, c); {>>{u, bytes, c}} = {str, "s"}; $display("%s %0d %h", u, bytes.size(), c); $finish; end
endmodule
