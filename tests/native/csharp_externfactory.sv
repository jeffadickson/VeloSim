// Both spellings must construct the requested specialization. The default
// unsigned word and explicit signed word have different comparison rules.
class AliasBox #(type T = int unsigned);
    typedef AliasBox#(T) self_t;
    T value;
    extern static function self_t make(T x);
endclass
class DirectBox #(type T = int unsigned);
    T value;
    extern static function DirectBox#(T) make(T x);
endclass
function AliasBox::self_t AliasBox::make(T x);
    AliasBox#(T) obj = new;
    obj.value = x;
    return obj;
endfunction
function DirectBox#(DirectBox::T) DirectBox::make(T x);
    DirectBox#(T) obj = new;
    obj.value = x;
    return obj;
endfunction
module t;
    initial begin
        automatic AliasBox#(string) text_box;
        automatic DirectBox#(string) other;
        automatic DirectBox word_box;
        automatic DirectBox#(int) signed_box;
        text_box = AliasBox#(string)::make("first");
        other = DirectBox#(string)::make("second");
        word_box = DirectBox#()::make(-1);
        signed_box = DirectBox#(int)::make(-1);
        if (text_box.value != "first" || other.value != "second") $fatal(1, "factory");
        if (word_box.value < 1 || signed_box.value >= 1) $fatal(1, "signedness");
        $display("EXTERN_FACTORY_OK");
        $finish;
    end
endmodule
