# To look at after the speed run 2027-01-01

6 open. The run is still going.

- **Caliptra** waveforms differ since 2027-01-01, last run 2027-01-01: elaborate: stopped after 300 s
- **NVDLA** waveforms differ since 2026-12-26, last run 2027-01-01: verilate: stopped after 900 s
- **AXI-Crossbar** behind Verilator since 2026-12-25, last run 2027-01-01: 0.90 of Verilator's speed
  - Functions: `eval_p0` 12%, `mark_readers<unsigned short, 2496UL, 761UL, 1172UL>` 7%, `_settle_after` 6%
  - 0.6%, line `80447: if ((((_rose0[0] & 0x1ULL) | (_fell0[0] & 0x1000ULL)) != 0)) { try { seq745(); } catch (const ModelExit`
  - 0.5%, line `73663: for (int _it = 0; _run[4] | _run[5] | _run[6] | _run[7] | _run[8] | _run[9] | _run[10] | _run[11] | _ru`
- **BlackParrot** behind Verilator since 2026-12-29, last run 2027-01-01: 0.53 of Verilator's speed
  - Functions: `eval_p0` 6%, `_settle_after` 4%, `void vsim_rt::mark_changed<false, Vt::NbaRegs0, 1717ul, 1716ul>` 2%
  - 1.2%, line `452325: const bool _vsTrig1 = (((_fell & 0x1ULL)) != 0);`
  - 0.7%, line `87390: s13901_rs1_rev = vsim_rt::vsim_stream_rl<65>(vsim_rt::Wide<65>::zero().put_wide(0, s13858_data_o_325), `
- **HammerBlade** behind Verilator since 2026-12-26, last run 2027-01-01: 0.40 of Verilator's speed
  - Functions: `_settle_after` 8%, `eval_p0` 4%, `_settle_part245` 2%
  - 0.6%, line `363822: for (int _it = 0; _run[244] | _run[245] | _run[246] | _run[247] | _run[248] | _run[249] | _run[250] | `
  - 0.4%, line `31465: ++_sva_pass_count;`
- **XiangShan** behind Verilator since 2026-12-25, last run 2027-01-01: 0.82 of Verilator's speed
  - Functions: `void vsim_rt::commit_groups<true, Vt::NbaRegs0, 1130ul, 67258ul, 23140ul>` 12%, `mark_readers<unsigned int, 195392UL, 67258UL, 23140UL>` 3%, `to_ullong` 2%
  - 0.4%, line `1538502: _now255320_ = static_cast<uint8_t>(static_cast<uint64_t>(((static_cast<uint64_t>((static_cast<uint64_`
  - 0.3%, line `1377452: _now83475_ = vsim_rt::WideJoin<4096>().u64(0, 64, (static_cast<uint64_t>(s79265_data_next_0) | (stati`

## Merges between the good run of 2026-12-31 and that of 2027-01-01: Caliptra

- VeloSim 32dc657d #347: Report VPI forces in $countdrivers and replay driver cases in Hunter
- VeloSim dc0a99ee #346: Count live net drivers under force and verify X/Z behavior in Hunter
- VeloSim afabae63 #345: Support 14 Icarus system functions with independent Hunter checks
- VeloSim f1e2c6ee #344: Protect generated names, test collisions independently in Hunter and support $abs
- VeloSim f3cb177f #342: Prevent VPI writes and host forces from targeting shadowing locals
- VeloSim 6d80419a #343: Replay real model callback traces in SpeedBench
- VeloSim 64ba8796 #341: Benchmark ordered callback grouping against VTimedCalls
- VeloSim e8cb63de #340: Keep wide packed members and indexed record fields live across ref calls
- VeloSim 575c0f26 #339: Preserve live ref aliases for associative entries and packed fields
- velosim-frontend caf42db #158: Preserve optional output slots and scalar type for $countdrivers
- velosim-frontend 4bc9222 #157: Fold Icarus real min and max and type system functions in C#
- velosim-frontend 5f8f10d #156: Fold $abs and preserve its real result type
- velosim-frontend a1f1524 #155: Reduce C# UHDM allocations using measured field counts
