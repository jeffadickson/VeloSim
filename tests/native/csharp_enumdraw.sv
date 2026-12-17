// The enum is the target of a scope draw. It is not the receiver
// of an enum method. Check the draw status and the resulting value.
module t;
  typedef enum bit [3:0] { LOW=2, HIGH=9 } code_t;
  class Picker;
    static code_t choices[$];
    static function code_t choose();
      code_t picked;
      int ok;
      picked=LOW;
      ok=std::randomize(picked) with {picked inside {choices};};
      if (ok!=0 || picked!=LOW) $stop;
      choices.push_back(HIGH);
      ok=std::randomize(picked) with {picked inside {choices};};
      if (ok!=1) $stop;
      return picked;
    endfunction
  endclass
  initial begin
    code_t value;
    value=Picker::choose();
    if (value!=HIGH) $stop;
    if (value.next()!=LOW) $stop;
    $display("ENUMDRAW_OK");
    $finish;
  end
endmodule
