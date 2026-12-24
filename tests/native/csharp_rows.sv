// VSIM-M10-QUAL-193. Distinct row lengths, selected storage and
// unchanged neighboring values must survive selected-element draws.
class Grid;
  logic [7:0] dyn[][];
  function new();
    dyn=new[3];
    foreach(dyn[i]) dyn[i]=new[i+1];
  endfunction
endclass
module t;
  initial begin
    automatic Grid g=new;
    g.dyn[0][0]=99;
    g.dyn[1][1]=101;
    g.dyn[2][0]=103;
    repeat (16) begin
      if (!std::randomize(g.dyn[2][2]) with {g.dyn[2][2] inside {[51:55]};}) $stop;
      if (g.dyn[2][2]<51 || g.dyn[2][2]>55) $stop;
      if (g.dyn[0][0]!=99 || g.dyn[1][1]!=101 || g.dyn[2][0]!=103) $stop;
      if (std::randomize(g.dyn[1][2]) with {g.dyn[1][2] inside {[1:2]};}) $stop;
    end
    $display("ROWS_OK");
    $finish;
  end
endmodule
