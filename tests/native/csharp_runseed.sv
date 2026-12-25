// The seed given to the program reaches every generator: those of processes, of clocked blocks and of objects.
module runseed;
    class Item;
        rand bit [31:0] value;
        rand bit [7:0] tiny;
        constraint low { tiny < 100; }
    endclass
    Item item = new;
    bit clk;
    int unsigned initial_value, second_value, ranged, clocked;
    initial begin
        initial_value = $urandom;
        ranged = $urandom_range(1000000);
        void'(item.randomize());
        #5 clk = 1;
        #5 $display("RUNSEED %0d: %h %h %h %h %h %0d", $get_initial_random_seed, initial_value, ranged, item.value, second_value,
                    clocked, item.tiny < 100);
        $finish;
    end
    initial #1 second_value = $urandom;
    always @(posedge clk) clocked = $urandom;
endmodule
