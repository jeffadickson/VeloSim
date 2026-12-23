// A write to one sparse member creates all fields. A fresh dynamic
// allocation discards previous records. Check both with live loop counts.
class Rec;
  typedef struct { rand int lanes[2]; rand int tag; bit keep; } word_t;
  rand word_t dyn[], pending[$], labels[string], codes[bit[5:0]];
  constraint domains {
    foreach (dyn[i]) foreach (dyn[i].lanes[j]) dyn[i].lanes[j] inside {[7:13]};
    foreach (dyn[i]) dyn[i].tag inside {101,203};
    foreach (pending[i]) foreach (pending[i].lanes[j]) pending[i].lanes[j] inside {19};
    foreach (pending[i]) pending[i].tag inside {81};
    foreach (labels[i]) foreach (labels[i].lanes[j]) labels[i].lanes[j] inside {44};
    foreach (labels[i]) labels[i].tag inside {77};
    foreach (codes[i]) foreach (codes[i].lanes[j]) codes[i].lanes[j] inside {45};
    foreach (codes[i]) codes[i].tag inside {78};
  }

  function new();
    dyn = new[3];
    dyn[0].keep = 1;
    dyn = new[3];
    dyn[2].keep = 1;
    labels["a"].tag = 3;
    labels["b"].lanes[1] = 7;
    labels["b"].keep = 1;
    codes[6'd31].lanes[0] = 3;
    codes[6'd16].keep = 1;
    pending.push_back('{tag: 2, lanes: '{4,5}, keep: 1});
  endfunction

  function void check();
    int hits;
    hits = 0;
    foreach (dyn[i]) begin
      if (dyn[i].keep != (i == 2)) $stop;
      if (!(dyn[i].tag inside {101,203})) $stop;
      foreach (dyn[i].lanes[j]) begin
        if (!(dyn[i].lanes[j] inside {[7:13]})) $stop;
        hits++;
      end
    end
    if (hits != 6) $stop;
    hits=0;
    foreach (labels[k]) begin
      if (labels[k].tag != 77 || labels[k].lanes[1] != 44) $stop;
      hits++;
    end
    if (hits != 2) $stop;
    if (labels["a"].lanes[0] != 44 || labels["a"].lanes[1] != 44) $stop;
    if (labels["b"].tag != 77 || !labels["b"].keep) $stop;
    if (labels["absent"].tag != 0 || labels["absent"].lanes[1] != 0) $stop;
    if (codes[6'd31].tag != 78 || codes[6'd16].lanes[1] != 45 || !codes[6'd16].keep) $stop;
    if (pending[0].lanes[1] != 19 || pending[0].tag != 81 || !pending[0].keep) $stop;
  endfunction
endclass

class Group;
  typedef struct { rand int ragged[]; rand int q[$]; rand int by_name[string]; bit keep; } entry_t;
  rand entry_t pair[2];
  constraint c {
    foreach(pair[i]) foreach(pair[i].ragged[j]) pair[i].ragged[j] inside {22};
    foreach(pair[i]) foreach(pair[i].q[j]) pair[i].q[j] inside {18};
    foreach(pair[i]) {
      pair[i].by_name["one"] inside {[15:17]};
      pair[i].by_name["two"] inside {20};
    }
  }
  function new();
    foreach(pair[i]) begin
      pair[i].ragged = new[i+1];
      pair[i].q = {1, 2};
      pair[i].by_name = '{"one": 0, "two": 0};
      pair[i].keep = i;
    end
    pair[0].by_name["left"] = 3;
  endfunction
  function void check();
    int hits;
    hits=0;
    foreach(pair[i]) begin
      if (pair[i].keep != i) $stop;
      foreach(pair[i].ragged[j]) begin
        if (pair[i].ragged[j] != 22) $stop;
        hits++;
      end
      foreach(pair[i].q[j]) begin
        if (pair[i].q[j] != 18) $stop;
        hits++;
      end
      if (!pair[i].by_name.exists("one") || !(pair[i].by_name["one"] inside {[15:17]})) $stop;
      if (pair[i].by_name["two"] != 20) $stop;
      if (pair[i].by_name.exists("left") != (i==0)) $stop;
    end
    if (hits!=7) $stop;
  endfunction
endclass

// Existence of outer rows does not imply existence of cells. An
// inconsistent cell domain becomes unsatisfiable only after allocation.
class EmptyRows;
  typedef struct { rand int cells[2][]; } item_t;
  rand item_t data;
  constraint c {
    foreach(data.cells[i,j]) data.cells[i][j] inside {8};
    foreach(data.cells[i,j]) data.cells[i][j] inside {9};
  }
  function void populate();
    data.cells[1]=new[1];
    data.cells[1][0]=99;
  endfunction
  function void check();
    if (data.cells[1][0]!=99) $stop;
  endfunction
endclass

module t;
  EmptyRows edge_case;
  Rec p;
  Group g;
  initial begin
    edge_case = new();
    if (!edge_case.randomize()) $stop;
    edge_case.populate();
    if (edge_case.randomize()) $stop;
    edge_case.check();
    p = new();
    g = new();
    p.srandom(401001);
    g.srandom(401002);
    repeat (128) begin
      if (!p.randomize() || !g.randomize()) $stop;
      p.check();
      g.check();
    end
    $display("COLUMNS_OK");
    $finish;
  end
endmodule
