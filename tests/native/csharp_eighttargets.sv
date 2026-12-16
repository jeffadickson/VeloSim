// Punctuation consumes syntax slots, never randomization target slots.
module t;
  int a,b,c,d,e,f,g,h,ok;
  int map[string];
  int changed;
  initial begin
    a=100; b=101; c=102; d=103; e=104; f=105; g=106; h=107;
    ok=std::randomize(a,b,c,d,e,f,g,h) with {
      a==1; b==2; c==3; d==4; e==5; f==6; g==7; h==8;
    };
    if (!ok || a!=1 || b!=2 || c!=3 || d!=4 || e!=5 || f!=6 || g!=7 || h!=8) $stop;
    ok=std::randomize(a,b,c,d,e,f,g,h) with {
      a==10; b==20; c==30; d==40; e==50; f==60; g==70; h>g; h<g;
    };
    if (ok || a!=1 || b!=2 || c!=3 || d!=4 || e!=5 || f!=6 || g!=7 || h!=8) $stop;
    ok=std::randomize(a,b,c,d,e) with { a>0; a<b; b<c; c<d; d<e; e<6; };
    if (!ok || a!=1 || b!=2 || c!=3 || d!=4 || e!=5) $stop;
    map["red"]=1; map["blue"]=2;
    // A successful draw must visit the map as well as the scalar prefix.
    // Check activity over the deterministic stream, not on every draw.
    changed=0;
    for (int i=0;i<16;i++) begin
      ok=std::randomize(a,b,c,d,e,f,g,map);
      if (!ok || map.num()!=2 || !map.exists("red") || !map.exists("blue")) $stop;
      if (map["red"]!=1) changed|=1;
      if (map["blue"]!=2) changed|=2;
      if (g!=7) changed|=4;
    end
    if (changed!=7) $stop;

    $display("EIGHT_TARGETS_OK");
    $finish;
  end
endmodule
