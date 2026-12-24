// Runs examples/rv32i_core.sv on the program of docs/slang_frontend.md: a loop with Fibonacci steps, a memory
// store and load, and a hash mix. +loops changes the repeat count, which the program keeps in x2.
module rv32i_tb;
    logic clk = 0, rst_n = 0, imem_we = 0;
    logic [7:0] imem_waddr = '0;
    logic [31:0] imem_wdata = '0;
    logic [31:0] pc, inst, a0, a1, cycle_count;
    logic halted;
    int loops = 100_000_000;

    logic [31:0] program_ [0:22] = '{
        32'hff002083, 32'h0007a137, 32'h12010113, 32'h00000193, 32'h00100213, 32'h00100293, 32'h00008513,
        32'h00520333, 32'h00028213, 32'h00030293, 32'h00f1f393, 32'h00239393, 32'h0063a023, 32'h0003a403,
        32'h008544b3, 32'h00355613, 32'h00c48533, 32'h00141693, 32'h00d50533, 32'h00118193, 32'hfc21c6e3,
        32'h00018593, 32'h00100073};

    rv32i_core dut(.clk, .rst_n, .imem_we, .imem_waddr, .imem_wdata, .host_arg(32'h1357_2468),
                   .pc, .inst, .x10_a0(a0), .x11_a1(a1), .cycle_count, .halted);
    always #5 clk = ~clk;

    initial begin
        void'($value$plusargs("loops=%d", loops));
        // lui and addi together load the repeat count. addi takes a signed value, so round the upper part.
        program_[1] = {20'((loops + 32'h800) >> 12), 12'h137};
        program_[2] = {loops[11:0], 20'h10113};
        for (int i = 0; i < 23; i++) begin
            @(negedge clk);
            imem_we = 1;
            imem_waddr = 8'(i);
            imem_wdata = program_[i];
        end
        @(negedge clk) imem_we = 0;
        @(negedge clk) rst_n = 1;
        while (!halted) @(negedge clk);
        $display("halted");
        $finish;
    end
    final $display("a0 %h a1 %0d after %0d cycles", a0, a1, cycle_count);
`include "__rtlmeter_top_include.vh"
endmodule
