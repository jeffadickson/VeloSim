// PULP's AXI crossbar with 8 masters and 8 memories, 64 bits wide. Every master writes and reads random bursts of 1 to
// 16 beats at random memories at the same time. +bursts sets the number of read bursts to finish.
`include "axi/typedef.svh"
package xbar_types;
    typedef logic [31:0] addr_t;
    typedef logic [3:0] id_t;
    typedef logic [6:0] wide_id_t;
    typedef logic [63:0] data_t;
    typedef logic [7:0] strb_t;
    typedef logic [0:0] user_t;
    `AXI_TYPEDEF_ALL(s, addr_t, id_t, data_t, strb_t, user_t)
    `AXI_TYPEDEF_ALL(m, addr_t, wide_id_t, data_t, strb_t, user_t)
endpackage

module xbar_master import xbar_types::*; #(parameter int ME = 0) (
    input logic clk, rst_n, output s_req_t req, input s_resp_t resp, output logic [31:0] bursts, sum);
    logic [31:0] w, r;
    logic [7:0] beats;
    logic aw_valid, w_valid, ar_valid;
    logic [3:0] open, pause;
    function automatic logic [31:0] mix(input logic [31:0] x);
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        return x;
    endfunction
    always_comb begin
        req = '0;
        req.aw.id = w[31:28];
        req.aw.addr = {13'd0, w[27:25], 4'd0, w[24:21], 5'd0, 3'd0};
        req.aw.len = 8'(w[20:17]);
        req.aw.size = 3'd3;
        req.aw.burst = axi_pkg::BURST_INCR;
        req.aw_valid = aw_valid;
        req.w.data = {w, 24'(ME), beats};
        req.w.strb = '1;
        req.w.last = beats == 8'(w[20:17]);
        req.w_valid = w_valid;
        req.b_ready = 1;
        req.ar.id = r[31:28];
        req.ar.addr = {13'd0, r[27:25], 4'd0, r[24:21], 5'd0, 3'd0};
        req.ar.len = 8'(r[20:17]);
        req.ar.size = 3'd3;
        req.ar.burst = axi_pkg::BURST_INCR;
        req.ar_valid = ar_valid && open < 4;
        req.r_ready = pause != 0;
    end
    always_ff @(posedge clk or negedge rst_n) if (!rst_n) begin
        w <= 32'h1234_5671 + 32'(ME * 7919); r <= 32'h7654_3211 + 32'(ME * 104729);
        beats <= '0; aw_valid <= 0; w_valid <= 0; ar_valid <= 0; open <= '0; pause <= 4'(ME); bursts <= '0; sum <= '0;
    end else begin
        if (!aw_valid && !w_valid) begin
            w <= mix(w); aw_valid <= 1; w_valid <= 1; beats <= '0;
        end else begin
            if (resp.aw_ready) aw_valid <= 0;
            if (w_valid && resp.w_ready) begin
                beats <= beats + 1;
                if (req.w.last) w_valid <= 0;
            end
        end
        ar_valid <= 1;
        pause <= pause + 1;
        if (req.ar_valid && resp.ar_ready) r <= mix(r);
        open <= open + 4'(req.ar_valid && resp.ar_ready) - 4'(resp.r_valid && req.r_ready && resp.r.last);
        if (resp.r_valid && req.r_ready) begin
            sum <= {sum[30:0], sum[31]} ^ resp.r.data[31:0] ^ resp.r.data[63:32] ^ {28'd0, resp.r.id};
            if (resp.r.last) bursts <= bursts + 1;
        end
    end
endmodule

module xbar_memory import xbar_types::*; (input logic clk, rst_n, input m_req_t req, output m_resp_t resp);
    data_t mem [0:511];
    logic writing, answer, reading;
    logic [8:0] wa, ra;
    logic [7:0] left;
    wide_id_t wid, rid;
    initial for (int i = 0; i < 512; i++) mem[i] = 64'(i) * 64'h9e37_79b9_7f4a_7c15;
    always_comb begin
        resp = '0;
        resp.aw_ready = !writing && !answer;
        resp.w_ready = writing;
        resp.b_valid = answer;
        resp.b.id = wid;
        resp.ar_ready = !reading;
        resp.r_valid = reading;
        resp.r.id = rid;
        resp.r.data = mem[ra];
        resp.r.last = left == 0;
    end
    always_ff @(posedge clk or negedge rst_n) if (!rst_n) begin
        writing <= 0; answer <= 0; reading <= 0; wa <= '0; ra <= '0; left <= '0; wid <= '0; rid <= '0;
    end else begin
        if (req.aw_valid && resp.aw_ready) begin writing <= 1; wa <= req.aw.addr[11:3]; wid <= req.aw.id; end
        if (req.w_valid && resp.w_ready) begin
            wa <= wa + 1;
            if (req.w.last) begin writing <= 0; answer <= 1; end
        end
        if (answer && req.b_ready) answer <= 0;
        if (req.ar_valid && resp.ar_ready) begin
            reading <= 1; ra <= req.ar.addr[11:3]; rid <= req.ar.id; left <= req.ar.len;
        end else if (reading && req.r_ready) begin
            ra <= ra + 1; left <= left - 1;
            if (left == 0) reading <= 0;
        end
    end
    always_ff @(posedge clk) if (req.w_valid && resp.w_ready)
        for (int i = 0; i < 8; i++) if (req.w.strb[i]) mem[wa][8*i +: 8] <= req.w.data[8*i +: 8];
endmodule

module xbar_tb;
    import xbar_types::*;
    localparam int N = 8;
    localparam axi_pkg::xbar_cfg_t CFG = '{
        NoSlvPorts: N, NoMstPorts: N, MaxMstTrans: 8, MaxSlvTrans: 8, FallThrough: 1'b0,
        LatencyMode: axi_pkg::CUT_ALL_AX, PipelineStages: 0, AxiIdWidthSlvPorts: 4, AxiIdUsedSlvPorts: 3,
        UniqueIds: 1'b0, AxiAddrWidth: 32, AxiDataWidth: 64, NoAddrRules: N};
    logic clk = 0, rst_n = 0;
    longint unsigned bursts = 64'd1_000_000_000_000, total;
    s_req_t [N-1:0] sreq;
    s_resp_t [N-1:0] srsp;
    m_req_t [N-1:0] mreq;
    m_resp_t [N-1:0] mrsp;
    axi_pkg::xbar_rule_32_t [N-1:0] map;
    logic [31:0] count [0:N-1], sum [0:N-1];
    for (genvar i = 0; i < N; i++) begin : ports
        assign map[i] = '{idx: i, start_addr: 32'(i) << 16, end_addr: 32'(i + 1) << 16};
        xbar_master #(i) master(.clk, .rst_n, .req(sreq[i]), .resp(srsp[i]), .bursts(count[i]), .sum(sum[i]));
        xbar_memory memory(.clk, .rst_n, .req(mreq[i]), .resp(mrsp[i]));
    end
    axi_xbar #(.Cfg(CFG), .ATOPs(1'b0), .slv_aw_chan_t(s_aw_chan_t), .mst_aw_chan_t(m_aw_chan_t), .w_chan_t(s_w_chan_t),
        .slv_b_chan_t(s_b_chan_t), .mst_b_chan_t(m_b_chan_t), .slv_ar_chan_t(s_ar_chan_t), .mst_ar_chan_t(m_ar_chan_t),
        .slv_r_chan_t(s_r_chan_t), .mst_r_chan_t(m_r_chan_t), .slv_req_t(s_req_t), .slv_resp_t(s_resp_t),
        .mst_req_t(m_req_t), .mst_resp_t(m_resp_t), .rule_t(axi_pkg::xbar_rule_32_t)) dut (
        .clk_i(clk), .rst_ni(rst_n), .slv_ports_req_i(sreq), .slv_ports_resp_o(srsp), .mst_ports_req_o(mreq),
        .mst_ports_resp_i(mrsp), .addr_map_i(map), .en_default_mst_port_i('0), .default_mst_port_i('0));

    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("bursts=%d", bursts));
        repeat (4) @(negedge clk);
        rst_n = 1;
        forever begin
            repeat (256) @(negedge clk);
            total = 0;
            for (int i = 0; i < N; i++) total += 64'(count[i]);
            if (total >= bursts) begin
                automatic logic [31:0] all = '0;
                for (int i = 0; i < N; i++) all = {all[30:0], all[31]} ^ sum[i];
                $display("%0d read bursts, checksum %h", total, all);
                $finish;
            end
        end
    end
`include "__rtlmeter_top_include.vh"
endmodule
