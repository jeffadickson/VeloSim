// $past of values over 64 bits, with an enable, skipped arguments, signs and the relatives of $past.
module t;
  logic clk = 0; always #5 clk = ~clk;
  int cyc = 0, good = 0, bad = 0, held = 0, broken = 0;
  logic [255:0] v = 7, kept = 0; logic en = 0;
  logic signed [99:0] s = -5; logic signed [7:0] b = -3; logic signed [129:0] wide;
  logic [255:0] all[$], enabled[$]; logic signed [99:0] olds[$];
  function automatic void check(bit ok); if (ok) good++; else bad++; endfunction
  always_ff @(posedge clk) begin
    cyc <= cyc + 1; v <= {v[250:0], v[255:251]} ^ 256'(cyc); en <= cyc % 3 != 1; s <= cyc[1] ? -(s <<< 1) + 7 : s; b <= b - 7;
    wide = $past(s);
    if (cyc >= 1) check(wide == 130'(olds[$]) && $past(b) == 8'(-3 - 7 * (cyc - 1)) && ($past(b) < 0) == (8'(-3 - 7 * (cyc - 1)) > 8'd127));
    if (cyc >= 9) begin
      check($past(v) == all[cyc - 1]); check($past(v, 2) == all[cyc - 2]); check($past(v, 9) == all[cyc - 9]);
      check($past(v, 5) >> 100 == all[cyc - 5] >> 100); check($past(v ^ 256'(cyc), 3) == (all[cyc - 3] ^ 256'(cyc - 3)));
      check($stable(s) == (s == olds[$])); check($changed(v)); check($rose(v) == (v[0] && !all[cyc - 1][0])); check($fell(v) == (!v[0] && all[cyc - 1][0]));
      check($past(v, 2, en) == enabled[enabled.size() - 2]); check($past(v, , en) == enabled[enabled.size() - 1]); check($past(v, , ) == all[cyc - 1]);
    end
    all.push_back(v); olds.push_back(s); if (en) begin enabled.push_back(v); kept <= v; end
    if (cyc == 60) begin $display("PAST_ENABLE %0d %0d %0d %0d", good, bad, held, broken); $finish; end
  end
  assert property (@(posedge clk) cyc > 9 |-> $past(v, 1, en) == kept && v == ((($past(v) << 5) | ($past(v) >> 251)) ^ 256'($past(cyc)))) held++; else broken++;
endmodule
