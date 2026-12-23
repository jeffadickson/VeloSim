// A missing required sequence cannot supply a scalar zero or an empty queue.
module t;
  function automatic int count(input int data[$]);
    return data.size();
  endfunction
  initial if (count() == 0) $finish;
endmodule
