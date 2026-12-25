// Constant functions and parameters read and write ranges of outer packed dimensions.
package p;
    typedef logic [7:0] b_t;
    localparam b_t [3:0] Q=32'h11223344;
    localparam logic [2:0][1:0][3:0] R=24'habcdef;
endpackage
module a;
    import p::*;
    localparam logic [3:0][7:0] A=32'h11223344;
    localparam logic [0:3][7:0] B=32'h11223344;
    localparam logic [7:4][1:0][3:0] C=32'h12345678;
    localparam b_t [1:0] D [3]='{16'h1234,16'h5678,16'h9abc};
    localparam int E [3]='{7,8,9};
    localparam logic [31:0] a0=A[2:1],b0=B[1:2],c0=C[6:5],c1=C[6][1:0],a1=A[1+:2],a2=A[2-:2],b1=B[1+:2],b2=B[2-:2],q0=Q[3:2],q1=p::Q[1:0],r0=R[2:1],r1=R[1][1:0],d0=D[1][1:0],d1=D[1][0][7:4],d2=D[2][1];
    function automatic logic [31:0] f(input logic [3:0][7:0] x,input int j);
        logic [7:4][1:0][3:0] y;
        y=x;
        y[6:5]=16'haabb;
        y[7][j]=4'h0;
        return {x[2:1],y[6:5]}^y;
    endfunction
    int o=1;
    logic [31:0] w;
    logic [15:0] h;
    initial begin
        #1 $display("%h %h %h %h %h %h %h %h %h %h %h %h %h %h %h",a0,b0,c0,c1,a1,a2,b1,b2,q0,q1,r0,r1,d0,d1,d2);
        $display("%h %h %h %h %h %h %h %h %h %h",A[2:1],B[1:2],C[6:5],A[o+:2],A[2-:2],B[o+:2],Q[3:2],p::Q[1:0],R[2:1],D[1][1:0]);
        $display("%h %h %h %h %h",D[o][1],D[o][o],D[o][1:0],D[o],D[o][1][3:0]);
        $display("%h %h",f(32'h12345678,1),f(32'h12345678,o));
        o=2;
        $display("%h %h %h %0d",A[o],Q[o][3:0],C[o+4][1],E[o]);
        $finish;
    end
endmodule
module b;
    typedef logic [7:0] b_t;
    typedef struct packed {logic [3:0][7:0] a; logic [7:0] b;} r_t;
    function automatic logic [31:0] f(input logic [31:0] x,input int j);
        logic [7:4][1:0][3:0] y;
        y=x;
        y[6:5]=16'haabb;
        y[7-:2]^=16'h1111;
        y[4+:1]+=8'h1;
        y[5][1:0]=8'hc3;
        y[4][0]=4'hd;
        return y;
    endfunction
    function automatic logic [31:0] g(input logic [31:0] x,input int j);
        logic [0:3][7:0] y;
        logic [3:0] z;
        y=x;
        {z,y[1:2]}=20'h12345;
        {y[0],z[1:0]}=10'h2b7;
        y[3]={z,z};
        return y;
    endfunction
    function automatic logic [31:0] h(input logic [31:0] x,input int j);
        logic [1:0][7:0] y [2];
        logic [7:0] z;
        {y[0],y[1]}=x;
        {z,y[j][0]}=16'h8967;
        {y[0][1:0],z[3:0]}=20'hfedcb;
        return {y[0],y[1]}^z;
    endfunction
    function automatic logic [39:0] k(input logic [31:0] x,input int j);
        r_t r;
        r.a=x;
        r.a[2:1]=16'h55aa;
        r.b=r.a[3:2];
        r.a[j][3:0]=4'h7;
        {r.a[0],r.b[3:0]}=12'habc;
        return r;
    endfunction
    function automatic logic [31:0] l(input logic [31:0] x,input int j);
        logic [3:0][7:0] y;
        y=x;
        y[3:2]=-4'sd1+y[1][3:0];
        y[0]=~y[1];
        return y[2:1]+y;
    endfunction
    int o=1;
    initial begin
        #1 $display("%h %h %h %h %h",f(32'h12345678,1),g(32'h12345678,1),h(32'h12345678,1),k(32'h12345678,1),l(32'h12345678,1));
        $display("%h %h %h %h %h",f(32'h12345678,o),g(32'h12345678,o),h(32'h12345678,o),k(32'h12345678,o),l(32'h12345678,o));
    end
endmodule
module t;
    a a();
    b b();
endmodule
