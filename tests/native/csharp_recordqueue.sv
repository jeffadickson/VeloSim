// Same class, distinct receiver storage and identical field types.
// The two long values collide if truncated to their low eight bytes.
typedef struct {string city; string path; string note;} route;
class Ledger;
  route entries[$];
  virtual function void record(route item);
    entries.push_back(item);
  endfunction
endclass
module t;
  Ledger a,b;
  string extra;
  initial begin
    a=new;
    b=new;
    extra="one-12345678";
    a.record('{"north",extra,""});
    extra="two-12345678";
    b.record('{"west",extra,"second"});
    a.entries.push_front('{"east","short","first"});
    if (a.entries.size()!=2 || b.entries.size()!=1) $stop;
    if (a.entries[1].city!="north" || a.entries[1].path!="one-12345678") $stop;
    if (a.entries[1].note!="" || b.entries[0].path!="two-12345678") $stop;
    if (b.entries[0].note!="second" || a.entries[0].note!="first") $stop;
    if (a.entries[0].city!="east" || b.entries[0].city!="west") $stop;
    if (a.entries[10].path!="" || a.entries.size()!=2) $stop;
    if ($sformatf("%p",b)!="'{entries:'{'{city:\"west\", path:\"two-12345678\", note:\"second\"}}}") $stop;
    $display("RECORD_QUEUE_OK");
    $finish;
  end
endmodule
