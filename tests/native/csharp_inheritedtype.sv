// Inherited member names designate the base's type, even through two bases.
class Base;
    class Entry;
        int value;
        typedef logic [8:0] word_t;
    endclass
endclass
class Middle extends Base;
endclass
class Derived extends Middle;
endclass
module t;
    class Local;
        int payload;
        typedef enum {READY = 22} status_t;
    endclass
    Local::status_t state;
    initial begin
        automatic Derived::Entry item = new;
        automatic Base::Entry alias_item = item;
        automatic Derived::Entry::word_t w;
        state = Local::READY;
        if (state != 22 || $bits(w) != 9) $fatal(1,"type");
        item.value = 41;
        if (alias_item.value != 41 || alias_item != item) $fatal(1,"identity");
        $display("INHERITED_TYPE_OK");
        $finish;
    end
endmodule
