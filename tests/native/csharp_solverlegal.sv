// Legal constraints that no specialized plan covers. Each class was refused before the general solver existed
// (VSIM-M10-QUAL-189 to 191, 195, 197, 206, 212, 213, 222 to 224 and 226).
typedef enum int {ONE=1, TWO=2} letters;
typedef enum int {RED=1, BLUE=2} colors;
typedef union packed { bit [7:0] a; bit [7:0] b; } byte_t;
class Packet; rand letters x; endclass
class Item; rand int x; endclass
class Pair; rand Item a, b; endclass
class Chain; rand Chain link; endclass
class Small; randc bit [3:0] x; endclass
class Guard; rand bit select_pin, extra; rand int value; constraint guard { if (select_pin) { value==7; } } endclass
class Power; rand bit [1:0] n; rand bit [7:0] value; constraint c { n inside {[0:5]}; value==8'(2**n); } endclass
class Overlap; rand byte_t word; constraint c { word.a==1; word.b==2; } endclass
class Overlaid; rand byte_t word; constraint c { word.a[3:0]==1; word.b[7:4]==2; } endclass
class Different; rand bit [2:0] a[2]; constraint c { unique {a}; a[0]<3; a[1]>3; } endclass
class Cell; rand bit [2:0] x; endclass
class Partial;
  rand Cell array[3];
  constraint rule_c { array[0].x<array[1].x; }
  function new(); foreach (array[i]) array[i]=new; endfunction
endclass
class Wide; longint q[$]; rand int n; constraint c { n<10; foreach(q[i]) n>i; } endclass
class Leaf; rand int unsigned n; rand bit flag; constraint c { soft n==9; soft flag==0; } endclass
class Root; rand Leaf child; rand bit control; constraint edge_c { if(control) child.n==7; } function new(); child=new; endfunction endclass
class Previous; rand logic [3:0] data[4]; constraint c { foreach(data[k]) data[k]==data[k-1]; } endclass
class Guarded; rand logic [3:0] data[4]; constraint c { foreach(data[k]) k>0 -> data[k]==data[k-1]; foreach(data[k]) k==3 || data[k+1]>4; } endclass
class Reduced; rand bit [7:0] x,y; rand bit a,b; constraint c { a==^x; } constraint d { b==|y; } endclass
class Base; rand int inherited; endclass
class Value; rand int value; endclass
class Mirror extends Base; rand int code; rand Value child; constraint equal { child.value==code; } function new(); child=new; endfunction endclass
class Free; rand bit enabled; rand bit [7:0] x; constraint c { enabled -> x dist { 7:=1 }; } endclass
class Either; rand int a,b,c,d; constraint axes { a == b || c == d; } endclass
class Node; rand Node link; rand int x; constraint coupled { link != null -> x == link.x + 1; } endclass
class Outside; rand bit [1:0] values[3]; constraint bad { unique {values[1], values[3]}; } endclass
class Count; rand bit [16:0] x; constraint c { $countones(x)==3; } endclass
class Owner;
  rand Item child; rand int n; rand int data[];
  constraint link { child.x==n; n inside {[2:6]}; }
  constraint length { data.size()==n; }
  function new(); child=new; endfunction
endclass
class Ordered; rand bit first[2]; rand bit [7:0] then_[2]; constraint c { !first[0] -> then_[1]==0; solve first[0] before then_[1]; } endclass
class Children;
  rand Cell list[]; rand Cell queue[$];
  constraint c { list.size()==3; foreach (list[i]) list[i].x>1; queue.size() inside {[1:2]}; }
  function new(); list=new[5]; foreach (list[i]) list[i]=new; repeat (4) begin automatic Cell one=new; queue.push_back(one); end endfunction
endclass
class Shared; randc bit [2:0] x; static constraint limited { x<3; } endclass
module t;
  `define CHECK(ok) if (!(ok)) begin $display("wrong at line %0d", `__LINE__); failures++; end
  int failures, high, zero;
  Packet packet=new; Pair pair=new; Chain chain=new; Small small_=new; Guard guard=new; Power power=new; Overlap overlap=new;
  Overlaid overlaid=new; Different different=new; Partial partial=new; Wide wide=new; Root root=new; Previous previous=new;
  Guarded guarded=new; Reduced reduced=new; Mirror mirror=new; Free free_=new; Either either=new; Node node=new;
  Outside outside=new; Count count=new; Owner owner=new; Ordered ordered=new; Children children=new; Shared one=new, two=new;
  initial begin
    wide.q='{5, 6, 7}; node.link=new; node.link.link=new;
    repeat (12) begin
      `CHECK(packet.randomize() with {x==RED;} && packet.x==ONE)
      `CHECK(pair.randomize() && pair.a==null) `CHECK(chain.randomize())
      `CHECK(small_.randomize() with {x==4;} && small_.x==4)
      `CHECK(guard.randomize() && (!guard.select_pin || guard.value==7))
      `CHECK(power.randomize() && power.value==(1<<power.n))
      `CHECK(!overlap.randomize()) `CHECK(overlaid.randomize() && overlaid.word==8'h21)
      `CHECK(different.randomize() && different.a[0]<3 && different.a[1]>3)
      `CHECK(partial.randomize() && partial.array[0].x<partial.array[1].x)
      `CHECK(wide.randomize() && wide.n>2 && wide.n<10)
      `CHECK(root.randomize() && root.child.n==(root.control ? 7 : 9) && !root.child.flag)
      `CHECK(previous.randomize() && previous.data[0]==0 && previous.data[3]==0)
      `CHECK(guarded.randomize() && guarded.data[0]==guarded.data[3] && guarded.data[1]==guarded.data[2] && guarded.data[1]>4)
      `CHECK(reduced.randomize() && reduced.a==^reduced.x && reduced.b==|reduced.y)
      `CHECK(mirror.randomize() && mirror.child.value==mirror.code)
      `CHECK(free_.randomize() && (!free_.enabled || free_.x==7))
      `CHECK(either.randomize() && (either.a==either.b || either.c==either.d))
      `CHECK(node.randomize() && node.x==node.link.x+1 && node.link.x==node.link.link.x+1)
      `CHECK(outside.randomize() && outside.values[1]!=0)
      `CHECK(count.randomize() && $countones(count.x)==3)
      `CHECK(owner.randomize() && owner.data.size()==owner.n && owner.child.x==owner.n && owner.n>=2 && owner.n<=6)
      `CHECK(children.randomize() && children.list.size()==3 && children.list[2].x>1 && children.queue.size() inside {1, 2})
    end
    // A static constraint is switched for every object of its class.
    repeat (6) begin `CHECK(one.randomize() with {x!=1;} && one.x<3 && one.x!=1) end
    one.limited.constraint_mode(0); `CHECK(!two.limited.constraint_mode())
    `CHECK(two.randomize() with {x==6;}) one.limited.constraint_mode(1); `CHECK(!two.randomize() with {x==6;})
    // Without an object for each element the draw fails and leaves the array alone.
    children.list=new[2]; `CHECK(!children.randomize() && children.list.size()==2)
    // Solved first, the condition is true half of the time.
    repeat (200) begin `CHECK(ordered.randomize()) if (ordered.first[0]) high++; else if (ordered.then_[1]==0) zero++; end
    `CHECK(high>60 && high<140 && high+zero==200)
    if (failures==0) $display("SOLVERLEGAL_OK");
    $finish;
  end
endmodule
