// Storing the value that an element already has wakes nothing, and a real change always does.
module t;
  logic clk = 0; logic [7:0] m[16]; logic [99:0] w[8]; logic signed [4:0] sm[4]; logic [2:0] a = 0; logic [7:0] d = 0; int cyc = 0;
  logic [7:0] smo; logic [99:0] swo; logic [31:0] parts[4]; logic [31:0] po; logic [7:0] ss;
  logic [255:0] keys[2]; logic [255:0] ko; // Stores to parts of wide elements
  initial begin foreach (m[i]) m[i] = 0; foreach (w[i]) w[i] = 0; foreach (sm[i]) sm[i] = -5'sd1; foreach (parts[i]) parts[i] = 0; foreach (keys[i]) keys[i] = 0; end
  always_comb begin smo = 0; foreach (m[i]) smo = smo * 3 + m[i]; end
  always_comb begin swo = 0; foreach (w[i]) swo = (swo << 3) ^ w[i]; end
  always_comb begin po = 0; foreach (parts[i]) po = po * 5 + parts[i]; end
  always_comb begin ss = 0; foreach (sm[i]) ss = ss * 5 + 8'(sm[i]); end
  always_comb ko = keys[0] ^ (keys[1] << 1);
  always @(posedge clk) begin
    for (int i = 0; i < 8; i++) keys[a[0]][i*32+:32] <= i == int'(a) && cyc % 4 == 1 ? {4{d}} : keys[a[0]][i*32+:32];
    for (int i = 0; i < 16; i++) m[i] <= i == {1'b0, a} && cyc % 3 == 0 ? d : m[i];
    m[3] <= 8'h77; m[3] <= m[3];             // The second one wins
    if (cyc % 5 == 0) begin w[a] <= {d, 92'(cyc)}; w[a] <= w[a] ^ 100'h1; end else w[a] <= w[a];
    parts[a[1:0]][15:8] <= cyc % 4 == 0 ? d : parts[a[1:0]][15:8];
    sm[a[1:0]] <= cyc % 6 == 0 ? 5'(d) : sm[a[1:0]];
  end
  initial begin
    repeat (60) begin #5 clk = 1; #5 clk = 0; cyc++; a = a + 3; d = d * 5 + 8'h31; #1 $display("%0d %h %h %h %h %h", cyc, smo, swo, po, ss, ko); end
    $finish;
  end
endmodule
