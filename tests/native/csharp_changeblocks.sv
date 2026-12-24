// A block that waits on a whole signal and uses its own earlier result runs once per change.
module t;
  logic [3:0] a = 0; logic en = 0, r = 0;
  wire [3:0] m = en ? a : 4'd0;
  int n = 0, k = 0, p = 0, q = 0, z = 0; int arr[4]; int s; logic [3:0] y;
  always @(m) n++;
  always @(m or r) if (r) k = 0; else k = k + 1;
  always @(m) begin p += 2; end
  always @(m) arr[1] = arr[1] + 1;
  always @(m) begin s = 0; for (int i = 0; i < 4; i++) s = s + m[i]; end
  always @(m, r) case (r) 1: q = 0; default: q = q + 1; endcase
  always @(m) y = ~m;
  initial begin
    #1 n = 0; k = 0; p = 0; q = 0; arr[1] = 0;
    #1 a = 1;
    #1 a = 2;
    #1 en = 1;
    #1 a = 7;
    #1 en = 0;
    #1 a = 7; en = 1;
    #1 if (n != 4 || k != 4 || p != 8 || arr[1] != 4 || q != 4) $stop;
    if (s != 3 || y != 8) $stop;
    $display("CHANGE_BLOCKS_OK");
    $finish;
  end
endmodule
