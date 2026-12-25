// Loops that only wait for an event, and processes on `wait (x)`, aren't resumed until they have something to do.
// They still have to notice a kill, a suspend, a change by a process that ran just before, and the end of the run.
module t;
    logic clk = 0, go = 0, slow = 0;
    logic [7:0] count = 0, limit = 9;
    logic [3:0] ready = 0;
    int woke = 0, order = 0, zero = 0, never = 0, polled = 0, turns = 0;
    process sleeper, looper;
    wire late = count > limit;
    always #5 clk = ~clk;
    always @(posedge clk) count <= count + 1;
    function automatic int poll(); // A condition that changes something runs once in each step
        polled++;
        return count == 6;
    endfunction

    for (genvar i = 0; i < 4; i++) initial begin
        repeat (i + 2) @(posedge clk);
        order = order * 10 + i + 1;
        $display("%0t: loop %0d done, count %0d", $time, i, count);
        ready[i] = 1;
        wait (ready == '1) woke++;
        while (!late) @(negedge clk);
        $display("%0t: loop %0d late, count %0d", $time, i, count);
    end
    initial begin
        repeat (0) @(posedge clk) zero++;
        repeat (0) @(posedge clk);
        do @(posedge clk); while (count < 3);
        $display("%0t: do while, count %0d zero %0d", $time, count, zero);
        go = 1; // Another process waits for this and for the same edge
        repeat (3) @(posedge clk);
        slow = 1;
    end
    initial begin
        while (!go) @(posedge clk);
        $display("%0t: go seen, count %0d", $time, count);
        wait (slow) $display("%0t: slow seen, count %0d", $time, count);
    end
    initial wait (poll()) $display("%0t: polled, count %0d", $time, count);
    initial begin
        looper = process::self();
        repeat (6) @(posedge clk);
        $display("%0t: looper done, count %0d", $time, count);
    end
    initial begin
        sleeper = process::self();
        wait (count == 4) $display("%0t: sleeper woke, count %0d", $time, count);
    end
    initial begin
        fork
            repeat (3) @(posedge clk);
            begin repeat (30) @(posedge clk); never++; end
            begin wait (count == 5); never++; end
        join_any
        disable fork;
        looper.suspend();
        sleeper.suspend();
        repeat (3) @(negedge clk);
        looper.resume();
        sleeper.resume();
        for (int i = 0; i < 3; i++) @(posedge clk) turns += i;
        wait (woke == 4 && late);
        repeat (2) @(posedge clk);
        $display("%0t: end order %0d woke %0d never %0d turns %0d looper %0d sleeper %0d", $time, order, woke, never, turns, looper.status(), sleeper.status());
        $finish;
    end
endmodule
