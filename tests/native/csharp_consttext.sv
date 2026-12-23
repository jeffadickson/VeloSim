// Constant-only observations must be reported once during elaboration.
// No procedural call to either function occurs in this simulation.
module t;
    function automatic int count();
        string text="abcd";
        string empty="";
        count=0;
        foreach (text[i]) count+=i;
        foreach (empty[j]) count+=100;
    endfunction
    function automatic int trace();
        int a[2][5:4];
        trace=0;
        foreach (a[,j]) begin
            $display(j);
            trace=trace*10+j;
        end
    endfunction
    localparam int A=count();
    localparam int B=trace();
    initial begin
        if (A!=6 || B!=54) $fatal(1,"count=%d trace=%d",A,B);
        $display("CONST_TEXT_OK");
        $finish;
    end
endmodule
