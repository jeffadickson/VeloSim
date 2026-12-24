// Each child must retain its own input handle after the method returns.
// The caller mutates the objects before yielding, so an eager call fails.
virtual class Target;
    int value;
    process owner;
    process child;
    pure virtual function void trigger();
    function void schedule(Target arg);
        fork
            begin
                if (arg.owner != null) arg.trigger();
            end
        join_none
    endfunction
endclass
class Worker extends Target;
    function void trigger();
        child = process::self();
        value += 10;
    endfunction
endclass
module t;
    initial begin
        automatic Worker a = new;
        automatic Worker b = new;
        automatic Worker disabled_item = new;
        a.schedule(a);
        a.schedule(b);
        a.schedule(disabled_item);
        a.owner = process::self();
        b.owner = a.owner;
        a.value = 11;
        b.value = 17;
        wait fork;
        if (a.value != 21 || b.value != 27 || disabled_item.value != 0) $fatal(1,"activation");
        if (a.child == null || b.child == null || a.child == b.child) $fatal(1,"child identity");
        if (a.child == a.owner || process::self() != a.owner) $fatal(1,"parent identity");
        $display("METHOD_FORK_OK");
        $finish;
    end
endmodule
