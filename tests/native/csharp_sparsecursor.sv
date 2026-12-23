// Ordered navigation has distinct owner and member domains. A failed
// search must leave the caller's cursor unchanged, even at the boundaries.
typedef struct { int values[int unsigned]; } row_t;
module t;
    row_t rows[int unsigned];
    int unsigned i,j;
    initial begin
        i=19;
        if (rows.first(i) || rows.last(i) || i!=19) $fatal(1,"empty");
        rows[0].values[0]=2;
        rows[0].values[32'hffffffff]=3;
        rows[5].values[9]=4;
        rows[5].values[7]=5;
        rows[32'hffffffff].values[0]=6;
        if (rows.first(i)!=1 || i!=0) $fatal(1,"first");
        if (rows.prev(i) || i!=0) $fatal(1,"before");
        if (rows.next(i)!=1 || i!=5) $fatal(1,"skip cells");
        if (rows[i].values.first(j)!=1 || j!=7) $fatal(1,"cell first");
        if (rows[i].values.prev(j) || j!=7) $fatal(1,"earlier row");
        if (rows[i].values.last(j)!=1 || j!=9) $fatal(1,"cell last");
        if (rows[i].values.next(j) || j!=9) $fatal(1,"later row");
        j=8;
        if (rows[i].values.prev(j)!=1 || j!=7) $fatal(1,"absent predecessor");
        if (rows[i].values.next(j)!=1 || j!=9) $fatal(1,"successor");
        if (rows.last(i)!=1 || i!=32'hffffffff) $fatal(1,"last");
        if (rows.next(i) || i!=32'hffffffff) $fatal(1,"after");
        if (rows.prev(i)!=1 || i!=5) $fatal(1,"previous owner");
        i=4;
        if (rows.next(i)!=1 || i!=5) $fatal(1,"absent owner");
        i=0;
        if (rows[i].values.last(i)!=1 || i!=32'hffffffff) $fatal(1,"alias");
        if (rows[0].values.next(i) || i!=32'hffffffff) $fatal(1,"max cell");
        if (rows[1].values.first(i) || rows[1].values.last(i) || i!=32'hffffffff) $fatal(1,"hole");
        if (rows.num()!=3) $fatal(1,"insertion");
        $display("SPARSE_CURSOR_OK");
        $finish;
    end
endmodule
