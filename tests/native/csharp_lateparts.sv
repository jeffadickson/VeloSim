// Arrays inside records, and streamed parts, of an instance that comes later in the source.
typedef struct packed {logic [3:0][7:0] m; logic [31:0] n;} in_t;
typedef struct packed {in_t [1:0] a; logic [7:0][7:0] m;} rec_t;
module data;
  rec_t s = {in_t'(64'h0123456789abcdef), in_t'(64'h1122334455667788), 64'h266e83a00a3ac8a0}; rec_t k [3];
  logic [7:0] c = 8'h12; logic [7:0] u [2]; logic [3:0][2:0][4:0] p = 60'h123456789abcdef;
  initial begin foreach (k[i]) k[i] = s; u[0] = 1; u[1] = 2; end
endmodule
module user(input int i);
  data d();
  logic [7:0] x; wire [7:0] w = {<<4{d.c}};
  initial begin
    #1;
    $display("%h %h %h %h", top.user.d.s.m[i], top.user.d.s.a[i[0]].m[i], top.user.d.s.a[i[0]].m[i][i[2:0]], top.user.d.s.a[1]);
    $display("%h %h %h %h", top.user.d.k[i-1].m[i], top.user.d.k[2].a[i[0]].m[i], top.user.d.k[i-1].m[i[1:0]][i[1:0] +: 3], $root.top.user.d.s.m[i[1:0]][5:2]);
    top.user.d.s.m[i] = 8'hff; top.user.d.k[1].a[i[0]].m[i] = 8'h77; #1 $display("%h %h", d.s, d.k[1]);
    $display("%h %h %h", 8'({<<4{d.c}}), 8'({<<4{user.d.c}}), 16'({<<4{top.user.d.s.a[1].m[2:1]}}));
    $display("%h %h %h", 8'({<<4{top.user.d.s.m[4]}}), 8'({<<4{d.c[5:2]}}), 16'({<<4{d.u[1], x}}));
    {<<4{x}} = top.user.d.c; $display("%h %h", x, w);
    $display("%h %h %h", 40'({<<{d.p[i-2][1][i-2 +: 3]}}), 40'({<<{d.p[1][i-2 +: 2]}}), 40'({<<{d.p[i-2 +: 2]}}));
    $finish;
  end
endmodule
module top; user user(.i(3)); endmodule
