// The task form reports an error and preserves the previous value.
class A;
  int id=47;
endclass
class B;
endclass
module t;
  A a;
  B b;
  initial begin
    a=new;
    b=new;
    void'($cast(a,b));
    if (a==null || a.id!=47) $stop;
    $cast(a,b);
    if (a==null || a.id!=47) $stop;
    $display("TASK_RETAINED");
    $finish;
  end
endmodule
