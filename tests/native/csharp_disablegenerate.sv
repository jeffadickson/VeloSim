// disable of a block in another generate iteration, and from a task outside the module.
task stop_pair;
  disable t.init.pair;
endtask
module t;
  int n[3], x;
  for (genvar j = 0; j < 3; j++) begin : genblk
    initial begin : init
      begin : named
        #(10 * (j + 1));
        n[j] = 1;
      end
      n[j] += 2;
    end
  end
  initial begin : init
    fork : pair
      begin x = 1; stop_pair(); x = 2; end
      begin #1 x = 3; end
    join
    if (x !== 1) $fatal(1, "pair %0d", x);
    #5 disable t.genblk[1].init.named;
    #1 if (n[1] !== 2) $fatal(1, "early %0d", n[1]);
    #50 if (n[0] !== 3 || n[1] !== 2 || n[2] !== 3 || x !== 1) $fatal(1, "late %0d %0d %0d", n[0], n[1], n[2]);
    $display("DISABLE_GENERATE_OK");
    $finish;
  end
endmodule
