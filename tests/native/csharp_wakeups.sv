// Processes that read logic after they change some of its inputs. Waking up recalculates only what they changed.
module t;
  logic clk = 0;
  always #5 clk = ~clk;
  logic [7:0] a = 0, b = 0, c = 0;
  logic [7:0] sum, mixed, held;
  logic [15:0] wide;
  int woken = 0;
  process worker;
  assign sum = a + b;
  assign mixed = sum ^ {c[3:0], c[7:4]};
  assign wide = {mixed, sum} * 16'd3;
  always_comb held = mixed & 8'h7f;
  // Only counts, and reads what the others change
  initial forever begin
    @(posedge clk);
    woken += int'(held[0]);
    if (woken % 5 == 0) woken += int'(wide[1]);
  end
  initial begin
    a = 1;
    fork
      begin
        worker = process::self();
        forever begin
          @(negedge clk);
          b = b + 3;
          if (sum != 8'(a + b)) $display("stale sum %0d %0d %0d", a, b, sum);
          b = b ^ wide[7:0];
        end
      end
      begin
        repeat (6) begin
          @(posedge clk);
          #1 c = c + held;
          assert (c[0] == (c & 8'h1));
          $display("%0t %h %h %h %h %h", $time, a, b, sum, mixed, wide);
        end
        worker.kill();
      end
    join_any
    disable fork;
    b = 8'h55;
    $display("after %h %h", sum, wide);
    force sum = 8'h0f;
    $display("forced %h %h", mixed, wide);
    release sum;
    $display("released %h %h", mixed, wide);
    repeat (3) @(posedge clk) a += mixed;
    $display("end %h %h %h %0d", a, sum, wide, woken);
    $display("WAKEUPS_OK");
    $finish;
  end
endmodule
