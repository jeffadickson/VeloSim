// Descending outer positions and nested packed lanes must preserve
// assignment-pattern order when the entire call is folded.
module t;
    typedef struct packed { bit [1:0][15:0] lane; } payload_t;
    typedef struct packed { payload_t data; } row_t;
    function automatic int fold();
        row_t rows[3:2];
        rows = '{'{'{'{2, 1}}}, '{'{'{5, 4}}}};
        fold = 0;
        foreach (rows[i])
            foreach (rows[i].data.lane[j])
                fold = fold*10 + rows[i].data.lane[j];
    endfunction
    localparam int A=fold();
    initial begin
        if (A!=2154) $fatal(1,"nested record %d",A);
        $display("CONST_RECORD_OK");
        $finish;
    end
endmodule
