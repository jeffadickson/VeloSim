// Alias lookup happens at declaration. Defaults are not stored entries.
module t;
  initial begin
    typedef bit [3:0] nibble_t;
    typedef string dict_t[nibble_t];
    dict_t a;
    string b[string];
    nibble_t k;
    a = '{default:"absent", 4'd3:"first", 4'd7:"last"};
    if (a.size()!=2 || a[4'd2]!="absent" || a.exists(4'd2)) $stop;
    if (a.first(k)!=1) $stop;
    if (k!=3) $stop;
    if (a.next(k)!=1) $stop;
    if (k!=7 || a[k]!="last") $stop;
    b = '{"default":"named", default:"missing"};
    if (b["default"]!="named" || b[""]!="missing" || b.size()!=1) $stop;
    a = '{};
    if (a.size()!=0 || a[4'd2]!="") $stop;
    $display("MAP_ALIAS_OK");
    $finish;
  end
endmodule
