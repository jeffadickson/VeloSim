// The original packed-pattern example finishes before its first edge.
// Check old and new NBA values in a separately clocked model.
module t;
  bit clk;
  initial begin
    #1 clk = 1;
    #1 clk = 0;
    #1 clk = 1;
    #1 clk = 0;
    #1 clk = 1;
    #1 clk = 0;
    #1 clk = 1;
    #1 clk = 0;
    #1 clk = 1;
    #1 clk = 0;
    $stop;
  end
  logic [0:3][3:0] up;
  logic [3:0][3:0] down;
  int cycle = 0;
  always @(posedge clk) begin
    cycle <= cycle + 1;
    case (cycle)
      0: begin
        up <= '{1:15,default:13};
        down <= '{2:15,default:13};
      end
      1: begin
        if (up !== 16'hdfdd || down !== 16'hdfdd) $stop;
        up <= '{cycle+3,cycle+4,cycle+5,cycle+6};
        down <= '{0:7,1:6,2:5,3:4};
        if (up !== 16'hdfdd || down !== 16'hdfdd) $stop;
      end
      2: begin
        if (up !== 16'h4567 || down !== 16'h4567) $stop;
        up <= '{default:'1};
        down <= '{4{4'hf}};
      end
      3: begin
        if (up !== 16'hffff || down !== 16'hffff) $stop;
        $display("PACKED_CLOCK_OK");
        $finish;
      end
      default: $stop;
    endcase
  end
endmodule
