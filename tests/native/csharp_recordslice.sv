// Declaration order defines the first lane even when the low subscript
// is on the left. A narrow element assignment must not corrupt the tag.
typedef struct {
  bit [7:0] tag;
  logic [15:0] data[5:2];
} down_t;
typedef struct {
  bit [7:0] prefix;
  logic [15:0] data[-2:1];
  bit [7:0] tag;
} up_t;
module t;
  down_t a, copy;
  up_t b;
  initial begin
    a.tag=8'hca;
    a.data[5]=16'h1234;
    a.data[4:2]='{2,3,4};
    copy.data[5:3]=a.data[5:3];
    if (copy.data[5]!=16'h1234 || copy.data[4]!=2 || copy.data[3]!=3) $stop;
    if (a.tag!=8'hca || a.data[2]!=4) $stop;
    b.prefix=8'hde;
    b.tag=8'hbc;
    b.data='{5,6,7,8};
    if (b.data[-2]!=5 || b.data[1]!=8) $stop;
    b.data[-1:1]=a.data[4:2];
    if (b.data[-2]!=5 || b.data[-1]!=2 || b.data[0]!=3 || b.data[1]!=4) $stop;
    if (b.prefix!=8'hde || b.tag!=8'hbc || $bits(b.data)!=64 || $bits(b.data[0])!=16) $stop;
    $display("RECORD_SLICE_OK");
    $finish;
  end
endmodule
