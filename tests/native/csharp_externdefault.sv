// The external definition repeats the class defaults. Omitting arguments
// exercises the declaration's literal values through a real specialization.
class Named;
    string label;
    function new(string s);
        label = s;
    endfunction
endclass
class Cache #(type K=int, type D=int) extends Named;
    typedef int unsigned size_t;
    size_t capacity;
    extern function new(string s="default", size_t count=73);
endclass
function Cache::new(string s="default", Cache::size_t count=73);
    super.new(s);
    capacity = count;
endfunction
module t;
    Cache#(real,real) defaults;
    Cache#(real,int) custom;
    initial begin
        defaults = new;
        custom = new("local",12);
        if (defaults.label != "default" || defaults.capacity != 73) $fatal(1,"defaults");
        if (custom.label != "local" || custom.capacity != 12) $fatal(1,"custom");
        $display("EXTERN_DEFAULT_OK");
        $finish;
    end
endmodule
