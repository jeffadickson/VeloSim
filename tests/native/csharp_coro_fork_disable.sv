// Phase D comprehensive C++20 coroutine fork, disable, wait fork, and VDynScope probe.
module t;
  logic clk = 0;
  always #2 clk = ~clk;

  int bad_cross = 0;
  int cross_done = 0;
  int cross_stage = 0;

  // 1. Cross-process disable targeting a NamedBegin in another initial.
  initial begin : cross_p
    cross_stage = 1;
    #5;
    bad_cross = 1;
  end

  initial begin
    #1;
    if (cross_stage != 1) $stop;
    disable cross_p;
    #1;
    cross_done = 1;
  end

  int fork_in_bad = 0;
  int fork_out_bad = 0;
  int fork_gc_bad = 0;
  int wrapper_alive = 0;
  int wf_val = 0;
  int loop_sum = 0;
  int shared_v = 10;
  int active_zero_order = 0;
  int clk_sum = 0;
  int task_j_val = 0;
  int task_ja_val = 0;
  int io_val = 5;

  task automatic wait_clk_add(input int delta);
    @(posedge clk);
    clk_sum = clk_sum + delta;
  endtask

  task automatic mut_inout(inout int p);
    fork
      p = p + 7;
    join_none
    #0;
  endtask

  task dis_join_task();
    task_j_val = task_j_val + 1;
    #4;
    task_j_val = task_j_val + 100;
  endtask

  task dis_join_any_task();
    task_ja_val = task_ja_val + 2;
    #4;
    task_ja_val = task_ja_val + 100;
  endtask

  class Helper;
    int count = 0;
    task run();
      forever begin
        #2;
        count = count + 3;
      end
    endtask
    task halt();
      disable run;
    endtask
  endclass

  initial begin
    Helper h;
    // 2. fork/join and join_any ordering + Active vs #0 ordering.
    fork
      begin
        #0 active_zero_order = active_zero_order * 10 + 2;
      end
      begin
        active_zero_order = active_zero_order * 10 + 1;
      end
    join
    if (active_zero_order != 12) $stop;

    // 3. Named fork self-disable (fork_in) and external disable (fork_out).
    fork : fork_in
      begin
        #0;
        disable fork_in;
        fork_in_bad = 1;
      end
      begin
        #3;
        fork_in_bad = 1;
      end
    join_none

    fork : fork_out
      #4 fork_out_bad = 1;
    join_none
    #1 disable fork_out;
    #4;
    if (fork_in_bad != 0 || fork_out_bad != 0) $stop;

    // 4. Grandchild living past finished intermediate child killed by disable fork,
    // without killing active named block wrapper.
    begin : active_wrap
      fork
        begin
          fork
            #3 fork_gc_bad = 1;
          join_none
          #1;
        end
      join_none
      #2;
      disable fork;
      wrapper_alive = 1;
    end
    if (wrapper_alive != 1) $stop;

    // 5. wait fork across named block wrapper.
    begin : wf_wrap
      fork
        begin
          #2 wf_val = wf_val + 9;
        end
      join_none
    end
    wait fork;
    if (wf_val != 9 || fork_gc_bad != 0) $stop;

    // 6. VDynScope parent/child shared mutation + loop capture + inout task writeback.
    fork
      begin
        #1 shared_v = shared_v + 5;
      end
    join
    if (shared_v != 15) $stop;

    for (int i = 0; i < 4; i++) begin : cap_blk
      automatic int k = i;
      fork
        #1 loop_sum = loop_sum + (k + 1);
      join_none
    end
    wait fork;
    if (loop_sum != 10) $stop;

    mut_inout(io_val);
    if (io_val != 12) $stop;

    // 7. @(posedge clk) inside forked task.
    fork
      wait_clk_add(3);
      wait_clk_add(4);
    join
    if (clk_sum != 7) $stop;

    // 8. disable <task> inside join, join_any, and class method task.
    fork
      dis_join_task();
      #1 disable dis_join_task;
    join
    if (task_j_val != 1) $stop;

    fork
      dis_join_any_task();
      #1 disable dis_join_any_task;
    join_any
    #5;
    if (task_ja_val != 2) $stop;

    h = new;
    fork
      h.run();
    join_none
    #5;
    h.halt();
    #6;
    if (h.count != 6) $stop;

    if (cross_done != 1 || bad_cross != 0) $stop;

    // 9. NamedFork automatic variable and queue capture across fork children.
    for (int j = 0; j < 2; j++) begin
      fork : f_loc_coro
        automatic int fa = 10;
        automatic int fq[$] = '{1};
        begin
          #1;
          fa = fa + j + 1;
          fq.push_back(fa);
          if (fa != 11 + j || fq.size() != 2) $stop;
        end
      join
    end

    // 10. Empty disabled NamedBegin (verifies trailing co_return; in _coro_blk_N).
    if (0) begin : empty_nb
    end
    disable empty_nb;

    // 11. Coroutine NBA after delay waking chained wait().
    #1;
    nba_c <= 1;
    #1;
    if (nba_seen != 1) $stop;

    // 12. Self-write immediately before @(ev) must ignore its own preceding write.
    ev_line = 1;
    @(ev_line);
    if (ev_line || ev_ack != 7) $stop;
    ev_rb = 1;
    #1;
    if (ev_rb != 1) $stop;

    $display("CORO_FORK_DISABLE_OK");
    $finish;
  end

  // Section 10 empty coroutine initial process.
  initial begin end

  // Section 11 chained wait process.
  bit nba_c = 0, nba_d = 0;
  int nba_seen = 0;
  initial begin
    wait (nba_c) nba_d <= 1;
    wait (nba_d) nba_seen = 1;
  end

  // Section 12 event responder process.
  bit ev_line = 0;
  int ev_ack = 0, ev_rb = 0;
  initial @(posedge ev_line) begin
    ev_line = 0;
    ev_ack = 7;
    @(edge ev_line);
    $stop;
  end
endmodule
