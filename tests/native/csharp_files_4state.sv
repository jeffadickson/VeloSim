// Files, scanning, $strobe and $monitor in a four-state model.
module csharp_files_4state(input clk);
  reg [7:0] m [0:9]; reg [9:0] w [4:0]; reg [70:0] big [0:1]; reg [7:0] a; reg [15:0] b; reg [31:0] txt; integer f, i, n; real r; reg [70:0] g; reg [3:0] nib;
  string s;
  initial begin
    f = $fopenw("files_byte.dat"); n = $fputc(321, f); $fclose(f);
    if (n !== 0) $fatal(1, "write failed");
    f = $fopena("files_byte.dat"); n = $fputc(255, f); $fclose(f);
    if (n !== 0 || $fputc(65, 1) !== 32'hffffffff) $fatal(1, "put status");
    f = $fopenr("files_byte.dat");
    n = $fgetc(f); if (n !== 65) $fatal(1, "low byte");
    n = $fgetc(f); if (n !== 255) $fatal(1, "append");
    $fclose(f);
    if ($sizeof(g) != 71 || !$is_signed(i) || $is_signed(g)) $fatal(1, "type query");
    f = $fopen("files_m1.hex", "w"); $fdisplay(f, "// c\n0 1x zz\n@5 a_b ?1 /* x */ xz\nff"); $fclose(f);
    f = $fopen("files_m1.bin", "w"); $fdisplay(f, "01xz\n1\n@4 zzzzzzzzzz 1x_0z"); $fclose(f);
    $readmemh("files_m1.hex", m); for (i = 0; i < 10; i = i + 1) $write("%b ", m[i]); $display;
    $readmemb("files_m1.bin", w, 0, 4); for (i = 0; i < 5; i = i + 1) $write("%b ", w[i]); $display;
    w[1] = 10'bzzxxzz1010; $writememh("files_o1.hex", w); $writememb("files_o1.bin", w);
    f = $fopen("files_o1.hex", "r"); while (!$feof(f)) begin n = $fgets(s, f); if (n > 0) $write("%0d:%s", n, s); end $fclose(f);
    n = $sscanf("1x 3z0 -12 x abc 2.5 hello", "%b %h %d %d %h %f %s", a, b, i, nib, g, r, txt);
    $display("%0d %b %b %0d %b %h %f %s", n, a, b, i, nib, g, r, txt);
    n = $sscanf("zz 1?", "%h %o", g, b); $display("%0d %h %b", n, g, b);
    $sformat(s, "%b-%0d", a, i); $display("%s", s); $swrite(txt, "ab%c", 8'h63); $display("%s|%h", txt, txt);
    f = $fopen("files_o2.txt", "w"); $fdisplay(f, "%b %h", a, b); $fwrite(f, "%s", "xyz"); $fclose(f);
    f = $fopen("files_o2.txt", "r"); n = $fgetc(f); $display("%c %0d", n[7:0], $ftell(f)); n = $ungetc(65, f); n = $fscanf(f, "%s %h", s, b); $display("%0d %s %b", n, s, b);
    n = $fseek(f, 1, 0); n = $fread(b, f); $display("%0d %h", n, b); n = $rewind(f); n = $fread(m, f, 2, 3); $display("%0d %h %h %h %h", n, m[2], m[3], m[4], m[5]); $fclose(f);
    $displayb(a, 4'd3); $displayh(b,, 5); $writeo(8'd9); $display;
    n = $fopen("/nonexistent/file", "r"); $display("%0d", n);
    $strobe("strobe %b", a); a = 8'bzzzz1111;
    
  end
  monitored d(clk);
endmodule

module monitored(input clk);
  reg [3:0] n = 0; reg [3:0] v; wire [3:0] y = v ^ n;
  initial $monitor("mon n=%0d v=%b y=%b", n, v, y);
  always @(posedge clk) begin
    n <= n + 1;
    if (n[1]) v <= {n[0], 1'bx, 2'b1z}; else v <= n[3:2];
    $strobe("strobe %0d %b", n, v); $display("disp %0d %b", n, v);
    if (n == 6) $monitoroff; if (n == 9) $monitoron;
    if (n == 12) $finish;
  end
endmodule
