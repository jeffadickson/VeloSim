// VSIM-M10-QUAL-198. No ordering assumption between initial blocks.
class Payload;
  int value;
  static int constructors;
  function new();
    constructors=constructors+1;
  endfunction
endclass
module t;
  process first, second;
  initial begin
    automatic process alias_p=process::self();
    automatic Payload a=new;
    automatic Payload b;
    automatic string state;
    automatic int sample1;
    automatic int sample2;
    first=process::self();
    if (first==null || first!=alias_p || first==second) $stop;
    if ($sformatf("%p",first)!="'{m_process:process}") $stop;
    a.value=17;
    b=new a;
    b.value=23;
    if (a==b || a.value!=17 || b.value!=23 || Payload::constructors!=1) $stop;
    first.srandom(100);
    state=alias_p.get_randstate();
    sample1=$urandom();
    sample2=$urandom_range(99,2);
    first.set_randstate(state);
    if ($urandom()!=sample1) $stop;
    if ($urandom_range(2,99)!=sample2) $stop;
    if ($urandom(100)!=sample1) $stop;
    if (second!=null) $finish;
  end
  initial begin
    second=process::self();
    if (second==null || first==second) $stop;
    if (first!=null) $finish;
  end
  final begin
    if (first==null || second==null || first==second) $stop;
    $display("PROCESS_DONE");
  end
endmodule
