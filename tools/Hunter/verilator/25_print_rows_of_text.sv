// `%p` of an array of texts prints only the first one.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; string a[2]='{"ab","cd"}; string s; initial begin s=$sformatf("%p",a); $display("%s '{\"ab\",_\"cd\"}",s.len()>6 ? "'{\"ab\",_\"cd\"}" : s); end endmodule
