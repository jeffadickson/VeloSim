// Both dimensions are unsigned. Boundaries catch sign-extension,
// owner aliasing, duplicate outer visits and crossing into another row.
typedef struct { int values[int unsigned]; } row_t;
module t;
    row_t rows[int unsigned];
    int owners, cells, trace;
    initial begin
        rows[32'hffffffff].values[0]=4;
        rows[0].values[32'hffffffff]=2;
        rows[0].values[0]=1;
        rows[32'h80000000].values[1]=3;
        foreach (rows[i]) begin
            owners++;
            foreach (rows[i].values[j]) begin
                cells++;
                trace=trace*10+rows[i].values[j];
            end
        end
        if (owners!=3 || cells!=4 || trace!=1234)
            $fatal(1,"sparse %0d %0d %0d",owners,cells,trace);
        // Reopening the traversal starts at the first owner, including
        // after an overwrite. Inner break must preserve the owner cursor.
        rows[0].values[0]=7;
        trace=0;
        foreach (rows[i]) begin
            if (i==32'h80000000) continue;
            foreach (rows[i].values[j]) begin
                trace=trace*10+rows[i].values[j];
                break;
            end
        end
        if (trace!=74) $fatal(1,"re-entry %0d",trace);
        $display("SPARSE_ROWS_OK");
        $finish;
    end
endmodule
