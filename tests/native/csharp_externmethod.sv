// Distinct method bodies with the same short name share no state.
class Outer;
    int count;
    extern task set_count(int x);
    extern function int read();
    class Inner;
        int count;
        extern task set_count(int x);
        extern function int read();
        extern static function int twice(int x);
    endclass
endclass
task Outer::set_count(int x); count = x; endtask
function int Outer::read(); return count; endfunction
task Outer::Inner::set_count(int x); count = x + 1; endtask
function int Outer::Inner::read(); return count; endfunction
function int Outer::Inner::twice(int x); return x + x; endfunction
module t;
    initial begin
        automatic Outer a = new;
        automatic Outer::Inner b = new;
        a.set_count(7);
        b.set_count(23);
        if (a.read() != 7 || b.read() != 24) $fatal(1,"ownership");
        if (Outer::Inner::twice(-9) != -18) $fatal(1,"static");
        $display("EXTERN_METHOD_OK");
        $finish;
    end
endmodule
