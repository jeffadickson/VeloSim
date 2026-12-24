// Compare sequence elements in a common domain without truncating the needle.
module t;
    bit lows[]='{1,0};
    byte signed_bytes[$]='{-1,2};
    string words[]='{"A","a longer sequence",""};
    function automatic int allowed(string key);
        static string codes[$]='{"ns","us","s"};
        return key inside {codes};
    endfunction
    initial begin
        if (3 inside {lows}) $fatal(1,"narrowing");
        if (!(1 inside {lows})) $fatal(1,"bit match");
        if (!(-1 inside {signed_bytes})) $fatal(1,"signed match");
        if (255 inside {signed_bytes}) $fatal(1,"byte truncation");
        if (!("a longer sequence" inside {words})) $fatal(1,"text");
        if (!("" inside {words})) $fatal(1,"empty");
        if ("a" inside {words}) $fatal(1,"case");
        if (!allowed("us") || allowed("ms") || !allowed("s")) $fatal(1,"local");
        $display("SEQUENCE_SET_OK");
        $finish;
    end
endmodule
