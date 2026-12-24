// Locals of a static function or task keep their values between calls (13.4.2).
module staticlocals;
    int one = 1, two = 2, fails = 0, got;
    logic [1:0] pick = 0;
    logic [7:0] in = 8'h35, held, swapped, mirrored;
    typedef struct packed { logic [3:0] a, b; } pair_t;

    function int count(input int step);
        int c;
        c += step;
        return c;
    endfunction
    function automatic int fresh(input int step);
        int c;
        c += step;
        return c;
    endfunction
    function string join_text(input string x);
        string all;
        all = {all, x};
        return all;
    endfunction
    function int nested(input int step);
        begin : inner
            int k;
            k += step;
            nested = k;
        end
    endfunction
    task bump(output int o);
        int k;
        k++;
        o = k;
    endtask
    function [7:0] latch(input [1:0] k, input [7:0] d);
        reg [7:0] r;
        begin
            case (k)
                0: r = d;
                1: r = ~d;
            endcase
            latch = r;
        end
    endfunction
    // These always assign every bit first, so they still only compute a value.
    function pair_t swap(input [7:0] a);
        pair_t r;
        r.a = a[3:0];
        r.b = a[7:4];
        return r;
    endfunction
    function [7:0] mirror(input [7:0] a);
        reg [7:0] r;
        integer i;
        begin
            for (i = 0; i < 8; i = i + 1) r[i] = a[7 - i];
            mirror = r;
        end
    endfunction

    always_comb held = latch(pick, in);
    always_comb begin
        swapped = swap(in);
        mirrored = mirror(swapped);
    end

    task check(input int want, input int seen, input string what);
        if (want != seen) begin
            fails++;
            $display("%s: expected %0d, got %0d", what, want, seen);
        end
    endtask

    initial begin
        got = count(one); check(1, got, "count");
        got = count(two); check(3, got, "count again");
        got = count(4); check(7, got, "count with a constant");
        got = fresh(one); check(1, got, "automatic");
        got = fresh(two); check(2, got, "automatic again");
        got = nested(one); got = nested(two); check(3, got, "nested block");
        bump(got); bump(got); check(2, got, "task");
        void'(join_text("a"));
        if (join_text("b") != "ab") begin fails++; $display("text"); end
        #1 check('h35, held, "assigned"); check('h53, swapped, "structure"); check('hca, mirrored, "loop");
        pick = 1; #1 check('hca, held, "inverted");
        pick = 2; #1 check('hca, held, "kept");
        in = 1; #1 check('hca, held, "still kept");
        if (fails == 0) $display("STATIC_LOCALS_OK");
        $finish;
    end
endmodule
