// The first and last positions differ on each axis and use negative indices.
interface link_if;
  int v;
endinterface
module endpoint(interface p[1:0][-1:1]);
  initial begin
    #1;
    if (p[1][-1].v != 17 || p[0][1].v != 61) $stop;
    p[0][0].v = p[1][-1].v + p[0][1].v;
  end
endmodule
module t;
  link_if links[1:0][-1:1]();
  endpoint u(.p(links));
  initial begin
    links[1][-1].v = 17;
    links[0][1].v = 61;
    links[1][0].v = 40;
    #2;
    if (links[0][0].v != 78 || links[1][0].v != 40) $stop;
    $display("SHAPE_OK");
    $finish;
  end
endmodule
