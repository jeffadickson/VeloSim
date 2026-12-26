module t;
  logic [7:0] h = 8'h5a; typedef struct packed {logic [5:0] hi; logic [9:0] lo;} h_t;
  task automatic w(output logic [1:4][15:0] z [4], h_t q [2], logic [7:0] m [2][3]);
    z = '{default:h+1}; q = '{'{hi:9'd119, lo:13'sh1000}, '{h, h}}; m = '{'{default: h+2}, '{1, 2, 9'h1ff}}; m[0] = '{h+3, 4, 5}; z[2] = '{1, 2, h, 4};
  endtask
  function automatic int f(input logic [7:0] a [3]); a = '{default: h+1}; return a[0]+a[1]+a[2]; endfunction
  logic [1:4][15:0] v [4]; h_t q [2]; logic [7:0] m [2][3]; 
  initial begin w(v, q, m); $display("%p %p %p", v, q, m); v = '{default:64'(h)}; $display("%p", v); $display("%0d", f(m[0])); $finish; end
endmodule
