// A loop with little text and many rounds is a lot of work. Cheap logic that reads its result, and changes at every
// clock, must not make it run again.
module t;
  logic clk = 0; logic [31:0] file[32]; logic [4:0] rd = 0; logic [31:0] found; logic [7:0] cyc = 0, fsm = 0; logic [31:0] out; logic [7:0] next;
  initial foreach (file[i]) file[i] = i * 32'h1234567;
  always_comb begin
    found = 0;
    for (int k = 0; k < 16; k++) for (int i = 0; i < 32; i++) if (rd == 5'(i + k)) found = found ^ (file[i] >> k);
  end
  assign out = found ^ {4{fsm}};
  assign next = fsm + 8'd3 + {7'd0, found[0]};
  always @(posedge clk) begin cyc <= cyc + 1; fsm <= next; if (cyc % 16 == 5) begin rd <= rd + 7; file[rd] <= out; end end
  initial begin
    for (int i = 0; i < 100; i++) begin #5 clk = 1; #5 clk = 0; if (i % 7 == 0) $display("%0d %h %h %h", i, out, next, found); end
    $finish;
  end
endmodule
