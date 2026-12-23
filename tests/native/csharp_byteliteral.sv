// IEEE 1800 section 5.9. The first character goes to the left bound
// of an unpacked byte array. Packed scalars remain right justified.
module t;
    byte unsigned a[2:5] = "ABC";
    byte b[5:2] = "ABC";
    byte c[0:1] = "WXYZ";
    byte unsigned d[1] = "";
    bit [31:0] p = "ABC";
    initial begin
        if (a[2]!=65 || a[3]!=66 || a[4]!=67 || a[5]!=0) $fatal(1,"ascending");
        if (b[5]!=65 || b[4]!=66 || b[3]!=67 || b[2]!=0) $fatal(1,"descending");
        if (c[0]!=87 || c[1]!=88 || d[0]!=0) $fatal(1,"size");
        if (p!=32'h00414243) $fatal(1,"packed");
        a = "Z\000\377";
        b = "yx";
        if (a[2]!=90 || a[3]!=0 || a[4]!=255 || a[5]!=0) $fatal(1,"octal");
        if (b[5]!=121 || b[4]!=120 || b[3]!=0 || b[2]!=0) $fatal(1,"overwrite");
        $display("BYTE_LITERAL_OK");
        $finish;
    end
endmodule
