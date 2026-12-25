// Variables declared automatic in a block of a static module, set by a function that returns an array.
module t;
  typedef int row_t[4];
  typedef int q_t[$];
  function automatic row_t make(input int key, input int v);
    row_t tmp; tmp[key] = v; return tmp;
  endfunction
  function automatic q_t more(int n); q_t q; for (int i = 0; i < n; ++i) q.push_back(i * n); return q; endfunction
  function int first(int k); automatic row_t r = make(k, 7); r[0]++; return r[0] + r[k]; endfunction
  initial begin
    for (int i = 0; i < 4; ++i) begin
      automatic row_t row = make(i, 10 + i);
      automatic q_t q = more(i);
      row[0]++; q.push_back(1);
      $write("%0d %0d %0d %0d q %0d %0d f %0d; ", row[0], row[1], row[2], row[3], q.size(), q[0], first(i));
    end
    $finish;
  end
endmodule
