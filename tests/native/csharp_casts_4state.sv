// A cast to a two-state type turns x and z into 0. The other casts keep them (IEEE 1800-2023 6.3.1, 6.24.1).
module t;
  typedef enum int {A, B} two_t;
  typedef enum logic [3:0] {C, D} four_t;
  typedef struct packed {bit [3:0] p; bit [3:0] q;} pair_t;
  typedef bit [5:0] six_t;
  logic [3:0] a;
  logic [39:0] w;
  int sum;
  assign sum = int'(a) + 1;
  initial begin
    a = 4'b1xz1;
    w = 40'hx5z0f0f0f0;
    #1;
    if (int'(a) !== 32'd9 || int'(signed'(a)) !== 32'hfffffff9 || sum !== 10) $stop;
    if (bit'(a[2]) !== 1'b0 || byte'(w) !== 8'hf0 || shortint'(w) !== 16'hf0f0 || longint'(w) !== 64'h0500f0f0f0) $stop;
    if (six_t'(a) !== 6'd9 || pair_t'({a, a}) !== 8'h99 || two_t'(a) !== 32'd9) $stop;
    if (int'(12'b0z1z0010xx00) !== 32'h220) $stop;
    if (6'(a) !== 6'b001xz1 || signed'(a) !== 4'b1xz1 || four_t'(a) !== 4'b1xz1) $stop;
    if (integer'(a) !== 32'b1xz1 || logic'(a[1]) !== 1'bz) $stop;
    $display("CASTS_4STATE_OK");
    $finish;
  end
endmodule
