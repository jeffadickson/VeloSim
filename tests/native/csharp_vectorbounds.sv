// Vectors whose bounds don't end at 0, one-bit ones such as [1:1] included, in models and in constants (7.4.1, 11.5.1).
package vectorbounds_pkg;
    function automatic logic [1:1] invert(logic [1:1] x);
        logic [1:1] y;
        y[1] = ~x[1];
        return y;
    endfunction
    function automatic logic [7:4] high(int k);
        logic [7:4] y;
        y = 0;
        y[k] = 1;
        y[7] = 1;
        return y;
    endfunction
    function automatic logic [4:7] rising(int k);
        logic [4:7] z;
        z = 0;
        z[k] = 1;
        z[6:7] = 2'b01;
        return z;
    endfunction
    function automatic logic [2:0] pick(logic [7:4] x);
        return x[6:4];
    endfunction
endpackage

module vectorbounds_leaf #(parameter L = 1) (input logic [L:L] i, output logic [L:L] o, output logic [3:3] r);
    assign o[L] = ~i[L];
    always_comb r[3] = i[L];
endmodule

module vectorbounds;
    import vectorbounds_pkg::*;
    typedef logic [7:4] upper_t;
    typedef struct packed { logic [1:1] a; logic [2:2] b; logic [3:0] c; } fields_t;
    class holder;
        logic [1:1] m;
        logic [2:2] n [2];
    endclass

    localparam F1 = invert(0), F2 = high(5), F3 = rising(4), F4 = pick(4'b1101);
    localparam upper_t C = 4'b0010;
    localparam upper_t D [2] = '{4'b0010, 4'b1000};
    localparam logic [1:0][2:1] M [2] = '{4'b1001, 4'b0110};
    localparam C5 = C[5], D0 = D[0][5], D1 = D[1][7:6], M0 = M[0][1][2], M1 = M[1][0];

    logic [1:1] b = 0, q, so, nb, ps, ff, arr [2:0];
    logic [3:3] sr, q3;
    logic [-1:-1] qn;
    logic [1:1][3:0] outer;
    logic [2:0][1:1] inner;
    logic clk = 0;
    fields_t s;
    upper_t u = 4'b0010;
    holder h;
    int k = 1, m = -1, i = 1, j = 5, z = 0, fails = 0;

    assign q[1] = ~b[1];
    vectorbounds_leaf leaf (.i(b), .o(so), .r(sr));
    always @(posedge clk) ff[1] <= ~b[1];

    task automatic check(string what, string got, string want);
        if (got != want) begin
            fails++;
            $display("%s: expected %s, got %s", what, want, got);
        end
    endtask

    initial begin
        q3[3] = 1; qn[m] = 1; nb[k] <= 1; ps[1+:1] = 1;
        inner = '0; inner[1][1] = 1; outer = '0; outer[1][2] = 1;
        for (int n = 0; n < 3; n++) arr[n] = 0;
        arr[2][1] = 1;
        s = '0; s.b[2] = 1; s.a[k] = 1;
        h = new; h.m[1] = 1; h.n[0][2] = 0; h.n[1][2] = 1;
        #1 clk = 1;
        #1;
        check("signals", $sformatf("%b%b%b%b%b%b", q, q3, qn, nb, ps, ff), "111111");
        check("reads", $sformatf("%b%b%b%b", q[1], q3[3], qn[-1], q[k]), "1111");
        check("ports", $sformatf("%b%b", so, sr), "10");
        check("dimensions", $sformatf("%b %b %b%b%b", inner, outer, arr[2], arr[1], arr[0]), "010 0100 100");
        check("structure", $sformatf("%b %b", s, s.b[2]), "110000 1");
        check("class", $sformatf("%b%b%b%b", h.m, h.m[1], h.n[1][2], h.n[0]), "1110");
        check("constant functions", $sformatf("%b %b %b %b", F1, F2, F3, F4), "1 1010 1001 101");
        check("functions", $sformatf("%b %b %b %b", invert(b), high(j), rising(j - 1), pick(u)), "1 1010 1001 010");
        check("constant selects", $sformatf("%b %b %b %b %b", C5, D0, D1, M0, M1), "1 1 10 1 10");
        check("selects", $sformatf("%b %b %b %b %b", C[j], D[z][j], D[i][j+1+:2], M[z][i][2], M[i][z]), "1 1 10 1 10");
        if (fails == 0) $display("VECTOR_BOUNDS_OK");
        $finish;
    end
endmodule
