// VSIM-M10-QUAL-223. Whole structures with sparse enum leaves.
typedef enum bit [7:0] { A=2, B=71, C=199 } Code;
typedef struct packed { longint data; Code tag_id; } Inner;
typedef struct { int head; Inner pair; Code kind; } Row;
class Bundle;
  rand Row row;
  rand int count;
  int keep;
endclass
module t;
  Bundle obj;
  int first;
  int last;
  int saved;
  initial begin
    obj=new;
    obj.keep=19;
    repeat (1024) begin
      if (!obj.randomize() || obj.keep!=19) $stop;
      if (!(obj.row.kind inside {A,B,C})) $stop;
      if (!(obj.row.pair.tag_id inside {A,B,C})) $stop;
      if (obj.row.kind==A) first++;
      if (obj.row.pair.tag_id==C) last++;
    end
    if (first<240 || first>455 || last<240 || last>455) $stop;
    saved=obj.row.head;
    obj.row.rand_mode(0);
    repeat (10) if (!obj.randomize() || obj.row.head!=saved) $stop;
    $display("STRUCT_OK");
    $finish;
  end
endmodule
