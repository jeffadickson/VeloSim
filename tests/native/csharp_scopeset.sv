// VSIM-M10-QUAL-200. Membership is a union within a clause and
// an intersection across clauses. Failure cannot modify the target.
module t;
  int x;
  int status;
  initial begin
    x=71;
    status=std::randomize(x) with {x>10; x inside {2,3,[6:8]};};
    if (status!=0 || x!=71) $stop;
    repeat (32) begin
      status=std::randomize(x) with {x inside {1,[3:8],9}; x inside {2,4,[7:12]}; x!=8;};
      if (!status || (x!=4 && x!=7 && x!=9)) $stop;
    end
    status=std::randomize(x) with {x inside {1,[6:9],12}; x>7; x<9;};
    if (!status || x!=8) $stop;
    $display("SCALAR_SET_OK");
    $finish;
  end
endmodule
