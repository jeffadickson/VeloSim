// Nonblocking writes to parts of one array element in the same step must all arrive.
typedef struct packed { logic [69:0] hi; logic [39:0] mid; logic [9:0] lo; } entry_t;
interface store_if; logic [129:0] rows[4]; endinterface
class Holder;
    logic [99:0] rows[4];
    static logic [99:0] shared[4];
    task put(int i, logic [99:0] v);
        rows[i][7:0] <= v[7:0]; rows[i][99:90] <= v[99:90]; rows[i][64] <= v[64];
        shared[i][7:0] <= v[7:0]; shared[i][99:90] <= v[99:90];
    endtask
endclass
module bits #(int W = 100) (input logic clk, input logic [W-1:0] d, m, input logic [2:0] a);
    logic [W-1:0] mem[0:6];
    for (genvar i = 0; i < 2; ++i) begin : half // Two processes, each with half of the bits
        always_ff @(posedge clk) for (int b = i; b < W; b += 2) if (m[b]) mem[a][b] <= d[b];
    end
endmodule
module t;
    logic clk = 0;
    int n = 0;
    logic [159:0] d, m;
    logic [2:0] a, b;
    logic [3:0] k;
    bits #(65) u65(clk, d[64:0], m[64:0], a);
    bits #(100) u100(clk, d[99:0], m[99:0], a);
    bits #(130) u130(clk, d[129:0], m[129:0], a);
    logic [127:0] bytes_[0:6];
    logic [127:0] masked[0:6];
    entry_t recs[0:6];
    logic [3:0][31:0] words[0:6];
    logic [95:0] grid[0:6][0:2];
    logic [99:4] down[6:0];
    logic [99:0] mixed[0:6];
    logic [99:0] late[0:6];
    logic [99:0] whole[0:6], copy[0:6];
    logic [99:0] two[0:6];
    logic [199:0] big[0:6];
    logic [49:0] small_[0:6];
    logic [99:0] loop_[0:6];
    store_if vif();
    virtual store_if v = vif;
    Holder h = new;
    initial begin
        for (int i = 0; i < 7; ++i) begin
            u65.mem[i] = '0; u100.mem[i] = '0; u130.mem[i] = '0; bytes_[i] = '0; masked[i] = '0; recs[i] = '0; words[i] = '0; down[i] = '0; mixed[i] = '0;
            late[i] = '0; whole[i] = '0; copy[i] = '0; two[i] = '0; big[i] = '0; small_[i] = '0; loop_[i] = '0;
            for (int j = 0; j < 3; ++j) grid[i][j] = '0;
        end
        for (int i = 0; i < 4; ++i) begin vif.rows[i] = '0; h.rows[i] = '0; Holder::shared[i] = '0; end
    end
    always #5 clk = ~clk;
    assign d = {5{32'h9e3779b9 * 32'(n + 1)}} ^ 160'(n);
    assign m = {5{32'h85ebca6b * 32'(n + 3)}} ^ 160'(n * 77);
    assign a = 3'(n % 7), b = 3'((n / 2) % 7), k = 4'(n * 5);
    // Byte writes, and a variable part select
    always_ff @(posedge clk) begin
        for (int i = 0; i < 16; ++i) if (m[i]) bytes_[a][i * 8 +: 8] <= d[i * 8 +: 8];
        masked[a][k * 8 +: 8] <= d[7:0];
        masked[a][127 - k -: 5] <= d[12:8];
        masked[b][k] <= d[20];
    end
    // Fields and packed dimensions
    always_ff @(posedge clk) begin
        if (m[0]) recs[a].lo <= d[9:0];
        if (m[1]) recs[a].mid <= d[49:10];
        if (m[2]) recs[a].hi <= d[119:50];
        if (m[3]) recs[a].hi[3:0] <= d[3:0];
        for (int i = 0; i < 4; ++i) if (m[4 + i]) words[a][i] <= d[i * 32 +: 32];
        words[a][k[1:0]][k] <= 1'b1;
    end
    // Two unpacked dimensions and bounds that descend
    always_ff @(posedge clk) begin
        grid[a][0][5:0] <= d[5:0]; grid[a][1][95:60] <= d[95:60]; grid[a][0][95:60] <= d[95:60];
        grid[a][n % 3][40] <= d[40]; grid[a][n % 3][44] <= d[41];
        down[a][99:90] <= d[9:0]; down[a][4 +: 6] <= d[15:10]; down[a][60] <= d[60];
    end
    // A whole element and parts of it, in both orders
    always_ff @(posedge clk) begin
        if (n[0]) begin mixed[a] <= d[99:0]; mixed[a][70:60] <= ~d[70:60]; mixed[b][3] <= d[3]; end
        else begin mixed[a][70:60] <= ~d[70:60]; mixed[a][1] <= 1'b1; mixed[b] <= m[99:0]; mixed[a][80] <= d[80]; end
    end
    // Two processes, a part that a blocking write changes in between, and wide parts
    always @(posedge clk) begin two[a][9:0] <= d[9:0]; two[b][99:95] <= d[99:95]; end
    always @(posedge clk) begin two[a][90:80] <= m[90:80]; two[a][5] <= m[5]; end
    always @(posedge clk) begin
        big[a][79:0] <= d[79:0]; big[a][199:110] <= m[89:0]; big[a][100] <= d[100];
        big[a][85:75] <= d[95:85];
        loop_[a][10] <= d[10];
        loop_[a][50] = d[50];
        loop_[a][90] <= d[90];
        small_[a][3:0] <= d[3:0]; small_[a][49:30] <= d[49:30]; small_[a][k] <= m[1];
    end
    // Delayed writes
    always @(posedge clk) begin late[a][9:0] <= #1 d[9:0]; late[a][99:90] <= #1 d[99:90]; late[a][50] <= #3 d[50]; late[a][k] <= d[60]; end
    // An array copied whole, then parts of it
    always @(posedge clk) begin whole[a][20:10] <= d[20:10]; whole[a][88] <= d[88]; copy <= whole; copy[a][5:0] <= d[5:0]; copy[a][99] <= d[99]; end
    // Class members and a virtual interface
    always @(posedge clk) begin
        h.put(n % 4, d[99:0]);
        v.rows[n % 4][5:0] <= d[5:0]; v.rows[n % 4][129:100] <= d[129:100]; v.rows[(n + 1) % 4][70] <= d[70];
    end
    always @(negedge clk) begin
        n <= n + 1;
        $display("%0d %h %h %h", n, u65.mem[a], u100.mem[a], u130.mem[a]);
        $display("  %h %h %h %h", bytes_[a], masked[a], recs[a], words[a]);
        $display("  %h %h %h %h", grid[a][0], grid[a][1], grid[a][2], down[a]);
        $display("  %h %h %h %h %h", mixed[a], mixed[b], two[a], two[b], late[a]);
        $display("  %h %h %h %h %h", big[a], loop_[a], small_[a], whole[a], copy[a]);
        $display("  %h %h %h", h.rows[n % 4], Holder::shared[n % 4], v.rows[n % 4]);
        if (n == 30) $finish;
    end
endmodule
