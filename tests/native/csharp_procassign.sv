// Procedural continuous assignments, IEEE 1800-2023 10.6.1 and 10.6.2.
module t;
  logic [7:0] src = 8'h12, other = 8'h34;
  logic [7:0] x = 8'h01;
  logic [3:0] hi = 4'h1, lo = 4'h2;

  initial begin
    // The assignment overrides ordinary writes and follows its source.
    assign x = src;
    #1 if (x != 8'h12) $stop;
    x = 8'h44;
    #1 if (x != 8'h12) $stop;
    src = 8'h56;
    #1 if (x != 8'h56) $stop;

    // A second assignment replaces the first one.
    assign x = other;
    src = 8'h77;
    #1 if (x != 8'h34) $stop;

    // A force wins, and its release returns to the assignment.
    force x = 8'hcc;
    other = 8'h35;
    #1 if (x != 8'hcc) $stop;
    release x;
    #1 if (x != 8'h35) $stop;
    other = 8'h36;
    #1 if (x != 8'h36) $stop;

    // The variable keeps its value after deassign, until the next write.
    deassign x;
    other = 8'h99;
    #1 if (x != 8'h36) $stop;
    x = 8'h45;
    #1 if (x != 8'h45) $stop;

    assign {hi, lo} = 8'ha5;
    #1 hi = 4'h0;
    #1 if (hi != 4'ha || lo != 4'h5) $stop;
    deassign {hi, lo};
    hi = 4'h3;
    #1 if (hi != 4'h3 || lo != 4'h5) $stop;

    $display("PROCASSIGN_OK");
    $finish;
  end
endmodule
