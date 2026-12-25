// Latches and always_comb blocks that store into arrays with <=. Readers see the value in the same time step.
module t;
  typedef struct packed { logic [3:0] a; logic [7:0] b; } rec;
  typedef struct { logic [3:0] a; logic [70:0] b; } loose;
  logic clk = 0;
  logic [11:0] a = 1;
  logic [2:0] n = 0;
  logic [11:0] one [4], part [4], two [4], all [4], copy [4], moving [8], loop [4], back [4], seen;
  logic [99:0] wide [3];
  rec recs [3];
  loose mixed [2];
  logic [11:0] grid [2][3];
  logic [3:0] bits;
  always_ff @(posedge clk) begin a <= a * 5 + 3; n <= n + 3; end

  always_latch if (!clk) one[2] <= a;
  always_latch if (clk) part[1][7:4] <= a[3:0];
  always_latch if (!clk) wide[1] <= {a, 76'(a), a};
  always_latch if (!clk) wide[2][80:70] <= a[10:0];
  always_latch if (clk) recs[1].b <= a[7:0];
  always_ff @(posedge clk) recs[2] <= a;
  always_latch if (!clk) mixed[1].b <= {59'(a), a};
  always_latch if (!clk) grid[1][2] <= a;
  always_latch if (clk) moving[n] <= a;
  always_latch if (!clk) begin two[0] <= a; two[1] <= ~a; end
  always_ff @(negedge clk) two[3] <= two[1];
  always_latch if (!clk) all <= '{a, 12'(a + 1), 12'(a + 2), ~a};
  always_latch if (clk) copy <= all;
  always_latch if (clk) for (int i = 0; i < 4; i++) loop[i] <= a + 12'(i);
  always_latch if (clk) for (int i = 0; i < 4; i++) bits[i] <= a[3 - i];
  always_comb begin back[0] <= a; back[1] <= back[0] + 1; back[2] <= ~a - 1; back[3] <= ~a; end
  assign seen = one[2] ^ back[2];

  initial begin
    foreach (one[i]) begin part[i] = 0; end
    foreach (moving[i]) moving[i] = 0;
    wide[2] = 0; recs[1] = 0;
    repeat (4) begin
      #5 clk = ~clk;
      #1 $display("%h %h %h %h %h %h %h", one[2], part[1], wide[1], wide[2], recs[1], recs[2], mixed[1].b);
      $display("%h %p %p %p %p", grid[1][2], moving, two, all, copy);
      $display("%p %b %p %h", loop, bits, back, seen);
    end
    $finish;
  end
endmodule
