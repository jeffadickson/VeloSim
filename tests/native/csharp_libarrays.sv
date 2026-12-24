// Arrays inside arrays, selections through objects, and array methods with any clause, as a class library uses them.
`define CHECK(got, want) if ((got) != (want)) begin $display("%0d: got %0d, expected %0d", `__LINE__, got, want); fails++; end
package lib;
  int fails;
  typedef enum {RED = 3, GREEN = 5, BLUE = 9} color;
  class entry; int rank; string name; int scores[string]; function new(int rank, string name); this.rank = rank; this.name = name; endfunction endclass
  class store;
    typedef entry list_t[$];
    int by_name[string]; list_t groups[string]; static int limits[string]; entry entries[$]; bit used[entry];
    function int sum(); sum = 0; foreach (this.by_name[k]) sum += this.by_name[k]; endfunction
    function int deep(); deep = 0; foreach (entries[i]) foreach (entries[i].scores[k]) deep += entries[i].scores[k]; endfunction
    function void add(string group, entry e); groups[group].push_back(e); entries.push_back(e); used[e] = 1; endfunction
    function int grouped(string group); grouped = 0; foreach (groups[group][i]) grouped += groups[group][i].rank; endfunction
  endclass
  function int count(ref int map[string], input string skip); count = 0; foreach (map[k]) if (k != skip) count += map[k]; endfunction
  function string shown(color c); return {c.name(), ">", c.next().name()}; endfunction
endpackage
module t;
  import lib::*;
  initial begin
    store s; entry e, found[$]; int where[$], matrix[string][int], ranks[$]; string names[$];
    s = new; e = new(30, "thirty"); e.scores["x"] = 4; s.add("odd", e); e = new(10, "ten"); e.scores["y"] = 6; s.add("odd", e);
    e = new(20, "twenty"); s.add("even", e); s.by_name["a"] = 1; s.by_name["bb"] = 20; store::limits["top"] = 9;
    `CHECK(s.sum(), 21) `CHECK(s.deep(), 10) `CHECK(s.grouped("odd"), 40) `CHECK(s.grouped("even"), 20) `CHECK(s.grouped("none"), 0)
    `CHECK(s.groups.size(), 2) `CHECK(s.groups["odd"].size(), 2) `CHECK(s.groups["odd"][1].rank, 10) `CHECK(store::limits["top"], 9)
    `CHECK(s.used.exists(e), 1) `CHECK(s.used.size(), 3) `CHECK(count(s.by_name, "a"), 20)
    found = s.entries.find(item) with (item.name.len() > 3 && item.rank inside {[15:40]}); `CHECK(found.size(), 2)
    where = s.entries.find_first_index(item) with (item.name == "ten"); `CHECK(where[0], 1)
    s.entries.sort(item) with (item.rank); `CHECK(s.entries[0].rank, 10) `CHECK(s.entries[2].rank, 30)
    s.entries.rsort(item) with (item.name); if (s.entries[0].name != "twenty") begin $display("rsort: %s", s.entries[0].name); fails++; end
    matrix["r"][4] = 11; matrix["r"][6] = 12; matrix["s"][1] = 13; foreach (matrix[k, i]) ranks.push_back(matrix[k][i] + i);
    `CHECK(ranks.size(), 3) `CHECK(ranks.sum(), 47)
    matrix["r"].delete(4); `CHECK(matrix["r"].size(), 1) `CHECK(matrix.exists("s"), 1) `CHECK(matrix["r"].exists(4), 0)
    if (shown(GREEN) != "GREEN>BLUE" || shown(BLUE) != "BLUE>RED") begin $display("enumeration: %s", shown(BLUE)); fails++; end
    if (fails == 0) $display("LIBARRAYS_OK");
    $finish;
  end
endmodule
