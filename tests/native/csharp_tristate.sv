// Nets keep track of the bits that nobody drives, through ports, interfaces,
// selects, strengths and hierarchical references.
`define check(got, want) if ((got) !== (want)) begin \
  $display("line %0d: %h %h", `__LINE__, got, want); $stop; end
`define yes(cond) if (!(cond)) begin $display("line %0d", `__LINE__); $stop; end

module drive #(parameter W = 100) (inout [W-1:0] io, input en, input [W-1:0] d);
  assign io = en ? d : 'z;
endmodule
module leaf (inout p, input en, input v);
  bufif1 (p, v, en);
endmodule
module bank (inout [3:0] q, input [3:0] en, input [3:0] v);
  for (genvar i = 0; i < 4; ++i) begin : g
    leaf l (.p(q[i]), .en(en[i]), .v(v[i]));
  end
endmodule
module pair (inout [7:0] q, input [7:0] en, input [7:0] v);
  bank low (q[3:0], en[3:0], v[3:0]);
  bank high (q[7:4], en[7:4], v[7:4]);
endmodule
module loose (output open, output logic settled, inout [1:0] half);
  assign half[0] = 1'b1;
endmodule
module rows (output logic [3:0] r [2]);
  assign r[0] = 4'h3;
  assign r[1] = 4'hc;
endmodule
module reader (output logic [7:0] seen);
  assign seen = $root.t.bus;
endmodule
interface wires;
  tri [7:0] d;
  tri1 ack;
  logic oe = 0;
  assign d = oe ? 8'h3c : 'z;
endinterface
module device #(parameter logic [7:0] V = 1) (wires w, input en);
  assign w.d = en ? V : 'z;
  bufif1 (w.ack, 1'b0, en);
endmodule

module t;
  integer forced, active, d0, d1, dx, multiple, which = 70;
  tri [71:0] observed;
  assign observed[70] = e0 ? 1'b0 : 1'bz;
  assign observed[70] = e1 ? 1'b1 : 1'bz;
  assign observed[4] = 1'b1;
  task check_drivers(input int f, z, o);
    begin
      multiple = $countdrivers(observed[which], forced, active, d0, d1, dx);
      if (multiple != (z+o > 1) || forced != f || active != z+o || d0 != z || d1 != o || dx != 0)
        $fatal(1, "driver counts %d %d %d %d %d %d", multiple, forced, active, d0, d1, dx);
    end
  endtask
  logic e0 = 0, e1 = 0;
  logic [7:0] en = 0;
  logic [2:0] at = 3;

  // Wide net, and the same drivers on a pulled one.
  tri [99:0] wide;
  tri1 [99:0] pulled;
  drive w0 (wide, e0, 100'h123456789abcdef0123456789);
  drive w1 (.io(wide), .en(e1), .d(100'hfedcba9876543210fedcba987));
  drive w2 (pulled, e0, 100'h123456789abcdef0123456789);

  // Gates two levels down drive slices of one bus.
  wire [7:0] bus;
  wire [3:0] upper, lower;
  tri0 [7:0] grounded;
  pair p0 (bus, en, 8'ha5);
  pair p1 ({upper, lower}, en, 8'ha5);
  bank p2 (grounded[7:4], en[3:0], 4'h5);
  wire [7:0] copy = bus;
  wire [7:0] turned = {bus[3:0], bus[7:4]};
  wire [7:0] picked = e1 ? 8'h3c : bus;
  logic [7:0] seen;
  reader r0 (seen);

  // Wired nets, strengths and constants.
  wor [3:0] any;
  wand [3:0] all;
  assign any = e0 ? 4'h5 : 'z;
  assign any = e1 ? 4'h3 : 'z;
  assign all = e0 ? 4'h5 : 'z;
  assign all = e1 ? 4'h3 : 'z;
  wire feeble, open_drain;
  assign (weak1, highz0) feeble = e0;
  assign (highz1, strong0) open_drain = e0;
  pullup (open_drain);
  wire [7:0] ones, zeros;
  assign (strong0, strong1) ones = '1;
  assign (weak0, weak1) ones = '0;
  assign (pull0, pull1) zeros = '0;
  assign (weak0, weak1) zeros = '1;

  // Bits without any connection.
  wire open, settled, dangling;
  wire [1:0] half;
  wire [3:0] part;
  pullup (open);
  loose l0 (open, settled, half);
  assign part[1:0] = 2'b01;

  // An unpacked array spread over slices of a net with another driver.
  wire [8:0] spread;
  rows a0 (.r({spread[7:4], spread[3:0]}));
  assign spread[8] = e0 ? 1'b1 : 1'bz;

  wires i0 ();
  device #(8'h81) d0 (i0, e0);
  device #(8'h18) d1 (.w(i0), .en(e1));

  task floating;
    `yes(wide === 'z && wide[50] === 1'bz)
    `yes(pulled === '1)
    `yes(bus === 8'bz && copy === 8'bz && turned === 8'bz && seen === 8'bz)
    `yes(bus[at] === 1'bz && bus[at+:2] === 2'bzz)
    `check(grounded, 8'h00)
    `yes(any === 'z && all === 'z && feeble === 1'bz)
    `check(open_drain, 1'b0)
    `yes(i0.d === 'z && i0.ack === 1'b1)
  endtask

  initial begin
    #1;
    check_drivers(0,0,0);
    which = 4;
    check_drivers(0,0,1);
    which = 70;
    `check(ones, 8'hff)
    `check(zeros, 8'h00)
    `check(open, 1'b1)
    `yes(settled !== 1'bz && dangling === 1'bz && half === 2'bz1 && part === 4'bzz01)
    floating();

    e0 = 1; en = 8'h0f;
    #1;
    check_drivers(0,1,0);
    `check(wide, 100'h123456789abcdef0123456789)
    `check(pulled, 100'h123456789abcdef0123456789)
    `yes(bus === 8'hz5 && bus !== 8'h05 && bus[7:4] === 4'hz && bus[at] === 1'b0)
    `yes(copy === 8'hz5 && turned === 8'h5z && picked === 8'hz5 && seen === 8'hz5)
    `yes({upper, lower} === 8'hz5 && upper === 4'hz)
    `check(grounded, 8'h50)
    `check(any, 4'h5)
    `check(all, 4'h5)
    `check(feeble, 1'b1)
    `check(open_drain, 1'b1)
    `check(i0.d, 8'h81)
    `check(spread, 9'h13c)
    `check(i0.ack, 1'b0)

    e1 = 1; en = 8'hf0;
    #1;
    `check(any, 4'h7)
    `check(all, 4'h1)
    `check(picked, 8'h3c)
    `yes(bus === 8'haz && {upper, lower} === 8'haz)

    e0 = 0;
    #1;
    `check(wide, 100'hfedcba9876543210fedcba987)
    `yes(pulled === '1)
    `check(any, 4'h3)
    `check(i0.d, 8'h18)
    case (bus)
      8'h0a, 8'ha0: $stop;
      8'haz: ;
      default: $stop;
    endcase
    fork
      begin
        #1;
        case (bus)
          8'ha0: $stop;
          8'haz: #1;
          default: $stop;
        endcase
      end
    join

    force bus = 8'h5a;
    #1;
    `check(bus, 8'h5a)
    release bus;
    e1 = 0; en = 0;
    #1;
    floating();
    e0 = 1; e1 = 1;
    #1;
    check_drivers(0,1,1);
    if (!$countdrivers(observed[70])) $fatal(1, "multiple drives");
    force observed[70] = 0;
    #1;
    check_drivers(1,1,1);
    which = 4;
    check_drivers(0,0,1);
    release observed[70];
    #1;
    which = 70;
    check_drivers(0,1,1);
    $display("TRISTATE_OK");
    $finish;
  end
endmodule
