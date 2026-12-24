// Generate pairs with reversed bounds. Each pair has equal cardinality
// regardless of index origin or direction, with no object construction.
#r "FsCheck.dll"
open FsCheck
open FsCheck.FSharp
open System.IO

let output = fsi.CommandLineArgs.[1]
if not (Directory.Exists(output)) then failwith "missing output directory"
let create name = new StreamWriter(new FileStream(Path.Combine(output, name), FileMode.CreateNew))
let samples = Gen.zip (Gen.choose(0, 63)) (Gen.choose(1, 128))
let ranges =
    Array.append [|0,1; 7,32; 5,64; 3,65|] (Gen.sampleWithSeed (Rnd 9401UL) 128 28 samples)

let emit () =
    use sv = create "ranges.sv"
    use expected = create "ranges.expected"
    sv.WriteLine("class Fields;")
    for i, (low, width) in Array.indexed ranges do
        let high = low + width - 1
        sv.WriteLine($"  bit [{low}:{high}] a{i}; logic [{high}:{low}] b{i};")
        expected.WriteLine($"{width} {width}")
    sv.WriteLine("endclass\nmodule S #(parameter W); endmodule\nmodule t; Fields f;")
    for i in 0 .. ranges.Length-1 do
        sv.WriteLine($"  S #(.W($bits(f.a{i}))) x{i}(); S #(.W($bits(f.b{i}))) y{i}();")
    sv.WriteLine("  initial begin")
    for i in 0 .. ranges.Length-1 do
        sv.WriteLine("    $display(\"%0d %0d\",x" + string i + ".W,y" + string i + ".W);")
    sv.WriteLine("    $finish;\n  end\nendmodule")
emit ()
