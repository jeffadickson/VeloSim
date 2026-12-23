// Constant functions use declaration order and one jump target across axes.
module t;
    bit [2:1] rows[3:2][1:2];
    function automatic int fold();
        int k;
        k=9;
        fold=0;
        foreach (rows[i,,k]) begin
            if (i==2 && k==1) break;
            if (k==1) continue;
            fold=fold*100+10*i+k;
        end
        fold=fold+k;
    endfunction
    function automatic int local_sum();
        int a[-2:0][5:4];
        local_sum=0;
        foreach(a[i,j]) begin
            local_sum+=i+j;
            if (i==-1 && j==5) return local_sum;
        end
    endfunction
    localparam int A=fold();
    localparam int B=local_sum();
    initial begin
        if (A!=3231 || B!=9) $fatal(1,"constant foreach %d %d",A,B);
        $display("FOREACH_CONST_OK");
        $finish;
    end
endmodule
