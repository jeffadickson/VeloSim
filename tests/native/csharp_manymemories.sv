// Many small memories, few of them written in one step. Two clocks, wide elements, elements written in parts, several stores to
// one memory in a step, stores by a task, and between them memories that are cleared as a whole or shifted.
module little #(parameter int W = 40, D = 32, CLEARS = 0) (input logic clk, rst, we, input logic [$clog2(D)-1:0] wa, ra, input logic [W-1:0] d, output logic [W-1:0] q);
  logic [W-1:0] mem [0:D-1];
  assign q = mem[ra];
  if (CLEARS) begin
    always_ff @(posedge clk) if (rst) for (int i = 0; i < D; i++) mem[i] <= W'(i); else if (we) mem[wa] <= d;
  end else begin
    initial foreach (mem[i]) mem[i] = W'(~i);
    always_ff @(posedge clk) if (we) mem[wa] <= d;
  end
endmodule
module t;
  logic clk = 0, slow = 0; always #5 clk = ~clk; always #15 slow = ~slow;
  logic [31:0] r = 32'hdeadbeef, sum = 0, fold; logic [39:0] seen [0:79]; int cyc = 0; logic rst = 1;
  for (genvar i = 0; i < 80; i++) begin : m
    little #(.CLEARS(i % 9 == 8)) u(.clk(i % 5 == 4 ? slow : clk), .rst, .we(r[6:0] == 7'(i) || r[13:7] == 7'(i)), .wa(r[18:14]), .ra(r[23:19]), .d({r[7:0], r} ^ 40'(i)), .q(seen[i]));
  end
  logic [99:0] wide [0:99], last [0:2]; logic [31:0] parts [0:7], line [0:15]; logic [15:0] both [0:3], task_mem [0:3];
  logic [99:0] w;
  assign w = wide[r[8:2]] ^ last[1];
  always_comb begin fold = parts[r[2:0]] ^ line[15] ^ {both[r[5:4]], task_mem[r[7:6]]}; foreach (seen[i]) fold = {fold[30:0], fold[31]} + seen[i][31:0] + 32'(seen[i][39:32]); end
  task automatic store(input logic [1:0] at, input logic [15:0] v); task_mem[at] <= v; endtask
  initial begin foreach (wide[i]) wide[i] = 100'(i); foreach (last[i]) last[i] = 0; foreach (parts[i]) parts[i] = i; foreach (line[i]) line[i] = i;
    foreach (both[i]) begin both[i] = 16'(i); task_mem[i] = 16'(~i); end end
  always_ff @(posedge clk) begin
    r <= {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]}; cyc <= cyc + 1; rst <= cyc < 2 || cyc == 500;
    if (r[4]) wide[r[6:0]] <= {r, ~r, r, 4'(cyc)};
    if (r[5]) parts[r[8:6]][r[9]*16 +: 16] <= r[15:0];
    if (r[6]) parts[r[11:9]][7:0] <= r[23:16];               // Perhaps the element above
    line[0] <= r; for (int i = 1; i < 16; i++) line[i] <= line[i-1];
    both[r[1:0]] <= r[15:0]; if (r[7]) both[r[3:2]] <= r[31:16]; // The later store wins
    if (r[8]) store(r[1:0], r[20:5]);
    sum <= {sum[30:0], sum[31]} ^ fold ^ w[31:0] ^ w[99:68];
    if (cyc == 3000) begin $display("MANY_MEMORIES %h %h %h", sum, fold, w); $finish; end
  end
  always_ff @(negedge slow) if (r[10]) last[r[12:11]] <= {r, r, r, r[3:0]};
endmodule
