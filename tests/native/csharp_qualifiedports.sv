// A module and a package declare competing names. The qualified class
// comes from the package, while the explicit actuals come from the module.
package bus;
  typedef bit [3:0] Word;
  class Beat #(type T = Word, int N = 4);
    T data;
    bit [N-1:0] mask;
  endclass
  class Driver #(type T = Word, int N = 4);
    typedef Beat#(.N(N),.T(T)) item_t;
  endclass
endpackage
module t;
  typedef bit [11:0] Word;
  localparam int N = 9;
  class Driver; int unrelated; endclass
  typedef bus::Driver#(.N(N),.T(Word)) link_t;
  initial begin
    automatic link_t::item_t item = new;
    automatic bus::Beat#(Word,9) other = item;
    item.data = 12'habc;
    item.mask = 9'h155;
    if (other.data != 12'habc || other.mask != 9'h155) $fatal(1,"qualified data");
    if ($bits(item.data) != 12 || $bits(item.mask) != 9) $fatal(1,"width");
    $display("QUALIFIED_PORTS_OK");
    $finish;
  end
endmodule
