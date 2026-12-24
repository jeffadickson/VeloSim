module t;
    parameter string EMPTY="";
    string s;
    bit [31:0] value;
    initial begin
        s="";
        value=32'h00410042;
        $display("literal=<%s>/<%0s> nul=<%s>", "", "", "\000");
        $display("dynamic=<%s> param=<%s>", s, EMPTY);
        $display("bits=<%s>/<%0s>/<%6s>", value, value, value);
        $display("zero=<%s>/<%0s>/<%6s>", 32'h0, 32'h0, 32'h0);
        s=$sformatf("<%s>/<%0s>/<%6s>",value,value,value);
        $display("formatted=%s",s);
        $display("short=<%2s>/<%-6s>/<%06s>",value,value,value);
        $display("inner=<%s>/<%0s>/<%3s>","A\000B","A\000B","A\000B");
        s="z";
        $display("dyn=<%3s>/<%-3s>",s,s);
        $display("end=<%0s>/<%s>",32'h41000000,32'h41000000);
        $display("wide=<%s>/<%0s>",80'h00410042434445464748,80'h00410042434445464748);
        value=$time;
        $display("live=<%s>/<%0s>",value,value);
        $display("livefmt=%s",$sformatf("<%0s>",value));
        $finish;
    end
endmodule
