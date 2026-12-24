// Reallocation discards prior values unless a source is explicit.
// Evaluate the initializer against old storage, then pad or truncate.
class Box;
  int value;
endclass
module t;
  int a[];
  int b[];
  int initial_values[]=new[3]('{5,6});
  bit [7:0] c[];
  int calls;
  function automatic int bump();
    calls++;
    return calls;
  endfunction
  initial begin
    if (initial_values.size()!=3 || initial_values[0]!=5 || initial_values[1]!=6 || initial_values[2]!=0) $stop;
    a=new[2];
    a[0]=44; a[1]=33;
    a=new[2];
    if (a[0]!=0 || a[1]!=0) $stop;
    a=new[3]('{7});
    if (a[0]!=7 || a[1]!=0 || a[2]!=0) $stop;
    a=new[2]('{a[0]+1,a[0],99});
    if (a.size()!=2 || a[0]!=8 || a[1]!=7) $stop;
    a=new[4](a);
    if (a.size()!=4 || a[0]!=8 || a[1]!=7 || a[2]!=0 || a[3]!=0) $stop;
    b=new[1](a);
    b[0]=1;
    if (b.size()!=1 || a[0]!=8) $stop;
    c=new[4]('{8'd1,8'd2,8'd3,8'd4});
    if (c[0]!=1 || c[3]!=4) $stop;
    calls=0;
    a=new[2]('{bump(),bump()});
    if (calls!=2 || a[0]+a[1]!=3) $stop;
    a=new[0](a);
    if (a.size()!=0) $stop;
    repeat (2) begin
      automatic int tmp[]=new[2]('{42});
      automatic Box boxes[]=new[1];
      if (tmp.size()!=2 || tmp[0]!=42 || tmp[1]!=0) $stop;
      if (boxes.size()!=1 || boxes[0]!=null) $stop;
      tmp[0]=100;
      boxes[0]=new;
      boxes[0].value=5;
      if (boxes[0].value!=5) $stop;
    end
    $display("REALLOC_OK");
    $finish;
  end
endmodule
