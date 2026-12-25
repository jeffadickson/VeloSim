// Paths and bit ranges through arrays in constraints that the general solver draws.
package element_types;
  class F; rand bit [63:0] value; endclass
  class S; rand F value; int index; function new; value = new; endfunction endclass
  class B; rand S scratch[4]; rand S one; function new; one = new; foreach (scratch[i]) scratch[i] = new; endfunction endclass
endpackage
module array_paths; import element_types::*;
  B m = new;
  bit done;
  initial begin
    if (!m.randomize() with { scratch[2].value.value == 32'h77; one.value.value < 5; }) $stop;
    if (m.scratch[2].value.value != 32'h77 || m.one.value.value >= 5) $stop;
    if (!m.randomize() with { foreach (scratch[i]) scratch[i].value.value == i + 3; }) $stop;
    foreach (m.scratch[i]) if (m.scratch[i].value.value != i + 3) $stop;
    m.scratch[1].index = 6; m.scratch[3].index = 7; m.one.index = 1;
    if (!m.randomize() with { one.value.value == m.scratch[1].index + scratch[3].index; foreach (scratch[i]) (scratch[i].index == 6) -> scratch[i].value.value[7:4] == scratch[i].index; scratch[0].value.value < scratch[3].value.value; }) $stop;
    if (m.one.value.value != 13 || m.scratch[1].value.value[7:4] != 6 || m.scratch[0].value.value >= m.scratch[3].value.value) $stop;
    done = 1;
  end
endmodule

module nested_bits;
  class F; rand bit [31:0] value; bit [31:0] st; endclass
  class S; rand F value; rand bit [31:0] flat; int index; function new; value = new; endfunction endclass
  class B; rand S scratch[4]; rand S one; rand bit [7:0] words[3]; rand bit [5:0] flags; function new; one = new; foreach (scratch[i]) scratch[i] = new; endfunction endclass
  B m = new;
  bit done;
  initial begin
    if (!m.randomize() with { one.value.value[7:4] == 3; }) $stop;
    if (!m.randomize() with { scratch[1].flat[7:4] == 3; }) $stop;
    if (!m.randomize() with { scratch[1].value.value[7:4] == 3; }) $stop;
    if (!m.randomize() with { scratch[1].value.value[4] == 1; }) $stop;
    if (!m.randomize() with { scratch[1].value.value[4+:2] == 1; }) $stop;
    if (!m.randomize() with { one.value.value[4+:2] == 1; }) $stop;
    if (!m.randomize() with { one.flat == scratch[1].value.st[4+:2]; }) $stop;
    if (m.one.flat != 0) $stop;
    if (!m.randomize() with { scratch[0].value.value[7:4] == 9; scratch[1].value.value[3+:2] == 2; scratch[2].flat[9:2] == 8'h5a; one.value.value[5] == 1; one.flat[8-:4] == scratch[3].value.value[3:0]; scratch[3].value.value[3:0] == 6; words[1][7:4] == 5; words[2][0]; flags[3:1] == 2; }) $stop;
    if (m.scratch[0].value.value[7:4] != 9 || m.scratch[1].value.value[3+:2] != 2 || m.scratch[2].flat[9:2] != 8'h5a || !m.one.value.value[5] || m.one.flat[8:5] != 6) $stop;
    if (m.words[1][7:4] != 5 || !m.words[2][0] || m.flags[3:1] != 2) $stop;
    done = 1;
  end
endmodule

module element_bits;
  class B; rand bit [7:0] words[3]; rand bit [15:8] odd[2]; rand bit [7:0] x; int k = 2;
    constraint c { words[1][7:4] == 5; words[k][0]; !words[0][x[2:0]]; x > 3; odd[1][15:12] == 7; odd[0][k + 7]; words[2][2+:3] == 6; foreach (words[i]) words[i][7] == 0; words[0][7:0] > 5; words[0] == x; } endclass
  B m = new;
  bit done;
  initial begin
    repeat (20) begin
    if (!m.randomize()) $stop;
    if (m.words[1][7:4] != 5 || !m.words[2][0] || m.words[0][m.x[2:0]] || m.odd[1][15:12] != 7 || !m.odd[0][9] || m.words[2][4:2] != 6 || m.words[0][7] || m.words[0] != m.x || m.x < 6) $stop;
    end
    done = 1;
  end
endmodule

module csharp_solverelements;
  array_paths a0();
  nested_bits n1();
  element_bits e2();
  initial begin
    #1;
    if (!(a0.done && n1.done && e2.done)) $stop;
    $display("SOLVERELEMENTS_OK"); $finish;
  end
endmodule
