// Each kind of coverage, with counts that follow from the comments. The clock rises 10 times.
module unit #(parameter int LIMIT = 2) (input logic clk, input logic rst, input logic go);
  typedef enum logic [1:0] {IDLE, BUSY, DONE} state_t;
  typedef struct packed {logic hi; logic [1:0] lo;} pair_t;

  state_t state /*verilator fsm_reset_arc*/;
  state_t next;
  pair_t [1:0] pairs;
  logic _hidden;
  int count;

  always_ff @(posedge clk)
    if (rst) state <= IDLE;
    else state <= next;

  always_comb begin
    next = state;
    case (state)
      IDLE: next = go ? BUSY : IDLE;
      BUSY: next = DONE;
      default: next = IDLE;
    endcase
  end

  always_ff @(posedge clk) begin
    _hidden <= !_hidden;
    if (rst) begin
      count <= 0;
      pairs <= '0;
    end else if (count < LIMIT) begin
      count <= count + 1;
      pairs[1].lo <= pairs[1].lo + 2'd1;
    end else begin
      // verilator coverage_off
      count <= count;
      // verilator coverage_on
    end
    if (go && !rst) begin
      // verilator coverage_block_off
      pairs[0].hi <= 1'b1;
    end
  end

  started: cover property (@(posedge clk) disable iff (rst) state == IDLE && go);
  // Each `go` begins one attempt, which matches after one clock and again after two.
  cover sequence (@(posedge clk) go ##[1:2] 1'b1);
endmodule

module excluded(input logic clk);
  int n;
  always_ff @(posedge clk) begin n <= n + 1; end
endmodule

// Conditions that are constant. Each instance counts its own branches.
module settled(input logic clk);
  int n;
  always_ff @(posedge clk) begin
    n <= n + (1'b1 ? 1 : 2);
    if (0) n <= 0;
    else ;
  end
endmodule

// The drive strength of a tristate net repeats the condition, which counts once.
module pad(input logic oe, d, inout wire w);
  assign w = oe ? d : 1'bz;
endmodule

module t;
  logic clk = 0, rst = 1, go = 0;
  unit #(.LIMIT(3)) a (.*);
  unit b (.clk, .rst, .go(1'b0));
  excluded x (.*);
  settled c (.*), d (.clk(go));
  wire w;
  pad p (.oe(go), .d(clk), .w);
  // What a covergroup turns into is not part of the report.
  covergroup seen @(posedge clk);
    coverpoint go;
  endgroup
  seen s = new;
  initial begin
    for (int i = 0; i < 10; i++) begin
      #1 clk = 1;
      #1 clk = 0;
      rst = i < 1;
      go = i == 2 || i == 6;
    end
    $finish;
  end
endmodule
