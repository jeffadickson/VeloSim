// A base constructor may not receive both an extends argument and
// a second explicit argument list from the derived constructor.
class Base;
    function new(int n); endfunction
endclass
class Bad extends Base(1);
    function new();
        super.new(2);
    endfunction
endclass
module t;
    Bad b;
    initial begin
        b = new;
        $finish;
    end
endmodule
