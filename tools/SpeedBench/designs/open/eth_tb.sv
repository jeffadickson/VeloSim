// The design ends its files with `resetall, after which simulators choose different time units.
`timescale 1ns / 1ps
// A 10G Ethernet MAC with its FIFOs, looped back. The MAC runs at 156.25 MHz and the user side at 200 MHz, so
// every packet crosses between unrelated clocks twice. Packet lengths are random from 60 to 1500 bytes.
// +packets sets the number of packets.
module eth_tb;
    logic logic_clk = 0, mac_clk = 0, logic_rst = 1, mac_rst = 1;
    int packets = 100_000_000, sent = 0, received = 0, bad = 0;
    logic [63:0] tdata, rdata, xd, lfsr = 64'h0123_4567_89ab_cdef, sum = '0;
    logic [7:0] tkeep, rkeep, xc;
    logic tvalid = 0, tready, tlast, rvalid, rready, rlast;
    logic [0:0] tuser = '0, ruser;
    logic [10:0] left = '0;
    longint unsigned bytes = 0;

    eth_mac_10g_fifo dut(.rx_clk(mac_clk), .rx_rst(mac_rst), .tx_clk(mac_clk), .tx_rst(mac_rst), .logic_clk,
        .logic_rst, .ptp_sample_clk(1'b0), .tx_axis_tdata(tdata), .tx_axis_tkeep(tkeep), .tx_axis_tvalid(tvalid),
        .tx_axis_tready(tready), .tx_axis_tlast(tlast), .tx_axis_tuser(tuser), .m_axis_tx_ptp_ts_96(),
        .m_axis_tx_ptp_ts_tag(), .m_axis_tx_ptp_ts_valid(), .m_axis_tx_ptp_ts_ready(1'b1), .rx_axis_tdata(rdata),
        .rx_axis_tkeep(rkeep), .rx_axis_tvalid(rvalid), .rx_axis_tready(rready), .rx_axis_tlast(rlast),
        .rx_axis_tuser(ruser), .xgmii_rxd(xd), .xgmii_rxc(xc), .xgmii_txd(xd), .xgmii_txc(xc),
        .tx_error_underflow(), .tx_fifo_overflow(), .tx_fifo_bad_frame(), .tx_fifo_good_frame(),
        .rx_error_bad_frame(), .rx_error_bad_fcs(), .rx_fifo_overflow(), .rx_fifo_bad_frame(), .rx_fifo_good_frame(),
        .ptp_ts_96('0), .ptp_ts_step(1'b0), .cfg_ifg(8'd12), .cfg_tx_enable(1'b1), .cfg_rx_enable(1'b1));

    always #25 logic_clk = ~logic_clk;
    always #32 mac_clk = ~mac_clk;
    initial begin
        void'($value$plusargs("packets=%d", packets));
        #400 logic_rst = 0;
        mac_rst = 0;
    end

    assign tdata = lfsr;
    assign tlast = left <= 8;
    assign tkeep = tlast ? 8'hff >> (4'd8 - left[3:0]) : 8'hff;
    assign rready = 1'b1;
    always_ff @(posedge logic_clk) if (!logic_rst) begin
        if (!tvalid || tready) begin
            lfsr <= {lfsr[62:0], lfsr[63] ^ lfsr[62] ^ lfsr[60] ^ lfsr[59]} ^ {lfsr[0], 63'd0};
            if (!tvalid || tlast) begin
                tvalid <= sent < packets;
                sent <= sent + 1;
                left <= 11'd60 + (lfsr[20:10] > 1440 ? 11'(lfsr[20:10] - 1024) : lfsr[20:10]);
            end else left <= left - 8;
        end
        if (rvalid && rready) begin
            for (int i = 0; i < 8; i++) if (rkeep[i]) sum[8*i +: 8] <= {sum[8*i +: 7], sum[8*i + 7]} ^ rdata[8*i +: 8];
            bytes <= bytes + 64'($countones(rkeep));
            if (rlast) begin
                if (ruser[0]) bad <= bad + 1;
                received <= received + 1;
                if (received + 1 == packets) begin
                    $display("%0d packets, %0d bytes, %0d bad, checksum %h", received + 1, bytes, bad, sum);
                    $finish;
                end
            end
        end
    end
`include "__rtlmeter_top_include.vh"
endmodule
