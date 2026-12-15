# VSIM-M10-QUAL-141. Check state directly as well as both return values.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/scope.sv" [=[
module t;
  int x, seen, i, good, bad;
  int choices[$];
  bit [7:0] q[$];
  bit [7:0] dyn[];
  initial begin
    x=73;
    assert(std::randomize(x) with { x>99; x inside {1,2}; })
      $stop;
    else bad++;
    if(x!=73 || bad!=1) $stop;
    assert(std::randomize(x) with { x inside {1,2}; x>1; })
      good++;
    else $stop;
    if(x!=2 || good!=1) $stop;
    if(std::randomize(x) with { x inside {choices}; }) $stop;
    if(x!=2 || (x inside {choices})) $stop;
    choices='{-7, 13, -7, 99};
    seen=0;
    repeat(128) begin
      if(!std::randomize(x) with { x inside {choices}; x<20; }) $stop;
      if(x==-7) seen |= 1;
      else if(x==13) seen |= 2;
      else $stop;
      if(!(x inside {choices})) $stop;
    end
    if(seen!=3 || choices.size()!=4 || choices[0]!=-7 ||
       choices[1]!=13 || choices[2]!=-7 || choices[3]!=99) $stop;
    choices='{42};
    if(std::randomize(x) with { x inside {choices}; x<10; }) $stop;
    if(x inside {choices}) $stop;
    std::randomize(x) with { x inside {choices}; };
    if(x!=42) $stop;
    if(!std::randomize(q) with {foreach(q[j]) q[j]>9 && q[j]<2;}) $stop;
    if(q.size()!=0) $stop;
    q='{8'd3,8'd5,8'd7};
    if(std::randomize(q) with {foreach(q[j]) q[j]>9 && q[j]<2;}) $stop;
    if(q.size()!=3 || q[0]!=3 || q[1]!=5 || q[2]!=7) $stop;
    dyn=new[4];
    repeat(32) begin
      if(!std::randomize(q) with {foreach(q[j]) q[j]>8'd10 && q[j]<8'd30;}) $stop;
      if(!std::randomize(dyn) with {foreach(dyn[k]) dyn[k] inside {[1:4],9};}) $stop;
      if(q.size()!=3 || dyn.size()!=4) $stop;
      for(i=0;i<3;i++) if(q[i]<11 || q[i]>29) $stop;
      for(i=0;i<4;i++) if(dyn[i]!=9 && (dyn[i]<1 || dyn[i]>4)) $stop;
    end
    $display("scope draws ok");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/model"
  "${root}/scope.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "scope build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "scope draws ok\n")
  message(FATAL_ERROR "scope trace ${rc} [${out}]")
endif()

function(reject name expression pattern)
  file(WRITE "${root}/${name}.sv" "module t; int x,y; const int k=3; int q[$]; bit [7:0] d[];
initial if (${expression}) $stop; endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${pattern}" OR NOT err MATCHES "\\.sv:2" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missing rejection ${name} [${rc}] ${err}")
  endif()
endfunction()
reject(readonly "std::randomize(k)" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(multi "std::randomize(x,y)" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(wrong "std::randomize(x) with { x>5; y==6; }" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(mismatch "std::randomize(x) with { x inside {d}; }" "RAND_SCOPE")
reject(index "std::randomize(q) with { foreach(q[j]) q[x]==42; }" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")

# A missing four-state lowering must never be presented as a semantic X.
# Before the fix !randomize evaluated to X and skipped the stop with x=0.
function(reject_four name body reason)
  file(WRITE "${root}/${name}.sv" "module t; bit [3:0] x; initial begin\n${body}\nend endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --4state --top t --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED" OR NOT err MATCHES "${reason}"
      OR NOT err MATCHES "\\.sv:2" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missing four-state rejection ${name} [${rc}] ${err}")
  endif()
endfunction()
reject_four(value_four "if(!std::randomize(x) with {x==2;}) $stop;" "four-state std::randomize")
reject_four(task_four "std::randomize(x);" "four-state std::randomize")
reject_four(operator_four "if ((x ** x) != 1) $stop;" "four-state operator")
