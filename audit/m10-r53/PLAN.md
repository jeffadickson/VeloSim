# Independent qualification execution plan

Controlling specification: CODEX.md. All writes in Git remain in this directory.
The user explicitly requested autonomous execution through every feasible phase.

1. Pin both checkouts, establish isolated Linux-native build/output roots, record
   versions and verify the production tree and frontend remain unchanged.
2. Build and run all registered tests with one worker; inspect compiler, frontend,
   runtime and generated C++ paths. Record instrumentation scope honestly.
3. Build a standard-library .NET 10 qualification executable with a strict checker,
   adversarial self-tests, immutable input import, serial probe runner and JSONL/CSV
   evidence. Prefer built-in Process, SHA256 and JSON over new dependencies.
4. Run directed deterministic semantic probes with positive controls and explicit
   failure contracts. Compare simple expectations analytically and with installed
   independent reference tools where supported. Preserve every attempt.
5. Reconcile historical counts; replay only identifiable exact suite inputs. If
   missing, record zero original tests checked and precise missing-input commands.
6. Publish report, compact evidence, source excerpts, requirements and reproduction
   instructions. Verify clean-room reproduction, audit-only diff, checker rejection
   tests and frontend cleanliness; commit and push only the authorized branch.

Review focus: marker laundering; stale artifacts; skipped assertions; unresolved
names becoming zero; accepted but unimplemented randomization and state policies.

Reuse decision: existing CMake/CTest and installed Clang/GCC/Icarus are reused.
Custom code is confined to provenance and qualification contracts absent from the
repository harness. No product replacement, production fix or dependency migration.
Potential Dafny trial: evidence acceptance predicates could be proved total, but
this audit needs actual process/provenance integration; defer proof rather than
claim verification of external execution from a Boolean model.
