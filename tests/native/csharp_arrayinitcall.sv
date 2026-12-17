// Preserve sequence and fixed-array return boundaries on loop re-entry.
module t;
    typedef string words[];
    typedef int row[8];
    int serial;
    function automatic words join_word();
        words x;
        x={x,"s"};
        return x;
    endfunction
    function automatic row build_row();
        row x;
        serial++;
        x[serial]=serial;
        return x;
    endfunction
    function automatic void check();
        for (int i=1;i<=3;i++) begin
            words d=join_word();
            row r=build_row();
            if (serial!=i || d.size()!=1 || d[0]!="s") $fatal(1,"length");
            for (int j=0;j<8;j++) if (r[j]!=(j==i ? i : 0)) $fatal(1,"row");
        end
    endfunction
    initial begin
        check();
        $display("ARRAY_INIT_CALL_OK");
        $finish;
    end
endmodule
