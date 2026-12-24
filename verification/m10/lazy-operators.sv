// VSIM-M10-QUAL-023. Exercise nonconstant vector truth and count calls
// independently of result bits. No assumption about ambiguous arm order.
module t;
  int code, i, calls;
  logic [3:0] v;
  logic [1:0] a, b, selected;
  logic both, either;
  function automatic logic [1:0] tick(input logic [1:0] value);
    calls = calls + 1;
    return value;
  endfunction
  initial begin
    for (code=0; code<256; code++) begin
      for (i=0; i<4; i++) begin
        case ((code >> (2*i)) & 3)
          0: v[i]=1'b0;
          1: v[i]=1'b1;
          2: v[i]=1'bz;
          3: v[i]=1'bx;
        endcase
      end
      a=v[3:2]; b=v[1:0];
      calls=0;
      both=tick(a) && tick(b);
      $write("%b %b %b %0d ",a,b,both,calls);
      calls=0;
      either=tick(a) || tick(b);
      $write("%b %0d ",either,calls);
      calls=0;
      selected=tick(a) ? tick(b) : tick(a);
      $display("%b %0d",selected,calls);
    end
    $finish;
  end
endmodule
