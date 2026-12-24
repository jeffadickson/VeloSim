// A later package class supplies the static method used by an earlier class.
package factories;
    typedef class Product;
    class Client;
        function int read(int value);
            return Product::twice(value);
        endfunction
    endclass
    class Product;
        static function int twice(int x);
            return x * 2;
        endfunction
    endclass
endpackage
module t;
    import factories::*;
    initial begin
        automatic Client client = new;
        if (client.read(21) != 42 || client.read(-3) != -6) $fatal(1, "static dispatch");
        $display("FORWARD_STATIC_OK");
        $finish;
    end
endmodule
