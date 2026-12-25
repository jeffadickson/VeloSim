// The Ibex processor in its fast configuration (single-cycle multiplier, branch target ALU, writeback stage) with
// 1 MB of memory that answers after one clock. Runs firmware.hex (see firmware.c). +passes sets how often the
// program repeats its work.
module ibex_tb;
    import ibex_pkg::*;
    logic clk = 0, rst_n = 0;
    logic [31:0] mem [0:(1 << 18) - 1];
    int passes = 100_000_000;
    logic ireq, irv = 0, dreq, drv = 0, dwe;
    logic [31:0] ia, ird, da, dwd, drd;
    logic [3:0] dbe;

    ibex_top #(.RV32M(RV32MSingleCycle), .BranchTargetALU(1'b1), .WritebackStage(1'b1)) dut (
        .clk_i(clk), .rst_ni(rst_n), .test_en_i(1'b0),
        .ram_cfg_icache_tag_i('{default: prim_ram_1p_pkg::RAM_1P_CFG_REQ_DEFAULT}), .ram_cfg_icache_tag_o(),
        .ram_cfg_icache_data_i('{default: prim_ram_1p_pkg::RAM_1P_CFG_REQ_DEFAULT}), .ram_cfg_icache_data_o(),
        .cheriot_enable_i(IbexMuBiOff), .cheriot_enable_shadow_i(IbexMuBiOff), .cheriot_enable_cmp_i(IbexMuBiOff),
        .hart_id_i(32'd0), .boot_addr_i(32'h8000_0000), .trvk_heap_base_addr_i(32'd0),
        .instr_req_o(ireq), .instr_gnt_i(ireq), .instr_rvalid_i(irv), .instr_addr_o(ia), .instr_rdata_i(ird),
        .instr_rdata_intg_i('0), .instr_err_i(1'b0),
        .data_req_o(dreq), .data_gnt_i(dreq), .data_rvalid_i(drv), .data_we_o(dwe), .data_be_o(dbe), .data_addr_o(da),
        .data_wdata_o(dwd), .data_wdata_intg_o(), .data_tag_o(), .data_rdata_i(drd), .data_rdata_intg_i('0),
        .data_tag_i(IbexMuBiOff), .data_err_i(1'b0),
        .trvk_revbm_req_o(), .trvk_revbm_gnt_i(1'b0), .trvk_revbm_rvalid_i(1'b0), .trvk_revbm_addr_o(),
        .trvk_revbm_rdata_i('0), .trvk_revbm_rdata_intg_i('0), .trvk_revbm_err_i(1'b0),
        .irq_software_i(1'b0), .irq_timer_i(1'b0), .irq_external_i(1'b0), .irq_fast_i('0), .irq_nm_i(1'b0),
        .scramble_key_valid_i(1'b0), .scramble_key_i('0), .scramble_nonce_i('0), .scramble_req_o(),
        .debug_req_i(1'b0), .crash_dump_o(), .double_fault_seen_o(),
        .fetch_enable_i(IbexMuBiOn), .mcounteren_writable_i(IbexMuBiOn),
        .alert_minor_o(), .alert_major_internal_o(), .alert_major_bus_o(), .core_sleep_o(), .lockstep_cmp_en_o(),
        .data_req_shadow_o(), .data_we_shadow_o(), .data_be_shadow_o(), .data_addr_shadow_o(), .data_wdata_shadow_o(),
        .data_wdata_intg_shadow_o(), .instr_req_shadow_o(), .instr_addr_shadow_o(), .trvk_revbm_req_shadow_o(),
        .trvk_revbm_addr_shadow_o(), .scan_rst_ni(1'b1));

    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("passes=%d", passes));
        $readmemh("firmware.hex", mem);
        repeat (4) @(negedge clk);
        rst_n = 1;
    end
    always_ff @(posedge clk) if (rst_n) begin
        irv <= ireq;
        if (ireq) ird <= mem[ia[19:2]];
        drv <= dreq;
        if (dreq && !dwe) drd <= da[31:24] == 8'h80 ? mem[da[19:2]] : passes;
        if (dreq && dwe) begin
            if (da[31:24] == 8'h80) begin
                for (int i = 0; i < 4; i++) if (dbe[i]) mem[da[19:2]][8*i +: 8] <= dwd[8*i +: 8];
            end else if (da[3:0] == 4) $write("%c", dwd[7:0]);
            else if (da[3:0] == 8) $finish;
        end
    end
`include "__rtlmeter_top_include.vh"
endmodule
