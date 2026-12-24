// The default and an explicit unsigned argument share a static object.
// The signed specialization must have separate storage and key order.
typedef int unsigned UKey;
class Store #(type K=UKey);
    static int count;
    int entries[K];
endclass
class Child extends Store#(int unsigned);
endclass
module t;
    Store a;
    Store#(int unsigned) b;
    Store#(int) c;
    Child d;
    UKey u;
    int s;
    initial begin
        d = new;
        a = d;
        b = a;
        c = new;
        d.count = 9;
        b.entries[-1] = 44;
        a.entries[1] = 11;
        c.entries[-1] = 33;
        c.entries[1] = 22;
        if (b.count != 9 || c.count != 0) $fatal(1,"class");
        if (a.entries[32'hffffffff] != 44 || b.entries.size() != 2) $fatal(1,"map");
        if (!b.entries.first(u) || u != 1) $fatal(1,"unsigned order");
        if (!c.entries.first(s) || s != -1) $fatal(1,"signed order");
        $display("WORD_KEY_OK");
        $finish;
    end
endmodule
