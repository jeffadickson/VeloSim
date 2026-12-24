// Retain the entire packed word even when selecting across bit 64.
module t;
    typedef struct packed {int x,y;} Pair;
    typedef struct packed {Pair p; int z;} Entry;
    Entry q[$], result[$];
    initial begin
        q.push_back(Entry'{Pair'{1,2},3});
        q.push_back(Entry'{Pair'{2,3},5});
        q.push_back(Entry'{Pair'{1,4},5});
        result=q.find_first with (item.z==5);
        if (result.size()!=1 || result[0].p.y!=3 || result[0].p.x!=2) $fatal(1,"low");
        result=q.find_first with (item.p.x==1);
        if (result.size()!=1 || result[0].p.y!=2 || result[0].z!=3) $fatal(1,"high");
        q=q.find_last(r) with (r.p.x==1);
        if (q.size()!=1 || q[0].p.y!=4 || q[0].p.x!=1) $fatal(1,"alias");
        $display("RECORD_FIND_OK");
        $finish;
    end
endmodule
