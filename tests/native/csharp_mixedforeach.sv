// Unpacked dimensions precede the packed dimensions. An omitted axis
// contributes no iteration and does not renumber the remaining dimensions.
module t;
    bit [2:1][4:3] data[5:6][8:7];
    bit [1:2][6:5] word_value;
    int visits;
    int trace;
    initial begin
        visits = 0;
        foreach (data[,,,]) visits++;
        foreach (data[]) visits++;
        trace = 0;
        foreach (data[i,j,k,m]) begin
            if (i != 5 + (visits / 8)) $fatal(1,"outer");
            if (j != 8 - ((visits / 4) % 2)) $fatal(1,"second");
            if (k != 2 - ((visits / 2) % 2)) $fatal(1,"third");
            if (m != 4 - (visits % 2)) $fatal(1,"last");
            visits++;
        end
        if (visits != 16) $fatal(1,"count");
        foreach (data[,j,,m]) trace = trace*10 + (j-7)*2 + (m-3);
        if (trace != 3210) $fatal(1,"omission");
        trace = 0;
        foreach (word_value[k]) trace = trace*10 + k;
        if (trace != 12) $fatal(1,"prefix");
        $display("MIXED_FOREACH_OK");
        $finish;
    end
endmodule
