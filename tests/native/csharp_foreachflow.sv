// A single foreach owns all its index positions. A nested explicit
// loop still owns its own break and continue.
module t;
    int rows[4:2][2][1:0];
    int visits;
    int skipped;
    int inner;
    string src;
    string dst;
    initial begin
        repeat (2) begin
            visits = 0;
            inner = 0;
            skipped = 0;
            foreach (rows[i,j,k]) begin
                repeat (3) begin
                    inner++;
                    break;
                end
                visits++;
                if (i==3 && j==0 && k==0) break;
                if (k==1) continue;
                skipped++;
            end
            if (visits!=6 || inner!=6 || skipped!=2) $fatal(1,"escape");
        end
        src="abc";
        dst="xyz";
        visits=0;
        foreach (src[i]) begin
            dst[i]=src[i];
            visits++;
        end
        if (visits!=3 || dst!="abc") $fatal(1,"string");
        src="";
        foreach (src[j]) visits++;
        if (visits!=3) $fatal(1,"empty");
        $display("FOREACH_FLOW_OK");
        $finish;
    end
endmodule
