// Value locators keep the full string. Index locators return keys, not ranks.
module t;
    string words[$], found[$], keys[$];
    int score[string], data[], x;
    initial begin
        x=19;
        words.push_back("eleven bytes");
        words.push_back("none");
        words.push_back("eleven bytes");
        found=words.find(w) with (w=="eleven bytes");
        if (found.size()!=2 || found[0]!="eleven bytes" || found[1]!="eleven bytes") $fatal(1,"strings");
        found=words.find_first with (item!="eleven bytes");
        if (found.size()!=1 || found[0]!="none") $fatal(1,"first");
        found=words.find_last with ("none"!=item);
        if (found.size()!=1 || found[0]!="eleven bytes") $fatal(1,"last");
        words=words.find with (item=="none");
        if (words.size()!=1 || words[0]!="none") $fatal(1,"alias");
        score["zero"]=0;
        score["delta"]=8;
        score["alpha"]=7;
        score["gamma"]=7;
        keys=score.find_index(x) with (x==7);
        keys.sort();
        if (keys.size()!=2 || keys[0]!="alpha" || keys[1]!="gamma" || x!=19) $fatal(1,"keys");
        keys=score.find_last_index with (item>6);
        if (keys.size()!=1 || keys[0]!="gamma") $fatal(1,"last key");
        keys=score.find_first_index with (item>8);
        if (keys.size()!=0 || score.num()!=4) $fatal(1,"absent");
        data='{-5,2,-3,0,4};
        data.sort(x) with (x>=0 ? x : -x);
        if (data[0]!=0 || data[1]!=2 || data[2]!=-3 || data[4]!=-5 || x!=19) $fatal(1,"signed key");
        $display("TEXT_LOCATOR_OK");
        $finish;
    end
endmodule
