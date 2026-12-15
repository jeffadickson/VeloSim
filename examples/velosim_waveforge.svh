// Module-local WaveForge instrumentation. Include once inside each writer.
// Use the WaveForge sample header OR this one. Both publish the same six buses.
// Limit each scope to one event per precision tick and 1..32 printable ASCII bytes.
`ifdef WAVEFORGE_TAGS
  logic [63:0] wf_tag = 0, wf_fields = 0;
  logic [63:0] wf_text0, wf_text1, wf_text2, wf_text3;

  // Take the payload by value. In particular an assertion operand with
  // side effects must only be evaluated once, even when the result is X.
  task automatic vsim_publish(input integer line_number, input [15:0] origin,
                              input [7:0] code, input [255:0] label_bits,
                              input [31:0] payload);
    logic [31:0] data_word;
    logic [15:0] serial;
    begin
      if (line_number <= 0 || line_number > 65535)
        $fatal(1, "WaveForge source line does not fit the tag");
      data_word = payload;
      if (code == 1) begin
        case (payload[0])
          1'b1: data_word = 1;
          1'b0: data_word = 0;
          default: data_word = 2;
        endcase
      end
      serial = wf_tag[15:0] + 1'b1;
      wf_text0 = label_bits[63:0];
      wf_text1 = label_bits[127:64];
      wf_text2 = label_bits[191:128];
      wf_text3 = label_bits[255:192];
      if (code == 0)
        wf_tag = {16'h5746, origin, line_number[15:0], serial};
      else begin
        wf_fields = {code, 8'h00, serial, data_word};
        wf_tag = {16'h5747, origin, line_number[15:0], serial};
      end
    end
  endtask

  `define WF_NOTE(ID,TEXT)         vsim_publish(`__LINE__,ID,0,TEXT,0)
  // Match the 32-bit payload without coercing an unknown verdict to a bit.
  `define WF_ASSERT(ID,OK,TEXT)    vsim_publish(`__LINE__,ID,1,TEXT,{31'b0,|(OK)})
  `define WF_BEGIN(ID,KEY,TEXT)    vsim_publish(`__LINE__,ID,2,TEXT,KEY)
  `define WF_END(ID,KEY,TEXT)      vsim_publish(`__LINE__,ID,3,TEXT,KEY)
  `define WF_COVER(ID,BIN,TEXT)    vsim_publish(`__LINE__,ID,4,TEXT,BIN)
  `define WF_STATE(ID,OLD,NEW,TEXT) vsim_publish(`__LINE__,ID,5,TEXT,{16'(OLD),16'(NEW)})
  `define WF_CHECKPOINT(ID,K,TEXT) vsim_publish(`__LINE__,ID,6,TEXT,K)
`else
  // Leave the caller’s semicolon as the null statement after a delay.
  `define WF_NOTE(ID,TEXT)
  `define WF_ASSERT(ID,OK,TEXT)
  `define WF_BEGIN(ID,KEY,TEXT)
  `define WF_END(ID,KEY,TEXT)
  `define WF_COVER(ID,BIN,TEXT)
  `define WF_STATE(ID,OLD,NEW,TEXT)
  `define WF_CHECKPOINT(ID,K,TEXT)
`endif
