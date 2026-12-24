// VSIM-M10-QUAL-209. An unresolved prototype is not constructible.
virtual class Abstract;
  pure constraint bound;
endclass
module t;
  Abstract a;
  initial a=new;
endmodule
