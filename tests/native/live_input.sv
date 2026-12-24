module t(input bit [7:0] src, input bit [7:0] driver,
         output wire [7:0] forced_net, output bit [7:0] forced_var,
         output wire [7:0] consumer);
  assign forced_net = driver;
  assign consumer = forced_net ^ forced_var ^ driver;
  initial begin
    force forced_net = src;
    force forced_var = src;
  end
endmodule
