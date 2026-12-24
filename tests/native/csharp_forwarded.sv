// VSIM-M10-QUAL-203. Select a non-default width and keep two
// shadowing receiver fields distinct from the caller's local inputs.
class Item #(type T=int, int WIDTH=8);
  rand T data;
  rand bit [WIDTH-1:0] mask;
  int v;
  int m;
endclass
class Driver #(type T=int, int WIDTH=8);
  function int draw(T v, bit [WIDTH-1:0] m);
    Item #(.WIDTH(WIDTH),.T(T)) it;
    it=new;
    it.v=0;
    it.m=0;
    if (!it.randomize() with {data==local::v; mask==local::m;}) return 0;
    if (it.v!=0 || it.m!=0 || it.data!=v || it.mask!=m) return 0;
    return 1;
  endfunction
endclass
module t;
  initial begin
    Driver #(int,13) d;
    Driver #(.WIDTH(3)) s;
    d=new;
    s=new;
    if (!d.draw(-98,13'h1a52)) $stop;
    if (!s.draw(16,3'd7)) $stop;
    $display("FORWARDED_INPUTS_OK");
    $finish;
  end
endmodule
