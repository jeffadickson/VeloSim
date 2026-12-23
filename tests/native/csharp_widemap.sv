// VSIM-M10-QUAL-180. Use identical low limbs, including across
// pairs that share only an outer or an inner index.
class WideMap;
  rand bit [7:0] row[bit [64:0]];
  rand bit [7:0] cell_map[bit [64:0]][bit [128:0]];
  rand bit [7:0] names[string];
  constraint pins {
    row[65'h1]==8'h11;
    row[65'h10000000000000001]==8'h22;
    cell_map[65'd1][129'd1]==8'h33;
    cell_map[65'd1][129'h100000000000000000000000000000001]==8'h44;
    cell_map[65'h10000000000000001][129'd1]==8'h55;
    names["key"]==8'h66;
  }
  function new();
    row[65'h1]=1;
    row[65'h10000000000000001]=2;
    cell_map[65'd1][129'd1]=3;
    cell_map[65'd1][129'h100000000000000000000000000000001]=4;
    cell_map[65'h10000000000000001][129'd1]=5;
  endfunction
  function void verify(input int factor);
    if (row.size()!=2 || row[65'h1]!=factor || row[65'h10000000000000001]!=2*factor) $stop;
    if (cell_map[65'd1][129'd1]!=3*factor) $stop;
    if (cell_map[65'd1][129'h100000000000000000000000000000001]!=4*factor) $stop;
    if (cell_map[65'h10000000000000001][129'd1]!=5*factor) $stop;
  endfunction
endclass
module t;
  initial begin
    automatic WideMap v=new;
    v.verify(1);
    if (v.randomize() || v.names.size()!=0) $stop;
    v.verify(1);
    v.names["key"]=0;
    if (!v.randomize() || v.names["key"]!=102) $stop;
    v.verify(17);
    $display("WIDE_MAP_OK");
    $finish;
  end
endmodule
