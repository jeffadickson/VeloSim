// The dual-issue biRISC-V processor with its two 16 KB caches and 16 MB of memory behind AXI that answers after 8
// clocks. Runs firmware.hex (see firmware.c). +passes sets how often the program repeats its work.
module axi_ram_port(input logic clk, rst, input logic arvalid, input logic [31:0] araddr, input logic [7:0] arlen,
    input logic [3:0] arid, output logic arready, rvalid, rlast, output logic [31:0] raddr, output logic [3:0] rid,
    input logic rready);
    logic [2:0] wait_;
    logic [7:0] left;
    logic busy;
    assign arready = !busy;
    assign rvalid = busy && wait_ == 0;
    assign rlast = left == 0;
    always_ff @(posedge clk) if (rst) begin busy <= 0; wait_ <= '0; left <= '0; raddr <= '0; rid <= '0; end
    else if (arvalid && arready) begin busy <= 1; wait_ <= 3'd7; left <= arlen; raddr <= araddr; rid <= arid; end
    else if (busy) begin
        if (wait_ != 0) wait_ <= wait_ - 1;
        else if (rready) begin raddr <= raddr + 4; left <= left - 1; if (left == 0) busy <= 0; end
    end
endmodule

module biriscv_tb;
    logic clk = 0, rst = 1;
    logic [31:0] mem [0:(1 << 22) - 1];
    int passes = 100_000_000;
    logic iarv, iarr, irv, irl, irr, darv, darr, drv, drl, drr, awv, awr, wv, wr, wl, bv, br;
    logic [31:0] iara, ira, dara, dra, awa, wd, wa, ira2;
    logic [7:0] iarl, darl, awl;
    logic [3:0] iari, iri, dari, dri, awi, bi, ws;
    logic writing = 0;

    riscv_top #(.SUPPORT_SUPER(0), .SUPPORT_MMU(0), .MEM_CACHE_ADDR_MIN(32'h8000_0000), .MEM_CACHE_ADDR_MAX(32'h80ff_ffff)) dut (
        .clk_i(clk), .rst_i(rst), .axi_i_awready_i(1'b0), .axi_i_wready_i(1'b0), .axi_i_bvalid_i(1'b0),
        .axi_i_bresp_i(2'b0), .axi_i_bid_i(4'b0), .axi_i_arready_i(iarr), .axi_i_rvalid_i(irv),
        .axi_i_rdata_i(mem[ira[23:2]]), .axi_i_rresp_i(2'b0), .axi_i_rid_i(iri), .axi_i_rlast_i(irl),
        .axi_d_awready_i(awr), .axi_d_wready_i(wr), .axi_d_bvalid_i(bv), .axi_d_bresp_i(2'b0), .axi_d_bid_i(bi),
        .axi_d_arready_i(darr), .axi_d_rvalid_i(drv), .axi_d_rdata_i(dra[31:24] == 8'h80 ? mem[dra[23:2]] : passes),
        .axi_d_rresp_i(2'b0), .axi_d_rid_i(dri), .axi_d_rlast_i(drl), .intr_i(1'b0), .reset_vector_i(32'h8000_0000),
        .axi_i_awvalid_o(), .axi_i_awaddr_o(), .axi_i_awid_o(), .axi_i_awlen_o(), .axi_i_awburst_o(), .axi_i_wvalid_o(),
        .axi_i_wdata_o(), .axi_i_wstrb_o(), .axi_i_wlast_o(), .axi_i_bready_o(), .axi_i_arvalid_o(iarv),
        .axi_i_araddr_o(iara), .axi_i_arid_o(iari), .axi_i_arlen_o(iarl), .axi_i_arburst_o(), .axi_i_rready_o(irr),
        .axi_d_awvalid_o(awv), .axi_d_awaddr_o(awa), .axi_d_awid_o(awi), .axi_d_awlen_o(awl), .axi_d_awburst_o(),
        .axi_d_wvalid_o(wv), .axi_d_wdata_o(wd), .axi_d_wstrb_o(ws), .axi_d_wlast_o(wl), .axi_d_bready_o(br),
        .axi_d_arvalid_o(darv), .axi_d_araddr_o(dara), .axi_d_arid_o(dari), .axi_d_arlen_o(darl), .axi_d_arburst_o(),
        .axi_d_rready_o(drr));
    axi_ram_port code(.clk, .rst, .arvalid(iarv), .araddr(iara), .arlen(iarl), .arid(iari), .arready(iarr), .rvalid(irv),
                      .rlast(irl), .raddr(ira), .rid(iri), .rready(irr));
    axi_ram_port data(.clk, .rst, .arvalid(darv), .araddr(dara), .arlen(darl), .arid(dari), .arready(darr), .rvalid(drv),
                      .rlast(drl), .raddr(dra), .rid(dri), .rready(drr));

    assign awr = !writing && !bv;
    assign wr = writing;
    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("passes=%d", passes));
        $readmemh("firmware.hex", mem);
        repeat (4) @(negedge clk);
        rst = 0;
    end
    always_ff @(posedge clk) if (rst) begin writing <= 0; bv <= 0; bi <= '0; wa <= '0; end
    else begin
        if (awv && awr) begin writing <= 1; wa <= awa; bi <= awi; end
        if (wv && wr) begin
            wa <= wa + 4;
            if (wl) begin writing <= 0; bv <= 1; end
            if (wa[31:24] == 8'h80) begin
                for (int i = 0; i < 4; i++) if (ws[i]) mem[wa[23:2]][8*i +: 8] <= wd[8*i +: 8];
            end else if (wa[3:0] == 4) $write("%c", wd[7:0]);
            else if (wa[3:0] == 8) $finish;
        end
        if (bv && br) bv <= 0;
    end
`include "__rtlmeter_top_include.vh"
endmodule
