// Start values of a subroutine's own variables and of arrays, arguments that a body assigns, and size casts of operators.
module csharp_ownvalues_4state(input logic clk);
  typedef struct packed {logic [3:0] a, b;} pair_t;
  int cyc = 0;
  logic [7:0] zeros [3] = '{default: '0};
  logic [7:0] items [4] = '{1, 2, 3, 4};
  pair_t pairs [2:1] = '{'{4'h1, 4'h2}, '{default: 4'h5}};
  logic signed [7:0] grid [0:1][1:0] = '{'{-1, -2}, '{default: -3}};
  int counts [2] = '{7, 8};
  logic [3:0] unset [2];
  logic [1:0] low = 2'b10;

  function automatic logic [7:0] start(input logic [3:0] a);
    logic [7:0] sum = a + 8'h10;
    logic [7:0] twice = sum * 2;
    logic [7:0] none;
    begin
      automatic logic [7:0] inner = twice + 1;
      sum = inner;
    end
    return cyc == 2 ? none : sum;
  endfunction

  function automatic logic [7:0] shifted(input logic [7:0] v, input logic [7:0] same);
    v ^= v << 3; v += 1;
    return v ^ same;
  endfunction

  task automatic show(input logic [7:0] v);
    logic [7:0] next = v + 1;
    v = next + 1;
    $display("task %h %h", v, next);
  endtask

  always @(posedge clk) begin
    cyc <= cyc + 1;
    $display("%0d start %h %h shifted %h %h", cyc, start(4'(cyc)), start(4'hf), shifted(8'(cyc), 8'h1), shifted(8'h81, 8'(cyc)));
    show(8'(cyc));
    $display("cast %h %h %h", 8'(~low), 8'(low - 2'd3), 4'(8'hf0 + low));
    if (cyc == 0) begin
      $display("%h %h %h | %h %h %h %h", zeros[0], zeros[1], zeros[2], items[0], items[1], items[2], items[3]);
      $display("%h %h | %0d %0d %0d %0d | %0d %0d | %b", pairs[2], pairs[1], grid[0][1], grid[0][0], grid[1][1], grid[1][0], counts[0], counts[1], unset[1]);
    end
    if (cyc == 2) $finish;
  end
endmodule
