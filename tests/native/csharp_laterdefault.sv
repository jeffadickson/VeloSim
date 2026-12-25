// A nonblocking default pattern is stored at the end of the time step.
module t;
    bit clk;
    logic [2:0] a[4];
    logic [79:0] w[3];
    int d[8];
    logic [2:0] v;
    logic [79:0] x;
    int y;
    real r[3];
    real q;
    string s[2];
    logic [2:0] a2[2][3];
    always #5 clk=~clk;
    always_ff @(posedge clk) begin
        a<='{default:v};
        w<='{default:x};
        d<='{default:y};
        a2<='{default:v};
        if (y>2) d[y&7]<=9;
        $display("%p %p %p %p",a,w,d,a2);
    end
    always_ff @(posedge clk) begin
        v<=v+a[1]+1;
        x<={x,w[2][3:0]^4'h5};
        y<=y+d[3]+1;
    end
    initial begin
        #1 #50 $finish;
    end
endmodule
