// A block that calls a function runs again when others change bits of a variable that it writes itself.
module t;
    logic clk=0;
    logic [15:0] r=1;
    logic pick=1;
    logic [7:0] x;
    logic [3:0][3:0] y;
    function automatic void f();
        x[7]=pick ? {x[6],x[0],x[0]} : r[4:2];
    endfunction
    function automatic void g();
        y[1]=(y[2][0]>=1) ? y[3]+1 : y[3];
    endfunction
    always_comb x[0]=r[1]|r[9];
    always_comb f();
    always_comb y[3]=r[7:4];
    always_comb g();
    always_ff @(posedge clk) r<={r[14:0],r[15]^r[4]^r[2]^~r[1]};
    initial begin
        repeat(16) begin
            #1 clk=1;
            #1 clk=0;
            $display("%h %b%b %h %h",r,x[7],x[0],y[3],y[1]);
        end
        $finish;
    end
endmodule
