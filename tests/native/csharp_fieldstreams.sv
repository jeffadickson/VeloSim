// The stream of a packed structure that is a field of an object, IEEE 1800-2023 11.4.14.
module csharp_fieldstreams;
  typedef struct packed {logic [7:0] a; logic [7:0] b;} s_t; class C; s_t f; logic [15:0] g; s_t q[2]; endclass C c; class D; C i; endclass D d;
  initial begin c = new; d = new; d.i = c; c.g = 16'h1234; c.f = 16'habcd; c.q[1] = 16'h4321;
    $display("%h %h", 16'({<<4{c.g}}), 16'({<<4{c.f}}));
    c.f = '{a: 8'({<<4{c.g}}), b: 1}; $display("%h", c.f);
    c.f = '{a: 8'h12, b: 8'({<<4{d.i.f}})}; $display("%h %h", c.f, 16'({<<8{c.q[1]}})); $finish; end endmodule
