// Empty literal, packed value and dynamic string have distinct widths.
module t;
    localparam UNBOUND="";
    localparam string EMPTY="";
    localparam bit [23:0] PACKED="";
    localparam bit [15:0] SHORT="ABC";
    localparam string TEXT="\000x\000y";
    string s;
    initial begin
        if ($bits("")!=8 || $bits(UNBOUND)!=8) $fatal(1,"literal");
        if (""!="\000" || UNBOUND!="\000" || "\000A"!="A") $fatal(1,"left extension");
        if ("A\000"=="A" || "a\000b"=="ab") $fatal(1,"embedded zeros");
        if ($bits(PACKED)!=24 || PACKED!=0) $fatal(1,"zero");
        if ($bits(SHORT)!=16 || SHORT!=16'h4243) $fatal(1,"packed");
        if ($bits(EMPTY)!=0 || $bits(TEXT)!=16 || TEXT!="xy") $fatal(1,"string");
        s="\000yo\000";
        if (s.len()!=2 || s!="yo") $fatal(1,"nul");
        $display("TEXT_WIDTH_OK");
        $finish;
    end
endmodule
