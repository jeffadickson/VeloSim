// Keys are full strings. Reductions take their width from the projection.
module t;
    string words[$]='{"aabcdefgh","Aabcdefgh","babcdefgh"};
    string outq[$];
    int nums[$]='{2,3,5,8};
    int idx[$];
    initial begin
        outq=words.unique(s) with (s.toupper);
        if (outq.size()!=2 || outq[0]!="aabcdefgh" || outq[1]!="babcdefgh") $fatal(1,"keys");
        outq=words.find_last(s) with (s.tolower()=="aabcdefgh");
        if (outq.size()!=1 || outq[0]!="Aabcdefgh") $fatal(1,"case");
        if (words.sum with (item.len)!=27) $fatal(1,"length");
        if (words.product with (item.len())!=729) $fatal(1,"product");
        if (words.sum with (item=="Aabcdefgh")!=1) $fatal(1,"equal");
        if (words.product with (item inside {"aabcdefgh","Aabcdefgh","babcdefgh"})!=1) $fatal(1,"all");
        if (words.product with (item inside {"aabcdefgh","babcdefgh"})!=0) $fatal(1,"miss");
        words=words.unique(s) with (s.tolower());
        if (words.size()!=2) $fatal(1,"alias");
        idx=nums.find_index with (item[0]==1);
        if (idx.size()!=2 || idx[0]!=1 || idx[1]!=2) $fatal(1,"select");
        $display("TEXT_FOLD_OK");
        $finish;
    end
endmodule
