// bind with a list of instances (IEEE 1800-2023 23.11) reaches only those, named from the top or from the module around it.
module bind_leaf;
endmodule
module bind_monitor #(int ID = 0);
  initial bindlist.seen.push_back($sformatf("%0d %m", ID));
endmodule
module bind_middle;
  bind_leaf a();
  bind_leaf b();
  if (1) begin : g
    bind_leaf q();
  end
  bind bind_leaf : a bind_monitor #(3) m3();
  bind bind_leaf : g.q bind_monitor #(4) m4();
endmodule
module bindlist;
  string seen[$];
  bind_leaf a();
  bind_leaf b();
  bind_leaf c();
  bind_middle x();
  bind_middle y();
  initial begin
    #1 seen.sort();
    foreach (seen[i]) $write("%s|", seen[i]);
    $finish;
  end
endmodule
bind bind_leaf : bindlist.a, bindlist.c bind_monitor #(1) m1();
bind bindlist.b bind_monitor #(2) m2();
