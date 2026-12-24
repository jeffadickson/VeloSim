// Sparse keys must survive duplicate elimination and projected selection.
// The reduction function counts invocations to catch repeated evaluation.
module t;
  typedef struct {int x,y;} point;
  int calls;
  function automatic int metric(point p);
    calls=calls+1;
    return p.x*p.x+p.y*p.y;
  endfunction
  initial begin
    point data[int];
    automatic point loose[*]='{"a":point'{1,2},"b":point'{2,4},"c":point'{1,4}};
    int keys[$];
    point picks[$];
    int total;
    bit found;
    data[7]=point'{1,2};
    data[13]=point'{2,4};
    data[21]=point'{1,2};
    keys=data.unique_index();
    keys.sort();
    if (keys.size()!=2 || keys[0]!=7 || keys[1]!=13 || data.num()!=3) $stop;
    keys=data.find_last_index with (item.x==1);
    if (keys.size()!=1 || keys[0]!=21) $stop;
    picks=data.max(p) with (p.x+p.y);
    if (picks.size()!=1 || picks[0].y!=4) $stop;
    total=loose.sum with (metric(item));
    if (total!=42 || calls!=3) $stop;
    found=loose.sum with (metric(item) inside {5,17,20});
    if (!found || calls!=6) $stop;
    $display("RECORD_MAP_OK");
    $finish;
  end
endmodule
