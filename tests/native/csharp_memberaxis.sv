// Iterate the declared outer packed dimension of a field through an
// array of records. Its three lanes are distinct from the six packed bits.
module t;
    typedef struct packed { bit [2:0][1:0] lanes; } payload_t;
    typedef struct packed { payload_t data; } row_t;
    row_t rows[2];
    int trace;
    int total;
    initial begin
        rows[0].data.lanes = 6'b01_10_11;
        rows[1].data.lanes = 6'b11_10_11;
        trace = 0;
        total = 0;
        foreach (rows[i]) begin
            foreach (rows[i].data.lanes[j]) begin
                trace = trace*10 + j;
                total += rows[i].data.lanes[j];
            end
        end
        if (trace != 210210 || total != 14) $fatal(1,"nested field");
        $display("MEMBER_AXIS_OK");
        $finish;
    end
endmodule
