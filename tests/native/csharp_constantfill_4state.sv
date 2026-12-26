// An arm such as 'x fills the width of its context, also when the condition is constant. Casts of constants to
// two-state types turn x and z into 0.
module t #(parameter bit P = 1);
  typedef bit [5:0] six_t;
  localparam logic [63:0] FROM_Z = longint'(80'bz);
  localparam logic [31:0] MIXED = int'(12'b0z1z0010xx00);
  localparam logic [7:0] KEPT = 8'(6'b1xz001);
  localparam logic [5:0] NAMED = six_t'(6'b1xz001);
  logic [15:0] x, ones, both, nested;
  logic [7:0] b = 8'h5a;
  wire [15:0] bus = P ? 'z : '0;
  initial begin
    x = P ? 'x : '1;
    ones = P ? '1 : 'x;
    both = P ? 'x : 8'h11;
    nested = P ? (P ? 'z : '1) : 8'h11;
    #1;
    if (x !== 16'hxxxx || ones !== 16'hffff || both !== 16'hxxxx || nested !== 16'hzzzz || bus !== 16'hzzzz) $stop;
    if (FROM_Z !== 0 || MIXED !== 32'h220 || KEPT !== 8'b001xz001 || NAMED !== 6'b100001) $stop;
    casez (b)
      P ? 8'h5? : 8'h11: ;
      default: $stop;
    endcase
    $display("CONSTANTFILL_4STATE_OK");
    $finish;
  end
endmodule
