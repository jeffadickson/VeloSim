module t; logic signed [6:0] r = -1; logic signed [7:0] s = 1; logic signed [6:0] q = 7'sh78; logic [15:0] m [16]; logic [31:0] x; logic signed [2:0] k = -3; int n; logic clk = 0; logic [79:0] w;
 function automatic logic [15:0] f(logic [15:0] a); return a; endfunction
 initial begin #1; for (int i=0;i<16;i++) m[i] = 16'(i*3);
  if (r + s) $display("if bad"); $display("%0d", (r + s) ? 1 : 0); while (r + s) begin $display("while bad"); break; end
  $display("not %b and %b red %b %b", !(r + s), (r + s) && 1'b1, |(r + s), &(q + 8'sd0));
  $display("rep %h idx %h shift %h", {2{(q + 8'sd0)}}, m[(k + 4'sd4)], 16'h1 << (k + 4'sd4));
  $display("ones %0d %0d", $countones(q + 8'sd0), $clog2(q + 8'sd0));
  x = '0; x[4 +: 16] = q; $display("part %h", x); x = '0; x[n+4 +: 16] = q; $display("part %h", x);
  $display("f %h", f(q)); $display("disp %h %0d", (q + 8'sd0), (q + 8'sd0));
  case (r + s) 0: $display("case ok"); default: $display("case bad"); endcase
  $display("onehot %b", $onehot(q + 8'sd0)); $display("in %b", (r + s) inside {0}); $display("in %b", (r + s) inside {8'd0});
  w = {4{(q + 20'sd0)}}; $display("%h %h", w, {(q + 70'sd0), 2'b0}); x = {16'(q), (q >>> 1)}; $display("%h %b", x, ((k + 4'sd1) == 4'he));
  for (int i = 0; (r + s) != 0; i++) begin $display("for bad"); break; end repeat (r + 8'sd3) $write("R"); $display;
  assert (!(r + s)) else $display("assert bad"); $display("%b", ^(q + 8'sd0)); 
  $finish; end
endmodule
