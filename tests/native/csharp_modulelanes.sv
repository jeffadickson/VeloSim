// A packed bus, a broadcast operand and a twisted unpacked bus all
// associate by declaration order. Exercise writes as well as child reads.
module Lane(input bit [1:0] a, input bit invert, output wire [1:0] y);
  assign y = a ^ {2{invert}};
endmodule
module t;
  bit [9:4] src;
  bit invert;
  wire [3:8] dst;
  bit [1:0] data [4:2];
  wire [1:0] copy [1:3];
  Lane quad[0:2](.a(src), .invert, .y(dst));
  Lane words[7:5](data, invert, copy);
  initial begin
    src=6'b10_00_01;
    data[4]=2; data[3]=3; data[2]=1;
    #1;
    if (dst !== 6'b10_00_01 || quad[2].y !== 1) $stop;
    if (copy[1] !== 2 || copy[2] !== 3 || copy[3] !== 1) $stop;
    invert=1;
    #1;
    if (dst !== 6'b01_11_10 || quad[0].y !== 1) $stop;
    if (words[5].a !== 1 || copy[1] !== 1 || copy[2] !== 0 || copy[3] !== 2) $stop;
    $display("MODULELANES_OK");
    $finish;
  end
endmodule
