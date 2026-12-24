// Streams into targets of another size, containers inside returned records,
// and typed casts to queues.
module t;
  typedef struct { int b[$]; } bag_t;
  typedef struct { int v; } item_t;
  typedef struct { byte a; int b[$]; } head_t;
  typedef struct { byte a; byte unsigned d[]; logic [99:0] z; } middle_t;
  typedef bit bit_q_t[$];
  typedef integer int_q_t[$];

  function automatic bag_t fill();
    for (int i = 0; i < 4; ++i) fill.b.push_back(i);
  endfunction
  function void append(ref int_q_t q);
    q.push_back(42);
  endfunction
  function int_q_t single();
    single = '{101};
  endfunction

  bag_t bag;
  item_t items[$];
  head_t head;
  middle_t middle;
  logic [7:0] src = 8'b1010_0011;
  logic [1:0] narrow[3];
  logic [11:0][7:0] lanes = '1, lanes_next;
  logic [3:0] used = 4'd1;
  time stamps[3] = '{-1, -1, -1};
  logic [191:0] packed_192;
  logic [95:0] rows[1][2];
  logic [63:0] words[$];
  logic [127:0] wide;
  bit_q_t bits;
  int_q_t ints;
  int bounded[$:5];

  always_comb begin
    lanes_next = lanes;
    lanes_next[used+:4] = 32'd0;
  end

  initial begin
    bag = fill();
    if (bag.b.size() != 4 || bag.b[0] != 0 || bag.b[3] != 3) $stop;
    items.push_back(item_t'{15});
    if (items.size() != 1 || items[0].v != 15) $stop;

    // The stream is left aligned with a narrower target, then reversed.
    {<<{narrow}} = src;
    if (narrow[0] != 2'b00 || narrow[1] != 2'b01 || narrow[2] != 2'b01) $stop;

    // The first dynamically sized member takes every remaining bit.
    head.b.push_back(7);
    {>>{head}} = 40'h12_00000034;
    if (head.a != 8'h12 || head.b.size() != 1 || head.b[0] != 32'h34) $stop;
    middle.z = '1;
    {>>{middle}} = 32'h01_02_03_04;
    if (middle.a != 1 || middle.d.size() != 3 || middle.d[0] != 2 || middle.d[2] != 4 || middle.z != 0) $stop;

    #1;
    if (lanes_next != {{7{8'hff}}, 32'd0, 8'hff}) $stop;
    if (stamps[0] != '1 || stamps[2] != '1) $stop;

    words = '{64'hdeadbeef_cafebabe};
    wide = {>>{words}};
    if (wide != {64'hdeadbeef_cafebabe, 64'd0}) $stop;
    packed_192 = 192'h123456789abcdef012345678_9abcdef01234567812345678;
    rows = {>>{packed_192}};
    if (rows[0][0] != 96'h123456789abcdef012345678 || rows[0][1] != 96'h9abcdef01234567812345678) $stop;

    bits = bit_q_t'(4'he);
    if (bits.size() != 4 || bits[0] != 1 || bits[3] != 0) $stop;
    bits = bit_q_t'({>>{4'hd}});
    if (bits.size() != 4 || bits[0] != 1 || bits[2] != 0 || bits[3] != 1) $stop;

    append(ints);
    if (ints.size() != 1 || ints[0] != 42) $stop;
    ints = single();
    if (ints.size() != 1 || ints[0] != 101) $stop;

    // A maximum index of five holds six elements.
    for (int i = 0; i < 8; ++i) bounded.push_back(i);
    if (bounded.size() != 6 || bounded[5] != 5) $stop;
    $display("STREAMFIT_OK");
    $finish;
  end
endmodule
