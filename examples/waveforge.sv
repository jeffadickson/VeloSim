// Enable with --binary --trace -DWAVEFORGE_TAGS. Source 37 is this file.
`timescale 1ns/1ns
module transfer;
  `include "velosim_waveforge.svh"
  logic [1:0] response;
  initial begin
    $dumpfile("transfer.vcd");
    $dumpvars(0, transfer);
    #1 `WF_CHECKPOINT(37, 32'h80000001, "start");
    #1 `WF_NOTE(37, "0123456789ABCDEF0123456789abcdef");
    #1 `WF_BEGIN(37, 19, "first request");
    #2 `WF_BEGIN(37, 19, "second request");
    #1 `WF_STATE(37, 16'h8001, 3, "request to response");
    #1 response = 2'b00;
    #1 `WF_ASSERT(37, response, "response absent");
    #1 `WF_COVER(37, 4, "wait");
    #1 response = 2'b0x;
    #1 `WF_ASSERT(37, response, "response unsettled");
    #1 `WF_COVER(37, 4, "wait");
    #1 response = 2'bz0;
    #1 `WF_ASSERT(37, response, "driver released");
    #1 response = 2'b1x;
    #1 `WF_ASSERT(37, response, "response present");
    #1 `WF_END(37, 19, "first response");
    #3 `WF_END(37, 19, "second response");
    #1 $finish;
  end
endmodule
