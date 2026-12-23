// Preserve the declared enum through typed map reads, casts and choices.
module t;
    typedef enum logic [1:0] { Idle=0, Ready=2 } status_t;
    typedef enum logic [1:0] { Off=0, On=2 } switch_t;
    status_t status[int];
    switch_t power[int];
    bit choose;
    logic [127:0] tick;
    int i;
    initial begin
        i=-1;
        status[i]=Ready;
        power[i]=On;
        choose=1;
        if ($sformatf("%s", choose ? Ready : Idle)!="Ready") $fatal(1,"constant");
        if ($sformatf("%s",status[i])!="Ready") $fatal(1,"map");
        if ($sformatf("%p",power[i])!="On") $fatal(1,"nominal");
        if ($sformatf("%s",choose ? status[i] : Idle)!="Ready") $fatal(1,"choice");
        choose=0;
        if ($sformatf("%s",choose ? Ready : status_t'(3))!="3") $fatal(1,"invalid");
        if ($sformatf("%0p",choose ? Ready : status_t'(3))!="'h3") $fatal(1,"hex fallback");
        if ($sformatf("%0p",status[i])!="Ready") $fatal(1,"named pattern");
        if ($sformatf("%p",choose ? Ready : (i<0 ? Idle : Ready))!="Idle") $fatal(1,"nested");
        if ($sformatf("%0d",choose ? Idle : Ready)!="2") $fatal(1,"numeric");
        tick=128'h100000001;
        if ($sformatf("%0t:%0d",tick,7)!="4294967297:7") $fatal(1,"argument order");
        tick[7:0]="A";
        if ($sformatf("%c",tick)!="A") $fatal(1,"wide char");
        $display("ENUM_MAP_FMT_OK");
        $finish;
    end
endmodule
