// VSIM-M10-QUAL-031. Static patterns apply once, before procedural writes.
module t;
  typedef string dict_t [*];
  string names[string] = '{"alice":"first", default:"missing"};
  int values[int] = '{7:123, default:45};
  initial begin
    repeat(2) begin
      static dict_t d = '{default:"empty", 23'h434343:"letters"};
      $display("%s %s %0d", d["CCC"], d["X"], d.size());
      d["CCC"]="new";
    end
    $display("%s %s %0d",names["alice"],names["absent"],names.size());
    $display("%0d %0d %0d",values[7],values[1],values.size());
    $finish;
  end
endmodule
