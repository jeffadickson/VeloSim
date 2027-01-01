// Integer arguments of real functions are converted (IEEE 1800-2023 20.8.2),
// and numeric formats fill, trim and align their field as in 21.2.1.
module t;
  localparam real Log = $log10(100), Power = $pow(2, 3), Long = $hypot(3, 4);
  localparam int Whole = $rtoi($log10(1000.0)), Rounded = int'(7.6);
  logic [int'($pow(2, 3))-1:0] sized;
  bit [8:0] nine = 9'd12;
  real level = 100.0;
  int hundred = 100, two = 2;
  int bad = 0;
  localparam real Magnitude = $abs(-3.75);
  localparam real Minimum = $min(-3, 5) / 2, Maximum = $max(-1, 4.25);
  int calls = 0;
  integer s = 1, k = 123, i, first, second;
  function automatic real sample_voltage();
    calls++;
    return -0.125;
  endfunction
  task check(string got, string want);
    if (got != want) begin $display("got '%s' want '%s'", got, want); bad++; end
  endtask
  initial begin
    // Icarus extension. The result remains real even for integral arguments.
    check($sformatf("%g %g %g", Magnitude, $abs(-two - 1) / 2, $abs(sample_voltage())), "3.75 1.5 0.125");
    if (calls != 1 || $realtobits($abs(-0.0)) != 0) bad++;
    check($sformatf("%g %g %g %g", Minimum, Maximum, $min(-two-1, hundred)/2, $max(sample_voltage(), -two)), "-1.5 4.25 -1.5 -0.125");
    if ($sizeof(sample_voltage()) != 64 || !$is_signed(sample_voltage()) || calls != 2) bad++;
    if (!$is_signed(two) || $is_signed(nine) || $is_signed(two[31:0]) || $sizeof(nine) != 9) bad++;
    if ($simparam("unknown", -0.25) != -0.25 || $simtime != 0 || $abstime != 0.0) bad++;
    check($sformatf("%g %g %g %0d %0d %0d", Log, Power, Long, Whole, Rounded, $bits(sized)), "2 8 5 3 8 8");
    check($sformatf("%g %g %g", $log10(hundred), $pow(two, 3), $sqrt(hundred)), "2 8 10");
    check($sformatf("%6b|%2h|%12b", nine, nine, nine), "001100|0c|000000001100");
    check($sformatf("%-5d|%5d|%0d", nine, nine, level), "12   |   12|100");
    check($sformatf("%d", level), "                 100");
    check($sformatf("%b %h %0d", 4'b1x0z, 8'hx5, 4'bx), "1x0z x5 x");
    check($sformatf("%0s %0s", $simparam$str("module"), $simparam$str("custom","example-long")), "t example-long");
    if ($bits($simparam$str("analysis_name")) != 1024) bad++;
    // Independent Icarus 12 vectors across the MT twist boundary and a reseed.
    for (i = 0; i < 627; i++) begin
      first = $mti_random(s);
      second = $mti_random(k);
      if (i == 0 && {first, second} != 64'he2450886_94ea4bd8) bad++;
      if (i == 624) begin
        if ({first, second} != 64'h440f69ed_a559890f) bad++;
        s = 1;
      end
    end
    if ({first, second} != 64'hf94c56fa_222a02bb) bad++;
    if (bad == 0) $display("MATHFORMATS_OK");
    $finish;
  end
endmodule
