// Conditional and case properties, merged disables and a gated assertion.
module t;
  bit clk;
  always #5 clk = ~clk;
  logic [1:0] sel = 0;
  bit a = 1, b = 1, off, en, ok;
  int cyc;
  int if_pass, if_fail, case_pass, case_fail, inner_pass, inner_fail, gated_pass, gated_fail;

  // Without an else branch an unmatched condition passes.
  a_if: assert property (@(posedge clk) if (sel == 1) 0) if_pass++; else if_fail++;
  // The default is tried last wherever it is written.
  a_case: assert property (@(posedge clk) case (sel) default: 0; 2: 1; endcase)
    case_pass++; else case_fail++;
  property inner;
    @(posedge clk) disable iff (off) not (not (a |-> (a #=# b)));
  endproperty
  a_inner: assert property (inner) inner_pass++; else inner_fail++;
  always @(posedge clk) if (en) assert property (@(posedge clk) ok) gated_pass++; else gated_fail++;

  always @(negedge clk) begin
    cyc++;
    sel = cyc[1:0];
    b = cyc != 4;
    en = cyc == 2 || cyc == 5;
    ok = cyc == 5;
    if (cyc == 7) off = 1;
    if (cyc == 9) begin
      if (if_pass != 7 || if_fail != 2 || case_pass != 2 || case_fail != 7) $stop;
      if (inner_pass + inner_fail == 0 || inner_fail != 1) $stop;
      if (gated_pass != 1 || gated_fail != 1) $stop;
      $display("SVAFORMS_OK");
      $finish;
    end
  end
endmodule
