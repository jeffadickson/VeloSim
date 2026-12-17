// Implicit result storage follows the declaring function's lifetime.
module t;
    function static string collect(input string token);
        collect={collect,token};
    endfunction
    function automatic string fresh(input string token);
        fresh={fresh,token};
    endfunction
    function static int count_up();
        count_up=count_up+1;
    endfunction
    string a,b,c,d;
    int first,second;
    initial begin
        a=collect("red");
        b=collect("blue");
        c=fresh("red");
        d=fresh("blue");
        first=count_up();
        second=count_up();
        if (a!="red" || b!="redblue") $fatal(1,"shared");
        if (c!="red" || d!="blue") $fatal(1,"fresh");
        if (first!=1 || second!=2) $fatal(1,"number");
        $display("RETURN_STORAGE_OK");
        $finish;
    end
endmodule
