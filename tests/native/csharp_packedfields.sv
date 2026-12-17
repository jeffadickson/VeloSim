// Packed positions follow the declared left end. Each lane has its own
// assignment width. A keyed unpacked argument must not duplicate calls.
module t;
  typedef logic [0:2][7:0] triple;
  triple values[2];
  int calls;
  logic [2:0][3:0] desc;
  logic [0:2][3:0] asc;
  logic [3:0] flags;
  function automatic triple make(input logic [7:0] first,second,last);
    calls++;
    make='{2:last,0:first,1:second};
  endfunction
  initial begin
    flags='{0:1,2:1,default:0};
    if (flags!==4'h5) $stop;
    desc='{1:4,default:13};
    asc='{0:2,default:13};
    if (desc!==12'hd4d || asc!==12'h2dd) $stop;
    desc='{3,2,1};
    if (desc!==12'h321) $stop;
    calls=0;
    values='{0:make(1,2,3),1:make(4,5,6)};
    if (calls!=2 || values[0]!==24'h010203 || values[1]!==24'h040506) $stop;
    if (values[0][1]!=2 || values[1][0]!=4 || values[1][2]!=6) $stop;
    $display("PACKED_FIELDS_OK");
    $finish;
  end
endmodule
