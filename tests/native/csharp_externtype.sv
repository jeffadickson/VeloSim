// The same out-of-block definition belongs to every concrete specialization.
class Box #(type T=int);
    T data;
    extern function new(T arg);
    extern function T read();
endclass
function Box::new(Box::T arg);
    data = arg;
endfunction
function Box::T Box::read();
    return data;
endfunction
class Payload;
    int value;
endclass
module t;
    initial begin
        automatic Payload p = new;
        automatic Box#(Payload) a = new(p);
        automatic Box#(bit [8:0]) b = new(9'h1e5);
        automatic Box c = new(-7);
        automatic Payload q = a.read();
        p.value = 29;
        if (q != p || q.value != 29) $fatal(1, "identity");
        if (b.read() != 9'h1e5 || c.read() != -7) $fatal(1, "layout");
        $display("EXTERN_TYPE_OK");
        $finish;
    end
endmodule
