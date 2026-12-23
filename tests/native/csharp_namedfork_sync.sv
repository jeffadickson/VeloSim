module t;
  function automatic int recurse_self;
    input int i;
    static int local_static = 10;
    automatic int local_automatic;
    if (i == 0) begin
      local_static = 0;
      recurse_self = 0;
    end else begin
      local_static = local_static + 1;
      local_automatic = local_automatic + 10;
      recurse_self = i + recurse_self(i - 1) * 2 + recurse_self(i - 1) * 3 + local_automatic;
    end
  endfunction

  function int func_const_kj_init();
    int r;
    for (int i = 0; i < 3; i++) begin
      automatic int kj;
      automatic int kj_init = 10;
      kj = kj + 1;
      if (kj != 1) r = -1;
      kj_init = kj_init + 1;
      r = kj_init;
    end
    return r;
  endfunction

  localparam int F3 = recurse_self(3);
  localparam int KJ = func_const_kj_init();

  int out_sum = 0;

  task early_exit(output int seen);
    seen = 1;
    disable early_exit;
    $stop;
  endtask

  task check_fork_lifetimes();
    for (int i = 0; i < 3; i++) begin
      fork : f_named
        automatic int fj_auto;
        automatic int fj_auto_init = 10;
        automatic int fqueue_auto[$];
        automatic int fqueue_auto_init[$] = '{1};
        static int fj_static;
        static int fj_static_init = 10;
        static int fqueue_static[$];
        static int fqueue_static_init[$] = '{1};
        begin
          fj_auto = fj_auto + 1;
          if (fj_auto != 1) $stop;
          fj_auto_init = fj_auto_init + 1;
          if (fj_auto_init != 11) $stop;
          if (fqueue_auto.size() != 0) $stop;
          fqueue_auto.push_back(i + 10);
          if (fqueue_auto.size() != 1) $stop;
          if (fqueue_auto_init.size() != 1) $stop;
          fqueue_auto_init.push_back(i + 20);
          if (fqueue_auto_init.size() != 2) $stop;
          fj_static = fj_static + 1;
          if (fj_static != i + 1) $stop;
          fj_static_init = fj_static_init + 1;
          if (fj_static_init != i + 11) $stop;
          fqueue_static.push_back(i + 20);
          if (fqueue_static.size() != i + 1) $stop;
          fqueue_static_init.push_back(i + 20);
          if (fqueue_static_init.size() != i + 2) $stop;
        end
      join
    end
  endtask

  initial begin : top_init
    int seen;
    if (F3 != 348 || KJ != 11) $stop;

    fork : f1
    join : f1
    f2 : fork
    join_any : f2
    fork
    join_none

    if (0) begin : inactive_blk
    end
    disable inactive_blk;

    for (int i = 0; i < 3; i++) begin : p_named
      automatic int pj_auto;
      pj_auto = pj_auto + 1;
      if (p_named.pj_auto != 1) $stop;
    end

    begin : outer_loop
      for (int i = 1; i <= 5; i++) begin : inner_loop
        if (i == 2) disable inner_loop;
        if (i == 4) disable t.top_init.outer_loop;
        out_sum = out_sum + i;
      end
      $stop;
    end
    if (out_sum != 1 + 3) $stop;

    lbl_for : for (int k = 0; k < 5; k++) begin
      if (k == 2) disable lbl_for;
      out_sum = out_sum + 10;
    end
    if (out_sum != 24) $stop;

    fork : single_disable_fork
      begin
        disable single_disable_fork;
        $stop;
      end
    join : single_disable_fork

    early_exit(seen);
    if (seen != 1) $stop;

    check_fork_lifetimes();

    $write("NAMEDFORK_SYNC_OK\n");
    $finish;
  end
endmodule
