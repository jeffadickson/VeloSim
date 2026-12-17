// The requested row need not be the active outer foreach cursor.
// Seek its first stored low word and never borrow the next owner's data.
typedef struct { int values[int unsigned]; } row_t;
module t;
    row_t rows[int unsigned];
    int unsigned owner;
    int count, trace;
    initial begin
        foreach (rows[0].values[j]) count++;
        rows[0].values[0]=1;
        rows[0].values[32'hffffffff]=2;
        rows[2].values[3]=3;
        rows[2].values[4]=4;
        rows[32'hffffffff].values[32'hffffffff]=5;
        foreach (rows[1].values[j]) count++;
        if (count!=0) $fatal(1,"missing row");
        foreach (rows[0].values[j]) trace=trace*10+rows[0].values[j];
        owner=2;
        foreach (rows[owner].values[j]) begin
            owner=0;
            trace=trace*10+rows[2].values[j];
        end
        foreach (rows[32'hffffffff].values[j])
            trace=trace*10+rows[32'hffffffff].values[j];
        if (trace!=12345) $fatal(1,"order %0d",trace);
        if (rows[3].values[1]!=0 || rows[0].values[7]!=0) $fatal(1,"default");
        foreach (rows[i]) begin
            count++;
            foreach (rows[i].values[j]) count++;
        end
        if (count!=8) $fatal(1,"read inserted a row %0d",count);
        $display("SPARSE_SEEK_OK");
        $finish;
    end
endmodule
