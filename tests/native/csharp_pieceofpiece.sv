// Bits of a field, chosen when it runs, are read from the variable itself, also outside of the field.
module t;
  typedef struct packed { logic [2:0] tail; logic [23:0][21:0] ctrl; logic [31:0][31:0] data; logic [4:0] head; } regs_t;
  regs_t r; logic [23:0] lock; logic [31:0] sum; logic [21:0] one; logic [21:0] two; int n = 0; logic signed [7:0] at = 0;
  always_comb begin
    for (int i = 0; i < 24; i++) lock[i] = r.ctrl[i][21] ^ r.ctrl[i][3];
    sum = 0; for (int i = 0; i < 32; i++) sum = sum * 3 + r.data[i];
    one = r.ctrl[at[4:0]]; // 24 to 31 don't exist
    two = r.ctrl[at[4:0] * 22 +: 1];
  end
  logic [21:0] three; assign three = r.data[at[4:0]][at[4:0] +: 22];
  initial begin
    r = '0;
    for (n = 0; n < 60; n++) begin r = {r[1558-41:0], 41'(n * 64'h1234567)}; at = 8'(n * 5 - 9); #1 if (at[4:0] < 24) $display("%0d %h %h %h %h", n, lock, sum, one, three[9:0]); end
    $finish;
  end
endmodule
