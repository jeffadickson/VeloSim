// Fixed rows cross queue boundaries by position, with no shared storage.
// Exercise both the high word and a string longer than a native integer.
module t;
  typedef string words[3:2];
  typedef words messages[$];
  typedef bit [95:0] packet;
  typedef packet pair[2];
  typedef pair packets[$];
  messages q;
  packets data;
  words src;
  string dst[6:7];
  pair wide;
  pair copy;
  int invalid;
  initial begin
    src[3]="first-long-value";
    src[2]="second";
    q.push_back(src);
    src[3]="changed";
    dst=q[0];
    if (dst[6]!="first-long-value" || dst[7]!="second") $stop;
    dst[7]="separate";
    if (q[0][2]!="second" || q[0][3]!="first-long-value") $stop;
    invalid=1;
    q[1][invalid]="invalid";
    if (q.size()!=1) $stop;
    q[1][2]="appended";
    if (q.size()!=2 || q[1][3]!="" || q[1][2]!="appended") $stop;
    if (q[8][2]!="" || q.size()!=2) $stop;
    wide[0]=96'hfedcba98_01020304_56789abc;
    wide[1]=96'hffffffff_00000000_00000000;
    data.push_front(wide);
    wide[0]=0;
    copy=data[0];
    data[0][1]=96'h12345678_ffffffff_12345678;
    if (copy[0]!==96'hfedcba98_01020304_56789abc || copy[1]!==96'hffffffff_00000000_00000000) $stop;
    if (data[0][1]!==96'h12345678_ffffffff_12345678) $stop;
    if ($sformatf("%p",q[0])!="'{\"first-long-value\", \"second\"}") $stop;
    if ($sformatf("%p",data[0])!="'{'hfedcba980102030456789abc, 'h12345678ffffffff12345678}") $stop;
    $display("FIXED_ROWS_OK");
    $finish;
  end
endmodule
