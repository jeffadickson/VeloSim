// A whole unpacked array copies by declaration position across opposite ranges.
typedef logic [7:0] mask_t [7:4];
parameter mask_t MASK = '{8'he1, 8'h03, 8'hc3, 8'h37};
module t;
    mask_t a;
    logic [7:0] b [3:6];
    assign a = MASK;
    assign b = MASK;
    initial begin
        #1;
        if ({a[7],a[6],a[5],a[4]} !== 32'he103c337) $fatal(1,"descending");
        if ({b[3],b[4],b[5],b[6]} !== 32'he103c337) $fatal(1,"ascending");
        $display("ARRAY_DRIVE_OK");
        $finish;
    end
endmodule
