// Context flows through continuous and procedural assignments. Mixed
// widths must constrain each field before the structure is assembled.
module t;
  typedef struct packed {
    bit valid;
    logic [2:0] code;
    logic [7:0] count;
  } message_t;
  int n;
  message_t direct,queued;
  assign direct='{count:n+1,valid:1,code:n-1};
  initial begin
    n=7;
    queued='{default:13};
    #1;
    if (direct!==12'he08 || queued!==12'hd0d) $stop;
    n=12;
    queued='{code:2,default:1};
    #1;
    if (direct!==12'hb0d || queued!==12'ha01) $stop;
    queued<='{0,n+1,n+2};
    #1;
    if (queued!==12'h50e) $stop;
    $display("PACKED_RECORD_OK");
    $finish;
  end
endmodule
