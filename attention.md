# To look at after the speed run 2026-12-26

13 open. The run is still going.

- **Caliptra** wrong result since 2026-12-26, last run 2026-12-26: check: output differs: ' >>> SoC: Ready for Fuses deasserted after polling 1 times', Verilator '* TESTCASE PASSED'
- **BlackParrot** wrong result since 2026-12-26, last run 2026-12-26: check: 5420 cycles, Verilator 5481
- **HammerBlade** wrong result since 2026-12-25, last run 2026-12-25: check: output differs: 'spmd_testbench.clock_gen with cycle_time_p 1000', Verilator 'MACHINE SETTINGS:'
- **XuanTie-E902** waveforms differ since 2026-12-26, last run 2026-12-26: 0 tb.x_uart_mnt.sout_flop 1 != 0
- **HummingbirdV2-E203** waveforms differ since 2026-12-26, last run 2026-12-26: 0 tb_top.u_e203_soc_top.io_pads_qspi0_cs_0_o_oval 1 != 0
- **XuanTie-E906** waveforms differ since 2026-12-26, last run 2026-12-26: 0 tb.x_uart_mnt.sout_flop 1 != 0
- **Vortex** waveforms differ since 2026-12-25, last run 2026-12-26: 7010 tb.mem_rsp[0].data_d [511:0] 00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000
- **NVDLA** waveforms differ since 2026-12-26, last run 2026-12-26: verilate: stopped after 900 s
- **XiangShan** waveforms differ since 2026-12-25, last run 2026-12-25: 0 tb.top.l_soc.misc.debugModule.debug.dmOuter.dmiBypass.bar.bypass_reg 0 != 1
- **OpenTitan** failed since 2026-12-25, last run 2026-12-25: generate: stopped after 300 s
- **AXI-Crossbar** behind Verilator since 2026-12-25, last run 2026-12-26: 0.93 of Verilator's speed
  - Functions: `eval_p0` 8%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 6%, `_settle_part27` 4%
  - 0.7%, line `80442: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x400ULL)) != 0)) { try { seq742(); } catch (const ModelExit&`
  - 0.5%, line `80448: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x10000ULL)) != 0)) { try { seq751(); } catch (const ModelExi`
- **OpenPiton** behind Verilator since 2026-12-25, last run 2026-12-25: 0.03 of Verilator's speed
  - Functions: `_comb_part0_141` 4%, `vsim_rt::Wide<364u> vsim_rt::Wide<2912u>::extract<364u>` 3%, `library (library)` 2%
  - 1.2%, line `99338: s18462_in_tmp.set_u64(_t91004, 1, ((0x1ULL != 0) ? (s18456_in_i).bit((int64_t{_i91003} * -1 + 108)) : (`
  - 1.0%, line `302: uint64_t get64(int64_t pos) const { if (pos < 0) return (-pos >= 64) ? 0ULL : (w[0] << static_cast<unsign`
- **XiangShan** behind Verilator since 2026-12-25, last run 2026-12-26: 0.72 of Verilator's speed
  - Functions: `mark_readers<unsigned int, 195392UL, 67258UL, 23144UL>` 9%, `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1128ul, 67258ul, 23144ul>` 4%, `vsim_rt::differing_bytes` 4%
  - 0.2%, line `1288543: if (((static_cast<uint64_t>(_now32840_) & static_cast<uint64_t>(static_cast<uint64_t>(_now32839_) == `
  - 0.2%, line `1538563: _now255319_ = static_cast<uint8_t>((static_cast<uint64_t>((static_cast<uint64_t>(_now255466_) != 0)) `

## Merges between the good run of 2026-12-25 and that of 2026-12-26: XuanTie-E902, HummingbirdV2-E203, XuanTie-E906

- VeloSim c8a28dbe #240: Four-state casts to two-state types turn x and z into 0; proofs for four-state models
- VeloSim bca48675 #238: Random designs: all tools in C#, no Python
- VeloSim 009bedc7 #239: Messages of divided always_comb blocks come on time; proof that no needed logic is skipped
- VeloSim aec0a403 #235: Hunter: C# generator, the whole PC when idle, shorter examples, and the guilty merge
- VeloSim 73be6bec #237: Clocking drives from subroutines, implicit lists with delays, four-state calls
- VeloSim bedf66ce #236: Prove rewrites with Z3; indices far outside a variable no longer wrap round
- VeloSim de6ecfc6 #234: Speed run: a short list of what needs looking at
- VeloSim d449d08a #233: Four-state models: whole arrays; %p: labels of arguments, results and elements
- VeloSim 11bfbe4e #231: Wide arguments of tasks that wait no longer crash with AVX2
- VeloSim 62ba0fcb #230: Random designs: forces, fields with their own processes, choices by index
- VeloSim 2145662b #229: Hunter: random designs all the time, with only new failures to read
- VeloSim 21fadd7f #222: Read chosen fields in place, mark logic with fewer branches
- VeloSim a266c98d #226: Skip unchanged clocked processes in designs with forces, std::process and shared registers
- VeloSim 3fc4f696 #221: Group settled logic by what ran together in an earlier run
- VeloSim b779164f #228: Nightly step for the drivers that Verilator keeps for itself
- VeloSim 2a87c03e #227: Move the constructor of a large model whatever its size
- VeloSim d0d15ea1 #224: Run timed stores to fields and arrays, waits on arrays and sequences
- VeloSim af3559d1 #225: Skip unchanged logic in models whose logic asserts or calls C code
- VeloSim 73dbafcd #223: Random designs: C functions, assertion actions and wide memories in clocked blocks
- VeloSim 97340a68 #218: Wake fewer readers of wide memories and of processes that call C code or assert
- VeloSim b170ce8b #220: Random designs: latches set by initial blocks
- VeloSim 835b4ce8 #217: Leave out idle clocked checkers, and end groups where nothing is shared
- VeloSim 3469b7d9 #219: Latches see what the start stores before its nonblocking stores
- VeloSim aaa5e512 #216: Run every fuzz test for a fixed time, and fuzz vectors and text
- VeloSim 00589413 #213: Run clocked processes only when something they read has changed
- VeloSim: 31 earlier ones
- velosim-frontend ab5645b #119: Elements and fields named through clocking blocks have the variable's dimensions
- velosim-frontend 8476b99 #118: Constant conditions and indices keep the widths of their operands
- velosim-frontend a25bddf #117: Elements of packed arrays of an enumeration keep the enumeration
- velosim-frontend 73e39eb #116: Folded calls keep the enumeration that their function returns
- velosim-frontend 8bf8342 #115: Accept streams of records and expressions in later instances
- velosim-frontend 69c7355 #114: Report a reference in a static task's fork once
- velosim-frontend d399f42 #113: Accept sequences as events, counted event controls and records in constant functions
- velosim-frontend 9171e88 #112: Fuzz constant expressions and directives, and fix what that found
- velosim-frontend 35312c7 #111: Items of a forced pattern have the widths of their fields
- velosim-frontend 193f361 #110: Use the declared types of records and streams in later instances
- velosim-frontend 7a728e4 #108: Command line macros, specify parameters and other legal code that was refused
- velosim-frontend 912c182 #109: Fix signs and sizes in constant functions, genvars and patterns
- velosim-frontend ecded64 #107: Fill every array element with a default that is an operation
- velosim-frontend 06fdee4 #106: Keep X, Z and j p x z digits of constants through parameters
