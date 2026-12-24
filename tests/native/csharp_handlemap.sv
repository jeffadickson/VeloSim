// Handle copies through a sparse table must retain identity. Constructor
// map arguments are value copies and must carry their declared key type.
class First;
  int tag=4;
  function int read(); return tag; endfunction
endclass
class Second;
  int tag=8;
  function int read(); return tag; endfunction
endclass
class Registry #(type T=First);
  protected T by_id[int];
  function void insert(int id,T object_in);
    by_id[id]=object_in;
  endfunction
  function T fetch(int id);
    return by_id[id];
  endfunction
endclass
class Save;
  typedef int entries_t[string];
  entries_t stored;
  function new(entries_t source);
    stored=source;
  endfunction
endclass
module t;
  localparam string KEY="alpha";
  initial begin
    automatic Registry a=new;
    automatic Registry #(Second) b=new;
    automatic First f=new;
    automatic Second s=new;
    automatic Save one;
    automatic Save two;
    int values[string];
    a.insert(9,f);
    b.insert(7,s);
    f.tag=13;
    if (a.fetch(9).read()!=13 || b.fetch(7).read()!=8) $stop;
    if (a.fetch(9)!=f || a.fetch(1)!=null) $stop;
    one=new('{KEY:42,"beta":19});
    values["alpha"]=3;
    two=new(values);
    values["alpha"]=5;
    if (one.stored["alpha"]!=42 || one.stored["beta"]!=19) $stop;
    if (two.stored["alpha"]!=3) $stop;
    $display("HANDLE_MAP_OK");
    $finish;
  end
endmodule
