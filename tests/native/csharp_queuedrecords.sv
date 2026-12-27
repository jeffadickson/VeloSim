// The members of a pattern keep their widths when a row of structures goes into a queue.
class keeper;
  typedef struct packed {logic valid; logic [15:0] value;} item_t;
  typedef item_t row_t [2];
  row_t list[$];
  function void add(logic [7:0] bits, logic [7:0] by);
    list.push_back('{'0, '{1'b0, (bits[2] <<< by) ^ 1'b1}});
  endfunction
endclass

module csharp_queuedrecords;
  typedef struct packed {logic valid; logic [15:0] value;} item_t;
  typedef struct {logic valid; logic [15:0] value;} loose_t;
  typedef item_t row_t [2];
  typedef item_t table_t [2][2];
  typedef loose_t loose_row_t [2];
  logic [7:0] n = 3, v = 8'hff;
  row_t q[$];
  table_t tables[$];
  loose_row_t loose[$];
  row_t lists[2][$];
  item_t plain[$];
  keeper k = new;
  initial begin
    q.push_back('{'0, '{1'b0, (v[2] <<< n) ^ 1'b1}});
    q.push_front('{'{1'b1, v[1] << n}, '{valid: v[0], value: v[7] + v[6]}});
    q.insert(1, '{'{default: 0}, '{1'b1, ~v[0]}});
    foreach (q[i]) $display("%0d %h %h", i, q[i][0], q[i][1]);
    tables.push_back('{'{'{1'b0, v[0] << 1}, '{1'b1, v[0] << 2}}, '{'{1'b0, v[0] << 3}, '{1'b1, v[0] << 4}}});
    $display("%h %h %h %h", tables[0][0][0], tables[0][0][1], tables[0][1][0], tables[0][1][1]);
    loose.push_back('{'{1'b1, v[3] << n}, '{valid: 1'b0, value: v[1] + v[2]}});
    $display("%b %h %b %h", loose[0][0].valid, loose[0][0].value, loose[0][1].valid, loose[0][1].value);
    lists[1].push_back('{'{1'b1, v[3] << n}, '{1'b0, v[4] << 5}});
    $display("%0d %h %h", lists[0].size(), lists[1][0][0], lists[1][0][1]);
    plain.push_back('{1'b1, v[3] << n});
    $display("%h", plain[0]);
    k.add(v, n);
    $display("%h %h", k.list[0][0], k.list[0][1]);
    $finish;
  end
endmodule
