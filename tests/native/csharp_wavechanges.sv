// A waveform names each value that changed, once per time step, whatever its size, kind and place.
module part #(parameter int STEP = 3) (input logic clk, input logic [6:0] in, output logic [6:0] out);
    logic [6:0] kept = 0;
    always_ff @(posedge clk) kept <= in + 7'(STEP);
    assign out = kept;
endmodule
module t(input logic clk);
    typedef struct packed { logic valid; logic [3:0] tag; logic [10:0] data; } entry_t;
    logic one = 0;
    logic [6:0] narrow = 0, back;
    logic [15:0] half = 16'h8000;
    logic [32:0] odd = 1;
    logic [63:0] full = 0;
    logic [64:0] over = 1;
    logic [199:0] wide = 0;
    logic [7:0] rows [2:5];
    logic [69:0] pairs [1:0][0:1];
    logic [7:0] many [0:63];           // Too large to be dumped
    logic [66:0] unset;                // X until n is 20
    logic [7:0] still = 8'h5a;         // Never changes
    entry_t entry = 0;
    real ratio = 0;
    int n = 0;
    part #(5) p (.clk, .in(narrow), .out(back));
    initial begin
        foreach (rows[i]) rows[i] = 8'(i);
        foreach (pairs[i, j]) pairs[i][j] = 0;
        foreach (many[i]) many[i] = 0;
    end
    always @(posedge clk) begin
        n <= n + 1;
        one <= n[2];
        narrow <= narrow + 7'd9;
        half <= {half[0], half[15:1]};
        odd <= {odd[31:0], odd[32]};
        if (n % 4 == 1) full <= full + 64'h8000_0000_0000_0001;
        over <= {over[63:0], over[64]};
        wide <= n % 5 == 0 ? 200'(n) << (n * 4) : wide;
        rows[2 + n % 4] <= 8'(n * 3);
        pairs[n % 2][n / 2 % 2] <= {70{n[3]}} ^ 70'(n);
        many[n] <= 8'(n);
        entry.data <= 11'(n);
        if (n % 3 == 0) entry.valid <= !entry.valid;
        if (n == 20) unset <= {61'd9, 6'bzz01xx};
        ratio <= n / 4.0;
        // Changes and changes back within one step
        if (n == 7) begin still = 0; still = 8'h5a; end
        if (n == 40) $finish;
    end
endmodule
