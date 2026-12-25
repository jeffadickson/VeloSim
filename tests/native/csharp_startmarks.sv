// Initial blocks that store into what other logic reads, and read logic that follows from what they or others stored.
// Only the logic behind each one's own variables runs after it.
module unit #(parameter int N = 0) (input logic clk, input logic [31:0] from, output logic [31:0] to);
  logic [31:0] a, b, c, mem [4]; logic [31:0] mix, deep, early, late, table_;
  assign mix = a ^ (b << 3) ^ from;
  assign deep = mix * 32'h9e3779b1 + c;
  always_comb table_ = mem[0] ^ mem[1] ^ {mem[2][15:0], mem[3][15:0]};
  initial a = 32'(N) * 7;
  initial begin early = deep; b = early + 1; late = deep; c = mix; end
  initial begin for (int i = 0; i < 4; i++) mem[i] = 32'(i * N); late = late ^ table_; end
  initial if (deep[0]) c = c + table_; else a = a + 1;
  assign to = deep ^ early ^ late ^ table_;
  always @(posedge clk) begin a <= to; if (from[1]) mem[from[3:2]] <= deep; end
endmodule
class note; int kept[$]; function void add(int x); kept.push_back(x); endfunction endclass
module t;
  localparam int N = 40;
  logic clk = 0; logic [31:0] chain [N + 1]; logic [31:0] seen, first;
  int changes = 0; note n;
  assign chain[0] = 32'h1234;
  for (genvar i = 0; i < N; i++) begin : u unit #(.N(i)) x(.clk, .from(chain[i]), .to(chain[i + 1])); end
  initial first = chain[N];
  initial begin n = new; n.add(int'(chain[N])); seen = chain[N / 2]; end
  always @(chain[N]) changes++;
  initial begin
    #1 $display("%h %h %h %0d", first, seen, chain[N], n.kept.size());
    repeat (50) begin #5 clk = 1; #5 clk = 0; end
    $display("%h %h", chain[N], chain[N / 2]);
    $finish;
  end
endmodule
