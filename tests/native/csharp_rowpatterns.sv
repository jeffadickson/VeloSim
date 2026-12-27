// Assignment patterns with the name of a type for packed rows of records (IEEE 1800-2023 10.9).
module t; typedef struct packed {logic [6:0] f0; logic [11:0] f1;} s; typedef s [1:0] r; typedef s [1:0][0:1] rr; r x; s a = '{3,4}, b = '{5,6}; rr y; logic [3:0] k = 9; int n;
  localparam r C = r'{'{1,2},'{3,4}}; localparam s sc = '{7,8}; localparam r D = r'{sc,sc}, F = '{sc, sc}; parameter r G = r'{'{f1:1,f0:2},sc};
  function automatic r f(r v); return r'{v[0],v[1]}; endfunction
  initial begin
    x = r'{a,b}; $display("%h", x); x = r'{'{1,2},'{3,4}}; $display("%h", x); x = '{a,b}; $display("%h %h", x, r'{a,b}); y = rr'{'{a,b},'{b,a}}; $display("%h", y);
    y = rr'{x,x}; $display("%h", y); x = r'{1:a,0:'{k,k}}; $display("%h", x); x = r'{2{a}}; $display("%h %h %h %h %h", x, C, D, F, G); $display("%h", f(r'{a,b})); x = r'{default:a}; $display("%h", x);
    n = $bits(r'{a,b}); $display("%0d %h", n, r'{b,'{k,1}} + 1'b1); $finish; end
endmodule
