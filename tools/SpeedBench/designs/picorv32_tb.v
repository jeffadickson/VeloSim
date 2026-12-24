// Runs Dhrystone on PicoRV32 (github.com/YosysHQ/picorv32), with the options of its own Dhrystone testbench:
// barrel shifter, fast multiplier and divider, and a memory that answers in one clock. The program is dhry.hex.
`timescale 1 ns / 1 ps
module picorv32_tb;
    reg clk = 0;
    reg resetn = 0;
    wire trap;
    wire mem_valid, mem_instr, mem_la_read, mem_la_write;
    wire [31:0] mem_addr, mem_wdata, mem_la_addr, mem_la_wdata;
    wire [3:0] mem_wstrb, mem_la_wstrb;
    reg [31:0] mem_rdata;
    integer passes;
    reg [7:0] memory [0:256*1024-1];

    always #5 clk = ~clk;
    initial begin
        $readmemh("dhry.hex", memory);
        // dhry.hex reads its number of passes from this address.
        if (!$value$plusargs("iterations=%d", passes)) passes = 1_000_000;
        {memory['h3fff3], memory['h3fff2], memory['h3fff1], memory['h3fff0]} = passes;
        repeat (100) @(posedge clk);
        resetn <= 1;
    end

    picorv32 #(.BARREL_SHIFTER(1), .ENABLE_FAST_MUL(1), .ENABLE_DIV(1),
               .PROGADDR_RESET('h10000), .STACKADDR('h10000)) uut (
        .clk(clk), .resetn(resetn), .trap(trap),
        .mem_valid(mem_valid), .mem_instr(mem_instr), .mem_ready(1'b1),
        .mem_addr(mem_addr), .mem_wdata(mem_wdata), .mem_wstrb(mem_wstrb), .mem_rdata(mem_rdata),
        .mem_la_read(mem_la_read), .mem_la_write(mem_la_write),
        .mem_la_addr(mem_la_addr), .mem_la_wdata(mem_la_wdata), .mem_la_wstrb(mem_la_wstrb));

    always @(posedge clk) begin
        if (mem_la_read) begin
            mem_rdata[ 7: 0] <= memory[mem_la_addr[17:0] + 0];
            mem_rdata[15: 8] <= memory[mem_la_addr[17:0] + 1];
            mem_rdata[23:16] <= memory[mem_la_addr[17:0] + 2];
            mem_rdata[31:24] <= memory[mem_la_addr[17:0] + 3];
        end
        if (mem_la_write) begin
            if (mem_la_addr == 32'h1000_0000) $write("%c", mem_la_wdata[7:0]);
            else begin
                if (mem_la_wstrb[0]) memory[mem_la_addr[17:0] + 0] <= mem_la_wdata[ 7: 0];
                if (mem_la_wstrb[1]) memory[mem_la_addr[17:0] + 1] <= mem_la_wdata[15: 8];
                if (mem_la_wstrb[2]) memory[mem_la_addr[17:0] + 2] <= mem_la_wdata[23:16];
                if (mem_la_wstrb[3]) memory[mem_la_addr[17:0] + 3] <= mem_la_wdata[31:24];
            end
        end
        if (resetn && trap) begin
            $display("TRAP");
            $finish;
        end
    end
`include "__rtlmeter_top_include.vh"
endmodule
