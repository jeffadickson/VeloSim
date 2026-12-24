// The implementation belongs to the derived class even when another
// package declares a class with the same local name and method.
package lib;
    class Base;
        int value;
    endclass
endpackage
package left;
    class Worker extends lib::Base;
        extern task update(input int n);
    endclass
    task Worker::update(input int n);
        value = n + 5;
    endtask
endpackage
package right;
    class Worker extends lib::Base;
        extern task update(input int n);
    endclass
    task Worker::update(input int n);
        value = n + 11;
    endtask
endpackage
module t;
    left::Worker a;
    right::Worker b;
    initial begin
        a = new;
        b = new;
        a.update(4);
        b.update(7);
        if (a.value != 9 || b.value != 18) $fatal(1,"receiver");
        $display("PACKAGE_EXTERN_OK");
        $finish;
    end
endmodule
