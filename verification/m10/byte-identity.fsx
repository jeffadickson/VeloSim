// Emit deterministic SystemVerilog and an independent signed-byte oracle.
// Each normalized key owns a counter even when spelled three ways.
open System
open System.IO
let output = fsi.CommandLineArgs.[1]
if not (Directory.Exists(output)) then failwith "missing output directory"
let rng = Random(7001)
let visits = Array.zeroCreate<int> 256
let sv = new StreamWriter(Path.Combine(output, "banks.sv"), false)
let expected = new StreamWriter(Path.Combine(output, "banks.expected"), false)
sv.WriteLine("""module t;
 class Bank #(byte N=0);
  static int count;
  static function int bump(); count++; return 1000*N+count; endfunction
 endclass
 initial begin""")
for i in 0 .. 511 do
    let raw = if i < 256 then i else rng.Next(-512,512)
    let key = ((raw % 256) + 256) % 256
    let signed = if key < 128 then key else key - 256
    visits.[key] <- visits.[key] + 1
    expected.WriteLine(1000*signed + visits.[key])
    sv.WriteLine("  $display(\"%0d\",Bank#(" + string raw + ")::bump());")
sv.WriteLine(" end\nendmodule")
sv.Dispose()
expected.Dispose()
