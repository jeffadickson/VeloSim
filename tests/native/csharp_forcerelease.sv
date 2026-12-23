module sub_force(input logic [7:0] in_v, output logic [7:0] out_v);
  logic [7:0] subvar = 8'h00;
  wire [7:0] subnet = in_v ^ 8'h0f;
  assign out_v = subnet;
endmodule

module t;
  parameter int P_MTM = (10:20:30);
  localparam logic [7:0] LP_MTM = (8'h11:8'h2a:8'hff);
  localparam string STR_MTM = ("min":"typ":"max");

  logic [((1:4:8)-1):0] vec_mtm;
  logic [7:0] x = 8'h01;
  logic [7:0] src_a = 8'h12;
  logic [7:0] src_b = 8'h34;
  logic [7:0] target = 8'h00;
  logic [7:0] sub_in = 8'ha0;
  wire [7:0] wn = src_a;
  wire [7:0] sub_out;
  logic [3:0] n1 = 4'h1, n2 = 4'h2;
  logic [3:0] slc = 4'b1001;
  logic [7:0] rt_mtm;
  string txt;

  sub_force u0(.in_v(sub_in), .out_v(sub_out));

  initial begin
    if (P_MTM != 20) $stop;
    if (LP_MTM != 8'h2a) $stop;
    if ($bits(vec_mtm) != 4) $stop;
    txt = STR_MTM;
    if (txt != "typ") $stop;
    rt_mtm = (8'd1 : src_a + 8'd5 : 8'd99);
    if (rt_mtm != 8'h17) $stop;

    force x = 8'h33;
    force wn = 8'h77;
    force {n1, n2} = 8'ha5;
    force slc[2:1] = 2'b10;
    force u0.subvar = 8'hbe;
    force u0.subnet = 8'hef;
    #1;
    if (x != 8'h33 || wn != 8'h77) $stop;
    if (n1 != 4'ha || n2 != 4'h5) $stop;
    if (slc != 4'b1101) $stop;
    if (u0.subvar != 8'hbe || sub_out != 8'hef) $stop;
    x = 8'h44;
    #1;
    if (x != 8'h33) $stop;

    release x;
    release wn;
    release {n1, n2};
    release slc[2:1];
    release u0.subvar;
    release u0.subnet;
    #1;
    if (x != 8'h33) $stop;
    if (wn != src_a) $stop;
    if (sub_out != (sub_in ^ 8'h0f)) $stop;

    force target = src_a;
    src_a = 8'h56;
    #1;
    if (target != 8'h56 || wn != 8'h56) $stop;

    force target = src_b;
    src_a = 8'h11;
    src_b = 8'h78;
    #1;
    if (target != 8'h78) $stop;

    force target = 8'hcc;
    src_b = 8'h22;
    #1;
    if (target != 8'hcc) $stop;

    release target;
    src_b = 8'h99;
    #1;
    if (target != 8'hcc) $stop;

    $display("FORCERELEASE_OK");
    $finish;
  end
endmodule
