// A function or task that counts or prints runs once for each event of the block that calls it.
module t;
  int calls = 0, kept_calls = 0, always_comb_calls = 0, task_calls = 0, errors = 0;
  logic [2:0] sel = 0;
  logic a = 0, b = 0, run = 0;
  logic [2:0] c, d, e;
  wire back;

  function logic negate(input logic x);
    calls++;
    negate = !x;
  endfunction
  function automatic logic through(input logic x);
    return negate(x);
  endfunction
  function logic [2:0] kept(input logic [2:0] x);
    int count;
    count++;
    kept_calls = count;
    kept = x;
  endfunction
  function automatic logic [2:0] counted(input logic [2:0] x);
    always_comb_calls += 1;
    return x;
  endfunction

  task tally(input logic [2:0] x);
    task_calls++;
    e = x;
  endtask

  // The block reads its own result back through a net.
  assign back = a ^ run;
  always @(sel or back)
    case (sel[1:0])
      2'd1: begin a = through(sel[2]); b = back; end
      default: b = 0;
    endcase
  always @(sel) c = kept(sel);
  always_comb d = counted(sel);
  always_comb begin tally(sel); end

  initial begin
    int kept_before, comb_before;
    // always_comb runs once at time 0.
    #1 if (always_comb_calls != 1 || task_calls != 1) errors++;
    for (int i = 1; i < 15; i++) begin
      #1 kept_before = kept_calls;
      comb_before = always_comb_calls;
      sel = i[2:0];
      run = i[3];
      #1 if (c != sel || d != sel || e != sel) errors++;
      if (kept_calls != kept_before + 1 || always_comb_calls != comb_before + 1 || task_calls != i + 1) errors++;
      // One call for the new value of sel, and one more when back follows a.
      if (calls != 2 * ((i + 3) / 4)) errors++;
    end
    if (errors != 0) $stop;
    $display("CALLEFFECTS_OK");
    $finish;
  end
endmodule
