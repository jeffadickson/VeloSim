// One statement sets several unrelated variables, and a chain passes through it more than
// once. Taken as a whole it closes a loop, but each variable on its own doesn't. The last
// module can't be split and keeps its loop. The checksum is what every simulator must get.
module picks(input logic [31:0] v, output logic [7:0] out);
  logic first, second, back;
  logic [3:0] other;
  // The second output depends on the first.
  always @(v or back) begin
    first = 1'b0;
    second = 1'b0;
    case (v[2:0])
      3'b001: begin first = v[3]; second = back; end
      3'b010: first = v[4];
      3'b011: second = back ^ v[5];
      3'b100: if (v[6]) second = ~back; else first = v[7];
      3'b101, 3'b110: begin
        if (v[8]) begin first = 1'b1; end
        second = v[9] & back;
      end
      default: begin first = v[10]; second = v[11]; end
    endcase
  end
  assign back = first ^ v[12];
  assign other = {second, first, back, v[0]};
  assign out = {other, ~other};
endmodule
module parts(input logic [31:0] v, output logic [15:0] out);
  // Pieces of buses as targets, three steps through one statement, no default.
  logic [7:0] a, b, c, da, db;
  always_comb
    if (v[0]) begin
      a = v[8:1];
      b[3:0] = da[3:0];
      b[7:4] = da[7:4] + 4'd1;
      c = db ^ 8'h5a;
    end else if (v[1] && v[2]) begin
      c = db;
      b = da;
      a = v[16:9];
    end else begin
      a = 8'd1; b = da << 1; c[7:4] = db[3:0]; c[3:0] = 4'(v[20:17]);
      c[v[23:21]] = db[7];
    end
  assign da = a + 8'd3;
  assign db = b ^ {b[6:0], b[7]};
  assign out = {c, a ^ b};
endmodule
module holds(input logic [31:0] v, output logic [7:0] out);
  // Latches: a copy must not touch the variable that keeps its value.
  logic [3:0] x, y, step;
  always_latch
    if (v[5]) begin
      x = v[3:0];
      if (v[6]) y = step;
    end else if (v[7]) y = ~step;
  assign step = x + 4'd1;
  assign out = {x, y};
endmodule
module whole(input logic [31:0] v, output logic [7:0] out);
  // The second assignment reads the first target.
  logic [3:0] p, q, r;
  always_comb
    if (v[0]) begin p = v[4:1]; q = p ^ r; end
    else begin p = v[8:5]; q = r; end
  assign r = p + 4'd2;
  assign out = {p, q};
endmodule
module t;
  logic clk = 0;
  logic [31:0] v = 32'h1234567, sum = 0;
  logic [7:0] o1, o3, o4;
  logic [15:0] o2;
  int cycle = 0;
  picks d1(.v, .out(o1));
  parts d2(.v, .out(o2));
  holds d3(.v, .out(o3));
  whole d4(.v, .out(o4));
  always #5 clk = ~clk;
  always @(negedge clk) begin
    cycle = cycle + 1;
    if (cycle > 40) sum = {sum[30:0], sum[31]} ^ {o1, o2, o3} ^ {24'd0, o4};
    v <= {v[30:0], v[31] ^ v[21] ^ v[1] ^ v[0]};
    if (cycle == 1000) begin
      $display("SPLIT %h", sum);
      $finish;
    end
  end
endmodule
