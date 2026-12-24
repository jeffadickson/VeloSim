// A typed index is bound once in its defining scope. Shadowing the
// identifier at a use site must not shrink either associative domain.
typedef bit [15:0] Word;
typedef int UnitMap[Word];
package storage;
  typedef bit [23:0] Word;
  typedef int PackageMap[Word];
endpackage
module t;
  import storage::PackageMap;
  typedef bit [7:0] Word;
  UnitMap a;
  PackageMap b;
  initial begin
    a[16'h0101] = 1;
    a[16'h0201] = 2;
    b[24'h010101] = 3;
    b[24'h020101] = 4;
    if (a.size() != 2 || b.size() != 2) $fatal(1,"aliased keys");
    if (a[16'h0101] != 1 || a[16'h0201] != 2) $fatal(1,"unit");
    if (b[24'h010101] != 3 || b[24'h020101] != 4) $fatal(1,"package");
    $display("SCOPE_MAP_OK");
    $finish;
  end
endmodule
