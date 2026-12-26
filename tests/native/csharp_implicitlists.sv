interface bus; logic [3:0] v = 0; logic [7:0] mem [4]; real r = 0; endinterface
// `always @*` waits for every variable that its statement reads, also where the statement contains a delay: for bits and
// elements with constant indices, for all of the variable with others, for each field, and for reals and strings.
// The counts agree with Icarus Verilog 12 where that can read the block.
module t; logic [7:0] n = 0; logic [7:0] a [4]; logic [3:0][7:0] p = 0; struct packed {logic [3:0] x, y;} s = 0; struct {logic [3:0] x; int y;} us; real r = 0.1; string str = "a"; int i = 0; logic [7:0] d2 [2][3];
 int q[$]; bus b(); int count[20];
 int expected[20] = '{3, 2, 2, 6, 9, 5, 1, 2, 6, 2, 2, 2, 5, 5, 2, 7, 6, 3, 4, 3};
 always @* begin if (n[0]) hit(0); #1; hit(0); end
 always @* begin if (n[3:2] == 1) hit(1); #1; hit(1); end
 always @* begin if (a[1] == 1) hit(2); #1; hit(2); end
 always @* begin if (a[i] == 1) hit(3); #1; hit(3); end
 always @* begin for (int k = 0; k < 4; k++) if (a[k] == 1) hit(4); #1; hit(4); end
 always @* begin if (s.x == 1) hit(5); if (s.y == 1) hit(5); #1; hit(5); end
 always @* begin if (r > 1) hit(6); #1; hit(6); end
 always @* begin if (str == "b") hit(7); #1; hit(7); end
 always @* begin if (p[i][3:0] == 1) hit(8); #1; hit(8); end
 always @* begin if (p[2] == 1) hit(9); #1; hit(9); end
 always @* begin if (b.v[1]) hit(10); #1; hit(10); end
 always @* begin if (b.mem[1] == 1) hit(11); #1; hit(11); end
 always @* begin if (b.mem[i] == 1) hit(12); #1; hit(12); end
 always @* begin if (us.x == 1) hit(13); if (us.y == 1) hit(13); #1; hit(13); end
 always @* begin if (d2[1][2] == 1) hit(14); #1; hit(14); end
 always @* begin if (d2[i][2][0]) hit(15); #1; hit(15); end
 always @* begin if (n[i +: 2] == 1) hit(16); #1; hit(16); end
 always @* begin if (b.r > 0.5) hit(17); #1; hit(17); end
 always @* begin if (|n[4:1]) hit(18); #1; hit(18); end
 always @* begin case (n[1:0]) 1: hit(19); default: ; endcase #1; hit(19); end
 function automatic void hit(input int k); count[k]++; endfunction // What a function reads isn't in the list
 task show; #5; endtask
 initial begin foreach (a[k]) a[k] = 0; foreach (b.mem[k]) b.mem[k] = 0; us.x = 0; us.y = 0; foreach (d2[k, l]) d2[k][l] = 0;
  show;
  foreach (count[k]) count[k] = 0;
  n = 1; show; n = 8'h10; show; n = 8'h04; show; a[1] = 1; show; a[3] = 1; show; i = 1; show; i = 0; a[0] = 1; show;
  s.y = 1; show; s.x = 1; show; r = 0.2; show; str = "b"; show; p[2] = 1; show; p[1] = 5; show; p[0][3:0] = 1; show; b.v = 4'h2; show; b.v = 4'h6; show; b.mem[1] = 1; show; b.mem[0] = 1; show;
  us.y = 1; show; us.x = 1; show; d2[1][2] = 1; show; d2[0][2] = 1; show; d2[0][1] = 1; show; b.r = 0.2; show; b.r = 0.7; show; 
  foreach (count[k]) if (count[k] != expected[k]) $display("%0d: %0d instead of %0d", k, count[k], expected[k]);
  $display("IMPLICITLISTS_OK");
  $finish; end
endmodule
