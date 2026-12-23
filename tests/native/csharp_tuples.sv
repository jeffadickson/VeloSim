// Common prefixes and empty components must preserve lexicographic order.
class Catalog;
  rand int table3[string][string][string];
  rand int table2[string][string];
  function new();
    table3["a"]["bc"][""]=3;
    table3["ab"]["c"][""]=4;
    table3["a"]["b"]["c"]=2;
    table3[""]["abc"][""]=1;
    table2["0:1"]["2"]=6;
    table2["0"]["1:2"]=5;
  endfunction
  function void verify();
    int n;
    n=0;
    foreach (table3[a,b,c]) begin
      n++;
      if (table3[a][b][c]!=n) $stop;
    end
    if (n!=4) $stop;
    foreach (table2[a,b]) begin
      n++;
      if (table2[a][b]!=n) $stop;
    end
    if (n!=6) $stop;
  endfunction
  int changed;
  function void count();
    int n;
    n=0;
    foreach (table3[a,b,c]) begin
      n++;
      if (table3[a][b][c]!=n) changed |= 1 << n;
    end
    if (n!=4) $stop;
    foreach (table2[a,b]) begin
      n++;
      if (table2[a][b]!=n) changed |= 1 << n;
    end
    if (n!=6) $stop;
  endfunction
endclass
module t;
  Catalog x;
  initial begin
    x=new();
    x.verify();
    x.srandom(372001);
    repeat (16) begin
      if (!x.randomize()) $stop;
      x.count();
    end
    if (x.changed!=126) $stop;
    $display("TUPLES_OK");
    $finish;
  end
endmodule
