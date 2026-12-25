// Interfaces and packages see the imports at the top of a file.
package pk;
    typedef struct packed {logic [3:0] a; logic [3:0] b;} s_t;
    localparam int N = 3;
endpackage
import pk::*;
interface i_m;
    s_t x;
    logic [N:0] y;
    modport r(input x, y);
endinterface
module w(i_m.r p, output logic [3:0] o);
    assign o = p.x.b ^ p.y;
endmodule
module a;
    i_m b();
    logic [3:0] o;
    w w(b, o);
    initial begin
        b.x = 8'h12;
        b.y = 8;
        #1 $display("%h %h", o, b.x.a);
    end
endmodule
package pa;
    typedef struct packed {logic [3:0] a; logic [3:0] b;} r_t;
    localparam int M = 3;
endpackage
import pa::*;
package pb;
    typedef struct packed {r_t [1:0] x; logic [M:0] c;} q_t;
    function automatic logic [3:0] f(r_t s);
        return s.a + M;
    endfunction
endpackage
module c;
    pb::q_t q;
    initial begin
        q = 20'h12345;
        #2 $display("%h %h %h %0d", q.x[1].b, q.c, pb::f(q.x[0]), $bits(q));
    end
endmodule
module t;
    a a();
    c c();
    initial #100 $finish;
endmodule
