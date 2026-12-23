module t;
    function automatic bit [3:0] compare_values();
        bit lows[]='{1,0};
        byte signed_bytes[$]='{-1,2};
        return {(3 inside {lows}), (1 inside {lows}),
                (-1 inside {signed_bytes}), (255 inside {signed_bytes})};
    endfunction
    localparam bit [3:0] observed=compare_values();
endmodule
