// Two-state variables take 0 for X and Z (IEEE 1800-2023 6.3.1). A packed
// structure with one four-state member keeps them (7.2.1).
module t;
  typedef struct packed { bit [3:0] a; byte b; } two_t;
  typedef struct packed { bit [3:0] a; logic [3:0] b; } mixed_t;
  typedef enum bit [1:0] { E0, E1 } enum_t;
  function int through(input int x); through = x; endfunction
  function logic [3:0] kept(input logic [3:0] x); kept = x; endfunction
  int rows[4]; logic [3:0] kept_rows[4];
  two_t two; mixed_t mixed; enum_t e; byte part; bit [3:0] high; logic [3:0] low;
  initial begin
    if (rows[1] !== 0 || kept_rows[1] !== 4'bx || two !== 0 || mixed !== 8'bx) $fatal(1, "initial values");
    rows[1] = 32'bz1x; kept_rows[1] = 4'bx01z;
    two = 12'bx1z0_11xz_0101; mixed = 8'bx1z0_11xz; part[3:0] = 4'b1x1z; e = enum_t'(2'bx1);
    if (rows[1] !== 2 || kept_rows[1] !== 4'bx01z) $fatal(1, "elements");
    if (two !== 12'b0100_1100_0101 || mixed !== 8'bx1z0_11xz) $fatal(1, "structures");
    if (part !== 8'b1010 || e !== E1) $fatal(1, "part or enumeration");
    if (through(32'b1xz0) !== 8 || kept(4'b1xz0) !== 4'b1xz0) $fatal(1, "functions");
    {high, low} = 8'bx1x1_x1x1;
    if (high !== 4'b0101 || low !== 4'bx1x1) $fatal(1, "concatenation");
    $display("STOREDTWO_4STATE_OK");
    $finish;
  end
endmodule
