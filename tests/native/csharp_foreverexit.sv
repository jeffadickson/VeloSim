// Continue must target the inner forever rather than the enclosing for.
module t;
  typedef enum int {Near=3, Center=0, Far=2} Index;
  Index current;
  int samples[];
  initial begin
    int steps;
    int total;
    samples=new[4];
    total=0;
    for (int roundId=1;roundId<=2;roundId++) begin
      current=current.first;
      steps=0;
      forever begin
        steps++;
        if (steps>3) $stop;
        if (current==Center) begin
          current=current.next;
          continue;
        end
        samples[current]=roundId;
        total+=roundId;
        if (current==current.last) break;
        current=current.next;
      end
      if (steps!=3) $stop;
    end
    if (samples[3]!=2 || samples[0]!=0 || samples[2]!=2 || total!=6) $stop;
    $display("FOREVEREXIT_OK");
    $finish;
  end
endmodule
