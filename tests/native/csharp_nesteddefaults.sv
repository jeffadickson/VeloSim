// The default of a pattern reaches the members of the structures inside it, and a type as a key can name a structure (IEEE 1800-2023 10.9.2).
typedef struct packed {logic [11:0] f0; bit [32:0] f1;} in_t; typedef struct packed {in_t f0; in_t f1;} s_t; typedef struct {in_t x; int y;} u_t;
module sub(input s_t i); initial #1 $display("port %h", i); endmodule
module calls;
function automatic s_t id(input s_t a); return a; endfunction
function automatic s_t re(input int k); return '{default: 1'b1}; endfunction
function automatic in_t un(input u_t a); return a.x; endfunction
function automatic s_t df(input s_t a = '{default: 1'b1}); return a; endfunction
function automatic logic [89:0] vec(input logic [89:0] a); return a; endfunction
function automatic s_t ar(input s_t a [2]); return a[1]; endfunction
task tk(input s_t a); $display("task %h", a); endtask
class C; s_t v; function new(s_t a = '{default: 1'b1}); v = a; endfunction function s_t g(s_t a); return a; endfunction endclass
s_t r; C c; s_t q[$]; sub m(.i('{default: 1'b1}));
function s_t both(input logic z); return z ? '{default: 1'b1} : '{default: 1'b0}; endfunction
initial begin #2 $display("%h %h %h", id('{default: 1'b1}), re(1), un('{default: 1}));
 $display("%h %h", df(), id('{f0: '{default: 1'b1}, default: 1'b1})); $display("%h", ar('{default: '{default: 1'b1}})); tk('{default: 1'b1});
 c = new; $display("%h %h", c.v, c.g('{default: 1'b1})); c = new('{default: 1'b1}); $display("%h", c.v);
 q.push_back('{default: 1'b1}); $display("%h %h", q[0], both(1)); $display("%h", s_t'{default: 1'b1}); $display("%h", id('{in_t: '{default: 1'b1}}));
 $display("%h", id('{int: 3, default: 1'b1})); end endmodule
module keys;
  typedef struct packed {logic [11:0] f0; bit [32:0] f1;} in_t;
  typedef struct packed {in_t f0; in_t f1; int k;} s_t;
  typedef enum logic [1:0] {A, B, C} e_t;
  typedef struct packed {e_t e; in_t x; logic [3:0] z;} w_t;
  typedef int i2_t [2];
  typedef s_t s2_t [2];
int k = 3; s_t r; w_t w; localparam s_t L = '{in_t: '{default: 1}, int: 7}; localparam w_t M = '{e_t: C, default: 1'b1};
function automatic int ai(input int a [2]); return a[1]; endfunction
function automatic s_t as(input s2_t a); return a[1]; endfunction
function automatic s_t lo(input int z); s_t v [2] = '{0, 5}; return v[1]; endfunction
localparam int N = ai('{3, 4}); s_t in; int cn [ai('{3, 4})];
initial begin #4 r = '{in_t: '{default: 1}, int: k}; $display("%h %h", r, L); w = '{e_t: C, default: 1'b1}; $display("%h %h", w, M); w = '{e: B, default: '1}; $display("%h", w);
 r = '{int: k, default: 1'b1}; $display("%h %h", r, s_t'{int: 3, default: 1'b1}); $display("%0d %0d", N, $size(cn)); $display("%h %h", as('{0, 5}), lo(1)); end endmodule
module t; calls a(); keys b(); initial #20 $finish; endmodule
