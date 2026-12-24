// Selects and patterns on packed structures in an interface, and $size of a type.
package pk_k1; typedef struct packed { logic [7:0] a; logic [2:0] b; } r_t; typedef r_t [3:0] ra_t; typedef logic [6:0][3:0] v_t; endpackage
module m_k1 #(parameter int P=1) (output [$size(pk_k1::r_t)-1:0] o, input [$size(pk_k1::ra_t)-1:0] p, input [$high(pk_k1::r_t):$low(pk_k1::r_t)] q, output [$bits(pk_k1::ra_t)-1:0] z);
 pk_k1::r_t r; assign r = '{a: 8'h5a, b: 3'd5}; assign o = r; assign z = '1; endmodule
interface li_k1 #(parameter N=1) (); typedef struct packed { logic rw; logic [N-1:0] mask; logic [N-1:0][3:0] be; logic [N-1:0][7:0] data; logic [1:0] tag; } r_t; r_t r; logic v; modport s(input r, v); modport m_k1(output r, v); endinterface
module ad_k1 #(parameter N=1, W=13) (li_k1.s a, output [N-1:0][W-1:0] o);
 for (genvar i=0;i<N;++i) begin assign o[i] = {a.r.rw, a.r.be[i], a.r.data[i]}; end endmodule
module t_k1; 
 wire [10:0] o; wire [43:0] z; m_k1 u(o, 4'd0, 11'd0, z); 
 li_k1 #(4) x[2]();  wire [3:0][12:0] w[2];
 for (genvar g=0; g<2; ++g) begin assign x[g].r = '{rw: 1, mask: 4'hf, be: 16'h1234, data: {4{8'h8}}, tag: 0}; ad_k1 #(4) ua(.a(x[g]), .o(w[g])); end
 initial #1 $display("%h %0d %0d %0d %h | %h %h", o, $bits(u.o), $bits(u.p), $bits(u.q), z, w[0], w[1]);
endmodule
interface li_k2 #(parameter N=1) (); typedef struct packed { logic rw; logic [N-1:0][3:0] be; logic [N-1:0][7:0] data; } r_t; r_t r; modport s(input r); endinterface
module ad_k2 #(parameter N=1) (li_k2.s a);
 logic [2:0] j = 2;
 for (genvar i=0;i<N;++i) begin : g wire [3:0] c = {a.r.be[i]}; wire [7:0] d = a.r.data[i]; wire [7:0] e; assign e = a.r.data[i][7:0]; end
 initial #3 $display("%h %h %h %h | %h %h | %h %h", a.r.be[0], a.r.be[1], a.r.be[2], a.r.data, g[0].c, g[1].c, g[2].d, g[1].e, a.r.be[j]);
endmodule
module t_k2;
 li_k2 #(4) x();  assign x.r = '{rw: 1, be: 16'h1234, data: 32'h05060708};  ad_k2 #(4) ua(.a(x));
endmodule
interface li_k5 #(parameter N=1) (); typedef struct packed { logic rw; logic [N-1:0][3:0] be; logic [N-1:0][7:0] data; logic [1:0] tag; } r_t; r_t r; modport s(input r); endinterface
module ad_k5 #(parameter N=1, W=13) (li_k5.s a, output [N-1:0][W-1:0] o, output [N-1:0][W-1:0] o2);
 for (genvar i=0;i<N;++i) begin assign o[i] = {a.r.rw, a.r.be[i], a.r.data[i]}; assign o2[i] = {1'b1, a.r.be[i], a.r.data[i]}; end 
 initial #5 $display("%h %h %h %h", a.r, a.r.be[1], a.r.data[1], {a.r.be[1], a.r.data[1]}); endmodule
module t_k5; 
 wire [3:0][12:0] w[2], w2[2];  wire [3:0][12:0] v, v2;
 li_k5 #(4) x[2](); li_k5 #(4) y();
 for (genvar g=0; g<2; ++g) begin assign x[g].r = '{rw: 1, be: 16'h1234, data: {4{8'h8}}, tag: 0}; ad_k5 #(4) ua(.a(x[g]), .o(w[g]), .o2(w2[g])); end
 assign y.r=x[0].r; ad_k5 #(4) ub(.a(y), .o(v), .o2(v2));
 initial #5 $display("%h %h %h %h", w[0], w2[1], v, v2);
endmodule
module t; t_k1 i_k1(); t_k2 i_k2(); t_k5 i_k5();
  initial #100 begin $display("IFACERECORDS_OK"); $finish; end
endmodule
