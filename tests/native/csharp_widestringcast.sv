// Each cast consumes the entire runtime string once, at its own width.
// 65 and 68 bits retain part of the ninth byte.
module t;
    typedef bit [64:0] word65_t;
    typedef bit [67:0] word68_t;
    typedef bit [87:0] word88_t;
    typedef bit [135:0] word136_t;
    string s;
    word65_t a;
    word68_t b;
    word88_t c;
    word136_t d;
    initial begin
        s="ABCDEFGHIJK";
        a=word65_t'(s);
        b=word68_t'(s);
        c=word88_t'(s);
        if (a!=65'h1_4445464748494a4b) $fatal(1,"bit64");
        if (b!=68'h3_4445464748494a4b) $fatal(1,"nibble");
        if (c!=88'h414243_4445464748494a4b) $fatal(1,"eleven");
        s="prefix0123456789ABCDEFG";
        d=word136_t'(s);
        if (d!=136'h30_3132333435363738_3941424344454647) $fatal(1,"three words");
        s="Hi";
        d=word136_t'(s);
        if (d!=136'h4869) $fatal(1,"padding");
        s="";
        a=word65_t'(s);
        if (a!=0) $fatal(1,"empty");
        $display("WIDE_STRING_CAST_OK");
        $finish;
    end
endmodule
