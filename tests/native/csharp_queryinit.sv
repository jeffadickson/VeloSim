// Initialization occurs in declaration order, once per lifetime.
// Class static methods still have automatic locals.
class Helper;
    static function bit enabled();
        return 1;
    endfunction
    static function int pick();
        if (enabled) begin
            int data[$]={-7,3,6,7};
            int indexes[$];
            indexes=data.find_index(x) with (x==6);
            data.push_back(7);
            return data.size()*10+indexes[0];
        end
        return 0;
    endfunction
endclass
module t;
    function bit even(int n);
        return n%2==0;
    endfunction
    function static int persistent();
        int d[]={1,2,3,4};
        int indices[$]=d.find_index(i) with (even(i));
        d[1]=3;
        indices.push_back(9);
        return indices.size()*10+indices[0];
    endfunction
    function automatic int fresh();
        int d[]={1,2,3,4};
        int indices[$]=d.find_first_index(i) with (i%2==0);
        d[1]=3;
        indices.push_back(9);
        return indices.size()*10+indices[0];
    endfunction
    initial begin
        if (persistent()!=31) $fatal(1,"first");
        if (persistent()!=41) $fatal(1,"static");
        repeat (2) begin
            if (fresh()!=21) $fatal(1,"automatic");
            if (Helper::pick()!=52) $fatal(1,"class");
        end
        $display("QUERY_INIT_OK");
        $finish;
    end
endmodule
