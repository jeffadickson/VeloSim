// VSIM-M10-QUAL-029. These two keys have identical low 64 bits.
module t;
  int by_id[bit [64:0]];
  int signed_id[bit signed [64:0]];
  bit [64:0] a, b, cursor;
  int status;
  initial begin
    a=65'h1; b=65'h1_00000000_00000001;
    by_id[a]=10;
    by_id[b]=20;
    $display("%0d %0d %0d",by_id.size(),by_id[a],by_id[b]);
    $display("%p",by_id);
    $display("%0d %0d",by_id[65'h1],by_id[65'h1_00000000_00000001]);
    status=by_id.first(cursor);
    $display("%0d %0h", status, cursor);
    status=by_id.next(cursor);
    $display("%0d %0h", status, cursor);
    signed_id[a]=1;
    signed_id[b]=2;
    $display("%p",signed_id);
    by_id.delete(b);
    $display("%0d %0d %0d",by_id.exists(a),by_id.exists(b),by_id.size());
    $finish;
  end
endmodule
