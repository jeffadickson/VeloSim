// The Verilator array-in-pattern extension splices the source in ascending
// numeric index order, even for p[4:2]. Key placement follows the destination.
package pattern_pkg;
  localparam int p[4:2]='{23,24,25};
endpackage
module t;
  localparam int IDX=6;
  localparam int x[1:3]='{-2,3,5};
  localparam byte s[1]='{-4};
  localparam int y[7:3]='{IDX:x[2:3], 3:-9, default:12};
  localparam int z[6]='{x,pattern_pkg::p[3:2],9};
  localparam int w[4]='{pattern_pkg::p, x[1]};
  localparam int k[1:3]='{1:x[3], 3:x[1], default:99};
  localparam int widened[2]='{s[0],12};
  initial begin
    if (widened[0]!=-4) $stop;
    if (y[7]!=12 || y[6]!=3 || y[5]!=5 || y[4]!=12 || y[3]!=-9) $stop;
    if (z[0]!=-2 || z[1]!=3 || z[2]!=5 || z[3]!=25 || z[4]!=24 || z[5]!=9) $stop;
    if (w[0]!=25 || w[1]!=24 || w[2]!=23 || w[3]!=-2) $stop;
    if (k[1]!=5 || k[2]!=99 || k[3]!=-2) $stop;
    $display("ARRAY_PLACEMENT_OK");
    $finish;
  end
endmodule
