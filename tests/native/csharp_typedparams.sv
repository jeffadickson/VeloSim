// The long strings have a common low 64 bits. Comparing packed suffixes
// alone cannot establish equality. Struct fields also cross a word boundary.
typedef struct packed { longint code; longint value; longint tag; } row_t;
module inspect #(parameter string labels[2]='{"none","unset"},
                 parameter row_t rows[2]='{'{1,2,3},'{4,5,6}},
                 parameter bit [255:0] wide[2]='{0,1})();
  int i;
  initial begin
    i=0;
    if (labels[i]!="blue-98765432" || labels[i]=="red-98765432") $stop;
    // Lexical order differs from packed integer order for unequal lengths.
    if (labels[i]>="red-98765432") $stop;
    if (rows[i].tag!=203 || rows[i].value!=202 || rows[i].code!=201) $stop;
    if (wide[i]!==256'h1000000000000000000000000000000000000000000000000000000000000011) $stop;
    i=1;
    if (labels[i]!="red-98765432") $stop;
    if (rows[i].tag!=303 || rows[i].code!=301) $stop;
    if (wide[i]!==256'h22) $stop;
    i=2;
    if (labels[i]!="") $stop;
    $display("TYPED_PARAMS_OK");
    $finish;
  end
endmodule
module t;
  localparam string text[2]='{"blue-98765432","red-98765432"};
  localparam row_t info[2]='{'{code:201,value:202,tag:203},'{code:301,value:302,tag:303}};
  localparam bit [255:0] bits[2]='{256'h1000000000000000000000000000000000000000000000000000000000000011,256'h22};
  inspect #(.labels(text), .rows(info), .wide(bits)) inst();
endmodule
