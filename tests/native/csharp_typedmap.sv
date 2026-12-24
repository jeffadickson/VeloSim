// Distinct handle objects can have identical fields. A paired key also
// needs both limbs, even if the inner word happens to be small.
class Key;
  int value;
endclass
module t;
  int by_id[Key], copy[Key], positions[int];
  logic [31:0] grid[logic [31:0]][logic [63:0]];
  initial begin
    automatic Key a = new;
    automatic Key b = new;
    int i;
    by_id[a] = 4;
    copy[b] = 4;
    if (by_id == copy || by_id.exists(b)) $stop;
    copy.delete(b);
    copy[a] = 4;
    if (by_id != copy || copy[a] != 4) $stop;
    grid[5][8] = 17;
    grid[6][8] = 18;
    grid[5][64'h100000008] = 19;
    if (grid[5][8] != 17 || grid[6][8] != 18 || grid[5][64'h100000008] != 19) $stop;
    // Upstream's finish-only check misses a dropped postincrement.
    i = 60;
    positions[i++] = 600;
    positions[i++] = 601;
    if (i != 62 || positions.size() != 2 || positions[60] != 600 || positions[61] != 601) $stop;
    positions[--i] = 7;
    positions[i--] = 8;
    if (i != 60 || positions[61] != 8) $stop;
    positions[++i] = 9;
    if (i != 61 || positions[61] != 9) $stop;
    $display("TYPED_MAP_OK");
    $finish;
  end
endmodule
