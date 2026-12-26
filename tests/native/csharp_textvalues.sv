// Texts: bytes above 127, single characters, formats of real numbers and values read back.
module t_txa; string s, u; logic in1 = 1; logic signed [0:0] is = -1; int k; logic [15:0] m18; real m19 = 0.5, m21 = 0.5; logic signed [3:0] m20 = 7;
initial #0 begin
 $swriteo(s, $sformatf("%0d", 2'(1)), $sformatf("%s", 24'h61_41_30)); $display("1[%s]", s);
 $swriteh(s, "ab", 12, "cd"); $display("2[%s]", s);
 s = $sformatf("%s", 24'h61_41_30 + {2'(32'sha9e1ffbe), 8'(3'($onehot0(in1))), 8'(3'((1'sh1 == 14'sh3fff)))}); $display("3[%s]", s);
 s = $sformatf("%s", 24'h61_41_30 + {2'b10, 8'd1, 8'd0}); $display("4[%s]", s); s.putc(3'(1), 8'd44); $display("4[%s] %h %h", s, s.getc(3'(1)), s.getc(3'(7)));
 s = $sformatf("%h,%0.3f:", 8'h2d, 2.5e-3); $display("5[%s]", s); s = s.substr(0, 1); k = $sscanf(s, "%2h,%g:%d - %f,", m18, m19, m20, m21); $display("6 %0d %h %.3f %0d %.3f", k, m18, m19, m20, m21);
 $display("7 %b %0d", 1'sh1 == 14'sh3fff, $onehot0(is));
 $display("8 %0.3f %0.3f %0.3f %.3f", 0.0025, 2.5e-3, 0.0035, 2.5e-3);
end endmodule
module t_txd; string s = "a\377z", q[$] = '{"b", "a", "b"}; int x; initial #20 begin $display("[%d] [%d]", s.getc(0), s[0]); x = s.getc(1); $display("%0d", x); x = s[1]; $display("%0d %b %b", x, s[1] < 0, s.getc(1) < 0); foreach (s[i]) $write("%0d ", s[i]); $display; end endmodule
module t_txe; string s = "é\351\xe9\x41|"; logic [23:0] v = "\377\200A"; localparam string P = "\x80b"; localparam logic [15:0] Q = "\xffz"; initial #40 begin foreach (s[i]) $write("%h ", s[i]); $display("%h %h %0d %h", v, Q, P.len(), P[0]); if (s == {"é", 8'he9, 8'he9, "A|"}) $display("eq"); $display("%s", 16'hc3a9); $display("\303\251"); end endmodule
module t_txf; logic [7:0] a; logic [99:0] w; real r; string s; time t0; initial #60 begin a = 5; w = 77; r = 2.5; s = "ab"; t0 = 9;
$display("[%-10.3f][%-10d][%-10h][%-10s][%-10b][%-6c][%-8o][%-12e][%-12g][%-9t]", r, a, a, s, a, "x", a, r, r, t0);
$display("[%10.3f][%10d][%10h][%10s][%10b][%6c][%8o][%14e][%12g][%9t]", r, a, a, s, a, "x", a, r, r, t0);
$display("[%-3d]", a); $display("[%-30h]", w); $display("[%-30d]", w); $display("[%-0d]", a);
$display("[%020o]", a); $display("[%06h]", a); $display("[%06d]", a); $display("[%08.3f]", r); $display("[%-8s][%020o]", s, a); $display("[%-8s][%6d]", s, a); $display("[%.2f][%6.0f][%-6.0f]", r, r, r); $display("[%10s][%-10s]", 24'h414243, 24'h414243); $display("[%2s][%-2s]", s, "abcd"); end endmodule
module t_txg; string f = "%-8.1f|%08.2f|%-10g|%8.1e|"; localparam string P = "xyz"; localparam logic [7:0] Q = P[1]; initial #80 begin $display("%s", $sformatf(f, 2.5, -2.5, 0.5, 100.0)); f = "[%-9.2f]"; $display("%s", $sformatf(f, 1.0/3)); $display("%h %s %0d", Q, {P[2], P[0]}, P[0] + 200); end endmodule
module t; t_txa txa(); t_txd txd(); t_txe txe(); t_txf txf(); t_txg txg(); initial #100 $finish; endmodule
