module t; int m = -5; int dy[]; int q[$]; int as[string]; string s = "ab"; int fx[3]; typedef enum int {A=1,B=2} e_t; e_t e = A; bit [3:0] a = 5; event ev; mailbox #(int) mb = new; 
 class C; rand int x; function int size(); return 2; endfunction endclass C c = new; int k; 
 initial begin dy = new[2]; q.push_back(1); as["x"] = 1; #1
 $display("dy %0d q %0d as.num %0d as.size %0d exists %0d", dy.size() > m, q.size() > m, as.num() > m, as.size() > m, as.exists("x") > m);
 $display("s.len %0d getc %0d cmp %0d atoi %0d e.num %0d", s.len() > m, s.getc(0) > m, s.compare("ab") > m, s.atoi() > m, e.num() > m);
 $display("size %0d bits %0d countones %0d clog2 %0d countbits %0d dims %0d", $size(fx) > m, $bits(a) > m, $countones(a) > m, $clog2(a) > m, $countbits(a,'1) > m, $dimensions(fx) > m);
 $display("mb %0d c %0d tpa %0d vpa %0d", mb.num() > m, c.size() > m, $test$plusargs("zz") > m, $value$plusargs("zz=%d", k) > m);
 $display("sub %0d %0d %0d", dy.size() - 3 < 0, as.num() - 3 < 0, q.size() - 3 < 0);
 $display("sum %0d min %0d", fx.sum() > m, q.sum() > m);
 $display("time %0d urandom %0d rtb %0d", $stime > m, $urandom > m, $shortrealtobits(-1.0) > 0);
 $display("cast %0d rand %0d", $cast(e, 2) > m, c.randomize() > m);
 $finish; end
endmodule
