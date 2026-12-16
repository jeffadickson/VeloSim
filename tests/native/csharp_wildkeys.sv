// Wildcard keys compare by unsigned packed value, independent of literal
// spelling. A default does not materialize a row on a missing read.
module t;
  initial begin
    typedef string names_t[*];
    static names_t names='{default:"absent","AB":"word",8'shff:"byte"};
    static string copy[*]='{79'h4343:"pair"};
    if (names.num()!=2 || names[16'h4142]!="word" || names[255]!="byte") $stop;
    if (names[5]!="absent" || names.exists(5) || names.num()!=2) $stop;
    if (!names.exists("AB") || copy["CC"]!="pair") $stop;
    names[32'h4142]=copy["CC"];
    if (names["AB"]!="pair" || names.num()!=2) $stop;
    names.delete("AB");
    if (names.exists(16'h4142) || names[16'h4142]!="absent" || names.num()!=1) $stop;
    names='{"Z":"replaced"};
    if (names.num()!=1 || names[90]!="replaced" || names.exists(255)) $stop;
    $display("WILDCARD_KEYS_OK");
    $finish;
  end
endmodule
