// VSIM-M10-QUAL-028. Missing reads, deletion, copying and replacement.
module t;
  string words[string], saved[string];
  int values[int];
  initial begin
    words = '{"key":"value", default:"other"};
    $display("%0d %s %s", words.size(), words["key"], words["absent"]);
    $display("%0d %0d", words.size(), words.exists("absent"));
    saved = words;
    words.delete();
    $display("%0d %s", words.size(), words["key"]);
    words = '{default:"only"};
    $display("%0d %s %s", words.size(), words["missing"], saved["missing"]);
    words = '{"old":words["absent"], default:"new"};
    $display("%s %s", words["old"], words["absent"]);
    words = '{};
    $display("%0d [%s]",words.size(),words["absent"]);
    values = '{default:17, 3:42};
    $display("%0d %0d %0d",values[3],values[4],values.size());
    $finish;
  end
endmodule
