// Invalid call argument forms and invalid net aliases must fail loudly at elaboration.
module t;
  wire [7:0] w8;
  wire [15:0] w16;
  logic [7:0] v8;
  int r;

  function automatic int f(int a, int b = 1);
    return a + b;
  endfunction

  alias w8 = w16;
  alias v8 = w8;

  initial begin
    r = f(.b(2));
    r = f(.a(1), .a(2));
    r = f(.bogus(3));
  end
endmodule
