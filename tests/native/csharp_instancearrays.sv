// Ports that are arrays, on arrays of instances (IEEE 1800-2023 23.3.3.5).
package done; int count; endpackage

// Outputs and inputs, one element for each instance, or the same array for all
module s_lanes #(parameter K=1)(input logic [7:0] i, output logic [7:0] o[2], output int c[3]); assign o[0]=i+1; assign o[1]=i+2; always_comb foreach(c[k]) c[k]=i*k; endmodule
module t_lanes; logic [7:0] i[2]; logic [7:0] o[2][2]; int c[2][3];
  s_lanes u[2](.i(i),.o(o),.c(c));
  logic [7:0] one[2]; int cc[3]; s_lanes w(.i(i[0]),.o(one),.c(cc));
  initial begin i[0]=10;i[1]=20; #1
   if (o[0][0]!=11||o[0][1]!=12||o[1][0]!=21||o[1][1]!=22) $display("%%Error o %p", o);
   if (c[1][2]!=40||c[0][1]!=10) $display("%%Error c %p", c);
   if (one[1]!=12||cc[2]!=20) $display("%%Error one");
   done::count++; end
endmodule
module s2_lanes(input int a[2], output int o[2][2], input int k); always_comb begin o[0][0]=a[0]+k; o[0][1]=a[1]; o[1]=a; end endmodule
module t2_lanes; int a[-1:0][1:0]; int o[2:1][2][2]; int k[2]; int b[2]; int o2[2:1][2][2];
  s2_lanes s2[2](.*, .o(o)); 
  s2_lanes bc[1:0](.a(b),.o(o2),.k(1));
  initial begin a='{'{1,2},'{3,4}}; b='{8,9}; k='{10,20}; #1
  if (o[2][0][0]!=11||o[2][0][1]!=2||o[2][1][0]!=1||o[2][1][1]!=2||o[1][0][0]!=23||o[1][1][1]!=4) $display("%%Error o %p", o);
  if (o2[1][0][0]!=9||o2[2][1][1]!=9) $display("%%Error o2 %p", o2);
  a[0][1]=7; #1 if (o[1][0][0]!=27) $display("%%Error late"); done::count++; end
endmodule

// Rows of an array on single instances
module s_rows #(parameter K=1)(input logic [7:0] i, output logic [7:0] o[2], output int c[3], input int q[2]); assign o[0]=i+1; assign o[1]=i+2; always_comb foreach(c[k]) c[k]=i*k+q[1]; endmodule
module t_rows; logic [7:0] o[2][2]; int c[2][3]; int q[2][2];
  s_rows u0(.i(8'd10),.o(o[0]),.c(c[0]),.q(q[0]));
  s_rows u1(.i(8'd20),.o(o[1]),.c(c[1]),.q(q[1]));
  initial begin q[1][1]=100; #1
   if (o[0][0]!=11||o[0][1]!=12||o[1][0]!=21||o[1][1]!=22) $display("%%Error o %p", o);
   if (c[1][2]!=140||c[0][1]!=10) $display("%%Error c %p", c);
   done::count++; end
endmodule

module t;
  t_lanes t_lanes_i();
  t2_lanes t2_lanes_i();
  t_rows t_rows_i();
  initial #1000 begin
    if (done::count == 3) $display("INSTANCEARRAYS_OK");
    else $display("%0d of 3 finished", done::count);
    $finish;
  end
endmodule
