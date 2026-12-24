// Chained calls wrap in declaration order. Member names must use the
// selected field's enum even with distinct types of the same width.
module t;
  typedef enum bit [2:0] {North=6, South=2, East=4} Wind;
  typedef enum bit [2:0] {Cold=2, Warm=6} Temp;
  typedef struct packed { Wind wind; Temp temp; } Station;
  Station s;
  Wind w;
  int hops;
  initial begin
    w = North;
    hops = 2;
    if (w.next(hops).next() != North) $stop;
    if (w.prev().prev().name() != "South") $stop;
    s.wind = South;
    s.temp = Cold;
    if (s.wind.name != "South" || s.temp.name() != "Cold") $stop;
    if (s.wind.next().name() != "East") $stop;
    $display("ENUMPATH_OK");
    $finish;
  end
endmodule
