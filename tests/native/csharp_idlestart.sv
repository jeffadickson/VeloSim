// Registers that initial blocks store to as well: at time 0, after a delay, and in the middle of the run. The process that owns such a
// register has to run at the next edge even if nothing that it reads has changed.
module unit #(parameter int ID = 0) (input logic clk, rst, input logic [31:0] r, output logic [31:0] out);
  logic [31:0] a, b, fixed; logic [63:0] wide; logic [7:0] mem [0:3]; logic flag = 0;
  always_ff @(posedge clk or posedge rst) if (rst) a <= 32'(ID); else a <= r ^ 32'h55;
  always_ff @(posedge clk) begin b <= r + 32'(ID); if (r[2]) mem[r[1:0]] <= r[15:8]; end
  always_ff @(posedge clk) begin wide <= {r, ~r}; flag <= r[3]; if (r == 32'(ID) + 3) fixed <= r; end
  initial if (rst) a = 32'(ID);
  initial begin b = 32'h1111 + 32'(ID); foreach (mem[i]) mem[i] = 8'(ID + i); wide = 64'(ID); fixed = 32'(ID); end
  initial begin
    #(302 + 10 * ID); b = 32'hdead0000 + 32'(ID); wide[40:20] = 21'h12345; #400 a = 32'hbeef0000; fixed = fixed + 1; mem[1] = 8'h77;
    repeat (3 + ID % 5) @(negedge clk);
    #1
    flag = ~flag; b[7:0] = 8'h5a; #1001 fixed = 32'(ID) * 7; wide = '1;
  end
  assign out = r ^ a ^ {b[30:0], b[31]} ^ wide[63:32] ^ wide[31:0] ^ {fixed[28:0], fixed[31:29]} ^ {mem[0], mem[1], mem[2], mem[3]} ^ 32'(flag);
endmodule
module t;
  localparam int N = 40;
  logic clk = 0, rst = 1; always #5 clk = ~clk;
  logic [31:0] r = 32'h89abcdef, sum = 0, all, out [0:N-1]; int cyc = 0;
  for (genvar i = 0; i < N; i++) begin : u
    logic [31:0] in; assign in = cyc[9:4] == 6'(i) ? r : 32'(i) + 3;
    unit #(.ID(i)) x(.clk, .rst, .r(in), .out(out[i]));
  end
  initial begin #12 rst = 0; #2001 rst = 1; #3 rst = 0; end
  always_comb begin all = 0; foreach (out[i]) all = {all[30:0], all[31]} ^ out[i]; end
  always_ff @(negedge clk) begin
    r <= {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]}; cyc <= cyc + 1; sum <= {sum[30:0], sum[31]} ^ all;
    if (cyc == 2000) begin $display("IDLE_START %h %h", sum, u[7].x.b); $finish; end
  end
endmodule
