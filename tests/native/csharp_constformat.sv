// Named return storage, local strings, signed formatting and repeated calls.
module t;
    function automatic string label(input int limit);
        string prefix = "v";
        label = $sformatf("%s%%", prefix);
        for (int i = -1; i < limit; ++i)
            label = $sformatf("%s[%0d]",label,i);
    endfunction
    function automatic string direct(input int value);
        return $sformatf("%d", value);
    endfunction
    localparam string A = label(2);
    localparam string B = label(-1);
    localparam string C = direct(-7);
    localparam D = $sformatf("id=%0d",32'hffff_ffff);
    initial begin
        if (A!="v%[-1][0][1]" || B!="v%" || C!="         -7" || D!="id=4294967295")
            $fatal(1,"constant string mismatch");
        $display("CONST_FORMAT_OK");
        $finish;
    end
endmodule
