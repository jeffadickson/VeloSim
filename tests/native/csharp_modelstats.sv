// Every figure here is checked against the statistics report.
interface class Shape;
  pure virtual function int area();
endclass
interface class Named extends Shape;
endclass
class Base;
  int id = 7;
endclass
class Square extends Base implements Shape;
  int side = 3;
  virtual function int area(); return side * side; endfunction
endclass
class Dot implements Named;
  bit [3:0] tag = 9;
  virtual function int area(); return 0; endfunction
endclass
module t;
  parameter int WAIT = 4;
  Shape shape;
  Named named;
  bit clk;
  bit [7:0] data;
  bit [1:0] sel;
  int hits, unsigned_wait = 1;
  always #5 clk = ~clk;
  always @(posedge clk) data <= data + 1;
  // Three samples: two of data, shared by both calls, and one of its complement.
  always @(posedge clk) if ($time > 30) begin
    if ($past(data) != data - 8'd1) $fatal(1, "one step");
    if ($past(data, 2) != data - 8'd2 || !$changed(data)) $fatal(1, "two steps");
    if ($past(~data) != ~(data - 8'd1)) $fatal(1, "complement");
  end
  initial begin
    Square square = new;
    Dot dot = new;
    if ($sformatf("%p", shape) != "null") $fatal(1, "null handle");
    shape = square;
    if ($sformatf("%p", shape) != "'{side:'h3, id:'h7}") $fatal(1, "square");
    named = dot;
    shape = named;
    if ($sformatf("%p", shape) != "'{tag:'h9}") $fatal(1, "dot");
    #0;
    #WAIT;
    #(unsigned_wait);
    for (int i = 0; i < 4; i++) begin
      sel = 2'(i);
      unique case (sel) 0: hits += 1; 1, 2: hits += 10; 3: hits += 100; endcase // proven
      unique casez (sel) 2'b0?: hits += 1000; 2'b1?: hits += 1000; endcase      // proven
      unique case (sel) 0, 1: ; default: hits += 10000; endcase                 // proven
      priority case (sel) 0, 1, 2: ; 3: ; endcase                               // proven
      // The sum carries into the wider comparison, so two bits prove nothing.
      unique case (sel + 2'd1) 1: ; 2: ; 3: ; 4: ; endcase
    end
    if (hits != 24121) $fatal(1, "case results %0d", hits);
    #80 $display("MODEL_STATS_OK");
    $finish;
  end
endmodule
