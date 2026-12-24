// VSIM-M10-QUAL-241. A size belongs to one row. Publish it only
// if the sibling signed state bound and cross-object order hold.
class Leaf;
  rand int x;
endclass
class Bundle;
  rand int table_by_name[string];
  rand int rows[][];
  rand int q[$];
  rand Bundle next_obj;
  rand Leaf child;
  rand int top;
  rand int i;
  int st;
  constraint shape {
    rows.size() < 8;
    rows.size > 0;
    rows[1].size < 5;
    rows[1].size() > 1;
    rows[2].size == 1;
  }
  constraint bound { i < st + 2; }
  constraint linked { child.x < top; }
  function new();
    child=new;
    table_by_name["aa"]=77;
    q.push_back(42);
  endfunction
  function void check();
    if (rows.size()<3 || rows.size()>7) $stop;
    if (rows[1].size()<2 || rows[1].size()>4 || rows[2].size()!=1) $stop;
    if (child.x>=top || i>=st+2 || q.size()!=1 || table_by_name.num()!=1) $stop;
  endfunction
endclass
module t;
  Bundle b;
  int seen,old_i,old_x,old_q,old_entry;
  initial begin
    b=new;
    b.srandom(407001);
    b.st=-99;
    repeat (128) begin
      if (!b.randomize()) $stop;
      b.check();
      if (b.st!=-99) $stop;
      seen |= 1 << b.rows[1].size();
    end
    if (seen!=28) $stop;
    if (!b.randomize() with { rows.size==4; rows[1].size()==3; }) $stop;
    b.check();
    if (b.rows.size()!=4 || b.rows[1].size()!=3) $stop;
    old_i=b.i;
    old_x=b.child.x;
    old_q=b.q[0];
    old_entry=b.table_by_name["aa"];
    // INT_MAX-1 + 2 wraps to INT_MIN. No signed int lies below it.
    b.st=2147483646;
    if (b.randomize() with { rows.size==6; }) $stop;
    if (b.rows.size()!=4 || b.rows[1].size()!=3 || b.i!=old_i || b.child.x!=old_x) $stop;
    if (b.q[0]!=old_q || b.table_by_name["aa"]!=old_entry) $stop;
    b.st=2147483647;
    if (!b.randomize()) $stop;
    if (b.i!=32'sh80000000) $stop;
    b.rows.rand_mode(0);
    if (b.rows[1].size()==2) begin
      if (b.randomize() with { rows[1].size()==3; }) $stop;
    end else begin
      if (b.randomize() with { rows[1].size()==2; }) $stop;
    end
    if (!b.randomize()) $stop;
    b.check();
    $display("ROW_STATE_OK");
    $finish;
  end
endmodule
