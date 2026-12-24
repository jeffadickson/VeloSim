// VSIM-M10-QUAL-183. Preserve class identity and the declared array
// extent. Replacing a queue copies handles, not their pointees.
class Leaf;
  rand bit [3:0] value;
endclass
typedef Leaf Alias;
typedef Alias Slots[4];
class Owner;
  Alias leaves[$];
  function new();
    Alias a=new;
    leaves={a};
    a.value=8;
  endfunction
endclass
module t;
  initial begin
    automatic Owner o=new;
    automatic Alias other=new;
    automatic Owner owners[$]={o};
    Slots slots;
    if (owners.size()!=1 || owners[0].leaves.size()!=1) $stop;
    if (owners[0].leaves[0].value!=8) $stop;
    slots[0]=new;
    slots[3]=new;
    slots[0].value=7;
    if (!slots[3].randomize() with {value inside {1,4,9};}) $stop;
    if (slots[0].value!=7 || !(slots[3].value inside {1,4,9})) $stop;
    other.value=5;
    o.leaves={other};
    other.value=6;
    if (o.leaves.size()!=1 || owners[0].leaves[0].value!=6) $stop;
    $display("HANDLE_OK");
    $finish;
  end
endmodule
