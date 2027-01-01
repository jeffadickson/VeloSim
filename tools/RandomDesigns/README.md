# Random designs

One C# program, in `generator/`, writes random SystemVerilog designs, runs each one on two simulators or on two of VeloSim's own
models, reports every difference and shrinks it. The designs are legal, free of races and never read an unset value, so a difference
is a fault in one of the two. [Hunter](../Hunter/README.md) uses it to test all the time.

```sh
export VFE=.../vfe-cs READER=.../velosim_csharp_uhdm VERILATOR=.../bin/verilator
dotnet build -c Release tools/RandomDesigns/generator
G="dotnet tools/RandomDesigns/generator/bin/Release/net11.0/generator.dll"
$G 17 --size 0.3 > t.sv                                      # one design
$G nightly --minutes 6 --out nightly                         # new seeds each day, sorted by whose fault it is
$G compare 1 500 --out found                                 # against Verilator 5.050
$G compare 1 500 --against trace,save,check,share,O3         # VeloSim's options against each other
$G compare 1 500 --against four                              # four-state against two-state models
$G compare 1 100 --with only,drives,waits                    # only these kinds of code: `Styles` in Expressions.cs lists them
$G shrink found/s17.sv                                       # a shorter design with the same difference, in found/s17.min.sv
```

Without arguments it lists all commands and partners. The same seed and options always give the same design (`--plain`: one that
Icarus 12 can probably read). `compare` exits with 1 if a design differs. `nightly` prints each finding with its seed as VELOSIM
(certain), VERILATOR (certain) or CHECK, counts refused designs by who refused them, writes `summary.txt` and, with the reasons, `refused.txt`, and exits with 1 for VELOSIM or CHECK and with 2
if nothing ran. To repeat one: `--first SEED --count 1`. `shrink` goes on from its last result.

| File | Use |
|---|---|
| `Design.cs`, `Modules.cs`, `Pieces.cs`, `Processes.cs`, `Expressions.cs`, `Types.cs` | The generator, from the whole design down to its types |
| `Objects.cs` | Classes, queues, maps and interfaces |
| `Rows.cs` | Arrays whose elements are arrays (`--with rows`) |
| `Scratch.cs` | Local arrays, queues, maps and texts in blocks, loops, functions and tasks (`--with scratch`) |
| `Constraints.cs` | Classes with random variables and constraints that check their own draws (`--with constraints`) |
| `Nets.cs` | Nets with several drivers, pulls and strengths that check their own value (`--with nets`), gates and primitives with tables (`--with gates`) |
| `Patterns.cs` | Assignment patterns for structures, arrays, queues and maps in assignments, arguments, results, defaults, casts and ports (`--with patterns`) |
| `Texts.cs` | Texts: values in all formats, read back with `$sscanf`, methods and operators of strings, queues and maps of texts (`--with texts`) |
| `Reals.cs` | `real` and `shortreal` in queues, arrays, maps, structures and objects, and the methods that order, add and search them (`--with reals`) |
| `Tables.cs` | Constant arrays of numbers, texts, reals and enumerations: read by an index, as a whole, in generate blocks and as module parameters (`--with tables`) |
| `Streams.cs` | Streaming operators that pack and take apart vectors, arrays, queues, structures and texts, and check their own result (`--with streams`) |
| `Events.cs` | Named events, edges of parts of a variable, assignments with a wait inside, stopped blocks and processes (`--with events`) |
| `Timed.cs` | Tasks that wait, clocking blocks, indexes far outside, generate conditions |
| `Gpu.cs`, `GpuRuns.cs` | The same without a testbench, for a thousand copies on a GPU, see below |
| `Hardware.cs`, `Processor.cs`, `Storage.cs`, `Traffic.cs`, `Codes.cs`, `Numbers.cs`, `Chip.cs` | Working hardware of random sizes that checks its own answers (`--with hardware`), see below |
| `Choices.cs` | All random choices |
| `Simulators.cs` | Builds and runs the models. Its first lines list the environment variables |
| `Arcilator.cs` | Arcilator, the simulator of CIRCT, as one more opinion, see below |
| `Runs.cs` | `compare` and `nightly` |
| `Reached.cs` | `reached`: which lines of VeloSim's generator designs reach |
| `Shrinker.cs` | `shrink` |
| `Variation.cs`, `OwnDesigns.cs`, `Blame.cs` | `vary`, `own` and `blame`, for Hunter |
| `c_functions.cpp` | The C functions that designs import |

It needs Linux, clang 19, the .NET 11 SDK and, except with `--against`, Verilator 5.050. The shrinker always needs Verilator, to leave
out designs with missing drivers. With four processors, 500 designs of the default size take about 5 minutes against Verilator.

## How races are kept out

- Each signal carries the set of clock edges after which it can change: P (rising), N (falling), D (divided clock).
  A register on the divided clock reads only N and D. A latch with its own enable takes enable and data from different edges.
- Combinational logic is a graph without loops between bits, although whole signals and blocks may look like loops.
- `always @(a) b = x` is only made of plain registers that change together.
- A second clock (Q) never changes at the time of another edge, of the reset or of a print.
- A process that waits acts at a clock edge like a register, or 4 time units after one, when nothing else happens (T).
- How often an assertion fails is counted, because the order of printed messages is free.
- A reset that is active from the start loads the start values, because simulators may count its edge at time 0 or not.
- Indexes stay inside their range, divisors are never zero, every variable has a start value.

The random numbers are those of Python's `random.Random(seed)`, because the generator was a Python program first and seeds keep their designs.

## Working hardware

`--with hardware` makes a working part of a known kind instead of random logic. Its sizes are parameters, and the testbench has the same ones.
The right answers are in the testbench. The generator calculates them in another way than the design does, so a design prints `RULE` when an answer is
wrong, also when all simulators agree. Otherwise it ends with `PASS` and the number of checks. Icarus can read nearly all of them.

| Kind | What it is, and what it is checked with |
| --- | --- |
| `fsm` | State machines of 2 to 64 states, in three styles and four codings, up to four in a row. The table of the machine |
| `long` | The same with 65 to 4096 states, for up to 64000 clocks. A sum over all outputs, every 64 clocks |
| `uart` | A serial port with a queue: bits, parity, stop bits, speed. Each bit on the line, and the words that arrive |
| `cpu` | Processors: word size, registers, size of opcodes and constants, RAM, width and delay of the memory bus, one instruction at a time, a pipeline, or both side by side. The program and the instruction codes are random. The place and the result of each instruction, and all registers and the memory at the end |
| `fft` | Fourier transforms of 4 to 256 numbers, with one butterfly or all of them. The same steps in whole numbers, which are compared with the real transform |
| `fifo` | Queues with one clock or two of any speeds. Everything comes out once and in order |
| `cache` | Caches: sets, ways, length of a line, when they write back, which line they give up. A plain memory, and the number of hits |
| `arbiter` | Arbiters for up to 40 ports: the lowest first, in turns, the one that waited longest, or by weight. A model that gives each grant |
| `crossbar`, `network` | A crossbar, and a grid of switches. Every packet arrives once, at the right port, and in order. `LINKS=1` reads the wires of the neighbours by their names |
| `repair` | A Hamming code. Bits are turned over on the way: one is repaired, two are noticed |
| `cipher` | The cipher Speck, with the making of its keys. Each block goes there and back |
| `packer` | Packs runs of equal words and unpacks them behind a queue. Both sides may have to wait |
| `checksum` | A CRC of any width with a random polynomial, for one or more bits in each clock |
| `multiplier`, `divider` | Four ways to multiply, and a divider for one to four bits in each clock, with and without signs. Whole numbers without a limit |
| `float` | An adder and a multiplier for floating point numbers of any size, with everything that IEEE 754 asks for. Whole numbers without a limit |
| `chip` | One to four processors with caches that share a memory through an arbiter, queues to a part with another clock, and a timer |

```sh
$G 7 --with hardware > t.sv                       # any kind
$G 7 --with hardware:cpu:XLEN=8,BUILD=1 > t.sv    # an 8-bit processor with a pipeline. The other sizes are those of the seed
$G compare 1 40 --with hardware:cache --against verilator,icarus
```

The first line of a design has its kind and sizes. `shrink` makes it again with smaller sizes as long as the fault stays. A cast like
`10'(a + b)` of two 8-bit numbers calculates the sum in 10 bits in all three simulators, so a design that needs 8 bits stores the sum first.

## Hardware on a GPU

`gpu` tests hardware that checks itself on a GPU: about a thousand copies of one design at the same time, each with random programs of its own. So far there is
`hardware:cpu`: the simple processor beside the one with a pipeline, which must agree on the place and result of each instruction. A copy takes a new program after
64 instructions.

```sh
export VFE=.../vfe-cs READER=.../velosim_csharp_uhdm GPU=.../velosim-gpu-model        # see native/gpu/README.md. In WSL a Windows program works too
$G gpu 1 50 --with hardware:cpu --minutes 10 --backend vulkan --out random-gpu
$G 7 --with hardware:cpu --gpu > gpu.sv           # only the design. The usual design of seed 7 stays what it is without --gpu
```

- It never asks anything, and ends with 0 when all designs were right, 1 after at least one failure, 2 when something couldn't run (a tool is missing, a build failed, no GPU) or the
  time was up. The last line is `GPU_RESULT PASS|FAIL|INCOMPLETE` with counts.
- Up to five failing copies of a design are repeated on the processor, and six good ones to see that the GPU calculates right. Each failure has a line: the seed, the
  kind, `fails on both` (VeloSim or the design) or `fails only on the GPU` (native/gpu or the driver), the first wrong cycle, and what both gave.
- 1024 copies for 300000 cycles each, because more copies are slower on a small GPU: `--instances` and `--cycles` change that. On an Intel UHD Graphics 630 these designs run
  17 to 29 million cycles a second with 1024 copies, 7 to 21 with 2048, and without registers 3 to 4 with 16384, which is no more than one thread of the processor. Twelve busy
  threads together do about 37 (estimated from one thread).
- A copy that never checked anything is a failure too.
- `--out` gets a folder for each failure, named after the seed: the design, the generated C++, the commands, the VeloSim commit and both results.
- `--mistake` leaves out one path of the pipeline, to see that it is found: about 110 of 128 copies do within 1000 cycles.

Another kind needs a method like `CpuOnGpu` in `Gpu.cs`, a name in `GpuKinds`, and no delays, waits or `real`.

## Arcilator as one more opinion

Arcilator is the simulator of [CIRCT](https://github.com/llvm/circt). It shares no code with VeloSim, Verilator or Icarus: it has its own reader and its own order of
all logic, and makes machine code through LLVM. It is optional, and nothing uses it unless `--against` names it.

```sh
export CIRCT=.../bin                                         # the folder with circt-verilog, circt-opt, arcilator and llc
$G compare 1 100 --with hardware --against verilator,arcilator
$G arcilator FOLDER                                          # one design, FOLDER/t.sv, with the first difference and the modules left out
```

**Installing it.** Take a release of CIRCT, here firtool-1.166.1. There is nothing to build.

| Machine | File |
|---|---|
| Linux x86-64 | `circt-full-shared-linux-x64.tar.gz` (146 MB, needs `apt install libz3-4`) or `circt-full-static-linux-x64.tar.gz` (1.1 GB, needs nothing) |
| Windows x86-64 | `circt-full-static-windows-x64.zip` (1.1 GB). Not tried. In WSL take the one for Linux |
| Mac with Apple silicon | `circt-full-static-macos-arm64.tar.gz` (1.0 GB). Not tried |
| Linux on ARM | none |

The Python package `circt` doesn't contain these programs.

**How it is compared.** Arcilator runs each process once per step at a fixed place in one order, so it can't run a testbench that reads outputs and drives inputs. VeloSim
runs the whole design and records its waveforms. Then each module that the testbench contains runs by itself in Arcilator, with the recorded inputs, and its outputs are compared
at the end of each time step, from the first rising edge of every clock on. So a wrong value of VeloSim inside a module shows, and one in the testbench doesn't. The files stay in
`FOLDER/arcilator`: `units.txt` lists the modules, `MODULE.again.mlir` is what Arcilator got.

The tool writes some things in other words for CIRCT 1.166.1, always without changing what they mean: assignments to `{a, b}`, registers with an asynchronous
reset, initial blocks that fill memories, loops in clocked processes. A design ends as `same`, `same, without some modules`, `DIFFERENT` or `Arcilator can't run it`.

**What it can't check.** Testbenches, classes and everything with delays, and modules with

- a latch, or a variable or net with several drivers. Here Arcilator 1.166.1 is wrong: a register that reads a latch takes the value from after the clock edge. A `case` without
  all values makes a latch for CIRCT too. This turned a correct SHA-256 into a wrong one.
- an array with declared contents that a clocked process writes, as in `logic [7:0] m [0:3] = '{1, 2, 3, 4}`. CIRCT 1.166.1 drops the contents without a word.
- logic that looks like a loop because parts of one vector depend on each other, and loops of more than 1,024 rounds.

**How good it is** (2026-12-28, version 1.166.1, four processors in the cloud):

- 120 hardware designs, seeds 2001 to 2120: Arcilator agreed on 115 and couldn't take 5 (four arbiters with a latch, one design too large for its reader in 2 minutes). No
  difference. Verilator agreed on all 120 and Icarus on 116. The batch took 8 minutes with all three. Seeds 1001 to 1120 with Arcilator alone: 118 agreed, 4 minutes.
- 60 ordinary random designs, seeds 3001 to 3060: it took none, because of classes, queues, interfaces and waits. So use it with `--with hardware`.
- A planted fault (`>` instead of `>=` in a divider) was found in 2 of 3 designs.
- Speed: fastest of five runs in ns per clock cycle, one thread, `-O3 -march=native`, and the same results. "Direct" is without a testbench, called from C++, as Arcilator always is here.

| Design | VeloSim | Verilator | Verilator, direct | Arcilator, direct |
|---|---|---|---|---|
| FIR-direct | 49 | 248 | 171 | 63 |
| FIR-bank | 132 | 209 | 145 | 369 |
| RV32I | 45 | 160 | 66 | 33 |
| AES | 120 | 259 | 141 | 290 |
| ChaCha20 | 67 | 155 | 88 | 161 |

  Runs varied by up to 2 times on this machine. Building RV32I took VeloSim 7 s, Verilator 7 s and Arcilator about 1 s. Of the nine benchmark designs tried, three don't run
  correctly or at all (SHA-256, FFT-parallel, NoC-8x8) and FFT-stream gave no answer in 100 s.

## Which parts of VeloSim they reach

`reached` counts the lines of VeloSim's generator that designs run. It needs a generator that counts, about 45 seconds to build:

```sh
cmake -G Ninja -S . -B build-count -DCMAKE_BUILD_TYPE=None -DCMAKE_CXX_COMPILER=clang++-19 -DVELOSIM_BUILD_COMPILER=ON \
  -DVFE_ENABLE_NATIVE_SIMD=OFF -DVELOSIM_VFE_CPP_DIR=../velosim-frontend/cpp \
  -DCMAKE_CXX_FLAGS="-march=x86-64-v3 -O0 -fprofile-instr-generate -fcoverage-mapping"
ninja -C build-count velosim_csharp_uhdm
export READER=build-count/bin/velosim_csharp_uhdm
$G reached 1 300 --out reached                          # the functions with most lines that nothing reached, and the share
$G reached tests/native --out reached-tests             # the same for the probes
$G reached 301 310 --out reached --beside reached-tests # adds ten designs, and lists only what the probes reach and they don't
$G reached 311 330 --out reached --each                 # how many new lines each design adds
```

`lines.txt` in the folder has each line and whether it was reached (1 or 0). Lines that only refuse a design don't count. No model is
built or run. Rebuild the generator after a change to its source, and start with an empty folder then.

## Reading the results

- Verilator 5.050 refuses about 5% of the designs, and about 1% differ because of its own faults. Known ones: a narrow
  cast of a wide right shift, double shifts that are merged, and a signed right shift by at least the width. Check the standard for each difference.
- Designs with constraints print a line with RULE when a draw breaks one. Verilator 5.050 does that in about a third of them (fields
  over 64 bits, arrays, `solve before`, cyclic variables), which counts as its fault. VeloSim must never do it. Verilator
  needs a constraint solver such as z3 on the PATH for them. Without one every constraint looks broken, so the comparison names the missing solver instead.
- Nets print RULE too, when their value isn't what their drivers and strengths give. Verilator 5.050 refuses a third of these designs,
  and in a tenth its value is wrong, for example when a weak driver meets the pull of a `tri1` net.
- Streams print RULE as well. Verilator 5.050 refuses a quarter of these designs or writes C++ that doesn't compile, and puts bits in the
  wrong places of queue elements over 64 bits. `{<<4{a, b}} = v` with a `v` that has more bits than `a` and `b`: the standard (11.4.14.3) takes
  the bits on the left first and then turns them. Verilator turns all of `v` first if `a` and `b` are packed, its test t_stream.v asks for
  that, and VeloSim does the same. The designs don't check this case themselves.
- Faults of Icarus 12. `Icarus` in `Simulators.cs` gives it each design in other words that go around the first five:
  - `$countones`, `$onehot`, `$onehot0` and `$isunknown` read a wrong value if their argument is calculated, as in `$onehot0(!a)`.
  - `$clog2` of a negative constant, as in `$clog2(4'shf)`, takes the constant as 32 bits wide.
  - A slice of a signed variable as an index, as in `a[i[0:0]]`, counts as signed. A slice is always unsigned (IEEE 1800-2023 11.8.1).
  - What goes to a port is calculated with its own width and not with the width of the port, as in `.p(a - 1)`.
  - The result of a signed function of a package keeps its sign next to unsigned values, or turns into x.
  - A function call in a continuous assignment is calculated again only if its arguments change, also if the rest of the assignment changes.
  - `(a % CONSTANT) | b` in a continuous assignment was 0 instead of `a` in one design (seed 1000009903 of the generator at 9a1ab3c4..f47e092f).
- Verilator 5.050 never triggers `->> event`, misses events that a task waits for through an argument, hangs in `process.await()` in a loop
  of forks, ignores the delay of `text = #4 value`, mixes up bits of `{a, b} = #4 value`, takes `item.index` as 0 in reductions of fixed
  arrays, stores outside a vector when a calculated index is negative, and refuses names for events, `= repeat (n) @(edge)` and
  `process.suspend()`. The generator writes these only with `--known-faults`.
- Verilator 5.050 stops with an internal error on maps of fixed arrays over 64 bits and on map patterns whose values are fixed arrays,
  joins `{queue, '{...}}` without the type of the pattern (only with `--known-faults`), reads `a = '{a[0], a[1]}` after the first
  element has changed, gives a plain `default: 1` in an array of packed structures to the whole structure instead of each member, prints
  descending arrays with %p from the lowest index, stores wrong bits for `[5 -: 10]`, and gets `5'(rows >>> 3)` and `-(r >>> 1)` in
  a wide packed structure wrong. A read of `i.x` right after `v.x = ...` through a virtual interface may give the old value.
- Verilator 5.050 stops with an internal error where a row or slice of a fixed array becomes a queue or dynamic array, or a slice of a row stands in
  %p, `inside` or a concatenation. It refuses slices of rows at a calculated position and array patterns as class parameters, and its solver
  fails on some sets that are arrays.
- More known faults of Verilator 5.050: actions of assertions run before other processes read what they write at the same edge
  (the designs copy their counters at the other edge), `cover property` never runs its action, `get` of a mailbox misses
  logic that reads the variable, arguments of `push_back` are calculated with too few bits, and `'{default: ...}` is refused
  for some arrays of enumerations.
- A `force` on a signal of one instance sometimes reaches another instance of the module in Verilator 5.050. The generator forces
  only signals of the module that has one instance.
- An element of an unpacked array pattern, `'{signed >>> n, ...}`, is shifted as unsigned by Verilator 5.050 if the elements of the
  array are unsigned, and `'{signed / n, ...}` is divided as unsigned. The same goes for
  fields of unpacked structures. `%d` of `$sscanf` stops at the largest 64-bit number there, and VeloSim wraps around. A forced signal that is the index of a nonblocking store still has its old value there.
- A clocked process that reads a variable through a virtual interface in an object, and calls methods of that object, may read the new
  value of a nonblocking store of the same edge in Verilator 5.050, also with -O0. The generator reads them at the other edge,
  unless it gets `--known-faults`.
- Initial blocks may write one signal together, but at time 0 each writes other parts of it.
- Some registers have no start value. Both simulators start them with 0 here, so they are not a difference in two-state models.
- An inverted clock behind a gated or another inverted clock may count an edge at time 0. The standard leaves that open, and
  the generator avoids it.
- Verilator takes a packed array of a signed named type for signed, although the array as a whole is unsigned (IEEE 1800-2023
  7.4.1). `{p.a, p.b} = {p.b, p.a}` on interface variables gives both the same value there. The generator leaves both out, unless
  the generator gets `--known-faults`.
- Verilator 5.050 stores to another bit or element when an index is outside (`--with far` writes such designs), orders negative
  keys of maps as if they were unsigned, reads elements that a slice of an empty queue doesn't have, loses drives of a clocking
  output that has a skew or a delay like `##2` while an earlier one is on its way, sorts queues of signed numbers and finds their `min` and `max` as if they were
  unsigned, refuses casts like `e_t'(8'(8'h80 + e))` in some functions, and
  refuses two instances of a module with an `interface` port.
- Verilator 5.050 stores calculated elements of a pattern for a queue or a dynamic array with too many bits (`bit [2:0] q[$] = '{a}`),
  gives them the sign of the array's elements, and prints `1'(a)` with all bits of a signed `a`.
- Four-state models refuse many designs with arrays or records. That is a clear error and not a difference.
- Legal differences at time 0 between two-state and four-state models, which `generator --four` avoids: a falling clock edge from x to 0,
  and `always @(a)` or `always @*` blocks, which don't run until something changes.
- Faults of Verilator 5.050 with arrays of arrays, which the generator avoids except with `--known-faults`: it keeps too many bits
  of what is calculated in a pattern for a row, walks a fixed array of queues as if its first index were 0, pops once per element
  when a row with a fixed size goes to a variable, takes a negative index for a very large one, and stops with an internal error
  when both sides of an assignment ask for the size of the queue or a fixed row has elements over 64 bits. `next()` and `prev()` of
  an associative array find nothing when the key isn't in it.
- An assertion `a ##1 b |-> (c || d)` never fails in Verilator 5.050, nor does one that ends in `inside` with several items, which
  it turns into `||`. The generator adds `!= 0` there, except with `--known-faults`.
- A clocked block that reads an interface only through a virtual interface can see what another block stores there at the same edge in
  Verilator 5.050. The generator reads it at the other edge, except with `--known-faults`.
- A method of a class inside a module reads the signals of the first instance in Verilator 5.050, whichever instance made the object.
  The generator writes such classes only in the module that has one instance.
- A default of a constructor argument that reads an earlier argument stops Verilator 5.050 with an internal error.
  The generator writes one in ten of them, because VeloSim got these wrong too, and all with `--known-faults`. It also loses the values
  of more than 64 bits that a call of `super.new` needs, so most constructor arguments are narrower.
- Verilator 5.050 prints `%p` of a row of texts or reals, or of an array of texts that a function returns, as its first element.
- Formats and texts in Verilator 5.050, which the generator avoids except with `--known-faults`: a field such as `%-8s` also turns the
  later fields of its format to the left; a signed cast such as `8'(an_int)` prints more digits than it has in `%h`, `%b` and `%o`,
  and `$signed` of a cast can print bits above it in `%d`;
  `$sscanf` returns -1 instead of the number of values read when the text ends; `atoreal` stops at an underscore; `itoa` of an
  unsigned value over 31 bits isn't negative, although its argument is an `integer`.
- Verilator 5.050 adds up the elements of a dynamic array or map of reals, and of any array of `shortreal`, as whole numbers, visits
  negative keys of a map after the others, and prints `%p` of a fixed array of reals as its first element. `min` and `max` with a clause
  compare the values as whole numbers there.
- `s[i]` and `s.getc(i)` are a `byte`, which is signed: characters above 127 are negative in VeloSim (6.16) and positive in Verilator 5.050.
- A method of a class inside a module sometimes sees the new value of a signal at the clock edge that stores it in Verilator 5.050.
  Print the signal before the edge: the method has to use that value.
- Verilator 5.050 stops with an internal error on `localparam string S = $sformatf("%p", call_or_label)`, on `%p` of what `find()` or `max()`
  returns, and prints only the first element of `%p` of constant arrays of texts or reals. It can't assign a fixed array to a queue as one item of a
  list (`q = {q, array}`), nor use `inside` with an array of wide elements. `%h` of `{>>{array}}` prints nothing.
  `%p` of `q.pop_front()` can pop twice. `process::suspend()` is not supported.
- `$size` and `$right` of a queue inside a structure, and of a map in an object, give 0 in Verilator 5.050.
- Verilator 5.050 fails at many streams into or from a row of an array (C++ that doesn't compile, or wrong bits), and walks the array that
  a function of `real` elements returns in the wrong order. The generator writes few such rows, except with `--known-faults`.

## Name collisions

```sh
generator 66 --with names
generator compare 60 62 --with names --against four
generator compare 65 68 --with names --against trace,save,nofold
```

Each design permutes output declarations and writes seeded values to
ports with names like `a0`, `_ret`, `trace`, `_ctx`, `x$y`, `x_y` and
`vsEsc_782479`. A function uses the ports while its own argument and
return slot are live. The first comment gives the full expected line,
computed in C# before compiling the model. Missing, extra or different
values fail even if all builds agree. Varying a design regenerates the
values and expected line together. Hunter adds a separate VPI host.

## Table lookups

With the Release generator, VFE and READER set as above, these checks run without Verilator.

```sh
$G 42 --with lookups > t.sv
$G compare 41 44 --with lookups --against nofold --jobs 2 --out found
$G compare 41 44 --with mixed-records --against four --jobs 2 --out found
python3 tools/RandomDesigns/test_lookups.py
```

The C# generator chooses the cells in declaration order and writes their expected
values as literals in the testbench. Each seed exercises a packed record array,
a two-dimensional signed integer table and two-dimensional packed and unpacked
records. The ranges run in opposite directions and can start below zero.
Checks include signed field arithmetic, startup initialization, whole-record
`%p` output, an invalid inner index and indices with side effects.

The generator also makes a record with a string, a real number and logic.
It copies the enclosing record, changes the original, stores a mixed entry
at a variable row and column, and compares `%p` and `%0p` with C# literals.
`--with mixed-records` adds a class handle, checks it before and after allocation,
and prints both a record held by an object and the whole object. It passes
a seeded value through super.new and checks the inherited field and derived
sum through both handles. The record must identify the derived class even
though its child field has the base type. The generator also checks a
direct constructor default and a base constructor whose last argument
defaults to the sum of two earlier inputs. It supplies and omits the
middle input in separate calls and computes both answers in C#. One call
uses a counting function and another uses a postincrement. The generated
design checks that each changes the counter exactly once. Ordinary function
and method calls also chain defaults, including a default that reads the
receiver. C# computes the expected results and counter changes for these
calls, an explicit override and calls whose return values are discarded.
The same child object is called through two handle types. C# checks that
each uses its own declared default while both execute the child override.
It also checks an implicit virtual call and a direct parent call.

Task checks cover omitted and named output and inout destinations, chained
input defaults, ordinary and virtual methods and indexed copyback.
The generator computes expected values, counter changes and the unchanged
neighbor independently in C#. Seeds 51 through 54 in test_lookups.py
deliberately change each kind of result or count and verify the saved SV.

The same designs pass a variable twice by `ref`, then pass two distinct
variables. The second reference must see the first write during the task.
A function receives two references to one fixed array element, with a
postincrement in the first index and an input default that snapshots the
original value. C# checks the return, element, neighbor and index. Seeds 55
and 56 deliberately break each alias by substituting a different variable
or element with the same initial value.

Mixed-record designs also pass a fixed array and a reference to its first
element in the same call. The live array sees the scalar write while the
input array keeps its original value.

The mixed-record check passes the same named packed field twice. The
second argument must see the first write, and both adjacent bytes must
survive. Mutation 66 redirects the second argument to a separate variable
starting with the same value.

Mixed records also pass a field of a fixed array element twice. The
first index increments once. Mutation 71 removes the increment.

For associative arrays, dynamic arrays, nested rows and queues use
`$G compare 56 75 --with array-refs --against nofold --jobs 2 --out found`.
Native Hunter selects this mode for seeds ending in 56. Each design uses
a C# oracle, so a shared wrong answer fails even with Verilator absent.
Integer and string keys select the same map entry through two arguments.
The integer key increments once and the neighboring entry stays unchanged.
Mutations 67 and 68 remove the increment and change one string key.
Two calls write a 96-bit field surrounded by guard bytes, first on a
standalone record and then on a selected row. C# predicts the value
seen between writes and the entire final record. Mutation 69 redirects
one reference and mutation 70 removes the row index increment.
The queue check pushes a new element at the front during the call. The
reference must still change the original element. A second call inserts
and deletes in the middle while two references name the same element.
The C# generator checks the full queue and the two aliases after each
edit. Seeds 61 and 62 change the edit positions. Seeds 57 through 60 in
the integration test deliberately break aliasing, the input snapshot,
the queue observation and a nested index increment.

The generator also checks references into 96-bit arrays and queues.
It constructs the expected result from a seeded 80-bit prefix and a
16-bit suffix in C#. A same-size queue copy and a self-concatenation
check that an old reference cannot change replacement elements. Faults
63 through 65 exercise the wide write and both replacements. Four-state simulation
does not support these resizable collection declarations yet.

Use `--against four` to compare fixed lookups with the four-state model. Both models check
the unpacked fields numerically and compare the entire `%p` result with the
text computed by the generator.

A successful standalone design prints `LOOKUPS_DONE`. A `RULE lookup` line
reports the failing operation, indices and values. Hunter and `compare` treat
this as a VeloSim failure even if another model agrees. The Linux integration
test independently corrupts a cell, drops a class handle, changes the
argument to the base constructor, removes a term from the last default
and doubles the counter increment in separate runs before elaboration.
Seeds 47 and 48 inject an extra increment before a function call and drop
a property from a method default, respectively. Seed 49 removes virtual
dispatch and seed 50 changes the base function default.
It checks the diagnostics, exit codes and saved reproducers. To vary a design, use `$G vary t.sv 43` so that the
tables and expected answers change together.

Native Hunter runs `lookups` on seeds ending in 06 and `mixed-records` on seeds ending in 50. Its normal
startup still builds the Verilator runtime for other seeds. Mixed designs
that use tables include the same checks unless generated with `--plain`.
Verilator runs the portable subset in mixed comparisons. The unpacked record,
bounds and side-effect checks run on VeloSim only because Verilator 5.050
can crash on the unpacked lookup or wrap out-of-range indices.

### Icarus system functions

Run `generator compare 16 19 --with system-functions --against trace,save,nofold`.
The C# generator writes one expected SYSTEM line as a comment. The checker
compares the entire transcript, including missing or extra output. To vary
a case, use `generator vary t.sv 116` to recompute both inputs and answers.

The answers use integer arithmetic for quarter units and picosecond ticks,
the generated width and declared signedness, the bytes written and expected
EOF, and direct modular powers for the first two legacy MT19937 draws.
No simulator supplies expected values. Each model writes and reopens
`system.dat` in its own run directory. Run standalone designs in a scratch
directory because opening for write truncates that file.

On Linux run `python3 test_system_functions.py` with VFE and READER set.
It disables Verilator, checks variation, then injects faults in the math,
time, append, random, type and transcript checks and verifies the saved cases.

### Net drivers

Run `generator compare 30 39 --with drivers --against four` and separately
`generator compare 30 39 --with drivers --against nofold,save`. The
four-state design uses X and Z both as source values and as forces.
The two-state design disconnects individual sources with Z and forces
binary values. To vary a saved case with its answer, use
`generator vary t.sv 130`.

Each of twelve steps prints one field. In order, its digits are the
multiple-driver result, force flag, active count, zero count, one count,
X count and a continuous copy of the multiple-driver result. Four-state
cases append the visible resolved or forced bit. The generator limits
the number of sources to seven so every count fits one digit. It counts
each source directly, skipping Z and keeping X. Force changes visibility
while the original sources continue to change.

The integration test `python3 test_system_functions.py` also injects
swapped output arguments, a missing release, an incorrect force value and
a stale continuous query. It sets VERILATOR to a nonexistent executable.
