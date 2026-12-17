// Same width, different types. The final matching type wins, while an
// explicit member key overrides every applicable type or default key.
module t;
  typedef struct packed { int a; int b; byte c; bit [31:0] d; } packed_t;
  typedef struct { int a; int b; byte c; bit [31:0] d; } record_t;
  localparam packed_t S='{int:6, byte:7, int:8, default:2, a:9};
  packed_t p;
  record_t r;
  initial begin
    if (S.a!=9 || S.b!=8 || S.c!=7 || S.d!=2) $stop;
    p = '{default:4, int:5};
    r = '{default:4, int:5};
    if (p.a!=5 || p.b!=5 || p.c!=4 || p.d!=4) $stop;
    if (r.a!=5 || r.b!=5 || r.c!=4 || r.d!=4) $stop;
    p = '{a:9, int:6, byte:7, int:8, default:2};
    r = '{int:6, byte:7, int:8, default:2, a:9};
    if (p.a!=9 || p.b!=8 || p.c!=7 || p.d!=2) $stop;
    if (r.a!=9 || r.b!=8 || r.c!=7 || r.d!=2) $stop;
    r = '{1, 2, 3, 4};
    if (r.a!=1 || r.b!=2 || r.c!=3 || r.d!=4) $stop;
    r = '{2{11,12}};
    if (r.a!=11 || r.b!=12 || r.c!=11 || r.d!=12) $stop;
    $display("TYPE_KEYS_OK");
    $finish;
  end
endmodule
