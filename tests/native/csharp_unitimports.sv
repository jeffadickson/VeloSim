// Compilation-unit imports are lexical. A local declaration shadows a
// wildcard while a package-qualified actual still selects the package class.
package pool;
    class Box #(type T=int);
        T value;
        static function int tag(); return 42; endfunction
    endclass
    class Item;
        int value = 17;
    endclass
endpackage

import pool::*;

module t;
    class Derived extends Box#(Derived);
    endclass
    class Item;
        int value = 23;
    endclass
    Box#(pool::Item) external_box;
    Box#(Item) local_box;
    initial begin
        external_box = new;
        local_box = new;
        external_box.value = new;
        local_box.value = new;
        if (Derived::tag() != 42) $fatal(1,"inherited method");
        if (external_box.value.value != 17 || local_box.value.value != 23) $fatal(1,"shadow");
        $display("UNIT_IMPORT_OK");
        $finish;
    end
endmodule
