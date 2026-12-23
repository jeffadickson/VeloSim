// Width alone does not determine how an atom participates in comparisons.
module t;
    byte unsigned a[1];
    byte b[1];
    shortint unsigned c;
    shortint d;
    integer unsigned e;
    integer f;
    longint unsigned g;
    longint h;
    initial begin
        a[0]=8'hff; b[0]=8'hff;
        c=16'hffff; d=16'hffff;
        e=32'hffffffff; f=32'hffffffff;
        g=64'hffffffffffffffff; h=64'hffffffffffffffff;
        if (a[0]!=255 || b[0]!=-1) $fatal(1,"byte");
        if (c!=65535 || d!=-1) $fatal(1,"shortint");
        if (e<0 || f>=0) $fatal(1,"integer");
        if (g<0 || h>=0) $fatal(1,"longint");
        $display("ATOM_SIGN_OK");
        $finish;
    end
endmodule
