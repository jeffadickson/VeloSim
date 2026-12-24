// The cast is inside the fold. Bare nested sums retain the leaf width.
module t;
    initial begin
        automatic byte q[$]={-1,127,127};
        automatic bit ones[11];
        automatic logic [7:0] grid[2][3];
        automatic int v;
        grid='{'{200,33,22},'{5,7,8}};
        v=grid.sum with (item.sum with (item));
        if (v!=19) $fatal(1,"nested sum %0d",v);
        v=grid.xor with (item.xor with (item));
        if (v!=(200^33^22^5^7^8)) $fatal(1,"nested xor");
        v=q.sum with (int'(item));
        if (v!=253) $fatal(1,"signed cast %0d",v);
        q.find(k) with (k==127);
        if (q.size()!=3 || q[0]!=-1) $fatal(1,"discarded result");
        for (int i=0;i<11;i++) ones[i]=1;
        v=ones.sum with (int'(item));
        if (v!=11) $fatal(1,"bit cast %0d",v);
        $display("PROJECT_FOLD_OK");
        $finish;
    end
endmodule
