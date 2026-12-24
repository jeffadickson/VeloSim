// Generate a deterministic oracle for scalar clock writes in separate ticks.
// A blocking edge sees the old data. An NBA edge samples the committed value.
// Each observation happens a tick later, before the next assignment.
#r "FsCheck.dll"
open FsCheck
open FsCheck.FSharp
open System.IO

let output = fsi.CommandLineArgs.[1]
if not (Directory.Exists(output)) then failwith "missing output directory"
let create name = new StreamWriter(new FileStream(Path.Combine(output, name), FileMode.CreateNew))
let bits = Gen.choose(0,1)
let events = Gen.sampleWithSeed (Rnd 9601UL) 100 64 (Gen.zip bits bits)
let emit () =
    use sv = create "sweep.sv"
    use expected = create "sweep.expected"
    sv.WriteLine("""module t;
  bit clk=0;
  int rising, falling, data=100, sample;
  always @(posedge clk) begin
    rising <= rising+1;
    sample <= data;
  end
  always @(negedge clk) falling <= falling+1;
  initial begin""")
    let mutable prev = 0
    let mutable up = 0
    let mutable down = 0
    let mutable sample = 0
    for i,(level,nba) in Array.indexed events do
        let op = if nba = 1 then "<=" else "="
        sv.WriteLine($"    #1; data <= {101+i}; clk {op} {level};")
        if level > prev then
            up <- up+1
            sample <- 100+i+nba
        elif level < prev then down <- down+1
        prev <- level
        sv.WriteLine("""    #1; $display("%0d %0d %0d",rising,falling,sample);""")
        expected.WriteLine($"{up} {down} {sample}")
    sv.WriteLine("    $finish;\n  end\nendmodule")
emit ()
