// Dynamic arrays and queues inside arrays that are structure members, and their elements as output arguments.
module t;
  class I; int x; function new(int a); x=a; endfunction endclass
  typedef struct { I arr[2][][$]; int d[][]; string q[$][$]; string s[2][$]; int f[]; } r_t; r_t r, w; int k, a[1:0], z[$];
  function int bump(ref int x); x++; return x; endfunction
  int m[][], b;
  function int take(ref int x); take = x; x = 5; endfunction
  function automatic int give(output int x); x = 9; return 1; endfunction
  class C; int m[][]; function int take(ref int x); take = x; x = 2; endfunction endclass
  C c;
  initial begin
    r.arr[1] = new[3]; r.arr[1][2][0]=new(10); $display("%0d %0d", r.arr[1].size(), r.arr[1][2].size()); r.arr[1][2].push_back(new(4)); $display("%0d %0d", r.arr[1][2][0].x, r.arr[1][2][1].x);
    k=2; r.arr[1][k][0].x=7; $display("%0d %b", r.arr[1][2][0].x, r.arr[0].size()==0); $display("%0d", bump(r.arr[1][2][0].x)); $display("%0d",r.arr[1][2][0].x);
    r.d=new[2]; r.d[1]=new[3]; r.d[1][2]=5; r.d[1][7]=1; $display("%0d %0d", r.d[1][2], r.d[9][9]); r.s[1].push_back("a"); r.s[1]={r.s[1],"b"}; $display("%p", r.s[1]);
    a[1]=1; a[0]=2; r.f=a; r.f=new[3](r.f); $display("%p", r.f); r.f='{r.f[1], r.f[0]}; z=r.f; $display("%p %p", r.f, z); r.d='{'{1,2},'{3}}; $display("%p", r); w=r; w.d[0][0]=9; $display("%0d %0d", r.d[0][0], w.d[0][0]); 
    m = new[2]; m[0] = new[4]; m[0][1] = 10; b = take(m[0][1]); $display("%0d %0d", b, m[0][1]); void'(give(m[0][2])); $display("%0d", m[0][2]);
    c = new; b = c.take(m[0][1]); $display("%0d %0d", b, m[0][1]);
    c.m = new[2]; c.m[1] = new[2]; c.m[1][1] = 3; b = take(c.m[1][1]); $display("%0d %0d", b, c.m[1][1]); void'(give(c.m[1][0])); $display("%0d", c.m[1][0]);
    void'(give(m[0][9]));
    $display("RECORDROWS_OK"); $finish; end
endmodule
