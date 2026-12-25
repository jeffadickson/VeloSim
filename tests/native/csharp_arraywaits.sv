// Blocks wait for unpacked arrays of an interface, and streams reorder indexed part selects.
interface ifc;
    logic [7:0] a[4];
    logic [7:0] b;
    int n=0;
endinterface
module sub(ifc p, output int k);
    always @(p.a, p.b) k = k+1;
endmodule
module t;
    ifc i();
    logic [7:0] x[4];
    int k,m,n;
    sub s(i,k);
    always @(i.a or i.b) m = m+1;
    always @(x) n=n+1;
    logic [31:0] v=32'h12345678;
    logic [15:0] o;
    int j=4;
    assign o={<<4{v[j +: 16]}};
    initial begin
        #9 $display("%h %0d",o,$bits(v[j +: 12]));
        j=9;
        #1 $display("%h",o);
    end
    initial begin
        k=0;
        m=0;
        n=0;
        #1 i.a[1]=5;
        x[2]=1;
        #1 $display("%0d %0d %0d",k,m,n);
        i.b=3;
        #1 i.a[1]=5;
        #1 $display("%0d %0d %0d",k,m,n);
        i.a='{1,2,3,4};
        x='{1,2,3,4};
        #1 $display("%0d %0d %0d",k,m,n);
    end
    initial #100 $finish;
endmodule
