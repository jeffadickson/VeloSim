// VeloSim Cross-Target Cosimulation Example: Pipelined DRAM BIST Controller
// Talks to the shared C++20 StaticDram model (libvelosim_dram.so) across
// C++, Rust, and C# exported simulation targets.
module dram_controller (
    input  logic        clk,
    input  logic        rst_n,
    input  logic        dram_req_ready,
    input  logic        dram_rvalid,
    input  logic [31:0] dram_rdata,
    output logic        dram_req_valid,
    output logic        dram_we,
    output logic [31:0] dram_addr,
    output logic [31:0] dram_wdata,
    output logic [3:0]  dram_wstrb,
    output logic [31:0] digest,
    output logic [7:0]  reads_seen,
    output logic        done
);
    // FSM states: 0 = WRITE, 1 = BYTE_PATCH, 2 = READ, 3 = WAIT_READS, 4 = DONE
    logic [2:0]  state;
    logic [4:0]  idx;
    logic [31:0] acc;
    logic [7:0]  rx_count;

    assign digest     = acc;
    assign reads_seen = rx_count;
    assign done       = (state == 3'd4);

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            state          <= 3'd0;
            idx            <= 5'd0;
            acc            <= 32'h1357_2468;
            rx_count       <= 8'd0;
            dram_req_valid <= 1'b0;
            dram_we        <= 1'b0;
            dram_addr      <= 32'd0;
            dram_wdata     <= 32'd0;
            dram_wstrb     <= 4'hF;
        end else begin
            if (dram_rvalid) begin
                acc      <= (acc ^ dram_rdata) + 32'h9E37_79B9;
                rx_count <= rx_count + 8'd1;
            end

            case (state)
                3'd0: begin
                    // Write 16 words spread across banks & rows (stride 64 hits different banks/rows).
                    if (dram_req_ready) begin
                        dram_req_valid <= 1'b1;
                        dram_we        <= 1'b1;
                        dram_addr      <= {21'd0, idx, 6'd0} + {27'd0, idx};
                        dram_wdata     <= 32'hA500_0000 | ({27'd0, idx} * 32'h0001_0101);
                        dram_wstrb     <= 4'hF;
                        if (idx == 5'd15) begin
                            state <= 3'd1;
                            idx   <= 5'd0;
                        end else begin
                            idx <= idx + 5'd1;
                        end
                    end
                end
                3'd1: begin
                    // Partial byte-strobe patch on word 0 (replace low byte with 0xEE).
                    if (dram_req_ready) begin
                        dram_req_valid <= 1'b1;
                        dram_we        <= 1'b1;
                        dram_addr      <= 32'd0;
                        dram_wdata     <= 32'h0000_00EE;
                        dram_wstrb     <= 4'b0001;
                        state          <= 3'd2;
                        idx            <= 5'd0;
                    end
                end
                3'd2: begin
                    // Read back all 16 words across banks/rows.
                    if (dram_req_ready) begin
                        dram_req_valid <= 1'b1;
                        dram_we        <= 1'b0;
                        dram_addr      <= {21'd0, idx, 6'd0} + {27'd0, idx};
                        dram_wdata     <= 32'd0;
                        dram_wstrb     <= 4'hF;
                        if (idx == 5'd15) begin
                            state <= 3'd3;
                        end else begin
                            idx <= idx + 5'd1;
                        end
                    end
                end
                3'd3: begin
                    dram_req_valid <= 1'b0;
                    dram_we        <= 1'b0;
                    if (rx_count == 8'd16) begin
                        state <= 3'd4;
                    end
                end
                default: begin
                    dram_req_valid <= 1'b0;
                    dram_we        <= 1'b0;
                end
            endcase
        end
    end
endmodule
