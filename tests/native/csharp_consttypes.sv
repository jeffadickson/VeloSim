// Constant functions and parameters whose types are packed arrays of named types.
package p;
    typedef logic signed [3:0] n_t;
    typedef logic [7:0] b_t;
    typedef struct packed {logic [3:0] a; logic signed [3:0] b;} r_t;
    typedef enum logic signed [2:0] {EA=3'sd1,EB=-3'sd2} se_t;
    localparam n_t [2:0] PP=12'h9f3;
endpackage
module t;
    import p::*;
    function automatic logic [31:0] f1(input n_t [1:0] a, input int j);
        return $bits(a)*65536+a[j];
    endfunction
    function automatic logic [31:0] f2(input p::n_t [1:0] a, input int j);
        return $bits(a)*65536+a[j];
    endfunction
    function automatic logic [31:0] f3(input b_t [3:0] a, input int j);
        return a[j];
    endfunction
    function automatic logic [31:0] f4(input b_t [3:0] a, input int j);
        return a[j][3:0];
    endfunction
    function automatic logic [31:0] f5(input r_t [1:0] a, input int j);
        return a[j].b;
    endfunction
    function automatic logic [31:0] f6(input int j);
        b_t [1:0] a;
        n_t [2:0][1:0] c;
        a[0]=8'h12;
        a[1]=8'h34;
        a[j][3:0]=4'hf;
        c='0;
        c[j][1]=4'h9;
        return {a,c[j][1],c[j][1]};
    endfunction
    function automatic n_t [1:0] f7(input int j);
        f7='0;
        f7[j]=-4'sd2;
    endfunction
    function automatic se_t [1:0] f8(input int j);
        f8={EA,EB};
    endfunction
    function automatic logic [31:0] f9(input int j);
        n_t [1:0] a [2];
        a[0]=8'h9f;
        a[1]=8'h31;
        return a[0][j];
    endfunction
    localparam n_t [3:0] PN=16'h1f92;
    localparam p::n_t [1:0] PM=8'h91;
    localparam n_t [1:0] PA [2]='{8'h9f,8'hf1};
    localparam logic [15:0] C1=PN[1],C2=PM[1],C3=PA[0][1],C4=p::PP[2],C5=PN[2]>>>1;
    localparam int C6=$bits(PM);
    int o=1;
    logic [15:0] q;
    initial begin
        #1 $display("%h %h %h %h %h %h %h %h %h",f1(8'h9f,1),f2(8'h9f,1),f3(32'h11223344,1),f4(32'h11223344,1),f5(16'h1a2b,1),f6(1),f7(1),f8(1),f9(1));
        $display("%h %h %h %h %h %h %h %h %h",f1(8'h9f,o),f2(8'h9f,o),f3(32'h11223344,o),f4(32'h11223344,o),f5(16'h1a2b,o),f6(o),f7(o),f8(o),f9(o));
        $display("%h %h %h %h %h %0d",C1,C2,C3,C4,C5,C6);
        q=PN[o];
        $write("%h ",q);
        q=PM[o];
        $write("%h ",q);
        q=PA[0][o];
        $write("%h ",q);
        q=PA[o][1];
        $write("%h ",q);
        q=p::PP[o];
        $write("%h ",q);
        q=p::PP[2];
        $write("%h ",q);
        q=PN[2:1];
        $write("%h ",q);
        q=PN[1][3:0];
        $display("%h",q);
        $finish;
    end
endmodule
