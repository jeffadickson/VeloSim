// Locator methods return an empty or single-element queue. A string
// index must not become the result type or participate in ordering.
module t;
  int unsigned fixed_values[2]='{19,10};
  int unsigned pending[$]='{12,5,8};
  int unsigned data[]='{7,4};
  int unsigned records[string]='{"first":40,"last":3};
  int unsigned empty[int];
  int signed negatives[int]='{1:-4,7:9};
  byte unsigned singleton[$]='{8'had};
  int signed result[$];
  string text;
  initial begin
    if (pending.size()!=3 || pending[1]!=5 || data.size()!=2 || singleton.size()!=1) $stop;
    text=$typename(records.min);
    if (text!="int$[$]") $stop;
    text=$typename(singleton.max());
    if (text!="byte$[$]") $stop;
    text=$sformatf("%p",fixed_values.min);
    if (text!="'{'ha}") $stop;
    text=$sformatf("%p",pending.max());
    if (text!="'{'hc}") $stop;
    text=$sformatf("%p",data.min);
    if (text!="'{'h4}") $stop;
    text=$sformatf("%p",records.min());
    if (text!="'{'h3}") $stop;
    text=$sformatf("%p",records.max);
    if (text!="'{'h28}") $stop;
    text=$sformatf("%p",empty.min);
    if (text!="'{}") $stop;
    result=negatives.min;
    if (result.size()!=1 || result[0]!=-4) $stop;
    result=empty.max();
    if (result.size()!=0 || empty.size()!=0) $stop;
    pending=pending.min();
    if (pending.size()!=1 || pending[0]!=5) $stop;
    $display("LOCATOR_RESULTS_OK");
    $finish;
  end
endmodule
