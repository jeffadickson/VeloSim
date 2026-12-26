// Patterns for arrays behind a virtual interface, in a class that comes before the interface is elaborated.
typedef logic [1:0][3:0] ro; typedef ro wa [0:2][1:0]; typedef struct packed {logic [3:0] a, b;} re; typedef re we [0:2][1:0];
interface ih; wa x; we y; endinterface
class ch; virtual ih v; wa z; function void put(int k); 
 v.x = '{default: '1, 1: '{1: '{k, 2}, 0: '{0: 3, 1: 4}}, 2: '{'{1, k}, 8'h77}};
 v.y = '{default: '1, 1: '{1: '{k, 2}, 0: '{b: 3, a: 4}}, 2: '{'{1, k}, 8'h77}};
 v.y[1] = '{0: '{b: k, a: 4}, 1: 8'h12};
 z = '{default: '1, 1: '{1: '{k, 2}, 0: '{0: 3, 1: 4}}, 2: '{'{1, k}, 8'h77}}; endfunction endclass
module t; ih i(); ch c = new; wa m; initial begin c.v = i; c.put(5); foreach (m[a, b]) $display("%h %h %h", i.x[a][b], i.y[a][b], c.z[a][b]);
 m = '{default: '1, 1: '{1: '{5, 2}, 0: '{0: 3, 1: 4}}, 2: '{'{1, 6}, 8'h77}}; foreach (m[a, b]) $display("%h", m[a][b]); $finish; end endmodule
