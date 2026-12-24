// Distinct projection keys select original handles, never copies of fields.
class Cell;
    int code;
    function new(int n);
        code=n;
    endfunction
endclass
module t;
    Cell q[$], chosen[$];
    Cell c;
    int positions[$];
    initial begin
        c=new(7); q.push_back(c);
        c=new(4); q.push_back(c);
        c=new(7); q.push_back(c);
        chosen=q.unique with (item.code);
        if (chosen.size()!=2 || chosen[0]!=q[0] || chosen[1]!=q[1]) $fatal(1,"identity");
        positions=q.unique_index(x) with (x.code%2);
        if (positions.size()!=2 || positions[0]!=0 || positions[1]!=1) $fatal(1,"indices");
        q=q.unique with (item.code<10);
        if (q.size()!=1 || q[0]!=chosen[0]) $fatal(1,"alias");
        $display("OBJECT_KEY_OK");
        $finish;
    end
endmodule
