// Every kind of state that a saved model holds. Each clock changes all of it.
module t(input logic clk, input logic [31:0] a, output logic [31:0] sum);
  logic [31:0] count = 0;
  logic [99:0] wide = 1;
  real r = 0.5;
  string text = "";
  int fixed[3];
  int queue[$];
  int dynamic[];
  int by_name[string];
  string names[int];
  bit loop;
  always @* loop = ~loop; // Waits for itself, so it never runs.
  always @(posedge clk) begin
    count <= count + 1;
    wide <= {wide[98:0], wide[99] ^ wide[36]};
    r = r * 1.5;
    text = $sformatf("%s%0d", text, count % 10);
    fixed[count % 3] <= count;
    queue.push_back(count * 3);
    if (queue.size() > 5) void'(queue.pop_front());
    dynamic = new[count % 4 + 1](dynamic);
    dynamic[0] += count;
    by_name[$sformatf("k%0d", count % 4)] = count;
    names[count % 5] = text;
    sum <= sum * 31 + wide[31:0] + $urandom + fixed.sum() + queue.sum() + dynamic.sum() + by_name["k1"] + text.len();
    if (loop) $error("loop ran");
  end
endmodule
