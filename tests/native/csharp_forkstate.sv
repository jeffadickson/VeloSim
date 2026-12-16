// VSIM-M10-QUAL-211. The parent and both children must have
// distinct identities. Child reseeding must not change its sibling.
class Item;
  rand int value;
endclass
module t;
  process parent_handle, left_handle, right_handle, after_handle;
  int a,b,expected,after;
  initial begin
    parent_handle=process::self();
    parent_handle.srandom(77);
    // Two child seeds are drawn from the parent before it resumes.
    expected=$urandom();
    expected=$urandom();
    expected=$urandom();
    parent_handle.srandom(77);
    fork
      begin
        process p;
        Item object_a;
        p=process::self();
        left_handle=p;
        p.srandom(13);
        object_a=new;
        if (!object_a.randomize()) $stop;
        a=object_a.value;
      end
      begin
        process p;
        Item object_a;
        p=process::self();
        right_handle=p;
        p.srandom(13);
        object_a=new;
        if (!object_a.randomize()) $stop;
        b=object_a.value;
      end
    join
    after_handle=process::self();
    after=$urandom();
    if (a!=b || after!=expected) $stop;
    if (after_handle!=parent_handle || left_handle==right_handle) $stop;
    if (left_handle==parent_handle || right_handle==parent_handle) $stop;
    $display("FORK_RNG_OK");
    $finish;
  end
endmodule
