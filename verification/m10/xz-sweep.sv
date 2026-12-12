module t;
  // Two bits per position encode 0, 1, Z and X in that order.
  int code, i;
  logic [3:0] v;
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
      $display("%b %o %h %0d",v,v,v,v);
    end
    $finish;
  end
endmodule
