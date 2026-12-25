// One character of the text that a call returns. The call runs once, and a place outside the text gives 0.
module textcharacters;
  string str = "bar";
  int n = 0, i;
  byte b;
  function string counted(); n++; return str; endfunction
  function automatic string upper(string s); return s.toupper(); endfunction
  class Holder;
    string s = "foo";
    function string get(); return s; endfunction
    static function string fixed(); return "zq"; endfunction
  endclass
  initial begin
    Holder o;
    o = new;
    i = 1;
    b = counted()[i];
    $write("CHARACTERS %s %s %s %0d %0d %0d", counted()[1], o.get()[0], $sformatf("foo%s", "bar")[3], counted()[9], counted()[-1], b);
    $write(" %s %s %s %0d", upper(str)[2], Holder::fixed()[1], str.toupper()[0], n);
    i = 0;
    while (counted()[i] != 0) i++;
    $display(" %0d %b", i, {counted()[0], counted()[1]});
    $finish;
  end
endmodule
