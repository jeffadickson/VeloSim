// VSIM-M10-QUAL-184. A corrupt checkpoint cannot resume the program.
class Stream;
  rand int value;
endclass
module t;
  initial begin
    automatic Stream a=new;
    string state;
    state="not an engine checkpoint";
    a.set_randstate(state);
    $display("UNREACHABLE");
    $finish;
  end
endmodule
