// Visit every handle exactly once. Result queues retain object identity.
class Sample;
    int ticks;
    int value;
    function int read();
        ticks++;
        return value;
    endfunction
endclass
module t;
    Sample values[4];
    Sample hits[$];
    Sample one;
    initial begin
        one=new;
        one.value=-3;
        if (!(one.read() inside {1,[-4:-1],9})) $fatal(1,"signed range");
        if (one.read() inside {[-1:3],15}) $fatal(1,"missing range");
        if (one.ticks!=2) $fatal(1,"repeated direct subject");
        for (int i=0;i<4;i++) begin
            values[i]=new;
            values[i].value=i;
        end
        hits=values.find(s) with (s.read() inside {1,3});
        if (hits.size()!=2) $fatal(1,"size");
        if (hits[0]!=values[1] || hits[1]!=values[3]) $fatal(1,"identity");
        for (int i=0;i<4;i++)
            if (values[i].ticks!=1) $fatal(1,"call count");
        hits=hits.find with (item.read() inside {3,5,7});
        if (hits.size()!=1 || hits[0]!=values[3]) $fatal(1,"alias");
        if (values[1].ticks!=2 || values[3].ticks!=2) $fatal(1,"alias count");
        $display("HANDLE_FIND_OK");
        $finish;
    end
endmodule
