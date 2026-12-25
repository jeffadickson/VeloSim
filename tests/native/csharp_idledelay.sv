// Wires with a delay beside clocked processes that run only when something they read has changed. A delayed wire changes between the
// clock edges, or at one, and the process that reads it is due from then on.
module unit #(parameter int ID = 0) (input logic clk, input logic [31:0] r, output logic [31:0] out);
  logic [31:0] a = 0, b = 0, c = 0, sum = 0; logic flag = 0;
  wire [31:0] late, chained; wire lateflag;
  assign #1 late = a ^ {b[7:0], b[31:8]};
  assign #(ID % 9 + 1) chained = late + 32'(ID);
  assign #7 lateflag = ^b;
  always_ff @(posedge clk) begin a <= r; b <= a + 32'(ID); end
  always_ff @(posedge clk) c <= chained ^ c;
  always_ff @(posedge clk) begin flag <= lateflag; if (lateflag != flag) sum <= sum + late; end
  assign out = c ^ {sum[30:0], sum[31]} ^ 32'(flag);
endmodule
module t;
  localparam int N = 40;
  logic clk = 0; always #5 clk = ~clk;
  logic [31:0] r = 32'h89abcdef, sum = 0, all, out [0:N-1]; int cyc = 0;
  for (genvar i = 0; i < N; i++) begin : u
    logic [31:0] in; assign in = cyc[8:3] == 6'(i) ? r : 32'(i) + 3;
    unit #(.ID(i)) x(.clk, .r(in), .out(out[i]));
  end
  always_comb begin all = 0; foreach (out[i]) all = {all[30:0], all[31]} ^ out[i]; end
  always_ff @(negedge clk) begin
    r <= {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]}; cyc <= cyc + 1; sum <= {sum[30:0], sum[31]} ^ all;
    if (cyc == 2000) begin $display("IDLE_DELAY %h %h", sum, u[7].x.sum); $finish; end
  end
endmodule
