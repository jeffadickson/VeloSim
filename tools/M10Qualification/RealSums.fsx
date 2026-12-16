// VSIM-M10-QUAL-240. Independent numeric reference for the seven final
// binary64 sums in Verilator v5.050 t_math_real_random. No simulator input,
// UHDM, generated expressions or expected results are used by this model.
// Run dotnet fsi --exec RealSums.fsx and compare the hex lines in order.
open System
open System.Globalization
open System.Numerics

let mask width = (1I <<< width) - 1I

// Use exact decimal text as a bridge. This lets the runtime round directly
// to nearest binary64 even above UInt64.MaxValue.
let toDouble (n: BigInteger) =
    Double.Parse(n.ToString(CultureInfo.InvariantCulture), CultureInfo.InvariantCulture)

// The observed bus is four independently overridden lanes. The set operation
// takes priority over clear when both controls for a lane are high.
let bus (state: uint64) =
    let bit n = state &&& (1UL <<< n) <> 0UL
    match state &&& 7UL with
    | 0UL -> 0I
    | 1UL -> mask 128
    | 2UL -> 1I
    | 3UL -> mask 128 - 1I
    | _ ->
        [0..3] |> List.sumBy (fun lane ->
            let value =
                if bit (lane+7) then mask 32
                elif bit (lane+3) then 0I
                else (bigint state >>> (32 * (lane % 2))) &&& mask 32
            value <<< (32 * lane))

// The first rising edge loads the feedback register. Falling edges with
// counter 10 through 99 each contribute one unsigned and one signed term.
let sequence =
    let mutable feedback = 0x5aef0c8dd70a4497UL
    [for cycle in 1..99 do
        if cycle >= 10 then yield bus feedback
        let tap = feedback ^^^ (feedback >>> 2) ^^^ (feedback >>> 63)
        feedback <- (feedback <<< 1) ||| (tap &&& 1UL)]

for width in [48; 31; 32; 63; 64; 96; 128] do
    let addPair acc sample =
        let u = sample &&& mask width
        let s = if u >= (1I <<< (width - 1)) then u - (1I <<< width) else u
        (acc + toDouble u) + toDouble s
    let total = List.fold addPair 0.0 sequence
    printfn "%016x" (BitConverter.DoubleToUInt64Bits total)
