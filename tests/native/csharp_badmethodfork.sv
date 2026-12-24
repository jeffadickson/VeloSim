// Capturing arg by value would hide the later rebind. The child must find the null handle.
class Driver;
    int count;
    function void mark(); count++; endfunction
    function void launch(Driver arg);
        fork
            arg.mark();
        join_none
        arg = null;
    endfunction
endclass
module t;
    initial begin
        automatic Driver d = new;
        d.launch(d);
        wait fork;
        $finish;
    end
endmodule
