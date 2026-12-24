// Every string literal of a display task is a format, and a null argument prints a space.
module t;
  typedef struct { byte t; real r; real ra[2]; shortreal sa[2]; } reals_t;
  logic [7:0] a = 8'haa;
  string s, text = "x%d";
  reals_t r;
  int i = 1;
  interface_like dummy();
`define LINE_IN(x) \
    x = \
      `__LINE__
  int line;

  initial begin
    $swrite(s, "a=%x", a, " b=%x", a, " c=%0d", a, " d");
    if (s != "a=aa b=aa c=170 d") begin $display("%s", s); $stop; end
    $swrite(s, a, " b=%x", a,, "%%");
    if (s != "170 b=aa %") begin $display("%s", s); $stop; end
    // Only literals are formats, and a literal used as a value is not.
    $swrite(s, text, a, "%s", "%d");
    if (s != "x%d170%d") begin $display("%s", s); $stop; end
    s = $sformatf("%s", "%d");
    if (s != "%d") $stop;

    r.ra[0] = 1.5; r.ra[i] = r.ra[0] * 3;
    r.sa[1] = 2.5;
    if (r.ra[1] != 4.5 || $realtobits(r.ra[0]) != 64'h3ff8000000000000) $stop;
    if (r.ra[i] < 4.25 || int'(r.ra[1]) != 5 || r.sa[i] + 1 != 3.5) $stop;

    `LINE_IN(line);
    if (line != 30) begin $display("%0d", line); $stop; end
    $display("DISPLAYTEXT_OK");
    $finish;
  end
endmodule

interface interface_like;
  int v;
endinterface
