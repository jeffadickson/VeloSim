// Storage and driver cases the backend once emitted wrongly for valid designs.
interface cb_if(input logic clk);
  logic [7:0] d; struct packed {logic [3:0] a,b;} s;
  clocking cb @(posedge clk); inout d; input s; endclocking
  modport mon(clocking cb); modport drive(output d);
endinterface
class ctx; virtual cb_if v; endclass
class user;
  virtual cb_if.mon m; virtual cb_if.drive o; chandle h; int hits;
  function void connect(ctx c); m=c.v.mon; o=c.v.drive; endfunction
endclass
class forker;
  int id;
  function new(int i); id=i; endfunction
  // The child outlives the call, so it must own what it reads.
  function void go(user u, int n, string s); int k; k=n*2; fork begin #3; u.hits += k+id; if (s!="ab") u.hits=-1; end join_none endfunction
endclass
module zdrv(output wire o, inout wire io); assign o=1'bz; assign io=1'b1; endmodule
module zpart(inout tri [3:0] b); assign b[1:0]=2'b01; endmodule
module zopen(inout wire q); endmodule
module t;
  int errs=0;
  `define CK(n,c) if (!(c)) begin errs++; $display("BAD %s", n); end
  logic clk=0; always #5 clk=~clk;
  cb_if i(clk); ctx c; user u; forker f1, f2;
  chandle a, b;
  function automatic chandle same(chandle x); return x; endfunction
  int g; function automatic void later(int d); fork begin #d; g+=d; end join_none endfunction
  // Undriven nets hold z; any driver, even of one bit, ends that.
  tri n1; wire [7:0] n8; wire open_pin; wire [3:0] part, full; tri [3:0] thru; wire zo, zio, gate; wire [2:0] cat;
  assign part[2]=1'b1; assign full=4'h5; assign {cat[0]}=1'b1; bufif1 (gate,1'b1,1'b1);
  zdrv zd(.o(zo),.io(zio)); zpart zp(.b(thru)); zopen zq(.q(open_pin));
  // Sequences of different lengths can never end together.
  cover property (@(posedge clk) (1'b1 ##1 1'b1) intersect (1'b1 ##2 1'b1)) errs++;
  initial begin
    c=new; u=new; f1=new(1); f2=new(2); c.v=i; u.connect(c);
    `CK("null",a==null && u.h==null) b=a; a=same(b); u.h=a; `CK("handle",u.h==b && !u.h)
    f1.go(u,5,"ab"); f2.go(u,7,"ab"); later(2); later(4);
    i.s=8'h3c; u.o.d=8'h5a; @(posedge clk); @(posedge clk); #1
    `CK("sample",u.m.cb.d===8'h5a) `CK("member",c.v.cb.s.b===4'hc)
    u.o.d=8'h11; `CK("held",u.m.cb.d===8'h5a) c.v.cb.d<=8'h77; @(posedge clk); #1 `CK("store",i.d===8'h77)
    `CK("fork",u.hits==27) `CK("forkfn",g==6)
    `CK("z",n1===1'bz && n8==='z && open_pin===1'bz) `CK("nz",n8!==8'h0z)
    `CK("driven",part!=='z && full!=='z && thru!=='z && zio!==1'bz && gate!==1'bz && cat!=='z)
    if (errs==0) $display("BACKFIX_OK"); $finish;
  end
endmodule
