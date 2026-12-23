// Static counters belong to a model instance. Automatic scalars initialize on block entry.
module automatic t;
    function automatic int take();
        static int serial=0;
        int local_value;
        serial++;
        local_value++;
        return 100*serial+local_value;
    endfunction
    function automatic void check();
        for (int i=1;i<=3;i++) begin
            int result=take();
            if (result!=100*i+1) $fatal(1,"lifetime");
        end
    endfunction
    initial begin
        check();
        $display("LOOP_LIFETIME_OK");
        $finish;
    end
endmodule
