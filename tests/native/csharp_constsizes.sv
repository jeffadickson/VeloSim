// Constant functions size the values of stores to parts and of case statements as at run time.
module a;
    typedef struct packed {logic [4:0] f0; logic signed [39:0] f1;} s_t;
    function automatic s_t a1(int x);
        s_t r=0;
        r.f0=((x!=7)<<<2);
        return r;
    endfunction
    function automatic s_t a2(int x);
        s_t r=0;
        r.f1=~x[3:0];
        return r;
    endfunction
    function automatic s_t a3(int x);
        s_t r=0;
        r.f1[20:4]=~x[3:0];
        return r;
    endfunction
    function automatic logic [39:0] a4(int x);
        logic [39:0] r=0;
        r[20:4]=~x[3:0];
        return r;
    endfunction
    function automatic logic [39:0] a5(int x);
        logic [3:0][9:0] r=0;
        r[2]=~x[3:0];
        return r;
    endfunction
    function automatic logic [39:0] a6(int x);
        logic [3:0][9:0] r=0;
        r[2][8:1]=~x[3:0];
        return r;
    endfunction
    function automatic logic [39:0] a7(int x);
        logic [9:0] r[4]='{default:0};
        r[2]=~x[3:0];
        r[1][8:2]=~x[3:0];
        return {r[2],r[1]};
    endfunction
    function automatic logic [39:0] a8(int x);
        logic [9:0] r=0,q;
        r|=~x[3:0];
        {q,r[8:1]}=~x[3:0];
        return {q,r};
    endfunction
    function automatic s_t [1:0] a9(int x);
        s_t [1:0] r=0;
        r[1].f0=~x[1:0];
        r[0].f1[(x%3) +: 12]=~x[1:0];
        r[1].f1[x%5]=~x[1:0];
        return r;
    endfunction
    function automatic s_t b1(int x);
        s_t r=1;
        r.f1+=~x[3:0];
        r.f0^=~x[1:0];
        return r;
    endfunction
    function automatic logic [39:0] b2(int x);
        return ~x[3:0];
    endfunction
    function automatic logic [39:0] b3(int x);
        logic [19:0] r=~x[3:0];
        logic [19:0] q[2]='{~x[3:0],~x[1:0]};
        return {r^q[0],q[1]};
    endfunction
    function automatic logic [39:0] b4(int x);
        s_t r[2];
        r[0]=0;
        r[0].f1=~x[3:0];
        r[0].f0=(x!=7)<<<2;
        r[1]='{f0:~x[2:0],f1:~x[2:0]};
        return r[0]+r[1];
    endfunction
    function automatic logic [39:0] b5(int x);
        s_t r={5'd3,40'h0};
        r.f1 = x[0] ? ~x[3:0] : 5'd0;
        b5=~x[3:0];
        b5=b5+r;
    endfunction
    function automatic int b6(int x);
        case (~x[3:0]) 32'hfffffff2: b6=1;
            4'h2: b6=2;
            default b6=3;
        endcase
        if (~x[3:0]==32'hfffffff2) b6+=8;
    endfunction
    int x=77;
    `define C(i,f) localparam logic [89:0] K``i = f(77); initial #i $display(`"f %h %h`", K``i, f(x));
    `C(1,a1) `C(2,a2) `C(3,a3) `C(4,a4) `C(5,a5) `C(6,a6) `C(8,a8) `C(9,a9) `C(11,b1) `C(12,b2) `C(13,b3) `C(15,b5) `C(16,b6) endmodule
    `undef C module b;
    function automatic int a1(int x);
        case (~x[3:0]) 32'hfffffff2: a1=1;
            4'h2: a1=2;
            default a1=3;
        endcase
    endfunction
    function automatic int a2(logic signed [3:0] x);
        case (x) 8'shff: a2=1;
            default: a2=3;
        endcase
    endfunction
    function automatic int a3(logic signed [3:0] x);
        case (x) 8'shff: a3=1;
            4'hf: a3=2;
            default: a3=3;
        endcase
    endfunction
    function automatic int a4(int x);
        case (x[3:0]+x[3:0]) 4'ha: a4=1;
            5'h1a: a4=2;
            default: a4=3;
        endcase
    endfunction
    function automatic int a5(int x);
        case (x[3:0]+x[3:0]) inside 4'ha: a5=1;
            5'h1a: a5=2;
            default: a5=3;
        endcase
    endfunction
    function automatic int a6(int x);
        casez (x[3:0]+x[3:0]) 4'b1?1?: a6=1;
            5'b11??0: a6=2;
            default: a6=3;
        endcase
    endfunction
    function automatic int a7(int x);
        casez (~x[3:0]) 8'b1111_???0: a7=1;
            5'b11??0: a7=2;
            default: a7=3;
        endcase
    endfunction
    function automatic int a8(int x);
        case (x[3:0]) inside [2:x[1:0]]: a8=1;
            [5:13]: a8=2;
            default: a8=3;
        endcase
    endfunction
    function automatic int a9(int x);
        a9=0;
        for (int i=0;i<9;i++) case (i) x: a9+=100;
            1,2: a9+=1;
            x[1:0]+2, 7: a9+=10;
        endcase
    endfunction
    function automatic int b1(int x);
        case (1'b1) x[0]&&x[1]: b1=5;
            x[2]: b1=6;
        endcase
    endfunction
    int x=77;
    `define C(i,f) localparam int K``i = f(77); initial #(i+20) $display(`"f %0d %0d`", K``i, f(x));
    `C(1,a1) `C(2,a2) `C(3,a3) `C(4,a4) `C(5,a5) `C(9,a9) `C(11,b1) localparam int L=a2(15), M=a3(15);
    initial #50 $display("%0d %0d %0d %0d",L,M,a2(15),a3(15));
    logic [3:0] q=13;
    initial begin
        #31;
        case (q+q) inside 4'ha: $display("a");
            5'h1: $display("b");
            default: $display("d");
        endcase
    end
endmodule
module t;
    a a();
    b b();
    initial #100 $finish;
endmodule
