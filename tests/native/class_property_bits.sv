package dims; parameter OFFSET=3; endpackage
class Base;
  int data;
  bit [0:12] tag;
endclass
class Child extends Base;
  logic [70:0] payload;
endclass
module Sink #(parameter P); endmodule
module t;
  Child c;
  Sink #(.P(dims::OFFSET+$bits(c.data))) a();
  Sink #(.P($bits(c.tag))) b();
  Sink #(.P($bits(c.payload))) d();
  initial begin
    $display("widths %0d %0d %0d",a.P,b.P,d.P);
    if (a.P!=35 || b.P!=13 || d.P!=71) $stop;
    $finish;
  end
endmodule
