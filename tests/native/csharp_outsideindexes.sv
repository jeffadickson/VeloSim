// Reads and writes with indexes that lie partly or wholly outside of a vector, an element, a field or a row
// (IEEE 1800-2023 11.5.1): a write changes only the bits inside and never a neighbour, and bits outside read as 0
// in two-state variables. The expected values come from a model that goes bit by bit.
// Verilator 5.050 writes to other bits and elements in many of these cases.
`timescale 1ns/1ns
`define PART(PLACE, SELECT, FROM, COUNT, OP, WAIT) \
  PLACE = start; around = image(); PLACE[SELECT] OP COUNT'(data); WAIT \
  want = start; got = '0; for (int k = 0; k < COUNT; k++) if ((FROM) + k >= 0 && (FROM) + k < W) begin want[int'(FROM) + k] = data[k]; got[k] = data[k]; end \
  checks++; if (PLACE !== want || 21'(PLACE[SELECT]) !== got) begin bad++; if (bad < 9) $display("%m %s at %0d: %h, not %h; reads %h, not %h", `"PLACE[SELECT]`", at, PLACE, want, PLACE[SELECT], got); end \
  PLACE = start; if (image() != around) begin bad++; if (bad < 9) $display("%m %s at %0d reached a neighbour", `"PLACE[SELECT]`", at); end
`define FORMS(PLACE, OP, WAIT) \
  `PART(PLACE, at, at, 1, OP, WAIT) `PART(PLACE, at +: 5, at, 5, OP, WAIT) `PART(PLACE, at -: 5, at - 4, 5, OP, WAIT) `PART(PLACE, at +: 21, at, 21, OP, WAIT)
module places #(parameter int W = 8, parameter type Index = longint) (output int bad, checks);
  typedef bit [W-1:0] word;
  typedef struct packed {bit [4:0] a; word f; bit [9:0] b;} packed_t;
  typedef struct {bit [6:0] a; word f; word g[2]; bit [6:0] z;} record_t;
  class holder; bit [6:0] a = '1; word f, g[2]; bit [6:0] z = '1; endclass
  word start, want, plain, items[1:3], queue[$], map[int], list[]; packed_t fields, fielded[2]; record_t record, records[2]; bit [2:0][W-1:0] rows; holder object = new;
  bit [20:0] data, got; Index at; typedef bit [31*W+63:0] all_t; all_t around;
  function automatic all_t image();
    return all_t'({plain, items[1], items[2], items[3], queue[0], queue[1], queue[2], map[-1], map[0], map[1], list[0], list[1], list[2], fields, fielded[0], fielded[1],
      record.a, record.f, record.g[0], record.g[1], record.z, records[1].a, records[1].f, records[1].g[0], records[1].g[1], records[1].z, rows, object.a, object.f, object.g[0], object.g[1], object.z});
  endfunction
  task automatic run();
    start = word'({$urandom, $urandom, $urandom, $urandom}); data = 21'($urandom);
    `FORMS(plain, =, ) `FORMS(items[2], =, ) `FORMS(queue[1], =, ) `FORMS(map[0], =, ) `FORMS(list[1], =, ) `FORMS(fields.f, =, ) `FORMS(fielded[0].f, =, )
    `FORMS(record.f, =, ) `FORMS(records[1].f, =, ) `FORMS(record.g[0], =, ) `FORMS(rows[1], =, ) `FORMS(object.f, =, ) `FORMS(object.g[0], =, )
    `FORMS(plain, <=, #1;) `FORMS(items[2], <=, #1;) `FORMS(fields.f, <=, #1;) `FORMS(fielded[0].f, <=, #1;) `FORMS(record.f, <=, #1;) `FORMS(rows[1], <=, #1;) `FORMS(object.f, <=, #1;)
  endtask
  initial begin
    queue = '{1, 2, 3}; map = '{-1: 4, 0: 5, 1: 6}; list = '{7, 8, 9}; items = '{1, 2, 3}; fields = '1; fielded = '{'1, '1}; rows = '1;
    for (int k = -26; k < W + 8; k += (k > 6 && k < W - 8 ? 9 : 1)) begin at = Index'(k); run(); end
    at = Index'(-300); run(); at = Index'(64'h1_0000_0002); run(); at = Index'(64'h8000_0000_0000_0004); run(); at = Index'(-64'sd1 <<< 40); run(); at = Index'(100'sd1 <<< 70); run();
  end
endmodule
module csharp_outsideindexes;
  int bad[5], checks[5];
  places #(7) narrow(bad[0], checks[0]);
  places #(33, int) half(bad[1], checks[1]);
  places #(64) word(bad[2], checks[2]);
  places #(65, logic signed [99:0]) wide(bad[3], checks[3]);
  places #(100, int) wider(bad[4], checks[4]);
  initial #100000 begin $display("%0d bad of %0d", bad.sum, checks.sum); $finish; end
endmodule
