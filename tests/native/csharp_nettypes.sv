// User-defined net types (IEEE 1800-2023 6.6.7), with and without a resolution function.
package nettypes_pkg;
  typedef struct { real volts; int count; } level;
  function automatic level total(input level drivers[]);
    total.volts = 0;
    total.count = 0;
    foreach (drivers[i]) begin
      total.volts += drivers[i].volts;
      total.count += drivers[i].count;
    end
  endfunction
  function automatic logic [7:0] any(input logic [7:0] drivers[]);
    any = 0;
    foreach (drivers[i]) any |= drivers[i];
  endfunction
  nettype level level_net with total;
  nettype logic [7:0] any_net with any;
  nettype any_net any_alias;
  nettype logic [7:0] plain_net;
endpackage
module nettypes_reader(input nettypes_pkg::any_net x, output logic [7:0] y);
  assign y = x + 1;
endmodule
module nettypes_plain import nettypes_pkg::*; (input plain_net x, output plain_net y);
  plain_net z = x + 2;
  assign y = z;
endmodule
module nettypes import nettypes_pkg::*;;
  nettype logic [15:0] local_net;
  logic [7:0] a = 1, b = 2, c = 4, y, y2;
  level l1, l2;
  any_net one;
  any_alias two = c;
  nettypes_pkg::any_net idle;
  plain_net plain;
  local_net wide;
  level_net sum;
  assign one = a, one = b;
  assign two = a;
  assign plain = 8'haa;
  assign wide = {a, b};
  assign sum = l1;
  assign sum = l2;
  nettypes_reader reader(.x(one), .y);
  nettypes_plain through(plain, y2);
  initial begin
    l1.volts = 1.5; l1.count = 2;
    l2.volts = 2.25; l2.count = 3;
    #1 $write("NETTYPES %h %h %h %h %h %h %.2f %0d %0d ", one, two, plain, wide, y, y2, sum.volts, sum.count, $bits(one));
    a = 8'h80; l2.volts = 0.5;
    #1 $write("%h %h %h %h %.2f", one, two, wide, y, sum.volts);
    $finish;
  end
endmodule
