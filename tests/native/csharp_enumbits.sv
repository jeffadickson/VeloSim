// Explicit and implicit enum values differ only above bit 63.
// Selecting a label must not bind an unrelated signal.
module t;
    typedef enum logic [95:0] { A=96'h1, B=96'ha0000000000000001, C } E;
    E e;
    initial begin
        e=B;
        if (e!==96'ha0000000000000001) $fatal(1,"wide");
        if ($sformatf("%0d",e)!="184467440737095516161") $fatal(1,"decimal");
        if (C!==96'ha0000000000000002 || A===B) $fatal(1,"increment");
        if (B[67:64]!=10 || A[0]!=1 || C[1]!=1) $fatal(1,"select");
        $display("ENUM_BITS_OK");
        $finish;
    end
endmodule
