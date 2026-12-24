// Events owned by objects, a sampled covergroup and a checker instance.
package p;
  class Source;
    event done;
  endclass
endpackage

checker mutex (input logic [31:0] sig, input bit clk, output bit failure);
  assert property (@(negedge clk) $onehot0(sig))
    failure = 1'b0; else failure = 1'b1;
endchecker

module t;
  bit clk, sig, failure;
  logic [31:0] value = 1;
  logic [7:0] cyc = 0;
  p::Source first, second;
  int periodic = 0, compound = 0;
  mutex guard (value, clk, failure);

  covergroup counter @(posedge clk);
    cp: coverpoint cyc;
    tg: coverpoint sig { bins off = {0}; bins on = {1}; }
  endgroup
  counter cg = new();
  cover property (@(posedge clk) (cyc < 10));
  always @(posedge clk) cg.sample();

  // Both handles are null when these processes start waiting.
  always @(first.done) periodic++;
  initial begin
    @(second.done or sig) compound++;
    @(second.done or sig) compound++;
  end

  initial begin
    #1 sig = 1;
    #1 if (compound != 1) $stop;
    second = new();
    first = new();
    #1 ->first.done;
    #1 ->first.done;
    #1 if (periodic < 1) $stop;
    #1 sig = 0;
    #1 if (compound != 2) $stop;

    clk = 1; #1 clk = 0;
    #1 if (failure) $stop;
    value = 3;
    #1 clk = 1; #1 clk = 0;
    #1 if (!failure) $stop;
    value = 4;
    #1 clk = 1; #1 clk = 0;
    #1 if (failure) $stop;
    $display("CLASSEVENTS_OK");
    $finish;
  end
endmodule
