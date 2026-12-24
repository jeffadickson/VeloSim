// A method's explicit receiver must win over the homonymous local.
typedef struct { int data[2][3]; } record_t;
class Grid;
    record_t row;
    function automatic int checksum();
        int row;
        row = 9;
        checksum = 0;
        foreach (this.row.data[i])
            foreach (this.row.data[i][j]) begin
                this.row.data[i][j] = 10*i+j+row;
            end
        for (int i=0; i<2; ++i)
            for (int j=0; j<3; ++j)
                checksum += this.row.data[i][j];
    endfunction
endclass
module t;
    initial begin
        automatic Grid g=new;
        if (g.checksum()!=90) $fatal(1,"class matrix");
        $display("CLASS_MATRIX_OK");
        $finish;
    end
endmodule
