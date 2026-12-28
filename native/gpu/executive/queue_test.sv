// A queue between two clocks, as Hunter's generator writes it (tools/RandomDesigns, seed 3 --with hardware:fifo). Its usual testbench has clocks made of delays and
// waits, which a GPU can't run. Here the test executive takes their place. With BROKEN a word that is offered to a full queue spoils the oldest one.
module queue #(parameter int WIDTH = 8, parameter int DB = 2, parameter int CROSS = 0, parameter int STAGES = 2, parameter int AHEAD = 0, parameter int BROKEN = 0)
  (input logic wclk, input logic rclk, input logic rst, input logic put, input logic [WIDTH-1:0] d, output logic full, output logic [DB:0] room,
  input logic get, output logic empty, output logic [WIDTH-1:0] q);
  logic [WIDTH-1:0] mem [0:(1<<DB)-1];
  logic [DB:0] head, tail, headseen, tailseen;
  function automatic logic [DB:0] gray(input logic [DB:0] v);
    return v ^ (v >> 1);
  endfunction
  function automatic logic [DB:0] back(input logic [DB:0] v);
    for (int i = 0; i <= DB; i++) back[i] = ^(v >> i);
  endfunction
  generate
    if (CROSS != 0) begin : two
      // Only one bit of a Gray number changes, so the other side sees the old number or the new one.
      logic [DB:0] headgray, tailgray;
      logic [STAGES-1:0][DB:0] toread, towrite;
      always_ff @(posedge wclk) if (rst) headgray <= '0; else if (put && !full) headgray <= gray(head + 1'b1);
      always_ff @(posedge rclk) if (rst) tailgray <= '0; else if (get && !empty) tailgray <= gray(tail + 1'b1);
      always @(posedge rclk) if (rst) toread <= '0; else toread <= {toread[STAGES-2:0], headgray};
      always @(posedge wclk) if (rst) towrite <= '0; else towrite <= {towrite[STAGES-2:0], tailgray};
      assign headseen = back(toread[STAGES-1]);
      assign tailseen = back(towrite[STAGES-1]);
    end else begin : one
      assign headseen = head;
      assign tailseen = tail;
    end
  endgenerate
  wire [DB:0] used = head - tailseen;
  assign full = used[DB];
  assign room = (DB+1)'(1 << DB) - used;
  assign empty = headseen == tail;
  always_ff @(posedge wclk) if (put && (!full || BROKEN != 0)) mem[head[DB-1:0]] <= d;
  always_ff @(posedge wclk) if (rst) head <= '0; else if (put && !full) head <= head + 1'b1;
  always @(posedge rclk) if (rst) tail <= '0; else if (get && !empty) tail <= tail + 1'b1;
  generate
    if (AHEAD != 0) begin : ahead
      assign q = mem[tail[DB-1:0]];
    end else begin : later
      always @(posedge rclk) if (get && !empty) q <= mem[tail[DB-1:0]];
    end
  endgenerate
endmodule

module queue_test import executive::*; #(parameter int BROKEN = 0)
  (input logic clk, input logic rst, input logic [31:0] seed, output logic fail, output logic done, output logic [31:0] checks, output logic [31:0] failed_test, output logic [31:0] failed_at);
  localparam int WIDTH = 32, DB = 3, WORDS = 60;
  // The list of tests.
  localparam logic [7:0] USUAL = 0,      // The clocks and chances of Hunter's design
                         ANY_CLOCKS = 1, // Both periods, the phase and the chances are random in each copy
                         PUSHING = 2,    // Words are also offered while the queue is full. It must not take them
                         BURST = 3;      // Fill it to the top, wait 300 units, then empty it

  logic [7:0] test;
  logic [31:0] key, now;
  logic reset, wclk, rclk;
  logic [1:0][15:0] half, first;
  logic [3:0] puts, gets;                // Chances of 16, less one
  always_comb begin
    half[0] = 16'd5; half[1] = 16'd14; first[0] = half[0]; first[1] = 16'd22; puts = 4'd7; gets = 4'd7;
    if (test != USUAL) begin
      half[0] = 16'd2 + 16'(key[3:0]); half[1] = 16'd2 + 16'(key[7:4]);
      first[0] = half[0]; first[1] = half[1] + 16'(key[11:8]);
      puts = key[15:12]; gets = key[19:16];
    end
    if (test == PUSHING) begin puts = 4'd15; gets = 4'd3; end
    if (test == BURST) begin puts = 4'd15; gets = 4'd15; end
  end

  logic put, get, full, empty;
  logic [WIDTH-1:0] d, q;
  logic [DB:0] room;
  queue #(.WIDTH(WIDTH), .DB(DB), .CROSS(1), .STAGES(2), .AHEAD(0), .BROKEN(BROKEN)) u (.wclk(wclk), .rclk(rclk), .rst(reset), .put(put), .d(d), .full(full), .room(room), .get(get), .empty(empty), .q(q));

  function automatic logic [WIDTH-1:0] word(input logic [31:0] of, input logic [15:0] k);
    return mix(of + 32'(k) * 32'h9e3779b9);
  endfunction
  // What offers words. full can't change between the edge at which it is looked at and the one that takes the word.
  logic [15:0] sent;
  logic [31:0] a;
  logic bad_room, paused, filled;
  wire offer = a[7:4] <= puts && sent != 16'(WORDS);
  always_ff @(negedge wclk)
    if (reset) begin put <= 1'b0; d <= '0; sent <= '0; a <= mix(key ^ 32'h1234567) | 32'd1; bad_room <= 1'b0; filled <= 1'b0; end
    else begin
      a <= mix(a + 32'h9e3779b9);
      put <= offer && (!full || test == PUSHING);
      d <= word(key, sent);
      if (offer && !full) sent <= sent + 1'b1;
      if (full) filled <= 1'b1;
      if (full != (room == 0)) bad_room <= 1'b1;
    end
  // What takes them and compares.
  logic [15:0] seen;
  logic [31:0] b;
  logic bad_word;
  wire [1:0] fired;
  assign paused = test == BURST && !fired[1];
  always_ff @(negedge rclk)
    if (reset) begin get <= 1'b0; seen <= '0; b <= mix(key ^ 32'h7654321) | 32'd1; bad_word <= 1'b0; end
    else begin
      b <= mix(b + 32'h9e3779b9);
      get <= !empty && b[7:4] <= gets && !paused;
      if (get) begin seen <= seen + 1'b1; if (q != word(key, seen)) bad_word <= 1'b1; end
    end

  wire all = seen == 16'(WORDS);
  wire bad = bad_room || bad_word || (fired[0] && (!empty || room != (DB+1)'(1 << DB)));
  test_executive #(.TESTS(4), .CLOCKS(2), .TIMERS(2)) run (.clk(clk), .rst(rst), .seed(seed), .test(test), .key(key), .reset(reset), .now(now),
    .half(half), .first(first), .reset_for(16'(6 * (half[0] + half[1]) + 16)), .limit(32'd100000), .clocks({rclk, wclk}),
    .arm({!reset && filled, !reset && all}), .delay({16'd300, 16'd200}), .fired(fired),
    .over(fired[0]), .bad(bad), .checked(32'(seen) + 32'd2), .fail(fail), .done(done), .checks(checks), .failed_test(failed_test), .failed_at(failed_at));
endmodule
