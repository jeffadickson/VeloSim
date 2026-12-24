// Values behind graph shapes that only the packed C# front end produces.
package csr_pkg; typedef struct packed {logic [7:0] msk; logic [7:0] val;} r_t; localparam r_t REG_RST='{msk:8'hA5,val:8'h3C}; endpackage
interface inner_if; int v; endinterface
interface outer_if; inner_if a(); int w; endinterface
class C; int k; function new(); k=9; endfunction endclass
interface ci; C m; endinterface
class D; typedef int q_t[$]; static function q_t get_q(); int local_q[$] = '{4,5,6}; return local_q; endfunction endclass
module memory(); reg [71:0] mem[4]; logic [3:0][7:0] pmem[4]; endmodule
module t;
  // Array initial values in generate scopes, and constant pattern forms.
  localparam int P=7;
  for (genvar i=0;i<2;i++) begin : g
    int c[2]='{i+1,i+P}; int q[$]='{5,6}; real r[2]='{1.5,2.5}; string s[2]='{"a","b"};
  end
  int k[1:0][2]='{'{default:1},'{2,3}}; int rep[4]='{2{5,6}};
  import "DPI-C" function int frontfix_sum(input int d[]);
  int errs=0; int da[3];
  `define CK(n,a,b) if ((a)!==(b)) begin errs++; $display("BAD %s got %0h exp %0h", n, a, b); end
  logic [7:0] x8; logic [15:0] x16; logic [3:0][3:0] sw;
  typedef struct packed signed {logic signed [3:0][3:0] lv;} s_t;
  typedef logic signed [3:0] nib_t; typedef nib_t [1:0] pair_t; typedef struct packed { pair_t p; } ps_t;
  ps_t ps; int si; int idx;
  union { real r; int i; } u;
  int aa[string];
  localparam string TN=$typename(aa);
  parameter int Q[$]='{1,2}; parameter int A[int]='{1:10,2:20};
  typedef struct {int f,s;} us_t; parameter us_t S='{f:10,s:20};
  parameter string QS=$sformatf(">%p<",Q); parameter string AS=$sformatf(">%p<",A); parameter string SS=$sformatf(">%p<",S);
  localparam [7:0] P1 = 122.6;
  typedef int md_t[2][2]; function md_t f(); md_t data; data[0]='{1,2}; data[1]='{3,4}; return data; endfunction
  md_t md; int q[$];
  outer_if o(); virtual outer_if vo;
  ci i(); memory i_memory();
  initial begin
    x8 = {<<{8'b1100_1010}}; `CK("s1",x8,8'b0101_0011)
    x8 = {<<4{8'hA5}}; `CK("s4",x8,8'h5A)
    x16 = {<<8{16'h1234}}; `CK("s8",x16,16'h3412)
    `CK("pkgstruct",csr_pkg::REG_RST.msk,8'hA5)
    idx=1; ps.p=8'hF3; si=ps.p[1]; `CK("sgn",si,-1) si=ps.p[idx]; `CK("sgnidx",si,-1) si=ps.p[0]; `CK("pos",si,3)
    u.r=2.5; if (u.r!=2.5) begin errs++; $display("BAD union"); end
    if (TN!="int$[string]" || QS!=">'{1, 2}<" || AS!=">'{1:10, 2:20}<" || SS!=">'{f:10, s:20}<") begin
      errs++; $display("BAD text %s %s %s %s", TN,QS,AS,SS);
    end
    da[0]=10; da[1]=20; da[2]=30; `CK("dpi",frontfix_sum(da),60)
    `CK("P1",P1,8'd123)
    md=f(); `CK("md",md[0][1],2) `CK("md2",md[1][0],3)
    q=D::get_q(); `CK("qs",q.size(),3) `CK("q2",q[2],6)
    vo=o; o.a.v=77; `CK("vif",vo.a.v,77) vo.a.v=78; `CK("vif2",o.a.v,78)
    i.m=new; `CK("new",i.m.k,9)
    i_memory.mem[0]=72'h55; i_memory.pmem[0]=32'h0000_7E00; #1 `CK("mem",i_memory.mem[0][7:0],8'h55) `CK("pmem",i_memory.pmem[0][1][3:0],4'hE)
    `CK("gc",g[1].c[0],2) `CK("gc1",g[1].c[1],8) `CK("gq",g[0].q[1],6)
    if (g[0].r[1]!=2.5 || g[1].s[1]!="b") begin errs++; $display("BAD gen real or string"); end
    `CK("k1",k[1][0],1) `CK("k0",k[0][1],3) `CK("rep",rep[3],6)
    if (errs==0) $display("FRONTFIX_OK"); $finish;
  end
endmodule
