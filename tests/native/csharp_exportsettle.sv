// A net driven by a variable that C code writes through an export has its new
// value when the importing call returns.
module holder #(parameter int WIDTH = 40) (output logic [WIDTH-1:0] value);
  task set_value(input bit [39:0] v);
    value = v[WIDTH-1:0];
  endtask
  export "DPI-C" task set_value;
endmodule

module t;
  wire [39:0] out;
  wire [39:0] next = out + 1;
  holder h (.value(out));
  import "DPI-C" context function void settle_poke(input int v);
  initial begin
    settle_poke(32'h1234);
    if (out !== 40'h1234 || next !== 40'h1235) $fatal(1, "startup %h %h", out, next);
    #5 settle_poke(32'h77);
    if (out !== 40'h77 || next !== 40'h78) $fatal(1, "later %h %h", out, next);
    $display("EXPORT_SETTLE_OK");
    $finish;
  end
endmodule
