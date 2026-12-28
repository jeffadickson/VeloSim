// A clock from a process that waits, and arrays that are stored whole at each edge. Such arrays keep their next values in a
// second array, unless a process that waits stores to them at once: that value must not be lost.
module dut(input logic clk, input logic [15:0] x, output logic [31:0] out);
  logic [15:0] line [0:31];                    // Only the clock stores here
  logic [15:0] mixed [0:15];                   // The test bench stores here too, scheduled and at once
  logic [31:0] late [0:7];                     // The test bench schedules stores here
  logic [31:0] delayed [0:7];                  // Stores that arrive later
  logic [15:0] loaded [0:15];                  // The test bench stores here at the start, and then waits
  initial for (int i = 0; i < 32; i++) line[i] = 16'(i * 77);
  initial for (int i = 0; i < 8; i++) begin late[i] = 32'(i); delayed[i] = 32'(i * 3); end
  always_ff @(posedge clk) begin
    line[0] <= x;
    for (int i = 1; i < 32; i++) line[i] <= line[i-1] + 16'(i);
  end
  always_ff @(posedge clk) for (int i = 0; i < 16; i++) mixed[i] <= mixed[(i + 1) % 16] ^ line[i];
  always_ff @(posedge clk) for (int i = 0; i < 16; i++) loaded[i] <= loaded[(i + 5) % 16] + 16'd3;
  always_ff @(posedge clk) for (int i = 0; i < 8; i++) late[i] <= late[(i + 3) % 8] + 32'(line[i]);
  always_ff @(posedge clk) for (int i = 0; i < 8; i++) delayed[i] <= #3 delayed[(i + 1) % 8] + 32'(x);
  always_comb begin
    out = 0;
    for (int i = 0; i < 32; i++) out = {out[30:0], out[31]} ^ 32'(line[i]);
    for (int i = 0; i < 16; i++) out = out + (32'(mixed[i]) ^ (32'(loaded[i]) << 7));
    for (int i = 0; i < 8; i++) out = {out[28:0], out[31:29]} ^ late[i] ^ (delayed[i] << 8);
  end
endmodule

module t;
  logic clk = 0;
  logic [15:0] x = 16'h1234;
  wire [31:0] out;
  dut u(.*);
  task automatic poke(int at, logic [15:0] value);
    #1 u.mixed[at] = value;
  endtask
  initial begin
    for (int i = 0; i < 16; i++) u.loaded[i] = 16'(i * 11);
    for (int i = 0; i < 16; i++) u.mixed[i] = 16'(i);
    repeat (40) begin
      #5 clk = 1;
      #5 clk = 0;
      x = {x[14:0], x[15] ^ x[4]};
    end
    $display("end %h", out);
    $finish;
  end
  initial begin
    #42 u.mixed[3] = 16'hbeef;                 // Between two edges
    #1 $display("%0t %h %h", $time, u.mixed[3], out);
    poke(5, 16'h0f0f);
    #1 $display("%0t %h %h", $time, u.mixed[5], out);
    #20 u.late[2] <= 32'hcafe;
    #1 $display("%0t %h %h", $time, u.late[2], out);
    #10 u.late[7][15:8] <= 8'h5a;
    fork
      #2 u.mixed[0] = 16'h1111;
      #7 u.late[1] <= 32'h2222;
    join
    #1 $display("%0t %h %h %h", $time, u.mixed[0], u.late[1], out);
    // At the edge itself, after the process that made it: both are scheduled, or this one stores first
    @(posedge clk) u.late[4] <= 32'h77;
    #1 $display("%0t %h", $time, u.late[7]);
  end
  always @(negedge clk) if ($time % 50 == 0) $display("%0t %h", $time, out);
endmodule
