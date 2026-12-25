// A settle loop in which a block writes a default first and calls a function that has arrays of its own.
module t;
  logic [7:0] a = 0, table_[4], x[4];
  logic [1:0] at = 1;
  function automatic logic [7:0] look(input logic [7:0] v);
    logic [7:0] m[string]; logic [7:0] f[2];
    m["k"] = v + 1; f[at[0]] = v; f[!at[0]] = m["k"];
    return f[1] ^ f[0] ^ v;
  endfunction
  always_comb begin
    table_ = '{default: 8'h0};
    table_[at] = look(a);
    table_[at + 2'd1] = x[at];
  end
  always_comb begin
    x = table_;
    x[at + 2'd2] = x[at + 2'd1] + 8'd1;
  end
  initial begin
    repeat (3) begin #1 a = a + 3; at = at + 1; end
    #1 $display("%h %h %h %h, %h %h %h %h", table_[0], table_[1], table_[2], table_[3], x[0], x[1], x[2], x[3]);
    $finish;
  end
endmodule
