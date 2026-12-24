// Each generated block owns a distinct class with its own upward path.
module Child;
  int value;
endmodule
module Parent;
  for (genvar i = 0; i < 4; i++) begin : gen_child
    Child child ();
  end
endmodule
module t;
  Parent parent ();
  virtual class AgentBase;
    pure virtual task automatic preload(int value);
    pure virtual function string name();
  endclass
  AgentBase agents[4];
  for (genvar i = 0; i < 4; i++) begin : gfor
    class Agent extends AgentBase;
      task automatic preload(int value);
        parent.gen_child[i].child.value = value;
      endtask
      function string name();
        return $sformatf("%m");
      endfunction
    endclass
    Agent agent = new();
    initial agents[i] = agent;
  end
  task automatic preload_children;
    for (int i = 0; i < 4; i++) agents[i].preload(i + 10);
  endtask
  initial begin
    #1;
    preload_children();
    if (parent.gen_child[0].child.value != 10 || parent.gen_child[3].child.value != 13) $stop;
    if (agents[2].name().len() == 0 || agents[2].name() == agents[1].name()) $stop;
    $display("GENCLASS_OK");
    $finish;
  end
endmodule
