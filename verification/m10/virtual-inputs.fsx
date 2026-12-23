// Compare concrete argument tuples with an independent sequential store.
// Both formals may alias. Writes to the first are visible through the second.
#r "FsCheck.dll"
open FsCheck
open FsCheck.FSharp
open System.IO

let output = fsi.CommandLineArgs.[1]
if not (Directory.Exists(output)) then failwith "missing output directory"
let create name = new StreamWriter(new FileStream(Path.Combine(output, name), FileMode.CreateNew))
let index = Gen.choose(1, 4)
let calls = Gen.sampleWithSeed (Rnd 9501UL) 64 48 (Gen.zip index index)

let emit () =
    use sv = create "pairs.sv"
    use expected = create "pairs.expected"
    sv.WriteLine("""interface Data; int x; endinterface
package Moves;
  typedef virtual Data Handle;
  function automatic void move(input Handle dst, input int n, input Handle src);
    dst.x=n;
    dst.x=src.x+1;
  endfunction
endpackage
module t;
  import Moves::*;
  Data bank[4:1]();
  initial begin
    bank[1].x=1; bank[2].x=2; bank[3].x=3; bank[4].x=4;""")
    let values = [|0;1;2;3;4|]
    for i, (dst, src) in Array.indexed calls do
        let n = 10 + i
        sv.WriteLine($"    move(bank[{dst}],{n},bank[{src}]);")
        sv.WriteLine("""    $display("%0d %0d %0d %0d",bank[1].x,bank[2].x,bank[3].x,bank[4].x);""")
        values.[dst] <- n
        values.[dst] <- values.[src] + 1
        expected.WriteLine($"{values.[1]} {values.[2]} {values.[3]} {values.[4]}")
    sv.WriteLine("    $finish;\n  end\nendmodule")
emit ()
