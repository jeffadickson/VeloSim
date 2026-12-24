// VSIM-M10-QUAL-036. Return a snapshot including the missing-key value.
module t;
  typedef string dict_t[int];
  dict_t a,b;
  function automatic dict_t make(input int k);
    dict_t tmp;
    tmp = '{default:"missing"};
    tmp[k]="hit";
    return tmp;
  endfunction
  initial begin
    a=make(3);
    b=make(5);
    $display("%0d %s %s",a.size(),a[3],a[5]);
    $display("%0d %s %s",b.size(),b[3],b[5]);
    repeat(2) begin
      automatic dict_t c=make(8);
      $display("%0d %s %s",c.size(),c[8],c[3]);
    end
    $finish;
  end
endmodule
