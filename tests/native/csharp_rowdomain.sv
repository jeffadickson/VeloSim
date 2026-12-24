// Ragged and fixed axes must retain their individual extents through a draw.
class Rows;
  rand int q[$][];
  rand int r[3][$];
  rand int f[$][2];
  rand int d[][];
  rand int flat[2][3];
  rand int pin;

  constraint apply_rows {
    foreach(q[i,j]) q[i][j] == (i+3)*7 + j*2;
    foreach(r[k,m]) r[k][m] == k + m*5;
    foreach(f[u,v]) f[u][v] == u*2 + v;
  }
  constraint points {
    d[0][1] inside {2,7,19};
    d[0][1] > 5;
    d[0][1] < 18;
    flat[1][2] == 37;
  }
  constraint tag { pin == 9; }

  function new();
    q={};
    q[0]=new[1];
    q[1]=new[0];
    q[2]=new[3];
    r[0]={3,4};
    r[2]={1};
    f='{'{4,5},'{6,7}};
    d=new[1];
    d[0]=new[2];
  endfunction

  function void check();
    int count;
    count=0;
    foreach(q[i,j]) begin
      if (q[i][j] != 21+i*7+j*2) $stop;
      count++;
    end
    if (count!=4 || q[2][2]!=39) $stop;
    count=0;
    foreach(r[k,m]) begin
      if (r[k][m]!=k+m*5) $stop;
      count++;
    end
    if (count!=3 || r[2][0]!=2) $stop;
    count=0;
    foreach(f[i,j]) begin
      if (f[i][j]!=2*i+j) $stop;
      count++;
    end
    if (count!=4 || f[1][1]!=3) $stop;
    if (d[0][1]!=7 || flat[1][2]!=37 || pin!=9) $stop;
  endfunction
  function void shrink();
    pin=11;
    d[0]=new[1];
  endfunction
endclass
module t;
  Rows p;
  initial begin
    p=new();
    p.srandom(360001);
    repeat (8) begin
      if (!p.randomize()) $stop;
      p.check();
    end
    p.shrink();
    if (p.randomize() || p.pin!=11) $stop;
    $display("ROWS_OK");
    $finish;
  end
endmodule
