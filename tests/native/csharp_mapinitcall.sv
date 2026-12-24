// Returning maps must transfer all entries by value exactly once per declaration.
module t;
    typedef string names[int];
    typedef string generic[*];
    int calls;
    function automatic names produce();
        names result;
        calls++;
        result[-calls]="name";
        return result;
    endfunction
    function automatic generic make_any();
        generic result;
        result[7]="other";
        return result;
    endfunction
    function automatic void check();
        for (int i=1;i<=3;i++) begin
            names m=produce();
            generic w=make_any();
            if (calls!=i || m.size()!=1 || m[-i]!="name") $fatal(1,"index");
            if (w.size()!=1 || w[7]!="other") $fatal(1,"wildcard");
            m[42]="stale";
            w[12]="stale";
        end
    endfunction
    initial begin
        check();
        $display("MAP_INIT_CALL_OK");
        $finish;
    end
endmodule
