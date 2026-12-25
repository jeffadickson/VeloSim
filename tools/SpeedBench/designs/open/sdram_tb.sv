// Random bursts through ultraembedded's AXI SDRAM controller into a 32 MB SDRAM. Every burst that was written is read
// back later and checked. +bursts sets the number of write and read pairs.
module sdram_chip(input logic clk, cke, cs_n, ras_n, cas_n, we_n, input logic [1:0] dqm, ba, input logic [12:0] a,
                  input logic [15:0] d, output logic [15:0] q);
    logic [15:0] mem [0:(1 << 24) - 1];
    logic [12:0] row [0:3];
    logic [23:0] read_at, write_at;
    logic reading = 0, writing = 0;
    logic [15:0] stage;
    wire [23:0] here = {row[ba], ba, a[8:0]};
    wire read = {cs_n, ras_n, cas_n, we_n} == 4'b0101, write = {cs_n, ras_n, cas_n, we_n} == 4'b0100;
    always_ff @(posedge clk) if (cke) begin
        if ({cs_n, ras_n, cas_n, we_n} == 4'b0011) row[ba] <= a;
        reading <= read;
        writing <= write;
        read_at <= here ^ 24'd1;
        write_at <= here ^ 24'd1;
        stage <= read ? mem[here] : mem[read_at];
        q <= stage;
        if (write) begin
            if (!dqm[0]) mem[here][7:0] <= d[7:0];
            if (!dqm[1]) mem[here][15:8] <= d[15:8];
        end else if (writing) begin
            if (!dqm[0]) mem[write_at][7:0] <= d[7:0];
            if (!dqm[1]) mem[write_at][15:8] <= d[15:8];
        end
    end
endmodule

module sdram_tb;
    logic clk = 0, rst = 1;
    int bursts = 100_000_000, done = 0, errors = 0;
    logic awvalid = 0, awready, wvalid = 0, wready, bvalid, arvalid = 0, arready, rvalid, rlast, wlast;
    logic [31:0] addr = '0, rdata, wdata, seed = 32'h1234_5678, sum = '0;
    logic [1:0] bresp, rresp, ba, dqm;
    logic [3:0] bid, rid, beat = 0;
    logic sclk, cke, cs, ras, cas, we, den;
    logic [12:0] sa;
    logic [15:0] sd, sq;
    typedef enum logic [2:0] {PICK, WRITE, RESPONSE, READ, DATA} state_t;
    state_t state = PICK;

    sdram_axi dut(.clk_i(clk), .rst_i(rst), .inport_awvalid_i(awvalid), .inport_awaddr_i(addr), .inport_awid_i(4'd1),
        .inport_awlen_i(8'd7), .inport_awburst_i(2'b01), .inport_wvalid_i(wvalid), .inport_wdata_i(wdata),
        .inport_wstrb_i(4'hf), .inport_wlast_i(wlast), .inport_bready_i(1'b1), .inport_arvalid_i(arvalid),
        .inport_araddr_i(addr), .inport_arid_i(4'd2), .inport_arlen_i(8'd7), .inport_arburst_i(2'b01),
        .inport_rready_i(1'b1), .sdram_data_input_i(sq), .inport_awready_o(awready), .inport_wready_o(wready),
        .inport_bvalid_o(bvalid), .inport_bresp_o(bresp), .inport_bid_o(bid), .inport_arready_o(arready),
        .inport_rvalid_o(rvalid), .inport_rdata_o(rdata), .inport_rresp_o(rresp), .inport_rid_o(rid),
        .inport_rlast_o(rlast), .sdram_clk_o(sclk), .sdram_cke_o(cke), .sdram_cs_o(cs), .sdram_ras_o(ras),
        .sdram_cas_o(cas), .sdram_we_o(we), .sdram_dqm_o(dqm), .sdram_addr_o(sa), .sdram_ba_o(ba),
        .sdram_data_output_o(sd), .sdram_data_out_en_o(den));
    sdram_chip chip(.clk(sclk), .cke, .cs_n(cs), .ras_n(ras), .cas_n(cas), .we_n(we), .dqm, .ba, .a(sa), .d(sd), .q(sq));

    function automatic logic [31:0] mix(input logic [31:0] x);
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        return x;
    endfunction
    assign wdata = mix(addr + 32'(beat) * 32'd4 + 32'(done) + 32'd1);
    assign wlast = beat == 7;

    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("bursts=%d", bursts));
        repeat (4) @(negedge clk);
        rst = 0;
    end
    always_ff @(posedge clk) if (!rst) case (state)
        PICK: begin
            seed <= mix(seed);
            addr <= {7'd0, seed[24:5], 5'd0};
            awvalid <= 1; wvalid <= 1; beat <= 0;
            state <= WRITE;
        end
        WRITE: begin
            if (awvalid && awready) awvalid <= 0;
            if (wvalid && wready) begin
                beat <= beat + 1;
                if (wlast) wvalid <= 0;
            end
            if (!awvalid && !wvalid) state <= RESPONSE;
            if (bvalid) begin state <= READ; arvalid <= 1; beat <= 0; end
        end
        RESPONSE: if (bvalid) begin state <= READ; arvalid <= 1; beat <= 0; end
        READ, DATA: begin
            if (arvalid && arready) begin arvalid <= 0; state <= DATA; end
            if (rvalid) begin
                if (rdata != wdata) errors <= errors + 1;
                sum <= {sum[30:0], sum[31]} ^ rdata;
                beat <= beat + 1;
                if (rlast) begin
                    done <= done + 1;
                    state <= PICK;
                    if (done + 1 == bursts) begin
                        $display("%0d bursts, %0d wrong words, checksum %h", done + 1, errors + 32'(rdata != wdata), sum ^ rdata);
                        $finish;
                    end
                end
            end
        end
        default: state <= PICK;
    endcase
`include "__rtlmeter_top_include.vh"
endmodule
