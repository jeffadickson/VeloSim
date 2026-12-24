// VSIM-M10-QUAL-228. Check corners independently of procedural
// traversal, then count all coordinates including the unrelated axis.
class Matrix;
  rand bit [3:0] data[2][2][3];
  constraint edges {
    foreach (data[i,j,k]) {
      data[i][j][k] >= 4'd2;
      data[i][j][k] <= 4'd15;
      if (i>0) data[i][j][k] > data[i-1][j][k] + 4'd2;
      if (j>0) data[i][j][k] > data[i][j-1][k];
    }
  }
  function void check();
    int visits=0;
    int mask=0;
    foreach (data[i,j,k]) begin
      if (data[i][j][k]<2 || data[i][j][k]>7) $stop;
      if (i>0 && data[i][j][k]<data[i-1][j][k]+3) $stop;
      if (j>0 && data[i][j][k]<=data[i][j-1][k]) $stop;
      visits++;
      mask=mask | (1 << (6*i+3*j+k));
    end
    if (visits!=12 || mask!=4095) $stop;
  endfunction
endclass
module t;
  initial begin
    automatic Matrix m=new;
    m.srandom(350001);
    repeat (128) begin
      if (!m.randomize()) $stop;
      if (m.data[1][1][2]<m.data[0][0][2]+4) $stop;
      m.check();
    end
    m.data.rand_mode(0);
    m.data[1][1][0]=2;
    if (m.randomize()) $stop;
    if (m.data[1][1][0]!=2) $stop;
    $display("GRID_OK");
    $finish;
  end
endmodule
