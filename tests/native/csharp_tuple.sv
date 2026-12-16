// VSIM-M10-QUAL-172. Distinguish loop identity, wide writes and atomic
// failure from a draw that returns 1 without updating the requested slots.
class Header;
  bit [7:0] code;
  int keep;
endclass
module t;
  Header h;
  bit [7:0] code;
  bit [94:0] data[3:1];
  bit [30:0] tag[2];
  int i, n, ok;
  int src[2], dst[2];
  initial begin
    h=new;
    h.keep=9;
    i=71;
    n=0;
    foreach (data[i]) data[i]='1;
    ok=std::randomize(data) with { foreach (data[j]) {
      data[j] >= 95'd4294967296;
      data[j] < 95'd4294967297;
    }};
    if (!ok || i!=71) $stop;
    foreach (data[i]) begin
      if (data[i]!=95'd4294967296) $stop;
      ok=std::randomize(data[i]) with { data[i] >= 95'd5; data[i] < 95'd6; };
      if (!ok || data[i]!=5) $stop;
      n++;
    end
    if (i!=71 || n!=3) $stop;
    ok=std::randomize(data) with { foreach (data[k]) { data[k] < 95'd0; }};
    if (ok || data[1]!=5 || data[2]!=5 || data[3]!=5) $stop;
    tag[0]=17;
    ok=std::randomize(code,h.code,tag[1]) with {
      code >= 8'd250; h.code > code; tag[1] > 31'(h.code); tag[1] < 31'd253;
    };
    if (!ok || code!=250 || h.code!=251 || tag[1]!=252 || tag[0]!=17) $stop;
    ok=std::randomize(code,h.code) with {code > h.code; h.code >= code;};
    if (ok || code!=250 || h.code!=251) $stop;
    src[1]=-21;
    void'(std::randomize(dst[0]) with { dst[0]==src[1]; });
    if (dst[0]!=-21) $stop;
    repeat (8) begin
      ok=std::randomize(code,h.code);
      if (!ok || h.keep!=9) $stop;
      if (code!=250 && h.code!=251) n++;
    end
    if (n==3) $stop;
    $display("TUPLE_OK");
    $finish;
  end
endmodule
