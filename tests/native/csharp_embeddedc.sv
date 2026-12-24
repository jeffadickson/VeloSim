// $c text names variables, tasks and ports of the enclosing instance.
module unit #(parameter int ID = 0) (input logic go);
  logic [23:0] mid;
  logic [71:0] wide;
  logic flag;
  int seen = 0, runs = 0;
  task set_mid(input logic [23:0] v); mid = v; endtask
  task swap(inout logic [71:0] v, output logic low); low = v[0]; v = {v[35:0], v[71:36]}; endtask
  function int id_plus(input int n); return ID + n; endfunction
  function automatic void bump(); seen++; endfunction
  always @(posedge go) begin
    $c("this->set_mid(0xff123456);");
    $c("this->wide = decltype(this->wide){}; { EData w[3] = {1, 2, 3}; bool b; this->swap(w, b); this->flag = b; VL_ASSIGN_W(72, this->wide, WDataInP::external(w)); }");
    $c("this->bump(); this->bump();");
    #0;
    if (mid !== 24'h123456) $fatal(1, "mid %h", mid);
    if (wide !== {36'h200000001, 36'h030000000} || flag !== 1) $fatal(1, "wide %h", wide);
    if ($c32("this->id_plus(5)") != ID + 5) $fatal(1, "id");
    if (seen != 2) $fatal(1, "seen");
    runs++;
  end
endmodule
module t;
  logic go = 0; int changes = 0, ups = 0, downs = 0;
  unit #(1) a(.go); unit #(40) b(.go);
  always @($c("this->go")) changes++;
  always @(posedge $c("this->go")) ups++;
  always @(negedge $c("this->go")) downs++;
  initial begin
    #1 go = 1; #1 go = 0; #1 go = 0; #1;
    if (a.runs != 1 || b.runs != 1 || ups != 1 || downs != 1) $fatal(1, "events %0d %0d", ups, downs);
    $display("EMBEDDEDC_OK");
    $finish;
  end
endmodule
