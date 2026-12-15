# Verify nested values through real generated storage and the public binary.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/rows.sv" [=[
module t;
  int rows[][$] = '{'{}, '{4}, '{5,6}};
  logic [3:0] fixed_rows[$][2] = '{'{19,2},'{1,14}};
  int cube[$][][$] = '{'{'{7},'{}},'{}};
  int empty[][] = '{};
  int flat[] = '{1,2,3};
  int q[$] = '{};
  initial begin
    $display("%p", rows);
    $display("%p", fixed_rows);
    $display("%p", cube);
    $display("%p", empty);
    $display("%0d %0d", rows.size(), $unpacked_dimensions(cube));
    $display("%0d %0d %0d %p", $size(flat), $size(rows), $size(q), q);
    if ($high(q) != -1) $stop;
    q.push_back(12);
    if ($right(q) != 0 || $size(q) != 1) $stop;
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe -O3
  --Mdir "${root}/model" "${root}/rows.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "nested build failed: ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vprobe${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
set(expected "'{'{}, '{'h4}, '{'h5, 'h6}}\n'{'{'h3, 'h2}, '{'h1, 'he}}\n'{'{'{'h7}, '{}}, '{}}\n'{}\n3 3\n3 3 0 '{}\n")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
  message(FATAL_ERROR "nested output: ${rc} [${out}] [${err}]")
endif()

# A missing fixed element cannot be filled with an implicit zero.
file(WRITE "${root}/short.sv" "module t; int a[][2] = '{'{1}}; endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --cc --top t --Mdir "${root}/bad" "${root}/short.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*short.sv:1:.*nested fixed row length mismatch")
  message(FATAL_ERROR "missing invalid-shape diagnostic: ${rc} ${err}")
endif()

# Distinguish read-only selection from queue append, gap writes and
# dynamic (non-growing) storage. Non-byte widths expose truncation.
file(WRITE "${root}/indexed.sv" [=[
module t;
  bit [4:0] q[$][$];
  bit [4:0] generated[$][$];
  int seed;
  int rows[][$] = '{'{3,4},'{}};
  int fixed_len[][] = '{'{7},'{8,9}};
  int i;
  int flat[$];
  string names[$];
  int dyn[] = '{7};
  function void update(ref int x);
    x=42;
  endfunction
  initial begin
    if ($increment(flat)!=-1 || $increment(dyn)!=-1) $stop;
    if ($sformatf("%p",names)!="'{}") $stop;
    names[0]="x";
    names[1]="abc";
    if ($sformatf("%p",names)!="'{\"x\", \"abc\"}") $stop;
    flat[0]=3;
    flat[1]++;
    flat[3]=9;
    update(flat[0]);
    dyn[1]=5;
    if(flat.size()!=2 || flat[0]!=42 || flat[1]!=1 || dyn.size()!=1) $stop;
    if(q[0].size()!=0 || q[0][0]!=0 || q.size()!=0) $stop;
    q[0][0]=63;
    q[0][1]=17;
    q[1][0]=9;
    q[3][0]=1;
    q[0][4]=2;
    q[0][-1]=2;
    if(q.size()!=2 || q[0].size()!=2 || q[1].size()!=1) $stop;
    if(q[0][0]!=31 || q[0][1]!=17 || q[1][0]!=9) $stop;
    rows[1][0]=77;
    rows[2][0]=99;
    if(rows.size()!=2 || rows[1][0]!=77 || rows[0][1]!=4) $stop;
    fixed_len[0][1]=1;
    if(fixed_len[0].size()!=1 || fixed_len[0][1]!=0) $stop;
    i=0;
    if(rows[i++][0]!=3 || i!=1) $stop;
    // Build a ragged shape, then replay the deterministic stream.
    seed=519;
    for (int r=0;r<12;r++) begin
      for (int c=0;c<=r;c++) begin
        seed=(seed*73+17)%65521;
        generated[r][c]=seed;
      end
    end
    seed=519;
    for (int r=0;r<12;r++) begin
      if (generated[r].size()!=r+1) $stop;
      for (int c=0;c<=r;c++) begin
        seed=(seed*73+17)%65521;
        if (generated[r][c]!=(seed%32)) $stop;
      end
    end
    $display("indexed %0d %0d",q[0][0],rows[1][0]);
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/indexed"
  "${root}/indexed.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "indexed build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/indexed/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "indexed 31 77\n")
  message(FATAL_ERROR "indexed trace ${rc} [${out}]")
endif()

foreach(shape IN ITEMS "[$:2]" "[$][$:2]")
  string(RANDOM LENGTH 10 id)
  if(shape STREQUAL "[$:2]")
    set(lhs "q[0]")
  else()
    set(lhs "q[0][0]")
  endif()
  file(WRITE "${root}/bounded.sv" "module t; int q${shape}; initial ${lhs}=1; endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/${id}"
    "${root}/bounded.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 60)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "bounded queue indexed growth" OR EXISTS "${root}/${id}/Vt.h")
    message(FATAL_ERROR "missed bounded shape ${shape} ${rc} ${err}")
  endif()
endforeach()

# Reads and empty pops must not create a missing key. A write through
# one selected row must never change a neighbor or re-evaluate its index.
file(WRITE "${root}/outer.sv" [=[
module t;
  int mapped[int][$];
  bit [4:0] lanes[5:3][$];
  int i;
  initial begin
    if (mapped[-2].size()!=0 || mapped[-2].pop_front()!=0) $stop;
    if (mapped.exists(-2)) $stop;
    mapped[-2].push_back(17);
    mapped[4].push_front(9);
    mapped[-2].push_front(42);
    if (!mapped.exists(-2) || mapped[-2].size()!=2) $stop;
    if (mapped[-2][1]!=17 || mapped[4][0]!=9) $stop;
    if (mapped[-2].pop_back()!=17 || mapped[-2].pop_front()!=42) $stop;
    mapped[4]={};
    if (mapped[4].size()!=0 || !mapped.exists(4)) $stop;
    i=3;
    lanes[i++].push_back(63);
    if (i!=4 || lanes[3].size()!=1 || lanes[4].size()!=0) $stop;
    lanes[5].push_front(22);
    lanes[2].push_back(9);
    if (lanes[2].size()!=0 || lanes[5].pop_front()!=22) $stop;
    if (lanes[3][0]!=31) $stop;
    lanes[4][0]=35;
    if (lanes[4][0]!=3 || lanes[3][0]!=31) $stop;
    $display("row %p",lanes[3]);
    $display("map %p",mapped);
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/outer"
  "${root}/outer.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "outer build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/outer/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "row '{'h1f}\nmap '{'hfffffffe:'{}, 'h4:'{}}\n")
  message(FATAL_ERROR "outer trace ${rc} [${out}]")
endif()

# Do not treat an unsupported lvalue as a successful write.
file(WRITE "${root}/badrow.sv" "module t; int q[int][$]; initial q[2][0]=1; endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/badrow"
  "${root}/badrow.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 60)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "indexed queue element store" OR EXISTS "${root}/badrow/Vt.h")
  message(FATAL_ERROR "missed unsupported row store ${rc} ${err}")
endif()

# Cross the same shape through object and module scopes. A new[N]
# allocation must clear retained rows even when the length is unchanged.
file(WRITE "${root}/scope.sv" [=[
class Packet;
  rand bit [4:0] data[$][$];
  constraint count { data.size() == 2; }
  function void fill();
    data = '{'{31,2},'{4},'{8}};
  endfunction
endclass
module t;
  Packet a,b;
  bit [4:0] m[][3:2];
  bit [4:0] neg[][-2:0];
  int changed;
  initial begin
    a=new; b=new;
    a.fill();
    if (a.data.size()!=3 || b.data.size()!=0) $stop;
    if (a.data[0][1]!=2 || a.data[1].size()!=1) $stop;
    a.rand_mode(0);
    if (a.randomize() || a.data.size()!=3 || a.data[0][0]!=31) $stop;
    a.rand_mode(1);
    a.srandom(2238);
    if (!a.randomize()) $stop;
    if (a.data.size()!=2 || a.data[0].size()!=2 || a.data[1].size()!=1) $stop;
    if (b.data.size()!=0) $stop;
    b.fill();
    b.srandom(2238);
    if (!b.randomize()) $stop;
    changed=0;
    repeat (32) begin
      if (a.data[0][1]!=b.data[0][1] || a.data[1][0]!=b.data[1][0]) $stop;
      if (a.data[0][0]!=31) changed=1;
      if (!a.randomize() || !b.randomize()) $stop;
    end
    if (!changed) $stop;
    b.fill();
    a.data[b.data[0][1]-2][1]=17;
    if (a.data[0][1]!=17 || b.data[0][1]!=2) $stop;
    neg=new[1];
    neg[0]='{6,7,8};
    if (neg[0][-2]!=6 || neg[0][-1]!=7 || neg[0][0]!=8) $stop;
    m=new[1];
    m[0]='{39,5};
    if (m[0][3]!=7 || m[0][2]!=5 || m[0][1]!=0) $stop;
    m[0][2]=21;
    if (m[0][2]!=21 || m[0][3]!=7) $stop;
    m=new[1];
    if (m[0][2]!=0) $stop;
    $display("shape ok");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/scope"
  "${root}/scope.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "scope build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/scope/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "shape ok\n")
  message(FATAL_ERROR "scope trace ${rc} [${out}]")
endif()

# A nested predicate must never silently become a length-only draw.
file(WRITE "${root}/unsupported.sv" [=[
class Packet;
  rand int data[$][$];
  constraint c { foreach (data[i,j]) data[i][j] == i+j; }
endclass
module t;
  Packet a;
  initial begin a=new; if (!a.randomize()) $stop; end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/unsupported"
  "${root}/unsupported.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 60)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*unsupported.sv:7:.*RAND_(OPAQUE|DOMAIN)"
   OR EXISTS "${root}/unsupported/Vt.h")
  message(FATAL_ERROR "missed nested predicate ${rc} ${err}")
endif()

# From t_foreach_array and t_constraint_dyn_queue_basic. Loop counters
# alone cannot catch a captured outer j or a wrong selected row.
file(WRITE "${root}/iterator.sv" [=[
class Rows;
  int q[$][$];
  function int visit();
    int total;
    q='{'{1,2},'{},'{3}};
    foreach (q[i,j]) begin
      q[i][j]=q[i][j]+i+j;
      total=total*10+q[i][j];
    end
    return total;
  endfunction
endclass
module t;
  int a[][] = '{'{1,2},'{},'{3}};
  int j=77;
  int hits;
  int value;
  int fixed_inner[][3:2] = '{'{4,5},'{6,7}};
  Rows obj;
  initial begin
    foreach (a[i,j]) begin hits++; a[i][j] += i+j; end
    if(hits!=3 || j!=77 || a[0][1]!=3 || a[2][0]!=5) $stop;
    foreach (fixed_inner[i,j]) value=value*10+fixed_inner[i][j];
    if(value!=4567) $stop;
    obj=new;
    if (obj.visit()!=135) $stop;
    $display("iterator ok");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --print-lowering --verilator-compat --top t --Mdir "${root}/iterator"
  "${root}/iterator.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "iterator build ${rc} ${err}")
endif()
if(NOT err MATCHES "ForeachLoopStatement[^0-9]+3" OR NOT err MATCHES "for[.]nested[^0-9]+3" OR NOT err MATCHES "row[.]size[^0-9]+2")
  message(FATAL_ERROR "iterator lowering profile ${err}")
endif()
execute_process(COMMAND "${root}/iterator/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "iterator ok\n")
  message(FATAL_ERROR "iterator trace ${rc} [${out}]")
endif()
