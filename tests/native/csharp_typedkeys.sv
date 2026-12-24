// Keys of a typed array pattern (10.9.1), and == on structures that hold strings (11.4.5).
module typedkeys;
    typedef int T [4];
    typedef int R [3:0];
    typedef logic [7:0] B [2];
    typedef struct { int k; T v; } S;
    typedef struct { string name; int v; } item_t;
    typedef struct { item_t in; int k; } outer_t;
    class holder;
        item_t f;
    endclass

    T a, b = T'{2: 5, default: 1};
    R r;
    B q;
    S s;
    int j = 2, fails = 0;
    item_t list[$], open[], pair[2], x, y;
    item_t map[int];
    outer_t w, ws[2];
    holder h;

    function automatic int digits(T v);
        return v[0] * 1000 + v[1] * 100 + v[2] * 10 + v[3];
    endfunction
    function automatic item_t make(string name, int v);
        item_t n;
        n.name = name;
        n.v = v;
        return n;
    endfunction
    task automatic check(string what, int seen, int want);
        if (seen != want) begin
            fails++;
            $display("%s: expected %0d, got %0d", what, want, seen);
        end
    endtask

    initial begin
        automatic T l = T'{0: 9, default: 3};
        check("declaration", digits(b), 1151);
        check("local", digits(l), 9333);
        a = T'{1: 5, default: 6};
        check("assignment", digits(a), 6566);
        a = T'{1: j, 3: 7, default: j + 1};
        check("variables", digits(a), 3237);
        r = R'{1: 5, default: 6};
        check("descending", r[3] * 1000 + r[2] * 100 + r[1] * 10 + r[0], 6656);
        q = B'{1: 8'h1, 0: 8'h2};
        check("bytes", {q[0], q[1]}, 'h0201);
        check("argument", digits(T'{1: 5, default: 6}), 6566);
        s = '{3, T'{0: 1, default: 2}};
        check("member", s.v[0] * 1000 + s.v[1] * 100 + s.v[2] * 10 + s.v[3], 1222);
        a <= T'{0: 4, default: 8};
        #1 check("nonblocking", digits(a), 4888);

        x = '{"a", 1};
        list.push_back(x);
        list.push_back('{"b", 2});
        open = new[2];
        open[1] = x;
        pair[1] = x;
        map[3] = x;
        w.in = x;
        w.k = 3;
        ws[1] = w;
        h = new;
        h.f = x;
        check("queue", {list[0] == x, list[1] == x, list[1] != x, x == list[0]}, 'b1011);
        check("arrays", {pair[1] == x, map[3] == list[0], open[1] === pair[1], open[0] !== x}, 'b1111);
        check("members", {w.in == x, ws[1].in == list[0], ws[1] == w, h.f == open[1]}, 'b1111);
        check("values", {make("a", 1) == x, make("a", 2) == x, item_t'{"a", 1} == x}, 'b101);
        check("outside", {list[5] == y, list[$] == make("b", 2)}, 'b11);
        if (fails == 0) $display("TYPED_KEYS_OK");
        $finish;
    end
endmodule
