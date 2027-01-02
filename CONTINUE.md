# How to carry on

For whoever goes on with this work without having seen it. Each commit brings its part up to date. Keep the parts of others that still hold.

## Flat VPI flushes visit only active numeric variable forces

Rebuild hosts and precompiled headers against velosim_verilated.hpp.
The generator and C# graph are unchanged. Runtime::forced_vars holds
unique signal IDs sorted by registration order. This preserves the old
last-writer result for aliases and survives signal table growth.
Clear it on attach and detach. doInertialPuts restores these variables
after committing the queue, even on empty flushes. Generated net masks
and native string storage remain separate. Insertion and release may
shift entries in proportion to active force count. Dense force churn
is worth profiling next, as are wide forced variables whose restoration
still stages temporary storage in v_write_ab.

The old variable path erased a saved force before validating its
replacement. The new flatnets and flatnets_4state probes both failed
at exit 132 on 2f9972c9. Decode into temporary planes before changing
the saved value. Handle release before checking for a null value.
Real forces now survive ordinary and queued writes. Queue the signal
ID with real deposits so a later hook cannot see a transient write
through a force. Test aliases forced in reverse order, replacement,
release before commit, malformed input, real values and empty flushes.

Linux x86-64 passed all 770 C# probes, three native tests, 89 contracts,
eight Hunter replays and GCC ASan/UBSan on both flatnets probes.
All 736 generated headers matched 2f9972c9. A scratch comparison with
a full scan passed 120,000 randomized operations across 12 model setups.
Windows and ARM remain untested.

Use tools/SpeedBench/force_flush.cpp and its README instructions.
Against 2f9972c9, Clang 19 -O3, one thread pinned to CPU 2, medians
over 40 alternating pairs after the build, with three active forces
and one queued deposit per flush, 16 variables went from 88.73 to
80.52 ns. At 65,536 variables the time fell from 287,953 to 80 ns.
Empty flushes with three forces at that size fell from 273,787 to
30.93 ns. Registration, force setup and model evaluation are excluded.

## Reuse storage for queued flat VPI writes

Rebuild the runtime PCH and hosts against velosim_verilated.hpp.
No generator or UHDM changes. Tested with velosim-frontend ac0d8bc.
Runtime::PendingBatch owns ordered writes and one vector of numeric
words. Pend::offset identifies adjacent A and B planes, so growing
the queue never invalidates earlier entries. decode_value requires
zeroed words. Decode at enqueue time, roll back invalid input and
apply masks at commit. Selected immediate writes now decode directly
into their temporary planes, avoiding a second copy.

doInertialPuts exchanges the current batch with an empty one before
committing. Never clear a new batch queued by a hook. If no new writes
arrived, retain the old vectors for reuse. Capacity can persist up to
the largest batch until model detach. String values still own their
storage. Do not skip the force refresh on an empty flush.

Run flatnets and flatnets_4state for buffer reuse, malformed input
and a hook queuing a real and a string for the next flush. Both passed
GCC ASan and UBSan on Linux x86-64. All 770 probes, three native tests,
89 contracts and eight saved Hunter replays passed. All 736 generated
model headers matched 82802871. Front end passed 684 unit tests and
236 fuzz tests at VFE_FUZZ_ITER=256. Windows and ARM remain untested.

Use tools/SpeedBench/packed_writes.cpp on both revisions with the same
flatnets models. Clang 19 -O3, one thread pinned to CPU 2, medians of
31 alternating pairs after the build. Against 82802871 the eight
row/mode cases improved 1.12–1.42x direct, 1.66–2.09x queued with
a flush per deposit and 2.62–3.40x with a flush every 32 deposits.
These are VPI microbenchmarks. A separate two-state build counting
operator new calls in the loop saw 300,000 calls for 100,000 single
queued writes before, two on the first small case after, then zero
at equal capacity. The first batch32 case needed ten growth calls
versus 218,750 before. See above for the force refresh measurements.

## Flat VPI packed row and bit writes

Rebuild the compiler, C# UHDM reader, generated models, runtime PCH
and hosts together. No front-end or UHDM change. An older generated
model still restores the entire force mask on a partial deposit.
Use --public-flat-rw and optionally --four-state.

Runtime::write_interval merges the input planes directly into the
selected words when a deposit commits. Narrow two-state parents use
v_read64 and v_write to avoid reading past their storage. Two-state
writes clear X and Z bits. Four-state writes preserve both planes.
The two generated wide-net hooks call restore_forced_words only on
words touched by the deposit. Both four-state planes use the mask's
A plane. A negative bit denotes the whole net, including queued
whole writes whose count is unused. Keep force setup, capture and
release separate. The regular evaluation path is unchanged.

Run flatnets and flatnets_4state. The tests interleave direct and
queued writes at all 64 alignments and verify the whole parent.
They also queue overlapping writes and install forces before flush.
Skipping B-plane restoration in a scratch generated model gave exit
116 as expected. Both probes passed GCC ASan and UBSan on Linux
x86-64. All 770 C# probes, 3 native tests and 89 contract checks
passed. Eight saved Hunter driver hosts rebuilt against the runtime
matched the previous output. Windows and ARM remain untested.

See tools/SpeedBench/README.md for packed_writes.cpp. Compare with
e2778786 using the same benchmark source and matching generated
headers. Clang 19.1.7 -O3, CPU 2, one thread, nine alternating pairs
after the build, 100,000 calls per sample. For 73-bit row 7 of a
4,672-bit net, median direct writes dropped from 334.7 to 75.3 ns
in two-state mode and from 289.7 to 75.2 ns in four-state mode.
Queued writes including a flush dropped from 409.6 to 159.9 ns and
370.9 to 162.6 ns respectively. These are VPI timings with a live
force. See above for queued deposit allocation and timing results.

## Flat VPI row reads touch only overlapping words

Rebuild hosts and runtime precompiled headers with the new
native/compiler/velosim_verilated.hpp. The generated model interface,
C# front end and simulation evaluation path are unchanged.
Runtime::read_row used to allocate two temporary parent planes for
parents over 512 bits and copy both before extracting the selected
interval. It now uses v_read64 for narrow two-state parents and
read_row_plane for wide storage and both four-state planes. An
unaligned row uses a carry word only if the requested bits reach
that word. Always mask padding or a change in the next row can
cause a false callback. See above for the corresponding write path.

See tools/SpeedBench/README.md for packed_rows.cpp. Compare this
source built against dc540417 and the new header on Linux x86-64.
Clang 19.1.7 -O3, one thread pinned to CPU 2, nine alternating pairs
after the build, medians in ns per call, 100,000 calls per sample.
For 1,024 rows of 73 bits, two-state vector reads went from 708.8
to 75.8 and unchanged callback polls from 852.2 to 80.8. Four-state
reads went from 775.4 to 48.5 and polls from 807.1 to 82.3. This
measures cached VPI access only. Timings vary on shared hardware.

The benchmark checks both planes, padding and callback isolation.
flatnets and flatnets_4state sweep all 64 alignments using a 4,672-bit
parent. Both probes and the benchmark passed GCC ASan and UBSan.
All 770 C# probes, 3 native tests and 89 contract checks passed.
Recompiled Hunter driver hosts for the eight previous designs with
seeds 30,36,130,136,230,236,330,336 passed their independent checks
and matched prior output. Windows and ARM remain untested here.

## Partial packed selections and chained indexing in flat VPI

Rebuild the compiler, C# UHDM reader, runtime PCH, generated models
and hosts together. NetForce::apply now accepts a count in addition
to the starting offset. An old generated header will fail to compile
with the new runtime. Use --public-flat-rw, adding --four-state for
Gen4. No front-end or UHDM change.

On a tracked driven net, t.matrix[2] for wire [2:1][3:6] matrix is a
four-bit unsigned vpiPartSelect with bounds [3:6]. Names, index tuples
and chained vpi_handle_by_index calls resolve through Runtime::select_net.
The cache key includes depth so that even singleton axes remain distinct.
vpiParent now steps back ONE axis, including from a fully selected bit.
Follow it repeatedly for the owning signal. vpiIndex is the last declared
index on that path. The model owns the handles until detach.

Offset and width identify a contiguous interval. Copy both value planes
and merge queued deposits at commit time. Both force generators mask
the interval in one operation, including links to live SV sources.
The normal eval path is unchanged. Row callbacks compare only the
selected planes on explicit polling. See above for bounded row reads.
This does not extend unpacked arrays, arbitrary [msb:lsb] part-select
strings, untracked nets or the separate object VPI implementation.

Run flatnets and flatnets_4state for chained handles, a force on each
row, a nested bit replacement, release, queued writes, callback payloads
and a 48-bit row crossing bit 64. Both passed GCC ASan and UBSan on
Linux x86-64. Hunter driver seeds ending in 30 or 36 exercise row_tap
without Verilator. The host predicts the low row from its held pattern
or inverted enabled mask and checks every high bit independently.
Changing row_tap to the other row produced driver-vpi exit 26 for
both seeds. Injecting a neighboring bit force produced exit 27 in
both modes. All eight unmodified seeds listed below passed.
Older generated tables without row_tap skip row forces.
Native Windows and ARM have not been exercised here.

## Fully indexed packed nets in flat VPI

Rebuild the compiler, C# UHDM reader, generated models, hosts and
runtime precompiled headers together. No front-end change. Use
--public-flat-rw and add --four-state for Gen4. Previously flat VPI
rejected multidimensional packed bit names in two-state models. Gen4
omitted the declared axes, exposing a misleading flattened vector.
Both generators now use register_packed_ranges at registration.

For tracked driven nets, vpi_handle_by_name("t.matrix[2][5]", ...)
and vpi_handle_by_multi_index(matrix, 2, indices) with indices {2,5}
share one HK_NET_BIT. The leftmost dimension comes first. Each right
bound maps to zero, so [2:1][3:6] gives offset 5 for that example.
Runtime::select_net checks each index and the shape against storage
width. See above for the parent and index semantics. Reads, writes,
force masks and callbacks use the flattened offset. Unpacked arrays
and the separate object VPI runtime are unchanged.

Run flatnets and flatnets_4state for the one-hot sweep and a negative
3-D index selecting bit 87, including callback levels and release.
Both passed GCC ASan and UBSan on Linux x86-64. Hunter driver seeds
30,36,130,136,230,236,330,336 passed without Verilator. The host
uses enabled and its current force to predict the high row and checks
the complementary low row independently. Changing the generated SV
tap from table_bits[2][2] to table_bits[1][2] gave driver-vpi exit
22 for both 30 and 36. Old replays without a table still work through
the previous checks. Windows and ARM are untested here.

## Value-change callbacks on flat VPI net bits

Rebuild C++ models, hosts and runtime precompiled headers against the
same velosim_verilated.hpp. No UHDM, front-end or generator change.
Hunter compiles tools/Hunter/driver_host.cpp for driver replay. Keep
that source in sync with the runtime on each test machine.

The old vpi_register_cb rejected HK_NET_BIT on both backends (exit 72
in the new test). Runtime::read_net_bit uses the already checked storage
offset from the canonical bit handle. Narrow two-state values may occupy
only one byte. Wider storage and Gen4 planes use 64-bit words. Read just
the selected word, encode the two state planes as A | (B << 1), and use
that same encoding for vpi_get_value and callback payloads. This keeps
X distinct from Z. Capture a baseline at registration, then update it
before calling user code. An explicit VerilatedVpi::callValueCbs poll
reports only the visible change since the last sample. It cannot see
a pulse that starts and ends between polls. This applies to existing
flat net-bit handles. The separate object VPI API is unchanged.

Run the native flatnets and flatnets_4state probes for scalar, vector
and no-value subscriptions on bit 87, adjacent changes, ascending
indices, high time words, removal, force and release. Both passed
GCC address and undefined-behavior sanitizers on Linux. To exercise
Hunter, use endings 30 and 36 without Verilator. At each report the
host predicts the change on observed[2] from enabled and the current
force, then polls twice. Expect at most one delivery. An inverted
callback payload injected in a scratch runtime caused host exit 18
for both seeds. Older designs with no observed wire skip this check.
Windows and ARM have not been exercised here.

## Flat VPI forces on ordinary driven nets

Use velosim-frontend main. Rebuild the reader, compiler, runtime
precompiled headers and models together. NetForce now has an apply
callback and an optional capture callback. Rebuild the RandomDesigns
generator and Hunter too. No UHDM change.

Previously a flat host could find the whole wire yet got no handle for
plain[5] unless the model already tracked force on that net. Both
backends exited 51 on the original test. In cpp_codegen_nets.inc the
resolver now marks named, driven nets for --public-flat-rw even when
SV never forces or queries them. The scope is the resolver's known
drivers and fully indexed packed bits. This does
not cover arbitrary undriven nets, delayed or otherwise blocked sources,
or the separate VPI object interface.

The first implementation roughly doubled time on an unforced chain of
64 wires. The generated combinational blocks now select the masked
version only when a net in host_only_nets_ has forced bits. Count nets
on transitions between empty and nonempty masks, including a partial
release and repeated forces. Discovery removes SV force and release
targets from that set. They need their usual mask checks even within a
block. A $countdrivers query also keeps its existing force handling.
Gen4 writes straight to visible storage on the fast path. Capture the
old value *before* a first force so even a release without an intervening
eval can restore it. A repeated force must preserve that original value.

Run flatnets and flatnets_4state alongside publicflat, publicflat_4state
and vpiobjects. The new tests cover ascending and offset declarations,
a constant, a scalar, bit 87, consumers, X/Z, partial release, repeated
release and writes between evaluations. Linux GCC ASan/UBSan also
passed both focused probes. Hunter's driver replay now forces
observed[2] without SV instrumentation on that wire. To check detection
change observed_bit = observed[2] to observed_bit = observed[1] in the
generated test. With Verilator absent, the judge detected this as
driver-vpi on seeds 30 and 36 (host exit 16). Older saved designs
without either observed signal skip that part. Windows and ARM remain
untested here.

## Mixed SV and flat VPI net forces

Rebuild the native reader, compiler, precompiled headers, models,
RandomDesigns and Hunter together. Generated net callbacks changed
signature. The C# front end and schema are unchanged. The original
two-state publicflat reproducer exited 22 on VPI release of a live SV
force. Gen4 refused the net force. A separate [4:4] test exited 50
until selecting the sole bit also disconnected the whole live source.

With --public-flat-rw the model's mask is authoritative for tracked
nets, including those with SV force/release or a $countdrivers query. Do not set SigDesc::forced for them. Otherwise
doInertialPuts can replay stale host data over a later SV force or
release. velosim_verilated.hpp indexes the hook by storage. A negative
offset means whole net. The hook updates only the selected bits, drops
their live links and reapplies remaining forced bits on deposits. Gen4
uses _unfollow and the unforced plane. Two-state uses _sf_clear and
the existing partial follow mask, including when only VPI selects bits.

The flat API provides canonical handles by index and by name for
one-dimensional packed vectors on these tracked nets. Test publicflat
and publicflat_4state for mixed replacement and release, live sources,
ascending indices, [4:4], bits 77 through 79, X/Z, immediate and
queued writes. The object API is separate. This does not implement
arbitrary part selects, VPI bit
access on arbitrary untracked nets, or four-state variable forces and
timed startup with VPI.

Hunter driver seeds also replay the sources on pair[1]. SV takes the
bit at steps 3 and 8, VPI replaces at 6 and releases at 9. pair[0]
must stay one. A missing clock denotes a saved scalar-only replay.
With Verilator absent the Linux Hunter judge caught an injected zero
on pair[0] for 30 and 36, and caught changing SV takeovers to releases
for 130 and 136. The two publicflat probes and test_system_functions.py
passed locally. Windows and ARM remain untested here.

## Host force and release on nets observed by $countdrivers

Rebuild the native compiler and C# UHDM reader, precompiled runtime
headers, generated models, Hunter and the RandomDesigns generator. Use
the same C# CLI as below. No schema change. With --public-flat-rw,
vpiForceFlag used to write the visible bits while the resolver could
overwrite them and $countdrivers reported forced=0. The flat VPI runtime
now calls the model's force hook for the storage of a queried net after
a successful force or on release. Nets with SV force also have this
hook. Gen4 restores the unforced plane.
Two-state reruns force settling. The object VPI interface already used
the model force mask for forceable nets.

Run publicflat, publicflat_4state and vpiobjects in the native C# probes.
Check a change of sources during force, identical-value force, re-force,
release, bit 78 and four-state X/Z. See the mixed tests above.

Hunter seeds ending in 30 and 36 also build a second copy of the same
design in host/ with HUNTER_DRIVER_VPI defined. DriverChecks emits a
combinational table using the very same source literals. driver_host.cpp
advances step through VPI, reads host_op (ASCII 0, 1, x, z or r, integer
zero for no change), applies the force or release and reads the counts.
Hunter first checks the SV run against the C# answer, then compares the
host transcript with that checked run. Verilator is unnecessary. Keep
both branches and the expected line in saved examples. To exercise the
failure path, replace host_op = 114 with host_op = 48 in the replay
only. On Linux both seeds 30 and 36 passed unmodified and both reported
driver-vpi DIFFERENT at field 10 after this change. All three focused
probes passed. Windows and ARM remain untested here.

## $countdrivers in both native backends

Use velosim-frontend main at caf42db (PR #158) or later. Rebuild the CLI,
regenerate UHDM and rebuild the reader and models. Old graphs drop the
empty output in `$countdrivers(net, , active)`. The call returns one
unsigned bit set when more than one source drives a scalar net or a
selected net bit. Outputs in order are the force flag, total active
drivers, 0 drivers, 1 drivers and X drivers. Z contributes nothing.
A force affects the flag and visible value. The counts still describe
the underlying sources, even while those sources change under a force.

cpp_codegen_nets.inc discovers queried nets before driver grouping.
Only those nets get private per-driver samples. The resolver stores the
inputs it already computed, so a query does not rerun any driver.
Keep these samples in the normal dependency tracking. Counts can change
even when the resolved value never changes. Two-state uses the value and
drive plane, including tristate enables. Select --four-state for actual
X/Z data, X/Z forces and X counts. Gen4 uses the existing A/B planes
and force mask. The query takes one snapshot before writing any outputs.
A driver outside the resolver, such as a delayed assignment it cannot
observe, must be diagnosed instead of guessed. See below for the separate
host and SV force tests.

Run the native tristate and netdrivers_4state probes for indexed wide
nets, undriven nets, optional arguments, X, Z, equal drivers and release.
Rebuild tools/RandomDesigns/generator and Hunter. Seeds ending in 30 use
the four-state model directly and 36 the two-state partner plan. The
first line contains a C# answer for 12 steps. Keep this line with the
design and use generator vary to regenerate both. See the RandomDesigns
README for the fields. Run generator compare 30 49 --with drivers
--against four, then --against nofold,save. Run test_system_functions.py
with VFE and READER set for the injected faults.

Linux passed three native tests, 89 contracts, 20 seeds per comparison
mode, the two targeted native
probes and all four driver fault injections. With Verilator unavailable,
the native Hunter judge accepted seeds 30 and 36 and detected a changed
answer for each. Icarus 12 asserted in vpip_count_drivers on a continuous
query. Moving just that query into the reporting task matched all four
reference transcripts. Keep the continuous query in Hunter. Windows and
ARM have not been exercised here.

## Icarus system functions and independent Hunter checks

Use velosim-frontend main at 4bc9222 (PR #157) or later. Rebuild the C#
CLI, the native reader, all generated models, precompiled runtime headers,
RandomDesigns and Hunter. The paused front ends and the UHDM schema
are unchanged. The compatibility reference was a set of small Icarus 12
runs. These extensions are separate from Verilator 5.050 parity.

- `$min` and `$max` take two real-converted operands. A signed integer
  pair still returns real. The generated lambda evaluates each operand
  once in source order. `$sizeof` is the deprecated unsigned 32-bit width
  query and `$is_signed` returns one bit without evaluating its operand.
- `$simtime` gives raw simulator ticks. `$abstime` scales those ticks to
  real seconds using the finest design precision. `$simparam` supports
  timeUnit, timePrecision, CPUWordSize, digital zero values for selected
  analog settings and caller defaults. `$simparam$str` returns 1024
  packed bits for analysis names, instance, path, module, cwd or fallback.
  Unknown names without defaults report an error. These are digital
  queries, with no analog solver or spoofed Icarus version.
- `$fopenr`, `$fopenw` and `$fopena` use the existing descriptor table.
  `$fputc` writes the low byte and returns 0 on success or -1 on error.
- `$mti_random` uses legacy MT19937 initialization. The unseeded stream
  starts at 4357. A writable 32-bit seed selects a call-site stream and
  receives the continuation marker 0x1ca1ca1c. `$mti_dist_uniform`
  ignores the seed and consumes the unseeded stream for a half-open
  interval. Reversed or empty intervals return the lower argument.
  Both backends emit stream members in final_code only for models that
  need them. Keep the seeded calls in a loop to test continuation.

Hunter runs system-functions on endings 16 and 26, and 20 for four-state
with literal picosecond delays. SystemChecks.cs calculates a 21-field
transcript including direct MT word calculations by modular exponentiation.
The judge checks the complete output before comparing VeloSim partners.
Preserve the first line and the full design. Reproduce with generator
compare 16 19 --with system-functions --against trace,save,nofold and
separately --against four. Run in scratch directories since each design
opens system.dat for write. With VFE and READER set, run
python3 tools/RandomDesigns/test_system_functions.py to check variation,
the four-state run and six deliberate faults with Verilator unavailable.

Linux passed mathformats (including MT rollover and reseed), files_4state,
three native tests and 89 contracts. Four generated designs agreed in
trace, save and nofold, eight in four-state. Native Hunter agreed on all
three dedicated seeds and rejected a corrupted first line. Icarus matched
six generated transcripts. Windows and ARM remain untested. Icarus reports `$scale` as
unavailable, so it provides no reference for that function.

## Generator names, independent Hunter checks and $abs

Regenerate C++ models and rebuild hosts. Port identifiers now come from
port_identifier in cpp_codegen.cpp in both state models. The C++ field
for a conflicting spelling is vsEsc_ plus two lowercase hex digits per
source byte, e.g. trace becomes vsEsc_7472616365. This includes model
API names, leading underscores, reserved helper families (including n_,
p_ and q_), C++ keywords and names needing escaping. The escape prefix
itself is escaped. The original SV names remain the lookup keys. Check
custom hosts using those names directly against the generated header.
Do not restore an unsafe spelling as a VPI alias. member_identifier is
also used for non-unique sanitized record, class and interface names.

The audit found that ordinary function argument a0, constructor parameters
ctx and nm, and edge locals c0 and t0 could hide real ports. The generated
locals use private names. The c input comparison, trace and save storage
addresses, archive members and SystemC pins use explicit this-> access.
When adding a generated local or API, check both state models, split
registration helpers and VPI aliases. Include a matching port in
tools/RandomDesigns/generator/NameChecks.cs. Do not rely on a compiler
error to catch shadowing. Native tests cover idlepins, systemc, savedmodel,
callmembers, vpiobjects and rootaccess. Keep the forcecopies, earlywrites
and quietstores checks aligned with the generated clock and trigger names.

Build the Release RandomDesigns generator and Hunter. Seeds ending 60
and 66 generate a permutation of collision-prone ports and a C# expected
transcript independent of simulation. Hunter checks the whole transcript,
runs the extra VPI host in tools/Hunter/name_host.cpp and skips external
simulator comparisons. It keeps failures whole. Both seeds passed and
altering one answer in scratch produced a name check failure. See
tools/RandomDesigns/README.md for direct four, trace, save and nofold runs.

Use velosim-frontend main including PR 156. $abs is an Icarus extension
with one operand converted to real. The runtime uses std::fabs once.
mathformats checks side effects, real division, fractions and negative
zero. Icarus accepted it. Verilator 5.050, Slang 12.3 and Yosys 0.72 did
not. Questa support is unverified. No standard or vendor mode is implied.

Linux Release passed native CTest (3), contracts (86 + 3) and all 767
registered probes including repeat runs for updated emitted-text checks.
Verilog-IP 431d24c passed 36 original benches and all 54 SharpTestBench
scoreboards (2,032,170 steps). Use isolated filters for Spi and Fabric
because the available SharpTestBench 8420dee matches substrings, including
SpiRegisters and FabricContention. Windows and ARM were not run here.

## VPI and host storage collisions

Regenerate models built with --vpi or root access. Old generated headers
can write to the wrong address. In _register_vpi_objects, a public port
named d was registered as &d, the local reference to the VPI Design.
A deferred write corrupted its context pointer. The name argument and
generated t0 and s0 pointers were also reachable. In _host_sync a
forceable 32-bit c silently updated a local change mask instead. Use
this-> for model storage, including the bases used for record offsets
and array strides. Keep generated local descriptors and constants local.
No scheduling or model evaluation order changes are required.

Run the registered C# probes vpiobjects and rootaccess. Both failed on
the old generator and passed on Linux after the fix. Check model members
directly because reading back through the same bad handle can hide a
bad write. Keep testing short names whenever adding generated locals.

Reproduction outside the quick suite uses Verilog-IP a271797 verification/
run.sh source lists and SharpTestBench (tested with available 8420dee).
Generate with --settle-reads --vpi VeloSim --public-flat-rw. LibraryPorts,
BoardPorts, Banks and EchoTraffic crashed before and passed after the VPI
fix with seed argument 1553682. EchoTraffic reuses board_path. A custom
VPI host for RtlSuite must advance to the earlier of nextTimeSlot() and
cbNextDeadline() or it skips intervening RTL events on both simulators.
The two $abs benches now pass on VeloSim. Verilator 5.050 has an internal
error on bch_trial, where VeloSim passes eight comparisons.

## Order-preserving grouping experiment

The current scheduler is unchanged. Build tools/SpeedBench/timed_groups.cpp
as described in tools/SpeedBench/README.md. This one-thread experiment
compares VTimedCalls against flat and callback-grouped storage with the
same rescheduling workload. It exits on the first differing trace,
touch count or timed checksum. A callback kind means a function pointer,
not an SV process instance. Never drain one group before checking the
other groups again. Earliest deadline wins, then earliest turn globally.

All 12 workloads matched. With 256 pending calls and 16 kinds the grouped
queue took 208 vs 424 ns per dispatch for varied delays, but with 64
pending and one kind it took 269 vs 97 ns. Do not enable by default.
Use tools/SpeedBench/trace_header.py on a scratch runtime header only
and follow the README to replay model calls with timed_groups. Five
Verilog-IP a271797 traces (BCH, fabric, line pressure, PCS and ports)
matched every dispatch across all three queues. All capture transcripts
matched normal runs. Peak occupancy was 1 to 3 calls. Grouped storage
lost all five comparisons in each of three runs. Echo produced no calls.
Keep the current queue and avoid a Boost dependency. The next useful
sample would be a real many-clock design with high queue occupancy.
Replay preserves the insertions caused by coroutines but does not test
the merged coroutine and callback scheduler. Verify full model traces
before changing either scheduler.
Frontend graph allocations are measured separately in the sibling
velosim-frontend/csharp/tools/GraphBench. No graph format change.

## Wide packed references and fields of array elements

Use the C# frontend on main. Rebuild velosim_cc, velosim_csharp_uhdm,
Hunter's runtime headers and the Release RandomDesigns generator. The
graph format is unchanged. For a packed record containing byte, logic
[95:0] value, byte, pass value twice by ref. Write bits 95:16 through
the first formal, observe the second, then write 15:0 through it. Old
copyback lost all 80 high bits. Passing rows[i++].value also advanced
i twice. Four-state codegen refused this fixed array argument.

cpp_codegen.cpp packed_ref now binds the parent, then the constant
member position. In the C# graph r.value is HierPath while rows[i].value
can be PartSelect over BitSelect. fixed_ref_target captures the index
once with private storage for invalid rows. Resizable two-state rows
reuse element_ref, including queue edit tracking. In velosim_verilated.hpp
VWideRef recognizes the field tag before accessing contiguous storage.
VWideField extracts from the current parent and writes just the member.
Partial writes through the formal update this view. The four-state path
uses LvRef over the full row with a captured offset and full-width scratch.

Check csharp_recordrows.sv for a 96-bit field, fixed rows and push_front
while a field is live. Check csharp_xvalues_4state.sv for X/Z guards,
an incrementing index and a default snapshot. In tools/RandomDesigns run
test_lookups.py with VFE and READER set. Hunter endings 56 (array-refs)
and 50 (mixed-records) use C# expected values. Faults 69, 70 and 71
must fail with wide field, array field and task member count respectively
even when both comparison runs make the same mistake.

Next check aliases that pair a whole parent with its member, nested
selections and invalid indices. Four-state resizable arrays and refs
across suspension are still separate. For grouping experiments first
inspect existing --learn-groups in velosim_groups.hpp and clocked grouping
in cpp_codegen.cpp. Keep the scheduler's visible order, check traces
and compare single-thread timings before enabling new grouping.

## Associative element and named packed member references

Use the C# frontend. Rebuild velosim_cc, the native reader, Hunter's
precompiled headers and the Release RandomDesigns generator. No graph
change. With m[5]=10, m[6]=11 and i=5, call a task taking m[i++] and
m[5] by ref. Add 2 through the first argument, read the second and add
3 through it. The correct i, read, m[5], m[6] are 6,12,15,11. Previously
they were 7,10,13,12. Two arguments naming the same packed field also
used separate copies and four-state codegen refused the call.

For ordinary two-state calls cpp_codegen.cpp and cpp_codegen_places.inc
bind the associative key once. VMapRef inserts a missing key using the
map fallback and checks the node identity on access. In designs that
use these views, generated VsimMap retires live views on erase, clear,
replacement, move and destruction. This matters when an allocator reuses
a node. Writes through a retired view are discarded. Views are scoped
to the call and linked per thread and map type. Wide values use VWideRef.

VPackedField reads and updates a named field of up to 64 bits in the
current scalar or wide parent, including a field crossing bit 64.
Four-state codegen uses LvRef for packed ref formals and splices both
planes using slice_idx and put_idx. Plain class handles and array
formals keep their existing paths. Check csharp_recordrows.sv and
csharp_xvalues_4state.sv for alias visibility, deletion and replacement,
a 96-bit map value, default evaluation and adjacent X/Z bits.

Run tools/RandomDesigns/test_lookups.py with VFE and READER set.
Hunter seeds ending in 50 (--with mixed-records --against four) check
packed members. Seeds ending in 56 (--with array-refs --against nofold)
check integer and string keys. The generator computes expected answers
in C# without Verilator. Mutations 66 through 68 must report RULE lookup
for task packed read, integer key and string key and save the changed SV.

Next cover named fields wider than 64 in two-state calls and fields of
array elements, including parent/field aliasing. Four-state resizable
collections and aliases across suspension remain separate work.

## Whole queue replacement and wide element aliases

Use the C# frontend on main. Rebuild velosim_cc, the native reader,
the Release RandomDesigns generator and Hunter's precompiled runtime.
With q={1,2,3}, an ordinary task receiving q[1] by ref and q by ref
could replace q with {4,5,6} and then write 99 into the new second
element through the retired alias. Copy assignment of a deque can reuse
all its storage. Address and size comparisons alone cannot detect this.

cpp_codegen.cpp replacement_target wraps the queue destination with
vsim_q_replace, retiring old element views through the existing clear
notification. Stage concatenations and scalar pattern items before the
replacement so the RHS can still read aliases into q. Keep the helper
a plain identity in models with no element views. New elements must
not inherit aliases even if the incoming values and size are identical.

The ordinary compatibility path now passes wide integral references
as VWideRef<Wide<W>>. It resolves the same VScalarRef binding as narrow
calls on each access, including forwarded refs, before a whole store
or a set_u64 or set_wide slice store. Keep the byte count large enough
for 2048 bits and above. Zero identifies a resolver, so truncating 256
bytes to uint8_t would treat a value as a callback. A 96-bit array
argument formerly copied back to a[i++] twice and lost its high bits
when a second reference also wrote the element.

Run velosim_compiler_tests wide_element_references, the recordrows
probe, and tools/RandomDesigns/test_lookups.py with VFE and READER set.
Hunter seeds ending in 56 (--with array-refs --against nofold) exercise
a seeded 80-bit slice and a low 16-bit write through two references,
plus queue copies and concatenations. Mutations 63 to 65 corrupt the
upper bits, self-concatenation and same-size replacement respectively.
Check for RULE lookup and saved reproducers with Verilator absent.

Scope is ordinary two-state compatibility calls. Four-state resizable
collections, references across suspension, packed subfield arguments
and general associative element references still need separate work.

## Queue references across insert and delete

Use the current C# graph. Rebuild the native reader and velosim_cc, the
Release RandomDesigns generator and Hunter's precompiled runtime headers.
An ordinary call passed q[1] and q[3] by ref from {1,2,3,4,5,6}, then
inserted 99 at 3 and added 10 and 20 through the aliases. This used to
add 20 to the inserted 99. After delete(2) and the same two additions
the final queue must be {1,22,99,44,5,6}. Tracking addresses alone fails
because deque can move either side and reuse an address for a neighbor.

cpp_codegen.cpp emits a call-local watch beside each VElementRef when
the design has queue edits. watch_queue compiles away for paths without
queues. The generated insert, erase, clear and pop helpers keep their
plain operations when there are no element refs. In velosim_verilated.hpp
VQueueWatch links ordinary calls on the current thread without heap
allocation. Before an edit, resolve any earlier end shift, identify the
edited dimension by the queue object, adjust surviving indices and
invalidate a deleted target. After the operation refresh identities at
and below that dimension before another push can shift them. Do not
retain a watch beyond the synchronous call or across suspension.

Run velosim_compiler_tests queue_reference_edits for nested edits,
removal, reuse and clear, plus the recordrows probe for two aliases
to one element, edits in a helper and a postincrement. Hunter's
--with array-refs designs now choose queue lengths and insertion points
and compute every expected element in a C# list. Run test_lookups.py
with VFE and READER set. Faults 61 and 62 change the insertion or deletion
index and must save reproducers with RULE lookup queue insert or delete.

The section above covers whole-queue replacement and wide elements.
This change covers ordinary call paths through the generated helpers.

## Resizable element references and mixed collection calls

Use the existing C# frontend from main. Rebuild velosim_csharp_uhdm,
velosim_cc, the native Hunter executable, its precompiled headers and
the Release RandomDesigns generator. A call passing data[i++] and
data[0] by ref with i initially zero used to increment twice, read an
old value through the second reference and lose a write on return.
A push_front in the callee used to redirect a write to the new front.

In cpp_codegen.cpp live_refs requires at least one scalar ref. Collection
formals use sequence_argument or gen_arr_arg. Copy input arguments at
binding and keep separate output/inout storage when an element alias can
also reach the collection. In four-state calls matching whole fixed ref
arrays bind directly, while input arrays in those calls take snapshots.
Keep collection-only calling conventions separate.

In the two-state compatibility runtime, element_ref builds a stack-local
VElementRef. cpp_codegen_places.inc retains the root and selectors when
nested arrays are turned into synthetic variables. Evaluate each selector
once, before entering the routine. VScalarRef with a non-null pointer and
zero byte count resolves the selected element on access. Recheck bounds
and identity at each dimension. A deque end operation can shift an element
without moving its storage, so relocate by address only on a mismatch.
No reference to an erased element is dereferenced. Keep the view in the
ordinary call lambda and never pass its address beyond that lifetime.

Run compiler_tests element_references plus the recordrows and
xvalues_4state probes. Hunter seeds ending in 56 use --with array-refs
--against nofold or another two-state partner. Seeds ending in 50 also
check a scalar alias with a fixed array ref and an input snapshot in both
state modes. Run tools/RandomDesigns/test_lookups.py with VFE and READER.
It hides Verilator and injects faults 57 through 60 for an alias redirected
to an equal neighbor, a live read instead of a snapshot, a wrong queue
observation and a lost nested increment. Each must save the failing design.

The first implementation handled ordinary integral scalar references
up to 64 bits into dynamic arrays and queues. Four-state models still lack resizable collections.
For queue edits see the section above. Address reuse after whole-array
replacement is still a limitation. Packed slices,
associative elements and references across suspension need separate work.

## Scalar ref arguments and aliasing

Use velosim-frontend main with task defaults (#154). The C# graph already
carries VpiRef. Rebuild the native reader and the Release RandomDesigns
generator. A task called with change(x,x,seen) starting at x=10 and doing
a += 3, seen = b, b += 5 used to leave x=15 and seen=10 in both modes.
The correct results are 18 and 13. Copying back in another order cannot
fix the read inside the task.

In cpp_codegen.cpp live_refs selects ordinary integral calls for bound_call.
Use the existing VScalarRef view for narrow two-state storage with the
compatibility runtime. Forward the same view through nested calls and load
its current value for a dependent input default. Standalone nonvirtual
calls can bind directly to the actual C++ storage. In cpp_codegen_4state.inc
call4 binds the Lv object directly and snapshots inputs. Hold the object
owning a field through the call. For fixed array elements evaluate the index
once and guard the access, including unknown indices. Output and inout
still copy back after the call. Preserve a function result across that step.

Run csharp_xvalues_4state for X/Z slices, virtual dispatch, field lifetime,
mixed inout and ref, omitted refs, snapshots and nested forwarding. Check
recordrows, enumargs, defaultformals, tiedwrites and fourcalls too. Hunter
mixed-records now checks a read during an aliased task, distinct variables,
a function with an indexed ref and the unchanged neighbor. Expected values
are C# literals. Run tools/RandomDesigns/test_lookups.py with VFE and READER
set. Mutations 55 and 56 must report RULE lookup task alias read and ref
result and save the changed designs even with no Verilator installed.

Keep built-in mailbox, semaphore and process methods out of live_refs.
The untimedmailbox probe caught a compile failure when try_get received
a VScalarRef instead of the native _MbElem& expected by the runtime.
Run that probe as well as the ordinary task regressions.

For resizable elements and calls mixing collection and scalar arguments,
see the section above. Coroutine,
DPI and interface call paths have separate calling conventions.

## Task defaults and output copyback

Pair with velosim-frontend codex/task-defaults. Rebuild the Release C# CLI,
native reader and Release RandomDesigns generator. A call like update(i++)
with input x, output y = dest, inout z = acc and input d = x + z used to
be refused. Both readers now bind the converted x and incoming z before
calling the task. The C# frontend uses vfe.call_default.1 for the effectful
binding. Copy y and z back on return. An explicit destination replaces
the default, so never also write dest or acc on that call.

In cpp_codegen.cpp bind_call_inputs and bound_call handle scalar task
arguments with dependent defaults and indexed inouts. Use the original
receiver for method field destinations. In cpp_codegen_4state.inc call4
keeps the inout temporary for defaults and emit_call_stmt4 emits setup,
call and copyback for both module and class tasks. Virtual task dispatch
uses mutable references for output and inout temporaries. Default binding
still follows the declared type. Keep the selected fixed array element or
packed bit in a temporary. Both models used to increment j twice for
src[j++] and write the result into the next element. Transcript comparison
alone missed it. Timing controls in tasks, collection reference arguments,
complex aggregate destinations and interface dispatch are separate work.

Run xvalues_4state for X/Z snapshots, overrides, omitted destinations,
receiver fields, virtual tasks, indexed defaults and postincrements.
Hunter mixed-records checks values and counter changes in SV from C#
literals without Verilator. Run tools/RandomDesigns/test_lookups.py.
Seeds 51 through 54 independently corrupt the output, inout, argument
count and destination index. Each must report RULE lookup task and save
the failing SV. Keep the checks of the unselected neighbor and unused
default destinations when extending this generator.

## Four-state virtual function dispatch

Rebuild velosim_csharp_uhdm and the Release RandomDesigns generator.
The current C# graph already identifies the virtual declaration and
default arguments. Gen4 formerly rejected a virtual method and could
call the wrong body through an intermediate override without the virtual
keyword. In native/compiler/cpp_codegen_4state.inc dispatch4 checks the
ancestor declarations. call4 binds each input once using the declaration
visible through the handle, including defaults that read object properties.
It collects reads and writes for each possible implementation. At runtime
a C++ virtual member forwards to the correct generated model function.
Generate these members only for signatures used by virtual calls.
An unqualified method call uses the current instance. A super call goes
straight to the parent implementation to avoid reentering the override.

Use xvalues_4state to check three concrete levels below a pure virtual
contract. Through the contract, input 7 gives 80. The same last object
through Base, Mid and Last handles returns 78, 90 and 112 with successive
inputs 7, 8 and 9. Also check X/Z, changing the receiver and an implicit
call from a base method. Keep interface dispatch, static
methods, array and reference formals separate from this scalar input work.

Hunter mixed-records checks base and child defaults, an explicit override
of a default, super calls and indirect dispatch. Run
tools/RandomDesigns/test_lookups.py without Verilator. Seed 49 removes
virtual from the base function and seed 50 drops its field from the
default. Each must report RULE lookup virtual base result and save the SV
even if the two executions agree.

## Evaluate ordinary function and method inputs once

Pair with velosim-frontend codex/call-defaults. Rebuild the Release C# CLI,
velosim_csharp_uhdm and RandomDesigns generator together. A function call or
postincrement used to be refused when a later default named that formal.
The frontend now emits vfe.call_default.1 for such expressions and shares
the original actual node. Continue accepting vfe.default_argument.1.
Never generate the original actual again from a marker pair.

In cpp_codegen.cpp bound_call stages converted scalar inputs in declaration
order, including intermediate defaults. The default helper on the captured
receiver sees its current properties. Calls without dependent defaults
keep their existing argument path. In cpp_codegen_4state.inc call4 emits
typed temporaries and bound_default supplies local aliases. A call can now
have setup statements without any output copyback. Keep that setup even
when discarding the result. Gen4 generates model helpers for concrete
nonvirtual instance functions with explicit receivers. Class-qualified
helper names prevent collisions. Static class methods,
general array and reference bindings are outside this change.

Run xvalues_4state for narrowing, Z, chained inputs, a named override,
changing object properties and discarded calls. Hunter --with mixed-records
uses C# to compute return values and counter changes before running SV.
Use tools/RandomDesigns/test_lookups.py without Verilator. Seed 47 injects
an extra increment and must report RULE lookup function count. Seed 48
removes total from the method default and must report RULE lookup method
result. Both designs must be saved even if the executions agree.

## Evaluate a constructor input once

Pair with velosim-frontend codex/ctor-eval-once. Rebuild the C# CLI,
native reader and RandomDesigns generator together. The frontend formerly
refused new(take()) and new(counter++) when another argument defaulted to
an expression using that input. A two-state reader used to replay the
original expression for every reference. Both readers now accept
vfe.constructor_default.1 for these calls and the old vfe.default_argument.1
for existing graphs. In cpp_codegen.cpp constructor_args prepares scalar
inputs when a dependent default occurs. Both state models use
bound_default to alias those values in the declaration expression.
Keep the call and its super.new prologue in sync. Ordinary calls without
dependent defaults retain the original direct two-state argument list.
Array and non-input default bindings are outside this change.

Run xvalues_4state for a function call, a postincrement and a second
postincrement inside super.new. In Hunter --with mixed-records the C#
generator checks the expected counter as well as the derived fields.
Run tools/RandomDesigns/test_lookups.py with no Verilator. Seed 46
deliberately increments twice and must report RULE lookup call count
and save the failing design. Keep the other four mutations too.

## Constructor defaults in four-state simulation

Rebuild the native reader and Release RandomDesigns generator. The C#
frontend already lowers defaults that name earlier formals to
`vfe.default_argument.1` in direct new, super.new, implied base calls
and extends arguments. Before this change Gen4 rejected those markers.
In cpp_codegen_4state.inc call_ctor4 materializes each input in declaration
order, converted to its formal type. bound_default binds only the marker's
named formals to these temporaries in a local scope and evaluates the
declaration expression. Do not evaluate the marker's copies of actuals
again or move a value before all dependent defaults have been evaluated.
Unbound trailing inputs without a marker still require literals.

Run xvalues_4state for narrowing, X/Z bits, chained defaults, named
overrides and both implied and explicit parent calls. Also run the
impliedsuper probe manually with --four-state and compare its two lines
to tests/native/csharp_impliedsuper.txt for parameterized packed inputs.
Hunter's existing mixed-records seeds now test both explicit and defaulted
constructor arguments. C# computes the expected checksum as twice the tag
plus the id, or tag plus id when the intermediate value is overridden.
Run tools/RandomDesigns/test_lookups.py without Verilator. Seed 45 removes
the tag from the final default and must report RULE lookup inherited
and save s45.sv even when the two executions would agree.

## Mixed records, object handles and Hunter

A four-state record containing a string used to lose the string on assignment
and print X for the whole record. For example, the fields "red", 5, 1.5 and
8'h3x should print as `'{name:"red", n:'h5, weight:1.5, data:'h3x}`.
Rebuild the native reader, the Release RandomDesigns generator and Hunter.
Use the current C# frontend. The graph already contains the field types.

Gen4 uses the shared mixed-record layout in cpp_codegen.cpp. Each integral
member has its own Lv storage, with X initialization for logic and coercion
for two-state fields. Strings, real bits, nested structures and shared
handles retain separate types. Evaluate a pattern before replacing the
destination. Use record_slot4 for a selected mixed row to preserve the
individual axis checks and evaluate the index once. Never register one of
these objects as a packed VPI signal. cpp_codegen_patterns.inc and
integral_pattern_writer print members in declaration order. A direct handle
shows contents. A nested handle shows null or the class name to avoid cycles.

Four-state new supports concrete data classes with inheritance, input
arguments and defaults that can reference earlier inputs. Before this change it refused even a
simple field initializer. In cpp_codegen_4state.inc call_ctor4 evaluates
the arguments once in caller scope. gen_ctor4 emits one model helper per
reachable class, including implicit constructors. It calls the parent
with extends arguments or the leading super.new, initializes this level's
properties and then runs the body. Keep the first super.new out of the body.
The model helper binds _object to the current instance and uses the shared
subroutine code for locals. ordered_classes emits bases first in both models.
Keep pattern writers virtual across the whole family. The concrete type
determines both the label in a record and the derived-first field list
when printing directly through a base handle.

The xvalues_4state probe passes 8'h4z through super.new, reads an inherited
initializer from a constructor with a shadowing argument and checks an
implicit base call with an 8'h3x default. A three-level case copies the
8'hzf extends argument before super.data changes to 8'h5x and checks a
constructor local. Run this probe after rebuilding
velosim_csharp_uhdm. Array and reference formals,
general class method calls, class array properties, resizable record members,
scheduled member updates and mixed VPI exposure remain outside this work.
Keep future constructor tests focused also on dependencies outside the
object and on calls from combinational processes.
The native xvalues_4state probe checks X/Z, copy independence, changed strings,
live and null handles and invalid or postincremented indices in a 2-D table.

Native Hunter seeds ending in 50 generate `--with mixed-records` and run both state
models. Seeds ending in 06 and non-plain random table designs also exercise
mixed record copies, nested fields and 2-D lookups. With the generator and
environment in tools/RandomDesigns/README.md run
`compare 41 44 --with mixed-records --against four` without Verilator. The C#
generator computes literal expected strings. Keep RULE lookup checks and the
LOOKUPS_DONE marker together on replay. tools/RandomDesigns/test_lookups.py
also drops a live handle before elaboration. Seed 43 must report child:null
where t::LookupChild was expected. Seed 44 changes super.new(v) to
super.new(0) and must report RULE lookup inherited. Both save the design
even if the models agree. C# computes the initialized label, the inherited
value and their companion sum from the seed before generating SV.

## Four-state record formatting

The four-state generator now handles %p and %0p for unpacked records stored
as flat bits. In cpp_codegen_4state.inc evaluate the operand once with gen4.
Use fmt_logic for numeric conversions and attach the record text to the same
FmtArg. LogicBits carries X/Z planes and can now carry record text too.
cpp_codegen_patterns.inc shares the two-state field walk. The four-state path
slices each member, including wide ones, before formatting so a partial hex
digit never includes bits from the next field. Keep packed types numeric.
Mixed records use the typed storage described above.

Run the native xvalues_4state probe for mixed %p and %0h, X/Z, a 68-bit
member, a partial digit and a postincremented table index. Rebuild both
velosim_csharp_uhdm and the Release RandomDesigns generator together, then
run tools/RandomDesigns/test_lookups.py. Old readers refuse the new four-state
checks. Seed 42 now gives identical standalone source with and without --four.

## Hunter record and multidimensional lookup checks

Hunter seeds ending in 06 now run dedicated lookup designs. Non-plain random
designs using tables also include these checks. LookupChecks.cs in
tools/RandomDesigns/generator computes the expected values in C# from the
original signed numbers and distinct tags in declaration order. It writes
literal answers for variable reads of packed records, 2-D integer tables and
packed and unpacked record grids. Check the direction and origins of both
axes, signed field arithmetic, startup reads, invalid columns, index
postincrements and whole unpacked values printed with %p. Both models
check the fields directly and the whole formatted record. Verilator 5.050
can crash on the unpacked lookup or wrap bad indices. Its mixed comparisons
exclude the unpacked, bounds and increment checks.

Rebuild the Release generator and Hunter after pulling. With VFE and READER
as in tools/RandomDesigns/README.md, run the generator with
`compare 41 44 --with lookups --against nofold` without Verilator.
Native Hunter still prepares Verilator for the other seeds. Dedicated designs
must print LOOKUPS_DONE. Both judges report RULE lookup as a VeloSim failure
before checking other simulators. Keep the entire failing case, since
shrinking the table alone invalidates the answers. Variation regenerates the
table and literals together. On Linux run
`python3 tools/RandomDesigns/test_lookups.py` for normal and four-state checks
and a deliberately corrupted cell that must be reported and saved.
In isolated native Hunter runs seed 990006 passed unchanged and changing
one cell to 9999 yielded a VELOSIM lookup failure at [0][1], expected -98.
No simulator runtime or frontend changes are required.

## Shared record and multidimensional table reads

Pair with velosim-frontend branch codex/shared-record-tables. Its C# front end
shares read-only arrays of packed and flat unpacked records and multidimensional
int and bit tables. Explicit package and module lookups may share a spelling,
so keep Actual_group. The reader already checks every axis of vfe.md_index.
In cpp_codegen.cpp literal_table now descends nested assignment patterns as
far as the declared rank. Unpacked record rows retain nested patterns even
when numeric tables are flattened. They must be ready before a scalar initializer
reads them. With the old reader first_lo = M[i][j].lo gave 0 instead of 10.
Patterns with runtime leaves must keep their normal initialization order.

Check recordelements for startup, shadowed names, signed fields, side effects,
mixed-direction ranges, invalid axes that would alias valid flat slots, a 3D
table and a 33x33 table. Fourarrays checks X in either index and packed record
reads in four-state mode. The paired Vfe.Tests checks shared graph identity.

To repeat the single-thread benchmark below use N=16,64,256, random.Random(43)
reset per case, v=randrange(1,65000) for each element. Compare int A[N/4][4],
packed records A[N] and packed records A[N/4][4]. Records hold bit [15:0] hi=v
and bit [7:0] lo=v%127. Sum the int or .hi. Use (state >> 8) % N for 1D and
(state >> 10) % (N/4), (state >> 8) % 4 for 2D. Checksums for the three sizes
are -1675595374, 1480989044, -1733877624. For allocation measurements replace
the repeat loop with 100 copies of the total assignment, no change to state.

## Shared constant table reads

Use with velosim-frontend branch codex/compact-constant-lookups. Its C# front end
emits a single read-only array for dynamic one-dimensional module int and bit
table reads. A variable initialized from A[i] originally saw a zero because
arrays were filled after scalars. In gen_init_values and gen_init4, literal_table
moves fixed constant storage with literal data before scalar reads. Const variables
whose initializers need runtime expressions retain their order. Four-state code
uses lv_ard<true> when the element type is two-state, so invalid and X indices
return zero. Four-state elements keep X. The system function name used to decide
two-state results now owns its string for the whole comparison.

Recheck arrayconstants (initialization, i++, negative and descending bounds,
signed arithmetic, invalid indices and 1025 elements), fourarrays (X indices
and initialization), recordelements and four_state_truth_table. The graph
sharing test is in Vfe.Tests. Do not infer speed from graph size alone.
For the single-thread microbenchmark use localparam int A[N] with N values
from Python random.Random(43).randrange(-300000,300001), seed reset for each N.
Start unsigned int state at 123 and int total at 0. Repeat ten million times
state = state*1664525+1013904223 and total += A[(state >> 8) % N], then display
total. Compile csharp_host.cpp with clang++-19 -O3, run old and new pinned to
one CPU and compare checksums. Test N=2,4,8,16,64,256. The previous front end
could not generate the 1025 case. This measures lookup throughput only.

## Conditional expressions and type preservation

Run the C# packed probe `recordelements` with the paired velosim-frontend fix.
The old front end printed 120 for the chosen pair of nibbles 7 and 8. The probe
checks field names and values for conditional arms, a folded choice, nested
$sformatf, package constants, descending and multidimensional ranges, and a
66-bit record. It also checks enum name/width and signed return arithmetic,
width and $typename after a cast. No native runtime change.

Hunter's Tables.cs uses the first eligible one-dimensional integral or enum
table in each group. Compare an indexed read and a conditional with an if/else
assignment to a typed variable, both by value and by %p. A mismatch prints
`RULE table`. It draws no extra random numbers. Try generator compare with
`--with only,tables --size 0.3 --seeds 70008,70015,80010,80015,80028,80038`.
These matched Verilator 5.050 on Linux. Seed 70001 was refused by Verilator
on an array pattern and a string parameter but matched VeloSim with
`--against nofold`. Unpacked record constants stay in the deterministic probe
because Verilator can crash on the variable index.

## Hunter

Hunter (`tools/Hunter`, C++) tests VeloSim with random designs all the time on Jeff's PC. The designs, comparison and shrinker are the C# program in
`tools/RandomDesigns/generator`. Both have a README. Jeff wants it to go on by itself and to cost no tokens while designs agree.

**Where it runs.** Windows PC Optiplex7090, WSL Ubuntu-24.04, folder `~/velosim-random`: own clones in `src/`, builds in `build/`, slang in `prof/slang`,
`wavediff/`, the solver wrapper `z3`. Results are in `J:\dev\hunter`. `Hunter.lnk` in Jeff's Startup folder opens its window and starts
`tools/Hunter/hunter.sh`, which fetches both mains, builds and runs. It takes a newer main at 7:00 AM and after three hours of running (`RENEW`), except for changes
to `hunter.sh`. To take those, or main at once: `touch J:\dev\hunter\stop`, wait until `phase.txt` says stopped, check out origin/main in `src/VeloSim` and `src/velosim-frontend`,
and open `Hunter.lnk`. It stands still from 11:40 PM to 7:00 AM and while the speed run, the nightly or the pull request tester holds its lock.

**Reading results.** `status.txt` for the counts, `findings.md` for failures to judge, `new/NAME/` for each one (`small.sv`, `about.txt`, `first.txt`),
`pending/` for those that wait for the shrinker, `hunter-log.md` for the lasting log. To judge a failure, work out the right value from the standard, and
ask slang and Icarus. A difference is often Verilator's fault. Correct the line in `log.tsv`, never in `hunter-log.md`, which is made from it.
Hunter closes a failure itself when a newer VeloSim no longer has it. Tell whoever works on VeloSim about its faults, with the small example.
A new fault of Verilator gets a program and a line in `tools/Hunter/verilator`, and the generator should avoid it.

**Trying a change.** Use a clone and copies of the reader and the front end that nothing else changes, and `HOME`, `--out` and `--work` of its own, with
`--count 150 --first SEED`. Changing the source folder during a trial makes every design fail, because the precompiled header no longer fits. Set `VFE`,
`READER`, `VERILATOR`, `VERILATOR_SOLVER`, `SLANG` and `WAVEDIFF` as `hunter.sh` does. Without `SLANG` the shrinker ends in illegal designs.
Without a solver every constraint seems broken.

**State on 2026-12-26.**
- Hunter on another PC (Jeff asked for it on 2026-12-27; that PC has Windows with WSL): `setup.cmd`, `setup.ps1` and `setup.sh` install it, `sync.sh` carries the
  finds, and `ROOT/settings` holds what differs between machines. See the README of `tools/Hunter`. The exchange was tried with two pretend machines and a local
  repository. On 2026-12-27 the
  setup installed everything in a new WSL distribution on Jeff's PC, in 15 minutes. The steps for Jeff are in `tools/Hunter/OTHER-PC.md`, with what was not tried. Jeff allowed the
  branch `hunter-results`, and it exists. `~/velosim-random/settings` on Jeff's PC makes it the one that collects (`SYNC=home`). A find went from
  there over GitHub to Jeff's PC and its verdict back. The trial distribution is deleted..
- Judged on 2026-12-27 after the move to 35b43c79: nothing is open. 1000013147 was fault 34. 1000012536 and 1000012905 were a race in the design (a task's delay of
  34 ends when a testbench with a period of 13 prints), 1000013132 was a design that is far too large, and the small example of 1000008167 had a rule that is wrong by
  itself. The generator, the shrinker and `hunter.cpp` are changed for these. Models with `g++-14` and with Clang, both C++26 and -O3, were tried by hand and print the same.
- Working hardware (Jeff asked for it on 2026-12-27): `Hardware.cs`, `Processor.cs`, `Storage.cs`, `Traffic.cs`, `Codes.cs`, `Numbers.cs` and `Chip.cs` in `tools/RandomDesigns/generator` make all kinds
  that Jeff said yes to, with random sizes and testbenches that know the right answers. The README of `tools/RandomDesigns` lists them. Two of ten designs of Hunter are such hardware (`hardware` in `hunter.cpp`).
  A new kind is a method in `Hardware` that writes the design with `Line` and the answers with `Fill`, takes each size with `Size`, and has a case in `Text` and in `Kinds`. Try it with
  Icarus first, then `compare` with all partners. `network` with `LINKS=1` works in VeloSim since 2026-12-28 (probe `laterblocks`).
- Designs where only Icarus disagrees are reported since 2026-12-27. The 174 logged before were tried again: 155 agree without the known faults of Icarus, 2 more are
  its faults too, 10 can't be read in the new words, and 7 couldn't be judged. None is VeloSim's fault.
  Nets with several drivers get a wrong value in Icarus (1000021767, 1000022317, 1000022423). The designs notice it themselves with `RULE`, and Hunter doesn't report it. If a new fault of Icarus turns up, let `AroundFaults` in `Simulators.cs`
  write it in other words, or add a line with `icarus` to `known.txt` of Hunter's output folder, and list it in the README of `tools/RandomDesigns`.
- Jeff asked for a break in the evening of 2026-12-26, except for Hunter ("keep up with hunter"): look at new finds at most once an hour, and hand
  VeloSim's faults with a small design to the coordinator. No large new features. Nothing wakes Claude by itself when Hunter finds something.
- Status windows of earlier runs stayed open. `hunter.ps1` now writes its number to `window.txt`, and older windows see that and close. They close
  after a stop too. If one stays open, press Q in it.
- Shrinker, repaired: the comparison dropped lines that begin with nine blanks from Verilator's output only, so `$display(0)` looked like a difference, and
  slang judged only designs that Verilator refuses. Now slang also has to take each result, if it takes the first design. Copy all of
  `tools/RandomDesigns` to run the generator elsewhere, not only its program, because it looks for `c_functions.cpp` beside it.
- 1000003594 was Verilator's fault number 46 in `tools/Hunter/verilator`. The generator still writes such a store in about one design of 600.
- Judged on 2026-12-26, see `log.tsv`: all that Hunter had made small by 8:45 PM. They are faults of Verilator (numbers 11, 13, 24, 26, 36, 46 and the new 47
  and 48), a race that the generator wrote (1000005192, 1000006005, 1000006111, 1000006722, 1000006886: a counter with `=` in `Timed.cs`, now `<=`), or streams that
  leave out bits, which is illegal or can be read in two ways (1000005331, 1000005443, 1000005890, 1000005988, 1000008007; `Streams.cs` no longer writes them).
  I had called these cured, because `--class` said "nothing".
- After a merge try each with
  `generator shrink FILE --against verilator --class` first: "same" means that it is gone. "nothing" means that the shrinker rejects the design, and says why.
  Until now it rejected each design with a function that sets its result bit by bit, so those were never made small.
- The seven finds of 2026-12-27 are fixed in the front end, with their neighbors, each with a probe: 1000008337 and 1000005838 (`constparts`: `T[1][3:4]`, a
  `localparam` structure with an unpacked array of packed rows), 1000012272 (`constparts` too: `T[i][1:2]` gave a wrong value without a word), 1000008987 and
  1000012401 (`typedrows`: a cast pattern with indexes or repetition for an array of arrays), undeclared nets
  inside an expression at a port (`innernets`: `m u((K));`), and 1000011118 (`instancelanes`: `m x[0:1](v[2]);`). What is left of them is listed in the front end's
  CONTINUE.md.
- The four of 2026-12-26 are fixed, each with a probe: 1000008167 (`queuedrecords`: `push_back` of a pattern for an unpacked array of packed
  structs lost the width of a member), 1000008257 (`enumrows`: `%p` of a row of an array of an enumeration), 1000008262 (`propertypaths`: `t.dut.u.b[0].f2` in a named
  property) and 1000005838 (`packedmembers`: a `localparam` structure whose packed-array member gets a pattern of its own). Hunter closes them itself when they are gone.
- New faults of Verilator: 49, 50 (`min with` rounds the elements of a `real` queue; the generator no longer writes it), 51, 52 and 53 (avoided too), and 54 (two shifts in a row by narrow variable
  amounts). The generator still writes 54, seen once in about 14,000 designs, because VeloSim should be tested with narrow amounts. It is right with -O0.
  The generator wrote 34 (a nonblocking store with `#14`, longer than the period) until 2026-12-27, seen once as 1000010987.
  55 (`5'(rows >> n)` for a packed array of rows) was known, and has a program now. The generator puts braces around the rows, which prevents it.
  Stores through a virtual interface now happen 4 after the edge, because others see them too early in Verilator (13, seen as 1000011111).
  56 (`(~x) >> n` with a small element `x`) is new, and the generator still writes it. 57 (`r >>> 32` of a negative number of up to 31 bits; seen as 1000013375) is wrong with and without optimization, and no longer written. 58 (undriven bits of `tri0` count as `z`; 1000014895) and 59 (a 0 in a copied wire counts as `z`) aren't written either.
  60 to 62 are from the evening of 2026-12-27 (1000016429, 1000017209, 1000015811). Hunter's `known.txt` skips 60 and 61, and the generator still writes 62.
  63 to 66 are from the same night (1000021127, 1000020961, 1000021386). `known.txt` skips 63 and 64, and the generator avoids 65 and 66.
- Open faults of VeloSim that Hunter found on 2026-12-27, handed to the coordinator with small examples: 1000018395 (`logic [79:0] y [2][3]` read through a virtual interface gives 0; a member
  of such a structure gives C++ that doesn't compile) and 1000017041 (`y[0] = '{f0:1, f1:'1}` with a map `y` that is an argument sets one bit of `f1`). Their fix is said to be in VeloSim f81465b5.
  1000019682, VeloSim's `==?` with constants, is fixed (front end PR 142, VeloSim PR 304). Of the finds after it none is VeloSim's: 1000024461 (fault 55), 2200060177 (63),
  1000024812 (58, a `pulldown`, which the generator now avoids) and 1000024966 (67, a clocking output that arrives too early). Nothing skips 67 yet; if it comes often, add it to `known.txt`.
- Since 2026-12-28 a rerun closes an open difference from Icarus only when Icarus agrees. Before, 1000023917 and 1000038813 were closed though they are still there; both are open again.
- The eleven finds up to the afternoon of 2026-12-28 are judged, on main 3b494f03. Four were VeloSim's and are fixed, each with a probe: 1000033111 (`portsigns`), 1000026771 (`nesteddefaults`,
  Verilator has this fault too), 1000030083 (`arrayconstants`) and 1000029882 (`inheritedarrays`). 1000025292, 1000027114, 1000027501, 1000028002 and 1000035434 are Verilator's faults, 1000023917 and 1000038813 Icarus's.
- VeloSim and Verilator print 4'd5 with `%-6b` as `101`, Icarus as `0101`. The standard leaves room, so this isn't counted.
  It no longer writes 17 for tables, 26 for classes in a module (methods that read signals run 4 after the edge), and what was left of 51.
- A small example can show another fault than the design did. 1000006438 did: it differed only in a line that Verilator still printed after `$finish` in the
  same time step, and its small example showed number 49. The generator now ends a run with `#1 $finish`. If in doubt,
  change the small example's cause in `t.sv` and see if the difference stays.
- About one design of 20 is illegal for slang (a clocked block that calls a task which waits, `unique case` without a match in a constant function, a few casts).
  Hunter no longer reports a difference from Verilator or Icarus for those, and counts them in its status as "different but illegal".
- Windows sometimes refuses to move a folder of the results for a moment. That lost four finds. `move_folder` tries for 5 seconds, and a start picks up what is left
  as `pending/*.part`.
- The generator no longer writes primitives that toggle at an edge (number 48), except with `--known-faults`.
- Hunter ended with 134 (an abort) at 1:22 PM and 4:11 PM. The reason isn't known: WSL keeps only ten dumps. Now `crash.txt` in the results and
  `hunter-errors.log` in `ROOT` get it. The clock and the search for merges had no guard against exceptions, and have one now. After a crash a search for merges
  went on for hours without its Hunter; `leftovers` in `hunter.sh` ends such programs.
- Hunter took a newer main only at the start of a run until now. The new check in `hunter.sh` (`newer`, `RENEW`) was tried with stand-ins for the build and
  for Hunter. It counts only after a stop and a new start with this `hunter.sh`, and has not been seen live yet.
- No small example yet: Verilator gives a random enumeration a value it doesn't have (seed 2200090005, `--with only,constraints`).
- Not seen live yet: the pause at 11:40 PM.
- Smart fuzzer: tried in three forms and stopped, because none reached more of VeloSim's generator on average than plain random designs do. Branches were counted
  with `-fsanitize-coverage=inline-8bit-counters`. The code and how to run it are in commit ef8eef6c, which the next commit takes out again.
  - Varying the choices or text of designs that reached something new, 3 threads, one run each: 71,957 branches against 74,028 in 12 minutes from
    nothing, and 1,315 new ones against 1,699 in 20 minutes from a full collection.
  - Three rounds of 15 minutes with 2 threads each, from the 77,707 branches that 8,729 random designs reach. New branches for plain random designs: 370, 288
    and 501. With more of the kinds and sizes that lately gave most: 305, 266 and 285. Varying small designs first: 403, 413 and 267.
  - Probably why (not measured): the generator already draws the weight of every kind anew for each design, so no kind stays rare, and what gives most changes from round to
    round. About 97% of the new random designs add nothing by then (measured), and most of the 416,662 branches may need language that the generator can't write, or
    other options of VeloSim. New kinds of code should help more. Faults per hour were not measured, because no form was ahead.

## Cache of compiled models (cloud thread "Cache compiled simulation models", issue 311)

Jeff asked for it on 2026-12-28. `velosim_build` and `velosim_cc` keep compiled objects in `objects` of the cache folder and reuse them in any folder.
User guide: `docs/model-build-time.md`, section "Reusing objects of other builds".

- `native/compiler/object_store.*` is the folder with its check, limit and trimming. `native/compiler/sha256.hpp` makes keys. `native/compiler/model_build.cpp` decides what is in a key:
  `prepare_runtime` (runtime and compiler), `describe_model` (what all parts share), `plan` (a part), `host_key` (other C++ files).
- A wrong hit is a wrong simulation. Whatever new thing can change an object must get into the key: a new compiler option of VeloSim, a file that an option reads
  (`reuse_of` switches the cache off for those it knows), a new kind of include in the generated header. When in doubt, compile.
- The key contains the preprocessed text of the model's preprocessor lines (`outline` in `<model>.pieces`), which shows changes in all headers. It costs 0.2 s per build.
- `balance` in `cpp_pieces.cpp` rounds the sizes of functions, so that a small change doesn't send others to different files.
- `native/compiler/generator_cache.*` keeps what `velosim_csharp_uhdm` (`tests/native/csharp_uhdm.cpp`) generates from designs of 2 MB or more. An option that isn't in one of its three lists switches
  it off. Add an option there only if the model depends on nothing but the option, its value and the file it names, and if it writes no other file. Messages of the generator must go
  through `tell`, or they are missing when a kept model is used.
- Tests: `compiler_object_store` (also the generator's key), `compiler_object_cache`. All other tests, the adapter and the speed run set `VELOSIM_CACHE_SIZE=0`.
- Not done, in the order of their use: names and a class layout that stay the same when a signal is
  added (today that compiles nearly everything again); moving code with `$display` texts out of the class, so that changing a text compiles one part.

## Wrong results and legal code that is refused (cloud thread "Find wrong results with random designs")

Goal: VeloSim gives the result that IEEE 1800-2023 demands, and runs all legal code. Wrong results come first. The front end part is in
velosim-frontend's CONTINUE.md. Most fixes need both repositories: merge the front end first, then VeloSim right after, never half a pair when the
midnight or the 4 AM run (Los Angeles) starts.

**Where things are.** The generator of C++ models is `native/compiler/cpp_codegen.cpp` with its `.inc` parts, the runtime is `velosim_verilated.hpp`. Text
formats: `gen_fmt_list` and `cpp_codegen_patterns.inc`. Processes and coroutines: `detect_coro_mode`, `VProc`, `VAlwaysGuard`. The kinds of code that random
designs contain are in `tools/RandomDesigns/generator`, one file per kind, listed in its README together with Verilator's known faults.

**Set up.** clang-19, ninja, cmake, z3 and Verilator 5.050 (built from source), .NET as in `global.json` of the front end.
Configure with `-DVELOSIM_BUILD_COMPILER=ON -DVFE_ENABLE_NATIVE_SIMD=OFF -DCMAKE_CXX_FLAGS=-march=x86-64-v3`; -O0 builds the reader in seconds.
Publish the front end with `dotnet publish csharp/src/Vfe.Cli -c Release -o DIR`. One design by hand:
`vfe-cs --single-unit --uhdm s.uhdm t.sv`, then `velosim_csharp_uhdm s.uhdm Vt.h --settle-reads`, then compile with `tests/native/csharp_host.cpp`.

**Method.**
1. Write a small design for one feature, or run `generator compare FROM TO --with only,KIND --size 0.3`. Compare with Verilator, also at -O0, and work out
   the right value from the standard. Verilator is often wrong.
2. Fix the cause for every case of its kind, not only for the example.
3. Add a probe: `tests/native/csharp_NAME.sv` and `.txt`, NAME in `csharp_registry.cmake` and in the long list of text probes in `csharp_packed.cmake`.
   It has to end with `$finish`. Run it with `-DVELOSIM_CSHARP_PROBES=NAME`.
4. Generate models with the old and the new version for all of Verilator's `test_regress/t` and all probes, compare the `Vt.h` files, and run those that
   differ. `docs` and the comments in `csharp_packed.cmake` say what a changed probe expects.
5. Before a merge: `ctest -E compiler_csharp_packed`, the front end's suites, and 60 designs of all kinds.

**State on 2026-12-26, evening.** Constant arrays, queues and maps run, also as `localparam` and static fields of classes; so do start values and keyed patterns for
arrays of queues and maps of arrays, `sort` and `reverse` of a row, functions that return fixed arrays of reals or text, and `q.max()[0].name()`.
Wrong results fixed on the way: `$size` and the like of a field of an object gave 0, a stream into a row (`{>>{b[1]}} = v`) wrote to other elements, and a
nonblocking stream into an array stored at once. 0 of the last 91 random designs differ because of VeloSim. Random designs reach 52% of the generator's lines, the
probes 76%.

New at night: class parameters that are arrays, reals or wide, arguments that are queues, dynamic arrays or maps of arrays, rows and slices of rows as values of queues
and dynamic arrays (`q = M[1]`), slices of rows read and stored, and whole arrays, rows and slices as sets in constraints. Wrong results fixed on the way:
`x inside {K}` in a constraint ignored the values of an array outside the object, a slice of a row read bits of one element, an argument `int m[string][2]` read 0,
and real constants made of those of packages were 0. The random designs have these too (`Rows.cs`, `Tables.cs`, `Reals.cs`, `Constraints.cs`).
99 of the last 100 designs of all kinds agree or fail in Verilator. The other, seed 920020 with `--with rows,reals,tables,constraints --size 0.3`, is a race that
the generator wrote: `#34` in a task ends at time 39, when the test bench prints. Both orders are legal. `Timed.cs` should avoid delays that end at a print.

**Stopped here on 2026-12-26 at night, at Jeff's wish.** Only faults that Hunter finds are still fixed ("keep up with hunter"), one pair of pull requests for each
batch, without going beyond their causes. The first four are above, under Hunter. Nothing is half done. When Jeff says to go on, go on with that race in the generator, then with the list of
refused code below from the top. A new kind of legal code gets a probe and, if Verilator can run it, a place in the random designs.

**How a few things work.** A row of a fixed array that a method or a stream takes is an array of its own (`read_by_method`, `row_shape`), and `ordered_row_` names the
copy that takes the place of the row afterwards. `call_item` reads one element of what a call or a search returns. `emit_later_unpack` keeps the values of a
nonblocking stream. An array query that can't be answered is an error (`refuse_unknown_queries`), never 0.

An argument that is an array of arrays is registered from the hidden variable `vfe.nested_formal.1` in `register_fn` and passed by `nested_argument`. `row_copy` is a
row or slice as a value, `solved_list` a set of a constraint, `member_values` a set of `inside` elsewhere.

**First two entries revisited, 2026-12-28.** Selected bits and elements on instance arrays work (`instancelanes`), and packed patterns
in constant arrays and structures work (`arrayconstants`, `packedmembers`). The remaining wrong result was `%p` on an element of an
unpacked structure array with a variable index. With two 4-bit fields of 7 and 8 it printed 120. The front end now keeps the type
on the conditional expression for this read. `gen_fmt_list` tries `flat_record_format` on a conditional, and `pattern_type` gets its
type. An ordinary conditional without a record type emits the same code as before. Probe `recordelements` passed on Linux with Clang 19,
including package constants and a 66-bit record. Pair with front end `codex/constant-record-print` and merge that first.
The next two refusals below both reproduce as written, with VFE_UNSUPPORTED_ARRAY_SHAPE and VFE_SEQUENCE_FORMAL.

**Legal code still refused in two-state models, next in this order.**
- functions that return arrays of arrays (`typedef int q2[$][2]; function q2 f()`), bounded queues as arguments (`int q[$:4]`)
- two-dimensional rows as values (`int q[$][2]; q = M[1]` with `int M[2][2][2]`), methods on slices (`M[1][1:2].sum()`)
- a module variable of an unnamed structure type with a queue inside, a slice of a random array in its own constraint
- a start value of a `rand` queue of arrays
- `q.find_first(x) with (...)[0].field`, streams with a range (`with [0 +: 2]`) as the target of a nonblocking assignment
- `d[4] = c` for maps of two-dimensional rows, maps of arrays in structures
- methods with a clause on an array inside a structure or queue row of an object, products over 128 bits in clauses
- `$urandom` inside constraints of `std::randomize`, defaults that need an earlier argument whose value calls a function
- `alias` with different ranges or signs, `localparam m = e.size()`

Four-state models refuse classes, queues, maps, dynamic arrays, delays, waits and forks. Jeff put that on hold on 2026-12-26: don't start it.

Fixed since then: a chain of more than eight registers in one time step (OpenTitan's late reset, see the midnight speed run below). 
A `release` in a clocked block settles the logic at once (`_force_settle`), which used up the marks of the clock edge (`_changed`), so what a later block of the same edge
stored with `=` reached nobody. The 4 AM run of 2026-12-27 found it (seed 72500052, only its two builds of VeloSim differed, because Verilator refuses its tristate net). Now
the marks are set again after the blocks, if one of them does more than compute (`settles_between`). Probe `releasededges`.
Sixteen other things at a clock edge were compared with Verilator in the same design: `fork`, events, mailboxes, methods through virtual interfaces, tasks that wait, functions
that store, `assign`/`deassign`, `randomize`, `kill`, assertion actions, clocking blocks, and forces of parts, elements and ports. Only releases had the fault. Events and
mailboxes differ from Verilator by the order of two blocks, which is free. Exported C functions and four-state models have not got it either. Not tried: VPI callbacks.

**Limits that ended silently (2026-12-27).** Jeff asked for each of them to report an error. Method: every depth limit of the generator was made switchable and lowered, one
at a time, over 3,843 designs. 46 of 104 could lose something without a word, the others only give up an optimization or refuse. Now:
- Walks over the design go `kDeepestCode` (20,000) levels down and then refuse (`too_deep`). A new walk that would *miss* something at its limit has to use it too.
- Loops of the running model end after `kMostRounds` (10,000) with `VSIM_NONCONVERGENCE` and exit code 1 (`never_settles`). Logic that feeds itself stopped after 32 passes, forces that
  follow each other after 32, a time step after 1,000,000. A default that a pass writes before the real value counts as a change, so after the old limit the values of
  two passes are compared as well (`keeps_values`, `vsim_rt::keep_values`).
- Front end: a vector whose range can't be calculated was one bit wide (`VFE_UNRESOLVED_RANGE` now), and `let`, sequences and properties stopped after 16 levels (`VFE_EXPANSION_DEPTH`).
- Left as they are, all with a message: the solver's budget, `$past` over 1,048,576 steps, constant functions over 500,000 steps, constant expressions over 256 levels, fields over 65,536 bits.
- Constraints that need an array of more than 1,048,576 elements: `randomize()` still returns 0, and a warning on stderr now says why (`velosim_solver.hpp`, `too_long_`).
- `keep_values` takes one argument per value, over a thousand in a large loop. Nothing in it may nest by that number (Clang stops at 256 nested folds), and it is only
  called through `vsim_rt::out_of_line`: inside the loop's function it cost the AXI crossbar 16% more instructions. No probe shows such a cost, so build the AXI crossbar
  of the benchmark designs and count its instructions after a change to settle loops.
Probes: `longsettles`, `manysettles`, `dividedsettles`, `neversettles_*`, `laterwidths`.

**Forces (2026-12-27).** A force of an array element, a real, a text or a field of a structure follows its expression now (`force_places_`, `force_exprs_`), as whole variables and parts of them did.
Stores with `=` to a forced field, and through a virtual interface to a forced signal, went past the force: `_hold_fields` and `hold_viewed` put the forced bits back. Probes `forcedplaces` and
`forcedfields`. A force of some bits after a force of the whole signal was lost, too (`_followsN`, probe `forcedbits`). Verilator 5.050 writes over the neighbors of forced fields, so don't trust it there. An instance with the name of the module instance around it (`b.b`) printed its path
instead of its signal (`resolve_concrete_iface`, probe `innernames`).

**Logic that reads objects (2026-12-27).** Two faults, found while testing the forces. A store with `<=` to a field, or behind a handle, woke nobody in the version that skips unchanged
logic (`wake_registers` marks what fired if `_nba_objs` isn't empty). Logic that read nothing but fields of objects counted as constant, because its reads list no scalar fields
(`reads_unlisted`). A block that prints compares the fields it reads (`fields_read`), so a message comes once per change; Verilator prints it on every pass. A block that only prints
and reaches a field through a second handle (`c.b.v`) or a method still runs only at the start. Probes `fieldwakes`, `objectlogic`.

**Later generate blocks (2026-12-28).** VeloSim refused each of Hunter's networks with `LINKS=1`: `row[y+1].col[x].w` from inside `row[y]`. The front end resolves such names now, see its
CONTINUE.md (`UhdmElaborator.LaterBlocks.cs`). The new probe `laterblocks` found a fault of the generator as well: when a delay such as `#(1 + P)` needs the scheduler, the first attempt ends
early, and `split_buses` then ran on items without code. That gave "a write to a split bus misses its pieces" for a wire driven in parts, or a crash in `drop_unused_clocks`.
`run()` now stops before it. 25 networks with `LINKS=1` agree with Verilator.

**Delays in `velosim_cc` (2026-12-28).** `velosim_cc` (the C++ front end, not the normal way through `vfe-cs` and the reader) refused `#1` in a loop, a condition or a task that waits, because it
never turned the scheduler on. It does now wherever the model gets the runtime files (`compat` in `main.cpp`). For a plain model, or with `--threads`, a note says which options make the
design work. `--calendar` keeps the old limits: ten tests in `tests/native` check them, so they use it. A delay with a point or a unit that is too long for the clock (`#18447s` at 1 fs) became
another number without a message in scheduled models (`literal_delay_overflows`); now it is refused. Still open: a delay that is calculated at run time and goes past 2^64 ticks wraps
silently (`VDelaySched::delay`, and the product with the ticks per unit). Four-state models still refuse such delays (Jeff: "Hold off"). Test: `compiler_scheduled_delays`.

**Stores into places inside functions (2026-12-28).** `drop_unread_variables` removes stores to variables of a function that nothing reads. The names that `cpp_codegen_places.inc` gives to elements
of nested maps and queues and to maps in structures look like such variables, so `y[1][2] = 5` for `ref int y[int][int]`, or `y.m[1] = 5`, vanished without a message when the function
didn't read the same element. `Sig::place` now marks them. Any new kind of name without storage of its own must go through `place_sig()`. Probes: `mappatterns` (also patterns for
elements of maps that are arguments or results, a front end fix) and `viewarrays` (arrays with several dimensions behind virtual interfaces, also the front end). Verilator 5.050's -O0
model of `views` in `viewarrays` crashes, so that text was checked by hand; so was `places` in `mappatterns`, which Verilator doesn't compile.

**Constants calculated by the reader (2026-12-28, Hunter's 1000019682).** `(24'd2048 <= (1'b1 ~^ 1'b1)) ==? 1'b0` was 1: `eval_const_4state` calculated each operand with its own size. It now passes the
size and sign of the expression down (`constant_in`, `constant_alone`, `compared`); callers that compare an item with a wider value give its width. It handles only the operators listed in
`only_constants`, others would fail in `self()`. Two more silent faults: `casez (a) 4'b????` matched any wider `a`, because `ext4_const` filled a sized literal's X or Z upwards (now only for
`ConstVal::open`, a literal without a size, or signed ones), and `===` beside `3'b01x == 3'b10x` took that for X although a known bit differs. Probe `constantsizes`: 90 random expressions as constants,
variables and parameters. Verilator 5.050 extends signed items of `inside` although another item is unsigned, doesn't extend a signed X or Z, and folds `casez` in constant functions without the
width of its items: there VeloSim follows the standard.

**Imports and hidden names (2026-12-28).** Fixed in the front end alone; the probes `importlocal`, `importbodies`, `importrules`, `hiddennames` and `calledscope` are here. They need
a front end from that morning or newer (its CONTINUE.md, "names and scopes"). Verilator 5.050 differs in one line of `importrules`: with `import c::*; import a::t_t; export *::*;` it exports
c's t_t, although the single import goes first. It also calls some functions of `importlocal`, `importbodies` and `hiddennames` not constant, so their values were worked out by hand.

**Patterns in parentheses and in comparisons (2026-12-28).** Random design 72600319 of the 4 AM run: `cb.r <= ##1 ('{f0:a, f1:b});` got a wrong value without a message, as did every pattern
in parentheses, and `s == s_t'{a:1, b:4}` with items of other sizes. Fixed in the front end alone; probes `parenpatterns` and `patterncompare`, which need a front end from that day or newer.
The other two designs of that run are Verilator's faults: 72600111 (its build with -O0 agrees with VeloSim) and 72600224 (a weak driver, `assign (weak0, weak1) n = en ? d : 'z`, gives nothing at
time 0 beside a supply driver that is off: with en = 1 and d = 094 it shows n = 000, and `=== 1'bz`).

**Arrays of objects in logic that feeds itself (2026-12-28, Hunter's 1000029882).** `assign w = f(x);` where `f` reads and writes an array of an object became a settle loop that compared the object's
`f_f11` in the model: C++ that doesn't compile. `Arr::in_object` marks such arrays, and `outside_model` keeps them out of the comparison, as an object's other properties always were. Static
ones belong to the model and stay in. Probe `inheritedarrays`. A `$display` in such a function prints several times before time 0 is settled, where Verilator prints once; that was so before.
Probes for faults of the front end alone, fixed the same day (see its CONTINUE.md): `portsigns`, `nesteddefaults`, `arrayconstants`. They need a front end from that afternoon or newer. Verilator 5.050 gives a
nested structure the default as a whole and refuses a structure type as key, so those lines of the last two were worked out by hand.

**Open differences.**
- `release` of a variable that `always_comb` drives: VeloSim shows the driven value at once. By 10.6.2 it keeps the forced value until the block runs again, as in Verilator.
- An array that one `always_comb` block shifts after an earlier store to it (`k[0] = a; for (...) k[n] = k[n-1]`, downwards) settles to the end in VeloSim, while the standard keeps old values.
- Refused with an error: a force of a field over 64 bits (`unsupported force/release target`), a force with a list as target or in a class that follows variables, `let` in constant
  expressions, `localparam` with 5,000 elements by replication, a field `int a[70000]` in a structure.

## Arcilator as an extra opinion (cloud thread "Check VeloSim against Arcilator")

Jeff asked for it on 2026-12-28: a trial of Arcilator, CIRCT's simulator, as one more reference for the random designs, and how good it is. Plan and results:
issue 310. How it works, how to install it and what it can't check: "Arcilator as one more opinion" in the README of `tools/RandomDesigns`. The code is
`Arcilator.cs` there, C# like the rest. Nothing of Arcilator is copied into VeloSim.

- Hunter uses it on its hardware designs since 2026-12-28 (Jeff: "Do both"), where VeloSim and Verilator agree: `arcilator` and `judge` in `hunter.cpp`. `hunter.sh`
  calls `setup.sh arcilator` at every start, which downloads the release into `ROOT/programs/circt-VERSION` when it isn't there and checks its checksum, and sets
  `CIRCT`. No administrator rights: z3's library comes from Ubuntu's package and goes into the release's own `lib`. For a newer release change `CIRCT_VERSION` and
  `CIRCT_SUM` in `setup.sh`. Otherwise nothing uses Arcilator unless `--against` names it and `CIRCT` is set.
- To test that part, plant a fault: a folder with links to the programs of the release, but `circt-opt` a script that calls the real one and then, when `-o` names
  `*.again.mlir`, turns `icmp uge` into `icmp ugt` and `icmp ult` into `icmp ule` with sed. With `CIRCT` set to it, `hunter --count 30 --first 6000000` finds 6000015, shrinks it (up to 20 minutes) and
  reports it. Started again with the real `CIRCT` and without `WORK/cases-ran-on`, it moves it to `done/`, and without `CIRCT` it leaves it in `new/`.
- To judge a difference: `generator arcilator FOLDER` names the output, the module and the time. Work out the right value from the standard and the testbench, ask
  Verilator and Icarus. Every difference so far was a fault of Arcilator, of CIRCT, or of the first versions of this tool, and none was VeloSim's.
- To see a fault of the rewriting: `FOLDER/arcilator/MODULE.mlir` is what CIRCT made of the design, `.one`, `.two`, `.three` and `.again.mlir` are the steps after it.
- After a new release of CIRCT, try the two faults in the README again. If they are gone, take out the rule for `llhd.sig` in `Build`, and `DeclaredContents`.
- Found on the way and repaired on 2026-12-28 (Jeff: "The slow clocks first, then Hunter"): testbenches that make the clock with waits,
  `repeat (n) begin #5 clk = 1; #5 clk = 0; end` instead of `always #5 clk = ~clk`, ran 2 to 14 times slower. There were two causes:
  - `plan_copies` (`cpp_codegen_loops.inc`) gave up for every design with a process that waits (`use_coro_`), so every nonblocking store to an array went through a
    queue. It now goes over the launched processes too (`coro_launch_items_`). An array that a waiting process stores directly stays on the queue, and so does everything
    in models that are saved or traced, or that have clocking blocks. A process that reaches objects ends the plan as before.
  - The scheduler needed about 700 instructions per wait. `VDelaySched::process_alone` and `run_process` (`velosim_verilated.hpp`) now go straight on with the process
    when nothing else is due at that time, and `VCoroHandle::wait_again` saves the counting of references. The generator emits them in `eval` beside `clock_alone`.
  Probe: `waitingclock`. When you change one of them, run it with `VELOSIM_CHECK_SETTLE` and both values of `VELOSIM_SETTLE` too. Its expected output equals Icarus 12's
  but for the last line, which Icarus doesn't print after `$finish`. Verilator 5.050 prints other values for this design; why wasn't looked at.
  What remains: a wait still costs about 50 ns per clock cycle, which small designs feel (RV32I, FIR-direct: about twice the time of an `always` clock).
- The speed trial: `/mnt/project-files/arcilator/speed` of the project (the designs, `build.sh`, `clk.sh`, `time2.sh`).
- `shrink --against arcilator` works, but one try takes seconds, so an example gets small only with a long `--limit`.
- Not tried: native Windows, Mac, designs with imported C functions.
- Ideas that weren't started: running more designs by rewriting vectors whose parts depend on each other, and Arcilator's own waveforms for internal signals.

## The midnight speed run (thread "Build the nightly speed benchmark")

Goal, in Jeff's words: beat Verilator core for core, one thread, two-state, on programs that run long enough.

**What runs.** The scheduled task `VeloSim-Speed-Midnight` on Optiplex7090 runs `tools/SpeedBench/speed.py` in WSL, folder `/home/jeffd/velosim-speed`, from 12:00 AM and
ends by 3:45 AM Los Angeles. It fetches both mains and runs the copy of `speed.py` that it finds there, so a change to it only needs a merge. It may push to the branch
`speed-results` and nowhere else. The README beside the script describes the options and designs. The front end is published, so the run uses the native `vfe-cs`.

**Reading a night** (branch `speed-results`): `attention.md` lists wrong results, failures, slowdowns, waveforms that differ and designs behind Verilator, with hot spots and the
merges since the last good night; `latest.md` has every number, `nights/` the older ones. `/mnt/project-files/speed/nightly-tools/to-look-at.py` (the project's shared
folder) prints only entries that `looked-at.txt` there doesn't answer yet. Add a line there for each one you deal with.

**Waveforms.** Both wavediffs compare them. If they differ, Verilator is built again with `-O0`, because its optimizer changes values that nobody reads. What is still different and
legal is named signal by signal in `tools/SpeedBench/known_waves.yaml`. Never list a whole design there. Caliptra's test bench tosses a coin, so it gets seed 50 (`SEEDS`).

**Compare the plain model too.** A model with waveforms, saved state or readable signals keeps variables that the fast model folds away or divides, so it can be right while the fast
one is wrong. BlackParrot was wrong that way from December 25 to 27, and neither the waveforms nor `compare_state.py` showed it. Always compare the printed output and the number of cycles
of the plain build with Verilator's as well. To find the place, build with `-DVELOSIM_CHECK_SETTLE`: its table names every stored value, so a dump per cycle
can be compared with the waveform of the traced model.

**The fault of BlackParrot** (probe `loopregisters`). All logic is generated twice, and `split_buses()` divides vectors between the passes. A loop that selects from a wide wire is
written out turn by turn, so that each bit it sets can be a variable of its own. In the second pass that wire was known to be a register, the loop was no longer written out, and
stored into the undivided vector, which nobody reads. So it was dropped. `written_out_` in `cpp_codegen_loops.inc` keeps the choice of the first pass. After the second pass a
write to a divided vector that misses its pieces is now an internal error. Any choice that depends on what the first pass learned can fail the same way.

**Fixed on 2026-12-27: a reset arrived late in OpenTitan.** At time 10,035 the clock and `rst_ni` fall together, and the reset goes from flop to flop within that time step. The
flops at its end (`dst_fsm_cs`, `dst_ack_q` in `u_rstmgr_aon.u_d0_i2c0.gen_rst_chk`, for example) followed at 10,040: 438 values were wrong for five time units, the text wasn't.
Cause: `eval_p0` stopped after eight rounds of clock edges in one time step and left the rest to the next evaluation, without a message. OpenTitan needs nine. Models with and without
waveforms had it. Now it goes on until nothing changes, and stops with `VSIM_EDGE_NONCONVERGENCE` after 10,000 rounds (`kMostRounds`), Verilator's limit. Probe `longresets`
(40 flops in a row, and ripple counters). Checked on OpenTitan at `-O0` for those flops of one block, and in full by the midnight run of December 28: 884 differences became the
eight legal values at time 0. Since December 29 `known_waves.yaml` names those eight signals, at time 0 only, so any difference listed for OpenTitan now is new. Before, each run of it
also spent 40 minutes on a Verilator model with `-O0` that didn't finish on the PC. If a design now stops with that message, its clocks really never settle, or it needs a look at why.
When counting instructions to compare two versions, set `VELOSIM_SETTLE=plain` and then `checked`: otherwise each run picks one by measuring time, which looked like 10% here.

**Caliptra's generator was stopped after 600 s in the night of December 29.** It normally took 520 to 550 s on the PC, and all builds were slower that night. It had taken 112 s until
December 25: since then `process_reaches_objects` runs for the code of all logic, not only of processes, and went through every signal and every coroutine of the design each time. Now it
does so only if the code holds a call that they matter for (`_checked_instance(`, `VProc::spawn(`). Cloud: 300 to 156 s, with byte for byte the same code for all 35 designs. What runs once per
item must not loop over `sigs_`, `items_` or `started_code_`. To find such a place, take gdb backtraces of all threads of the running generator (`thread apply all bt`); the main thread only waits.
STILL OPEN: the order of captured variables in a fork's frame changes with the length of the output path (probe `forkrefs`, with and without this change). Results are the same, but the
text of the model isn't, so a cached object may not be found. Something there is ordered by memory address.

**State on 2026-12-27.** Work pauses at Jeff's wish after this night. The Claude check at 1:10 AM only finds causes and reports them, and changes nothing for speed, until Jeff goes on.
Then: XiangShan and AXI-Crossbar (both about 0.91 of Verilator's speed) and HammerBlade (0.39) are behind Verilator. The night of December 27 ended at 3:40 AM with the
native front end (small designs elaborate in under 0.05 s instead of 0.9). C910 got no turn. NVDLA's waveforms aren't compared, because Verilator's model with
waveforms needs more than its 900 seconds (`LIMITS["verilate"]` in `speed.py`; 1,800 should do). `/mnt/project-files/speed/ideas.md` lists what was tried and what is open.

## The nightly and the pull request tester (thread "Set up nightly 3 AM regression")

Both run on Jeff's PC, Optiplex7090. Their scripts are only there and not in this repository, so back up the two `scripts` folders and the two
`launch.ps1` before you change anything. They need no tokens. All times are Los Angeles.

**The nightly.** The scheduled task `VeloSim-Nightly-Regression` starts `J:\dev\velosim-nightly\launch.ps1` at 4:00 AM, which runs the programs in
`scripts` one after another. The commits of both mains are fixed at 4:00 for all of them, and nothing is tested if neither changed. Work is in
`~/velosim-nightly` in WSL Ubuntu-24.04 (`runs/STAMP-main` for one night) and in `J:\dev\velosim-nightly\windows`.

| Program | What it does | Over by |
|---|---|---|
| `nightly.py` | Linux: builds, front end tests, compiler tests, probes, contracts, Verilator campaign, UVM, other native tests | about 5:15 |
| `windows.py` | Native Windows: build and ctest | about 5:25 |
| `random_designs.py` | Six minutes of random designs against Verilator | |
| `compare.py` | Output of the benchmark designs against Verilator's | 6:05 |
| `proofs.py` | `tools/RewriteProofs` and `tools/SkippedLogic`; the full table only when code it covers changed | 6:20 |
| `native_program.py` | Publishes the native `vfe-cs`, on Linux and then on Windows, and compares its output with that of `vfe-cs.dll`, which the rest of the night uses | 6:33, 6:43 |
| `fuzz.py` | `tools/fuzz/nightly.py` for the time that is left | 6:55 |
| `news.py` | Compares the night with earlier ones | |

A program that starts late gets less time or is left out, and says so. Most of them can be tried by hand without touching the report: see `--help`.

**Reading it.** `J:\dev\velosim-nightly\reports\news.md` lists only what is new, and `news.json` has `wake: true` when somebody has to look. All details are
in `latest.md`, one line per step and night in `history.txt`, and the times in `launch.log`. Known findings are in `~/velosim-nightly/proofs.json` and
`native-program.json`; what is listed there is only counted. A probe that only timed out was usually slowed by other work: run it alone first
(its command is the first line of `runs/STAMP-main/logs/packed/NAME.log`). `bigregs` is the slowest, with a limit of 360 seconds for its C++ compiler.

**The speed run.** `VeloSim-Speed-Midnight` starts `tools/SpeedBench/speed.py` at 12:00 AM. It stops by 3:41 and pushes only to the branch `speed-results`.

**The pull request tester.** docs/pull-request-tests.md says how to ask it. The task `VeloSim-PR-Tester` starts `J:\dev\velosim-prtest\launch.ps1` when Jeff
signs in to Windows. `status.txt` there says what it is doing, and `results` has every answer. To stop it, create a file `stop` there; to start it, run the task.
Only comments of jeffadickson count. Comments that a cloud session posts are altered on the way and don't work. For those, stop the tester, run
`prtest.py --once "VeloSim#12 with velosim-frontend#34 windows"` in WSL, which posts nothing, and start the task again. Hunter stands aside while it runs.

**Refused random designs.** The line of the random designs says who refused how many, and `random/refused.txt` of that night has each reason. On December 27 all 61 were
Verilator's: 29 refused, 10 with C++ that doesn't compile, 18 without a constraint solver and 4 with a broken constraint. The step has `z3` on its path since then. The four that
could have been illegal code are legal: slang takes them, the casts are explicit, and the array has as many elements as the overridden size.

**State on 2026-12-27, morning.** The first night with the whole chain ran on time, with VeloSim 6b4e2aa and front end b5d79d4. The proofs' full table took 19 minutes.
All steps were clean except for one random design, seed 72500052, which VeloSim 17ba699 still gets wrong. The model's two versions of its settled logic differ:
`VELOSIM_SETTLE=plain` against `checked`, and `-DVELOSIM_CHECK_SETTLE` stops at `s35_oh`. In the small example only the cycle of a `release` is wrong, for an output that reads
an interface signal, which depends on a variable that a C function writes. Verilator refuses the design. It went to the thread "Find wrong results with random designs". Repeat it with
`generator nightly --first 72500052 --count 1`. Work pauses here at Jeff's wish; the nightly goes on by itself.

**Next.**
- Look at `news.md` after each night. The next one should show the fix for BlackParrot in the midnight run too.
- `/test drivers` hasn't been tried on a pull request yet.
- The scripts of the nightly and the tester are only on the PC. Jeff may want them in a repository.

## C++26, LogForge and RailwayForge (cloud thread "Use LogForge and RailwayForge across VeloSim")

Goal (Jeff, 2026-12-27): the front end and the emitted code send their messages through LogForge and use RailwayForge where something can fail. RailwayForge's C++ headers
need C++26, so Jeff decided to move the emitted code to C++26. Vector types (`std::simd`) and other C++26 features in models, and loop hints, belong to the thread
"Speed up models with vector instructions".

**Step 1, the language switch (PR 277).** Everything that compiles a model says `-std=c++26`: `main.cpp` (`velosim_cc --build`), the probes, the adapter in
`tools/M10Qualification`, the speed run, Hunter, the random designs and the proofs. What only compiles Verilator's models stays at C++20, as Verilator itself asks for. The
old SDK of `src/VeloSim.Core` and its tests are unchanged. The compilers that work are in `docs/model-build-time.md` under Compilers: Clang 19 or GCC 14.
- Hunter's models with g++ need `g++-14` or newer, which Jeff's PC has. Without one Hunter builds those designs with Clang.
- To check a change of compiler settings, build the same `Vt.h` twice and compare `objdump -d` without addresses. For C++20 against C++26 it is equal on 15 designs.

**Step 2, LogForge (this commit).** `docs/messages.md` says how it works, what `VELOSIM_LOG` does and what it costs. The front end's part is in velosim-frontend's CONTINUE.md.
- LogForge is copied unchanged into `external/LogForge` (C++, commit 1304ab9) and, in the front end, `csharp/external/LogForge.StaticLogger` (see its README for the commit).
- New text for the user goes through `vsim_log` in the runtime, in generated code and in the tools, never straight to `std::cerr` or `stderr`.
- Nothing in `velosim_log.hpp` may be inlined into model logic: inlined, it cost up to 0.6% more instructions per cycle.
- Since LogForge PR 2 (cbd7559), its own thread makes the JSON text, and `WhenFull::Wait` loses nothing. A sink in the calling thread (`SinkThread::Caller`) makes the call build the
  whole record again, so with `VELOSIM_LOG` there is none, and `message()` prints itself.
- `Printed` in `velosim_messages.cpp` keeps its queue and thread in front of LogForge: without them the simulation of a program that prints 2 million lines takes 1.7 to 2.2 s
  instead of 0.4 to 0.5. LogForge's queue stays at 65,536 records here, so that a crash, which leaves it 0.3 s, still gets them written.
- PR 290 was tested on Jeff's PC on 2026-12-27, Linux and native Windows: 1,829 tests, all 750 probes, 10 runs with 2 million lines in order.
- LogForge 1304ab9 (its PR 3) is in: with `VELOSIM_LOG=tcp://...` and no viewer, a model tries once in 5 s instead of twice for every record, at most 3 s each time. Checked on Linux with a
  viewer that doesn't accept: 50 lines end after 3.0 s, 2 million after 5.3 s; to a file, 2 million lines take 2.5 s, all in order. Not run on Windows here; LogForge's own tests passed there.
- LogForge's PR 4 (C interface, Rust on top of it) waits for Jeff. VeloSim doesn't need it.

**LogForge refresh, 2026-12-28.** The copy in `external/LogForge` is now exactly `sdks/cpp/include/logforge.hpp` at 7a9765f (PR 8).
Reconfigure CMake after copying it. The tools link it and `model_build.cpp` also embeds it for generated programs. No simulation code changed.
Keep `WhenFull::Wait` and the caller-thread sink for stderr without a log. The limit of 65,536 records still applies, but the new 4 MiB limit usually comes first.
TCP now has a separate sender. A full sender queue can still make the writer wait. See `docs/messages.md`.
Linux Clang 19 smoke test of `velosim_messages.cpp` with a warning, 100,000 numbered prints and an error gave identical stdout and stderr with and without
`VELOSIM_LOG` and all 100,002 JSON records in order. Run `compiler_messages` to check the embedded copy and end with a fatal error.
The matching front end branch explicitly keeps its stderr sink on the caller. Test both together with `/test windows` on the PR, and check the reported SHAs.

**Step 3, RailwayForge (this commit).** What reads or writes a file in a model's runtime or in `velosim_coverage` gives a `vsim_log::Result<T>` (`velosim_files.hpp`): `$readmem`,
`$writemem`, coverage data and learned groups. Nothing in the simulation loop uses it.
- `velosim_railway.hpp` is RailwayForge's `Result` as one file, written by `external/RailwayForge/flatten.py <checkout of RailwayForge>`. Don't change it by hand. The script makes two
  changes: the reasons of deleted functions and the `std::expected` functions are there only for compilers that know them (Clang 18 with GCC's library doesn't).
- `settle()` reports a failure and returns false only for errors, so a warning keeps the simulation going, as before. Exit codes and texts of old messages didn't change.
- New messages: `$writemem` of an associative array to a file that can't be written used to say nothing, and so did a full disk. Test: `tests/native/messages.cmake`.
- Left as they are, because they already report and stop: `model_build.cpp` and `main.cpp` (exceptions caught in one place), saved models, `$dumpfile`.
- Check a change with `tests/native/readmem_tests.cpp` under Clang 18, 19 and GCC 14. Installing g++-14 makes Clang use its library, so remove it again afterwards.

Checked in the cloud: quick tests, contracts, 18 UVM test benches, all 728 probes. Next: the native Windows run on Jeff's PC for steps 2 and 3, then the merge, and ask Jeff about
the LogForge changes above.

## Vector types and loop hints (thread "Speed up models with vector instructions")

Jeff asked on 2026-12-27 for C++26 in the emitted code, above all `std::simd` types "so that we know what it's doing", and for loop hints to be measured again.
Models are compiled as C++26 since pull request 277.

**What there is.** `native/compiler/velosim_simd.hpp` has the names of `std::simd` as `vsim_simd`: the real one with GCC 16 on x86-64, otherwise a small version of our own, because
Clang, Apple's and Microsoft's libraries and every ARM compiler lack it. Users: `differing_bytes` in `velosim_verilated.hpp`, `Wide::Block`, and "Loops as vectors" in
`cpp_codegen_loops.inc`, which writes loops that calculate over arrays eight elements at a time. Models without the runtime headers get the header pasted in (`own_simd`). A checkout on Windows has CRLF line ends in embedded files,
so drop `\r` before searching such a text; `own_simd` is the only place that searches one. To try it on Linux, add the CRs to the header and run `compiler_codegen`.
When a library gets `std::simd`, only the test at the top of the header has to change: then compare speed, because the header's own version was tuned (`products`).

**Numbers and the list of other C++26 features** are in docs/model-cpu-setting.md. Clang stays the compiler for models. The unroll hint is only for loops that select bits at a place
that depends on the counter (`gains_from_unrolling`).

**To check a change here:** probes `vectorloops` (checksum from Verilator 5.050), `countedloops`, `partloops`, `widework`. Build the model of `vectorloops` also with GCC 16 `-std=c++26`,
`-march=x86-64-v3`, `-fsanitize=address,undefined` and for ARM (`clang++ --target=aarch64-linux-gnu -static`, run with `qemu-aarch64`). GCC 16 and Clang 23 come from conda-forge where apt.llvm.org is
blocked. Then time all designs of `/mnt/project-files/speed/designs` in turns, not only those with loops: the first version was right and made FIR-bank 16 times slower, because `stores_array`
took a vector load for a store and the delay lines lost their second array.

**Open ideas, none started.** Loops with `if` as a choice (`select`), loops over fields of records, comparisons that count hits. Of OpenTitan's 402 loops none has a vector form yet, and of Caliptra's 21,893 only twelve.

## Models on the GPU (cloud thread "Run fuzz tests on the GPU")

**Why.** Jeff (2026-12-27) wants the GPU target to work for Hunter, on the Intel GPU of Optiplex7090 ("old intel gpu. but still i would like to get it going for
fuzzing"). That GPU offers WebGPU (seen in the desktop app's browser: vendor intel, architecture gen-9, 2 GB buffers).

**What there is.** `native/gpu/model` turns the generated C++ of a model into a WGSL shader through LLVM IR. `native/gpu/README.md` has the commands, the limits and what
each file does. `velosim_csharp_uhdm --gpu-test` writes the test program. Without that option generated models are byte for byte what they were (104 models compared).

**What is checked** (software GPU llvmpipe in the cloud, 64 instances, 200 cycles, compared with the same test on the processor):
- Hunter's working hardware: `machine`, `sender`, `receiver`, `fft`, `times`, `queue`, `cache`, `ram`, `simple`, `pipeline`, `access`, `registers`, each as the top module: all the same.
- Random designs of kinds that hardware has, without the line `initial #1 if (K... !== ...)`, which is a coroutine: of seeds 200 to 270, 57 of 71 run and are
  the same. Of the others 5 use `real`, 1 calls itself too deep and 8 are too large. No wrong value was seen.
- `gpu_batch`, `gpu_model_ops`, `gpu_model_design`.

**What comes next.**
1. Done on 2026-12-27: on the PC's Intel UHD Graphics 630 through Vulkan `machine`, `simple`, `pipeline`, `cache` (up to 65536 instances) and `checked` (1024) give the processor's
   results. The table is in `native/gpu/README.md`. It is 1.3 times all twelve threads for `simple` and 0.4 times for `cache`; together
   with them it doubles the work for `simple` and slows the threads by a third. Not measured: what that costs Hunter.
   The program was built with Clang on Windows: `clang++ -std=c++20 -O2 -DVELOSIM_GPU_HAS_WGPU=1 -I prefix/include native/gpu/model/*.cpp` and an import library made from
   the DLL's exports. Files: `J:\dev\velosim-gpu-try` and `~/velosim-gpu-try` in WSL. Jeff allowed the download of wgpu-native there.
2. Done in the cloud: `generator gpu` (tools/RandomDesigns, `Gpu.cs` and `GpuRuns.cs`) tests the simple processor against the pipeline with random programs, repeats failures on
   the processor and saves them; a planted mistake (`--mistake`) is found. Hunter's thread agreed to this split and connects it to `hunter.cpp` itself, with Hunter's pause and
   locks. Tried on the PC from WSL with the Windows program as `GPU`: the planted mistake is found (first wrong cycles the same on both), four correct designs pass. It was slow
   with 16384 copies, so the default is now 1024 copies for 300000 cycles. A design needs about 40 s before its GPU run: two compilers 28 s, the shader 9 s, front end 2 s.
   With 1024 copies the GPU then did about a third of what all twelve threads do, and it slowed them down.
   `velosim-gpu-model --registers N` keeps the N busiest words of an instance's memory in registers during a call. It runs the test in the interpreter for 1000 cycles
   to find them, takes only words whose address every instruction names, and stops an instance (`Stop::Register`) if another address leads to one; then all run again without registers. On the software GPU 128 registers double the speed. The test has to be
   compiled with `-O3 -fno-vectorize -fno-slp-vectorize -fno-unroll-loops -mllvm -inline-threshold=1000000`, or the model's functions get its address as an argument. In the
   cloud all results stay right (cpu seed 5, 256 instances, 2000 cycles). A cycle of that design needs 173 reads and 116 writes, 157 and 115 with everything in line; the
   64 busiest words take 63% of all uses out of the memory, 128 words 84%. More are possible, but a GPU has only so many registers. 
   Measured on the PC on 2026-12-27, 1024 copies, million cycles a second: seed 5 from 12.1 to 17.4, seed 1 from 14.6 to 29.2 with 64 registers. Twelve threads do about 37 (one
   thread 3.6, times 10.3 as measured for `simple`), and they get a third slower while the GPU runs. So the GPU doesn't replace the processor on such designs, and Hunter doesn't use
   it unless somebody turns it on. Jeff decided that on 2026-12-27: `on_the_gpu()` in `hunter.cpp` runs one design after another while `OUT/gpu` exists (G in the status window),
   and `gpu_program()` in `hunter.sh` builds the Windows program with the files in `J:\dev\hunter\gpu-program`. The README of `tools/Hunter` says how it behaves. More than 64 registers are refused: with 112 seed 5 was wrong in 1016 of 1024 copies on Intel's driver without an error, and right on the software GPU.
   A quicker GPU of its own, with its own memory, would change this; so would designs with little state (the state machine ran at 209).
   Next kinds: cache against a plain memory, queues, dividers.
3. Trial of 2026-12-28 (Jeff: "ah so now we need a verilog based test executive"): `native/gpu/executive`, described in `native/gpu/README.md`, with the test `gpu_executive`. The
   queue between two clocks of seed 3 (`hardware:fifo`) can't run on the GPU with its usual testbench (the tool stops at "a loop with two entries" in a coroutine). With the
   executive all 1024 copies equal the processor on the software GPU, 880 find the planted mistake within 5000 steps, and a failing seed fails at the same time in an ordinary
   simulation and in Icarus. Software GPU: 1024 copies 37, 2048 copies 39 million steps a second; one processor thread does 18. Not measured on the PC's GPU yet.
   **Next step** (skipped on 2026-12-28 because Jeff's usage ran out): measure it on the PC's GPU, not between 11:50 PM and 7 AM. In WSL, from the repository, with `velosim-gpu-model.exe`
   built from main as described under 1 and the wgpu DLL beside it:
   ```sh
   E=native/gpu/executive; mkdir -p /tmp/e
   $VFE --single-unit --top-module queue_test --param BROKEN=0 --uhdm /tmp/e/s.uhdm $E/test_executive.sv $E/queue_test.sv
   $READER /tmp/e/s.uhdm /tmp/e/Vt.h --gpu-test /tmp/e/t.cpp --gpu-clock clk --gpu-reset rst --gpu-seed seed --gpu-fail fail --gpu-count checks --gpu-keep failed_test,failed_at
   $CXX -std=c++26 -w -O3 -march=native -I native/compiler /tmp/e/t.cpp -o /tmp/e/processor
   $CXX -std=c++26 -w -O3 -DVELOSIM_ON_GPU -fno-vectorize -fno-slp-vectorize -fno-unroll-loops -mllvm -inline-threshold=1000000 -S -emit-llvm -I native/compiler /tmp/e/t.cpp -o /tmp/e/t.ll
   /tmp/e/processor 1024 5000 1 /tmp/e/p.txt; time /tmp/e/processor 64 300000 1 /tmp/e/x.txt       # one thread; also twelve of them at once
   velosim-gpu-model.exe t.ll --backend vulkan --instances 1024 --cycles 5000 --registers 64 --results g.txt    # must equal p.txt but for line ends
   velosim-gpu-model.exe t.ll --backend vulkan --instances 1024 --cycles 200000 --registers 64                  # speed; also 2048, and --registers 0 and 32
   ```
   The same with BROKEN=1 must find the mistake in most copies. If the GPU is slower than twelve threads here too, turning ordinary testbenches with delays into state machines
   isn't worth the work: that is a large change in the translator, and copies that wait for different things slow a GPU down further.
   Ask Jeff before making more of it (more designs, `generator gpu --with hardware:fifo`, delays as state machines).
4. Ideas: `real` in software; big helper functions once in the shader instead of at each call; coroutines as state machines.

**Trying it in the cloud.** `export VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json`; wgpu-native from the PyPI wheel wgpu 0.19.3 (`wgpu/resources`, library renamed to
`libwgpu_native.so`, headers in `include/webgpu`); configure with `-DVELOSIM_BUILD_GPU=ON -DVELOSIM_GPU_WITH_WGPU=ON -DVELOSIM_WGPU_PREFIX=...`. llvmpipe needs 3 GB for
a shader of 1.2 MB with its calls in line, so don't run four of those at once.
