// Powers of two and wide constant tables, against values calculated without them.
module t;
  // Entry i of each table is i * 7 + 3, in rows of 8 and of 37 bits.
  function automatic logic [2047:0] bytes();
    for (int i = 0; i < 256; i++) bytes[8*i +: 8] = 8'(i * 7 + 3);
  endfunction
  function automatic logic [591:0] rows();
    for (int i = 0; i < 16; i++) rows[37*i +: 37] = 37'(i * 7 + 3) << 20;
  endfunction
  localparam logic [255:0][7:0] Bytes = bytes();
  localparam logic [2047:0] Flat = bytes();
  localparam logic [15:0][36:0] Rows = rows();
  localparam logic [255:0] Flags = 256'h8000_0000_0000_0001_0000_0000_0000_0000_ffff_0000_0000_0000_0000_0000_0000_0010;
  logic clk = 0;
  logic [7:0] n = 0;
  logic [7:0] element, flat;
  logic [36:0] row;
  logic [255:0] masked;
  logic [31:0] up;
  logic signed [31:0] down;
  logic [3:0] narrow;
  logic [63:0] full;
  logic signed [6:0] e;
  logic [63:0] expected;
  assign element = Bytes[n];
  assign flat = Flat[8*n +: 8];
  assign row = Rows[n[3:0]];
  assign masked = {4{56'd0, n}} & Flags;
  assign e = n[6:0];
  assign up = 2 ** n;
  assign down = 2 ** e;
  assign narrow = 4'd2 ** n[2:0];
  assign full = 64'd2 ** n;
  always #5 clk = ~clk;
  always @(posedge clk) n <= n + 1;
  always @(negedge clk) begin
    if (element !== 8'(n * 7 + 3) || flat !== element) begin $display("element %0d %h %h", n, element, flat); $stop; end
    if (row !== 37'(n[3:0] * 7 + 3) << 20) begin $display("row %0d %h", n, row); $stop; end
    if (masked !== {63'd0, n[0], 64'd0, 64'd0, 59'd0, n[4], 4'd0}) begin $display("masked %0d %h", n, masked); $stop; end
    expected = n > 63 ? 0 : 64'd1 << n;
    if (up !== expected[31:0] || full !== expected || narrow !== 4'(8'd1 << n[2:0])) begin $display("up %0d %h %h %h", n, up, full, narrow); $stop; end
    expected = e < 0 ? 0 : 64'd1 << e;
    if (down !== expected[31:0]) begin $display("down %0d %h", e, down); $stop; end
    if (2 ** 8 - 1 != 255 || 2'sd1 ** 3 != 1 || (-2) ** 3 != -8) $stop;
    if (n == 255) begin $display("TABLES_OK"); $finish; end
  end
endmodule
