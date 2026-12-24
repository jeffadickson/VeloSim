// Unique and priority violations are judged on settled values (IEEE 1800 12.4.2.1),
// and a message in always_comb appears once for each change of its inputs.
module t;
  bit clk; always #5 clk = !clk;
  logic [1:0] sel = 0; logic [1:0] onehot; logic other; logic [3:0] y; string s = "one"; int n, cyc;
  // onehot and other settle in different steps, so a glitch could match both items.
  always_comb onehot = 2'b01 << sel[0];
  always_comb other = ~onehot[0];
  always_comb unique case (1'b1)
    onehot[0]: y = 1;
    other: y = 2;
  endcase
  always_comb $display("sel %0d", sel);
  always_comb unique case (s)
    "one": n = 1;
    "three": n = 3;
  endcase
  always @(posedge clk) begin
    cyc <= cyc + 1;
    sel <= sel + 1;
    if (cyc == 1) s = "three";
    if (cyc == 2 && n != 3) $stop;
    if (cyc == 3) begin $display("SETTLEDCHECKS_OK"); $finish; end
  end
endmodule
