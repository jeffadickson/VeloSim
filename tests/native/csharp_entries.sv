// VSIM-M10-QUAL-181. Check real entries before and after randomization,
// including wrapping sums, mixed keys, and an otherwise unwritten sibling.
class Mixed;
  rand int users[string];
  rand int pair[int];
  rand int rows[string][bit [7:0]];
  rand int fixed_rows[string][2];
  rand int left[bit [5:0]];
  rand int right[bit [55:0]];
  constraint c {
    users["alice"] inside {13, 31};
    users["bob"] > 10;
    pair[1000] + pair[8000] == 2;
    left[6'd3] - right[56'd4] == 3;
    rows["a:1"][8'd42] == 17;
    rows["a:1"][8'd43] == 18;
    rows["a"][8'd42] == 19;
    fixed_rows["r"][0] == 47;
    fixed_rows["r"][1] == 48;
  }
  function new();
    users["stale"]=5;
    users='{"alice":1,"bob":2};
    pair='{1000:7,8000:11};
    rows='{"a:1":'{8'd42:3,8'd43:4},"a":'{8'd42:5}};
    fixed_rows["r"][0]=6;
    left='{6'd3:8};
    right='{56'd4:9};
  endfunction
  function void exercise();
    int count;
    int first;
    count=0;
    first=0;
    if (users.size()!=2 || users.exists("stale") || users["bob"]!=2) $stop;
    if (rows["a:1"][8'd42]!=3 || rows["a:1"][8'd43]!=4 || rows["a"][8'd42]!=5) $stop;
    if (fixed_rows["r"][0]!=6 || fixed_rows["r"][1]!=0) $stop;
    repeat (64) begin
      if (!randomize()) $stop;
      if (users["alice"]!=13 && users["alice"]!=31) $stop;
      if (users["bob"]<=10 || users.size()!=2) $stop;
      if (pair.size()!=2 || pair[1000]+pair[8000]!=2) $stop;
      if (left[6'd3]-right[56'd4]!=3) $stop;
      if (rows["a:1"][8'd42]!=17 || rows["a:1"][8'd43]!=18 || rows["a"][8'd42]!=19) $stop;
      if (fixed_rows["r"][0]!=47 || fixed_rows["r"][1]!=48) $stop;
      if (pair[1000]!=first) count++;
      first=pair[1000];
    end
    if (count<2) $stop;
  endfunction
endclass
module t;
  initial begin
    automatic Mixed m=new;
    m.exercise();
    $display("ENTRIES_OK");
    $finish;
  end
endmodule
