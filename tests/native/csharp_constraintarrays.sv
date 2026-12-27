// Sets in constraints and expressions that are whole arrays, rows or slices (IEEE 1800-2023 11.4.13, 18.5.3).
interface constraintarrays_bus;
  int allowed[2] = '{61, 62};
endinterface

module csharp_constraintarrays;
  localparam int CONSTANT[2] = '{9, 16};
  int plain[3] = '{21, 22, 23};
  int rows[2][3] = '{'{31, 32, 33}, '{41, 42, 43}};
  int lists[$][$] = '{'{9, 16}, '{1, 2}};
  int queue[$] = '{9, 16, 1};
  int map[string][2];
  typedef struct { int k[2]; int q[$]; } pair;
  pair both = '{'{9, 16}, '{3, 4}};
  constraintarrays_bus bus ();

  class item;
    static const int FIXED[2] = '{51, 52};
    virtual constraintarrays_bus view;
    rand int a, b, c, d, e, f;
    rand int u[2];
    constraint sets {
      a inside {CONSTANT};
      b inside {plain, 24};
      c inside {rows[1]};
      d inside {rows[0][1:2]};
      e inside {FIXED};
      f inside {view.allowed};
      foreach (plain[i]) u[0] != plain[i];
      u[0] inside {[21:24]};
      u[1] dist {CONSTANT[0] := 1, CONSTANT[1] := 1};
    }
  endclass
  item it;
  int good = 0, y = 16;

  initial begin
    it = new;
    it.view = bus;
    repeat (20) begin
      if (it.randomize() == 1 && it.a inside {9, 16} && it.b inside {[21:24]} && it.c inside {[41:43]} && it.d inside {32, 33} &&
          it.e inside {51, 52} && it.f inside {61, 62} && it.u[0] == 24 && it.u[1] inside {9, 16}) good++;
    end
    $display("%0d", good);
    plain = '{71, 71, 71};
    good = 0;
    repeat (10) if (it.randomize() with {b != 24;} == 1 && it.b == 71) good++;
    $display("%0d", good);
    map["a"] = '{3, 16};
    $display("%0d %0d", y inside {lists[0]}, y inside {lists[1]});
    $display("%0d %0d", y inside {map["a"]}, y inside {4, map["b"]});
    $display("%0d %0d", y inside {both.k}, y inside {both.q});
    $display("%0d %0d", y inside {queue[1:2]}, y inside {queue[0:0]});
    $display("%0d %0d %0d", 42 inside {rows}, 42 inside {rows[0]}, 32 inside {rows[0][0:1]});
    $finish;
  end
endmodule
