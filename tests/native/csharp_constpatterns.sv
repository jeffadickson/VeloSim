// Constant functions take assignment patterns and give the same result as at run time.
module a;
    typedef enum logic [2:0] {EA=3'd5,EB=3'd2} e_t;
    typedef struct packed {logic signed [3:0] b; logic [7:0] a; e_t e; logic [1:0][2:0] l;} s_t;
    typedef struct packed {logic x; s_t [1:0] s; s_t q;} o_t;
    typedef union packed {logic [20:0] m0; s_t m1; logic [2:0][6:0] m2;} n_t;
    function automatic logic [31:0] f1(input s_t a, input s_t [1:0] b, input logic [3:0][7:0] c);
        return a ^ b ^ c ^ (a.b*3);
    endfunction
    function automatic o_t f2(input logic [7:0] k);
        o_t r='{x:1'b1,s:'{default:'{b:-4'sd3,a:k,e:EA,l:'1}},q:'0};
        s_t z;
        z='{4'd3,k+8'd1,EB,'{3'd1,k[2:0]}};
        r.q='{a:k,e:EB,default:'0};
        r.s[1]=z;
        return r;
    endfunction
    function automatic n_t f3(input logic [7:0] k);
        n_t r;
        r='{m1:'{b:4'hf,a:k,e:EB,l:6'd9}};
        r.m2='{k[0]+7'd3,7'h11,k};
        r.m1.l='{default:k[2:0]};
        return r;
    endfunction
    function automatic logic [31:0] f4(input logic [3:0][7:0] k);
        logic [31:0] r=0;
        foreach (k[i]) r=r*3+k[i];
        foreach (k[i,j]) if (k[i][j]) r+=i*j;
        foreach (r[i]) if (i==4) r[i]=1;
        return r;
    endfunction
    function automatic logic [31:0] f5(input logic [7:0] k);
        logic [3:0][7:0] r;
        r='{0:k,2:k+1,default:8'h7};
        r='{r[0],r[1],k,8'(r[3]+1)};
        return r;
    endfunction
    localparam logic [31:0] A=f1('{b:4'd2,a:8'h34,e:EA,l:'{3'd2,3'd5}},'{'{4'd1,8'd2,EB,6'd0},'0},'{1,2,3,4});
    localparam o_t B=f2(8'h9c);
    localparam n_t C=f3(8'h9c);
    localparam logic [31:0] D=f4(32'h12345678), E=f5(8'h33);
    int o=0;
    initial begin
        #1 $display("%h %h %h %h %h",A,B,C,D,E);
        $display("%h %h %h %h %h",f1('{b:4'd2+o,a:8'h34,e:EA,l:'{3'd2,3'd5}},'{'{4'd1,8'd2,EB,6'd0},'0},'{1,2,3,4+o}),f2(8'h9c+o),f3(8'h9c+o),f4(32'h12345678+o),f5(8'h33+o));
    end
endmodule
typedef struct packed {logic [2:0] a; logic [4:0] b;} s_t;
typedef struct packed {logic signed [2:0] a; logic [4:0] b;} g_t;
module b;
    function automatic s_t [1:0] f0(int x);
        s_t [1:0] r=x;
        return r;
    endfunction
    function automatic s_t [1:0] f1(int x);
        s_t [1:0] r=x;
        r[0]='{a:x, b:3};
        return r;
    endfunction
    function automatic s_t [1:0] f2(int x);
        s_t [1:0] r=x;
        r[1].b=5;
        return r;
    endfunction
    function automatic s_t [1:0] f3(int x);
        s_t [1:0] r=x;
        r[1].b[2]=~r[1].b[2];
        return r;
    endfunction
    function automatic s_t [1:0] f4(int x);
        s_t [1:0] r=x;
        r[1]=r[0];
        return r;
    endfunction
    function automatic s_t [1:0] f5(int x);
        s_t [1:0] r=x;
        if (r[0].a[1]) r[1]=9;
        return r;
    endfunction
    function automatic s_t [1:0] f6(int x);
        s_t [1:0] r=x;
        foreach (r[i]) r[i]='{a:i,b:i+7};
        return r;
    endfunction
    function automatic s_t [2:1] f7(int x);
        s_t [2:1] r=x;
        r[2]='{a:x, b:3};
        r[1].b=r[2].b+1;
        return r;
    endfunction
    function automatic int f8(g_t [2:1] y, s_t [1:0] z);
        return y[2].a + z[0].b;
    endfunction
    function automatic int f9(int x);
        automatic s_t [3:0] v = {8'h3,x[7:0],8'h7e};
        v[x%4]='{a:1,b:2};
        return v;
    endfunction
    function automatic int fa(int x);
        s_t [1:0] v = x;
        return v[1] <<< 3;
    endfunction
    function automatic int fb(int x);
        s_t [1:0] v = x;
        return 1'({<<{x[4]}}) | {>>{v[1]}};
    endfunction
    localparam s_t [1:0] C0=f0(16'h1234), C1=f1(16'h1235), C2=f2(16'h1234), C3=f3(16'h1234), C4=f4(16'h1234), C5=f5(16'hff), C6=f6(9);
    localparam s_t [2:1] C7=f7(16'h1234);
    localparam int C8=f8(16'hf234,16'h7689), C9=f9(16'h1234), Ca=fa(16'h1234);
    localparam int Cb=fb(16'h1234);
    int a=16'h1234,b=16'h1235,c=16'hff;
    initial begin
        #2 $display("%h %h %h %h %h %h %h %h %h %h %h %h",C0,C1,C2,C3,C4,C5,C6,C7,C8,C9,Ca,Cb);
        $display("%h %h %h %h %h %h %h %h %h %h %h %h",f0(a),f1(b),f2(a),f3(a),f4(a),f5(c),f6(a),f7(a),f8(16'hf234,16'h7689),f9(a),fa(a),fb(a));
    end
endmodule
typedef struct packed {logic [4:0] f0; logic signed [39:0] f1; logic signed [31:0] f2;} s0_t;
typedef struct packed {logic [22:0] hi; logic signed [48:0] lo;} h1_t;
module c;
    function automatic s0_t a1(int x);
        s0_t r=x;
        r='{f0:(11'sh5c8 < x), f1:13'he93, f2:x};
        return r;
    endfunction
    function automatic s0_t a2(int x);
        s0_t r=x;
        r='{f0:1, f1:x, f2:{r, 1'd0}};
        return r;
    endfunction
    function automatic s0_t a3(int x);
        s0_t r=x;
        for (int i=0;i<4;i++) r='{f0:i, f1:x, f2:{r, 1'd0}};
        return r;
    endfunction
    function automatic s0_t a4(int x);
        s0_t r=x;
        r='{f0:(11'sh5c8 < 11'(x)), f1:(6'(x)), f2:4'sh8};
        return r;
    endfunction
    function automatic h1_t b1(int x);
        h1_t r;
        r = '{hi:((1'd1 - 2'h1) == {4{15'd1}}), lo:$signed(((|16'h0) ? x : 16'd51572))};
        return r;
    endfunction
    function automatic h1_t b2(int x);
        h1_t r=x;
        if (r) r.lo[(32'(r.lo[3:0]) % 41) +: 9] = {11'd1,r}% ((4'hf + 1'sh1) | 4'd1);
        return r;
    endfunction
    function automatic h1_t b3(int x);
        h1_t r=x;
        r.hi = (12'((12'h800 ^ (~^13'h1))) inside {12'h1, 12'hfff, 12'b?1??1???0?11, 12'b1?????1?111?});
        return r;
    endfunction
    function automatic h1_t b4(int x);
        h1_t r=x;
        r.lo[(32'(x) % 49)] = 1'sd1;
        r = $unsigned({7'h79, 7'd115, (r | 12'h800)});
        r.lo = $signed(5'(x));
        return r;
    endfunction
    function automatic h1_t b5(int x);
        h1_t r=x;
        r.lo = {{r}};
        r.hi={5{r.lo}};
        r=r^1;
        return r;
    endfunction
    localparam s0_t A1=a1(77), A2=a2(77), A3=a3(77), A4=a4(77);
    localparam h1_t B1=b1(77), B2=b2(77), B3=b3(77), B4=b4(77), B5=b5(77);
    int x=77;
    initial begin
        #3 $display("%h %h %h %h\n%h %h %h %h %h", A1,A2,A3,A4,B1,B2,B3,B4,B5);
        $display("%h %h %h %h\n%h %h %h %h %h", a1(x),a2(x),a3(x),a4(x),b1(x),b2(x),b3(x),b4(x),b5(x));
    end
endmodule
module t;
    a a();
    b b();
    c c();
    initial #100 $finish;
endmodule
