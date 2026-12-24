// A blocking assignment picks its target when it resumes. A nonblocking one
// picks it when it executes (IEEE 1800-2023 4.9.3 and 4.9.4).
module t;
  int late[3], early[3], keyed[int];
  int i = 0;
  event e;
  initial begin
    fork
      begin #1 i = 1; #2 i = 2; -> e; end
      late[i] = #2 5;
      keyed[i] = #2 6;
    join_none
    early[i] <= #2 7;
    late[i] = @e 8;
    #1;
    if (late[0] != 0 || late[1] != 5 || late[2] != 8) $stop;
    if (early[0] != 7 || early[1] != 0) $stop;
    if (keyed.exists(0) || keyed[1] != 6) $stop;
    $display("LATE_TARGET_OK");
    $finish;
  end
endmodule
