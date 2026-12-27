// A loop that selects from a wide register, before the process that makes it a register, and sets bits
// that are used one by one. The loop must not be lost (BlackParrot's hazard detector).
module t;
  typedef struct packed {logic v; logic [16:0] pad; logic [4:0] rd;} status_t;
  bit clk;
  int unsigned n;
  status_t [3:0] status;
  logic [4:0] a, b;
  logic [2:0] same_a, same_b, hazard;
  wire special = same_a[0] & status[0].v;

  always_comb begin
    for (int i = 0; i < 3; i++) begin
      same_a[i] = a == status[i].rd;
      same_b[i] = b == status[i].rd;
    end
    hazard[0] = (same_a[0] | same_b[0]) & ~special;
    hazard[1] = (same_a[1] | same_b[1]) & status[1].v;
    hazard[2] = (same_a[2] | same_b[2]) & status[2].v;
  end

  always_ff @(posedge clk) begin
    n <= n + 1;
    a <= 5'(n[1:0]);
    b <= 5'(n[3:2]);
    status <= {status[2:0], status_t'({n[2], 17'(n), 5'(n[2:1])})};
  end

  initial begin
    status = '0;
    a = 0;
    b = 0;
    repeat (16) begin
      #5 clk = 1;
      #1 $display("%0d %b %b", n, special, hazard);
      #4 clk = 0;
    end
    $finish;
  end
endmodule
