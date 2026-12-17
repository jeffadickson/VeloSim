// A typed allocation must use the selected subclass even when the
// receiving handle is a base. Each extends edge supplies its own inputs.
class Root;
    int value;
    function new(int seed = 1);
        value = seed;
    endfunction
endclass
class Branch extends Root(7);
    function new(int extra = 3);
        value = value + extra;
    endfunction
endclass
class Leaf extends Branch(9);
endclass
module t;
    Root a;
    Root b;
    Root c;
    initial begin
        a = Branch::new;
        b = Branch::new(11);
        c = Leaf::new;
        if (a.value != 10 || b.value != 18 || c.value != 16) $fatal(1,"constructor order");
        $display("TYPED_NEW_OK");
        $finish;
    end
endmodule
