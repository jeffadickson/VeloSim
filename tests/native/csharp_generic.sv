// Forward the same formal through two independent specializations.
// Wait for both child writes before allowing the completion marker.
interface channel #(parameter W = 1);
  logic [W-1:0] data;
  logic [W-1:0] reply;
  function int read_data();
    return int'(data);
  endfunction
  task write_reply(input int result);
    reply = result[W-1:0];
  endtask
  modport device(input data, output reply, import read_data, import write_reply);
endinterface
module worker(input logic active, interface.device link);
  initial begin
    #1;
    if (!active) $stop;
    if (link.read_data() != int'(link.data)) $stop;
    link.write_reply(link.read_data() + link.W);
  end
endmodule
module relay(interface port);
  worker child(1'b1, port);
endmodule
module t;
  channel #(5) smallBus();
  channel #(11) bigBus();
  relay a(.port(smallBus));
  relay b(bigBus);
  initial begin
    smallBus.data = 30;
    bigBus.data = 1022;
    #2;
    if (smallBus.reply != 3 || bigBus.reply != 1033) $stop;
    $display("GENERIC_OK");
    $finish;
  end
endmodule
