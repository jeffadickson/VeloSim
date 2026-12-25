// Time steps in which only a clock moves take a short way through the scheduler. Everything else has to
// leave it: clocks that move at the same time, waiting processes, events, #0 and a finish from an edge.
module csharp_briefsteps;
    logic a = 0, b = 0, late = 0;
    int   na = 0, nb = 0, old = 0, seen = 0, both = 0, zero = 0, waits = 0, falls = 0;
    logic [31:0] mix = 1;
    wire  [31:0] next = {mix[30:0], mix[31] ^ mix[21] ^ mix[1] ^ mix[0]};
    event tick;

    always #5 a = ~a;
    always #7 b <= !b;     // Scheduled, so its edge follows a commit
    always #35 late = ~late; // Due together with both others

    always_ff @(posedge a) begin
        na  <= na + 1;
        mix <= next;
        if (na % 16 == 3) -> tick;
        if (na == 197) begin
            $display("na=%0d nb=%0d old=%0d both=%0d falls=%0d", na, nb, old, both, falls);
            $display("seen=%0d zero=%0d waits=%0d mix=%h time=%0t", seen, zero, waits, mix, $time);
            $finish;
        end
    end
    always_ff @(posedge b) begin
        nb  <= nb + 1;
        old <= old + na;
    end
    always_ff @(negedge b) falls <= falls + 1;
    always @(late) both += na + nb;
    always @(tick) begin
        seen++;
        #0 zero += na;
    end

    initial begin
        #1200;                       // No process waits until here
        repeat (5) @(posedge a);
        waits += na;
        repeat (3) @(posedge b) #3 waits += nb;
        while (na < 180) @(posedge a);
        waits += 1000;
    end
endmodule
