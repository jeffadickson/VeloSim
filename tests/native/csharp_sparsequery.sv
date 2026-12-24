// A row may have several live cells. Read-only queries must not add owners.
typedef struct { int values[int unsigned]; } row_t;
module t;
    row_t rows[int unsigned];
    int unsigned i,j;
    initial begin
        if (rows.size()!=0 || rows.exists(0)) $fatal(1,"initial");
        rows[0].values[0]=0;
        rows[0].values[32'hffffffff]=6;
        rows[32'hffffffff].values[0]=7;
        rows[3].values[4]=8;
        rows[3].values[4]=9;
        i=3;
        j=4;
        if (rows.num()!=3 || rows.size()!=3) $fatal(1,"owners");
        if (!rows.exists(i) || rows.exists(1)) $fatal(1,"owner query");
        if (!rows[0].values.exists(0) || !rows[0].values.exists(32'hffffffff)) $fatal(1,"bounds");
        if (!rows[i].values.exists(j) || rows[i].values.exists(0)) $fatal(1,"cell query");
        if (rows[0].values.num()!=2 || rows[i].values.size()!=1) $fatal(1,"count");
        if (rows[32'hffffffff].values.size()!=1) $fatal(1,"max owner");
        if (rows[1].values.exists(0) || rows[1].values.num()!=0) $fatal(1,"missing");
        if (rows.num()!=3 || rows.exists(1)) $fatal(1,"insertion");
        $display("SPARSE_QUERY_OK");
        $finish;
    end
endmodule
