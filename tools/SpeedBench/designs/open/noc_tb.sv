// A network on a chip: 8 by 8 routers in a mesh, each with five ports, four-entry input FIFOs, XY routing and
// round-robin arbitration. Every node sends packets of one flit to random nodes and checks what it gets.
// +flits sets the number of flits to deliver.
package noc_pkg;
    typedef struct packed {logic [2:0] dx, dy, sx, sy; logic [31:0] data;} flit_t;
    typedef enum logic [2:0] {LOCAL, NORTH, SOUTH, EAST, WEST} port_t;
endpackage

module noc_fifo import noc_pkg::*; (input logic clk, rst, input logic put, input flit_t in, output logic full,
                                    input logic get, output flit_t out, output logic empty);
    flit_t mem [0:3];
    logic [2:0] head, tail;
    assign empty = head == tail;
    assign full = head[1:0] == tail[1:0] && head[2] != tail[2];
    assign out = mem[head[1:0]];
    always_ff @(posedge clk) if (rst) begin head <= '0; tail <= '0; end
    else begin
        if (put && !full) begin mem[tail[1:0]] <= in; tail <= tail + 1; end
        if (get && !empty) head <= head + 1;
    end
endmodule

module noc_router import noc_pkg::*; #(parameter int X = 0, Y = 0) (
    input logic clk, rst, input flit_t [4:0] in, input logic [4:0] in_valid, output logic [4:0] in_ready,
    output flit_t [4:0] out, output logic [4:0] out_valid, input logic [4:0] out_ready);
    flit_t [4:0] head;
    logic [4:0] empty, full, get;
    logic [4:0][2:0] want, last, grant;
    logic [4:0] granted;
    for (genvar i = 0; i < 5; i++) begin : inputs
        noc_fifo fifo(.clk, .rst, .put(in_valid[i]), .in(in[i]), .full(full[i]), .get(get[i]), .out(head[i]), .empty(empty[i]));
        assign in_ready[i] = !full[i];
        always_comb begin
            if (head[i].dx > 3'(X)) want[i] = EAST;
            else if (head[i].dx < 3'(X)) want[i] = WEST;
            else if (head[i].dy > 3'(Y)) want[i] = SOUTH;
            else if (head[i].dy < 3'(Y)) want[i] = NORTH;
            else want[i] = LOCAL;
        end
    end
    always_comb begin
        get = '0;
        for (int o = 0; o < 5; o++) begin
            granted[o] = 0;
            grant[o] = '0;
            for (int k = 1; k <= 5; k++) begin
                automatic int i = (int'(last[o]) + k) % 5;
                if (!granted[o] && !empty[i] && int'(want[i]) == o) begin granted[o] = 1; grant[o] = 3'(i); end
            end
            out_valid[o] = granted[o];
            out[o] = head[grant[o]];
            if (granted[o] && out_ready[o]) get[grant[o]] = 1;
        end
    end
    always_ff @(posedge clk) for (int o = 0; o < 5; o++)
        if (rst) last[o] <= '0;
        else if (granted[o] && out_ready[o]) last[o] <= grant[o];
endmodule

module noc_node import noc_pkg::*; #(parameter int X = 0, Y = 0) (
    input logic clk, rst, output flit_t out, output logic out_valid, input logic out_ready,
    input flit_t in, input logic in_valid, output logic [31:0] count, sum, wrong);
    logic [31:0] lfsr;
    assign out = '{dx: lfsr[4:2], dy: lfsr[9:7], sx: 3'(X), sy: 3'(Y), data: lfsr};
    assign out_valid = lfsr[13:12] != 0;
    always_ff @(posedge clk) if (rst) begin
        lfsr <= 32'h1357_9bdf + 32'(X * 977 + Y * 131071);
        count <= '0; sum <= '0; wrong <= '0;
    end else begin
        if (!out_valid || out_ready) lfsr <= {lfsr[30:0], lfsr[31] ^ lfsr[21] ^ lfsr[1] ^ lfsr[0]};
        if (in_valid) begin
            count <= count + 1;
            sum <= {sum[30:0], sum[31]} ^ in.data ^ {26'd0, in.sx, in.sy};
            if (in.dx != 3'(X) || in.dy != 3'(Y) || in.data[4:2] != 3'(X)) wrong <= wrong + 1;
        end
    end
endmodule

module noc_tb;
    import noc_pkg::*;
    localparam int N = 8;
    logic clk = 0, rst = 1;
    longint unsigned flits = 64'd1_000_000_000_000, total;
    flit_t [4:0] in [0:N-1][0:N-1], out [0:N-1][0:N-1];
    logic [4:0] iv [0:N-1][0:N-1], ir [0:N-1][0:N-1], ov [0:N-1][0:N-1], ordy [0:N-1][0:N-1];
    logic [31:0] count [0:N-1][0:N-1], sum [0:N-1][0:N-1], wrong [0:N-1][0:N-1];
    for (genvar y = 0; y < N; y++) begin : row
        for (genvar x = 0; x < N; x++) begin : col
            noc_router #(x, y) router(.clk, .rst, .in(in[y][x]), .in_valid(iv[y][x]), .in_ready(ir[y][x]),
                                      .out(out[y][x]), .out_valid(ov[y][x]), .out_ready(ordy[y][x]));
            noc_node #(x, y) node(.clk, .rst, .out(in[y][x][LOCAL]), .out_valid(iv[y][x][LOCAL]),
                .out_ready(ir[y][x][LOCAL]), .in(out[y][x][LOCAL]), .in_valid(ov[y][x][LOCAL]),
                .count(count[y][x]), .sum(sum[y][x]), .wrong(wrong[y][x]));
            assign ordy[y][x][LOCAL] = 1'b1;
            if (y > 0) begin : n
                assign in[y][x][NORTH] = out[y-1][x][SOUTH]; assign iv[y][x][NORTH] = ov[y-1][x][SOUTH];
                assign ordy[y][x][NORTH] = ir[y-1][x][SOUTH];
            end else begin : n
                assign in[y][x][NORTH] = '0; assign iv[y][x][NORTH] = 0; assign ordy[y][x][NORTH] = 0;
            end
            if (y < N - 1) begin : s
                assign in[y][x][SOUTH] = out[y+1][x][NORTH]; assign iv[y][x][SOUTH] = ov[y+1][x][NORTH];
                assign ordy[y][x][SOUTH] = ir[y+1][x][NORTH];
            end else begin : s
                assign in[y][x][SOUTH] = '0; assign iv[y][x][SOUTH] = 0; assign ordy[y][x][SOUTH] = 0;
            end
            if (x < N - 1) begin : e
                assign in[y][x][EAST] = out[y][x+1][WEST]; assign iv[y][x][EAST] = ov[y][x+1][WEST];
                assign ordy[y][x][EAST] = ir[y][x+1][WEST];
            end else begin : e
                assign in[y][x][EAST] = '0; assign iv[y][x][EAST] = 0; assign ordy[y][x][EAST] = 0;
            end
            if (x > 0) begin : w
                assign in[y][x][WEST] = out[y][x-1][EAST]; assign iv[y][x][WEST] = ov[y][x-1][EAST];
                assign ordy[y][x][WEST] = ir[y][x-1][EAST];
            end else begin : w
                assign in[y][x][WEST] = '0; assign iv[y][x][WEST] = 0; assign ordy[y][x][WEST] = 0;
            end
        end
    end
    always #5 clk = ~clk;
    initial begin
        void'($value$plusargs("flits=%d", flits));
        repeat (4) @(negedge clk);
        rst = 0;
        // Counting every node each cycle would be most of the work, so look only now and then.
        forever begin
            repeat (256) @(negedge clk);
            total = 0;
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) total += 64'(count[y][x]);
            if (total >= flits) begin
                automatic logic [31:0] all = '0, bad = '0;
                for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) begin
                    all = {all[30:0], all[31]} ^ sum[y][x];
                    bad += wrong[y][x];
                end
                $display("%0d flits, %0d to the wrong node, checksum %h", total, bad, all);
                $finish;
            end
        end
    end
`include "__rtlmeter_top_include.vh"
endmodule
