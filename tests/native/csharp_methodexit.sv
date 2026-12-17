// Pending children start when the initial process ends, before final blocks.
class Worker;
    int value;
    function void add();
        value += 5;
        if (value != 12) $fatal(1, "child ran before parent exit");
        $display("METHOD_EXIT_OK");
        $finish;
    endfunction
    function void schedule(Worker item);
        fork
            item.add();
        join_none
    endfunction
endclass
module t;
    Worker keeper;
    initial begin
        Worker caller;
        caller = new;
        keeper = new;
        caller.schedule(keeper);
        caller = null;
        keeper.value = 7;
    end
endmodule
