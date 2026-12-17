// Input queues are copied on entry, including default values. Adjacent
// elements belong to distinct slots even for a packed element type.
class Picker;
  static function int read(input bit [7:0] q[$] = {8'h81,8'h35});
    int original;
    original = q[0] * 256 + q[1];
    q[0] = 8'h11;
    return original;
  endfunction
endclass
module t;
  initial begin
    automatic bit [7:0] data[$] = {8'hfe,8'h23};
    if (Picker::read() != 16'h8135) $stop;
    if (Picker::read(data) != 16'hfe23) $stop;
    if (data[0] != 8'hfe) $stop;
    if (Picker::read() != 16'h8135) $stop;
    $display("QUEUEINPUT_OK");
    $finish;
  end
endmodule
