// The upstream range check does not observe the number of calls.
module t;
    int visits;
    bit [7:0] by_name[string];
    function bit [7:0] sample_value();
        visits++;
        return by_name["a"];
    endfunction
    initial begin
        by_name["a"]=25;
        if (!(sample_value() inside {[10:50]})) $fatal(1,"range");
        if (visits!=1) $fatal(1,"first: %0d",visits);
        if (sample_value() inside {1,2,[50:70]}) $fatal(1,"miss");
        if (visits!=2) $fatal(1,"miss: %0d",visits);
        by_name["a"]=255;
        if (!(sample_value() inside {3,255}) || visits!=3) $fatal(1,"unsigned");
        $display("CALL_SET_OK");
        $finish;
    end
endmodule
