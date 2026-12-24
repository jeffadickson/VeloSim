// A projection owns its iterator. Caller variables survive shadowing and
// string index searches return positions, including duplicate matches.
module t;
  string words[] = {"one", "two", "three", "two"};
  initial begin
    int a[], empty[], q[$], x, limit, total;
    int m[int], keys[$];
    x = 71;
    limit = 3;
    a = '{4, 2, 3, 1};
    a.sort(x) with (10 - x);
    if (a[0] != 4 || a[1] != 3 || a[2] != 2 || a[3] != 1) $stop;
    q = a.find_index(x) with (x < limit && x.index > 1);
    if (x != 71 || q.size() != 2 || q[0] != 2 || q[1] != 3) $stop;
    total = a.sum with (item + 2);
    if (total != 18) $stop;
    total = empty.product with (item + 1);
    if (total != 0) $stop;
    q = words.find_first_index with (item == "two");
    if (q.size() != 1 || q[0] != 1) $stop;
    q = words.find_last_index(word) with (word == "two");
    if (q.size() != 1 || q[0] != 3) $stop;
    q = words.find_index with (item == "none");
    if (q.size() != 0) $stop;
    // Sparse keys must not be replaced by queue positions.
    m = '{3: 12, 17: 2, 25: 2};
    keys = m.find_index(x) with (x == 2 && x.index > 4);
    keys.sort();
    if (keys.size() != 2 || keys[0] != 17 || keys[1] != 25) $stop;
    total = m.sum(x) with (x + x.index);
    if (total != 61) $stop;
    keys = m.find_last_index with (item == 2);
    if (keys.size() != 1 || keys[0] != 25) $stop;
    $display("PROJECTION_OK");
    $finish;
  end
endmodule
