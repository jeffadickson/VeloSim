# Independent VeloSim Milestone 10 audit at round 53

Execute this assignment end to end. Produce a reviewable audit, runnable probes, a tested results checker and evidence. Leave production behavior unchanged. The owner needs to know which results can be trusted and which engineering changes to prioritize while Claude continues development independently.

## 1. Isolate and verify before any build

Use a fresh dedicated clone under a unique audit root outside all existing project directories. If Codex already provided an isolated checkout of the audit branch, verify its origin, branch and clean status and use it. Never switch a shared checkout. For PowerShell in a new empty audit directory use

~~~powershell
git clone --single-branch --branch codex/m10-independent-audit-r53 https://github.com/jeffadickson/VeloSim.git VeloSim
git clone --no-checkout https://github.com/jeffadickson/velosim-frontend.git frontend
git -C frontend checkout --detach 759c1e279951d9c545538b4042e810a1f6cb0c47
git -C frontend rev-parse HEAD
git -C VeloSim branch --show-current
git -C VeloSim status --porcelain
git -C VeloSim merge-base --is-ancestor e4122df8c6a50d3fe879f9030597b2e0cbb19f37 HEAD
git -C VeloSim diff --name-only e4122df8c6a50d3fe879f9030597b2e0cbb19f37 HEAD
~~~

Check each exit code. Verify the exact frontend hash and that all differences from the VeloSim base are audit-only. If necessary build a separate detached clone of the exact base and keep the audit tools on the audit branch. Record both hashes and the actual audit tool revision. Keep the frontend read-only after checkout. Read applicable AGENTS.md files and build instructions.

- Write and commit only under audit/m10-r53/ on codex/m10-independent-audit-r53. No changes to production, shared CI, original tests, expected outputs or eligible list. No commits to main, feat/schematic-net11 or frontend. No merging, rebasing, resetting, force pushing, opening PRs or updating Claude's branches. If the audit branch moves unexpectedly preserve work locally and report the divergence.
- Use private build, temporary, generated C++, cache, logs and run directories. Never invoke another workspace's binaries or scripts in place. Never clean, kill or wait on Claude's jobs. Inspect copied scripts for absolute paths, shared output, process cleanup and implicit dependencies. Redirect everything locally and document adaptations. Use one worker on a shared machine, with time and memory limits. On an isolated worker scale conservatively. Terminate only audit-owned processes.
- Keep large raw artifacts outside Git. Commit compact machine-readable evidence, hashes and exact regeneration commands. Redact secrets and personal paths. Use portable relative paths throughout.

## 2. Establish what was measured

Read docs/milestone10-completion-plan.md, the top-level CMakeLists.txt, native/compiler/main.cpp, cpp_codegen.cpp, cpp_codegen_4state.inc, velosim_verilated.hpp, velosim_lv.hpp, velosim_stb_main.cpp, tests/native/compiler_tests.cpp and corresponding frontend elaboration and lowering code. Trace actual execution paths and inspect the emitted C++.

Treat 586/1,112 at r53 as a reported number. The plan records 658 at r20, 144 false passes and a corrected 513 at r22. Reconcile the one-test difference and the status totals against raw records where available. Separate single-run results from counts adjusted after isolated retries. Never infer the identities of the 586 from a count.

Locate the exact Verilator source revision, test_regress inputs, eligible.txt, run-all.ps1, run-one.ps1, classify.ps1, eligible-r53.txt, per-test logs and previous raw runs. The plan points to C:\Users\dickson\scratch\verilator and its parent. If accessible, copy only stable relevant inputs read-only into audit space, hashing originals before and after. Skip changing files. Check for duplicates, missing IDs, test variants, test-specific driver requirements, skipped checks, stale executables and mismatched revisions. Pin and hash the suite, scripts and flags. Preserve the original denominator. Flag any mismatch.

If these inputs are unavailable, continue the source audit, independent probes and checker tests. Provide a standalone import/replay command accepting explicit paths and validating inputs. Give exact workstation commands and a missing-input inventory. Label any substitute suite separately. Do not extrapolate a corrected pass rate from a sample.

## 3. Establish an independent build

From the private audit root use the repository-supported compiler and generator. Start with

~~~powershell
$fe = (Resolve-Path ./frontend/cpp).Path
cmake -S VeloSim -B build-r53 -DVELOSIM_BUILD_COMPILER=ON "-DVELOSIM_VFE_CPP_DIR=$fe" -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-r53 --config Release --parallel 1
ctest --test-dir build-r53 -C Release -N
ctest --test-dir build-r53 -C Release --output-on-failure --no-tests=error
~~~

Verify compiler_codegen is registered and executed. Inspect CLI usage before invoking velosim_cc. Identify the compiler used for generated C++ separately from the compiler building VeloSim. Record OS, versions, flags, runtime headers, seeds, timescale, top, defines, include paths and state mode. Use a separate sanitizer build where supported. Distinguish instrumentation of the compiler from that of generated simulators. Never mark unexecuted checks as passing.

## 4. Audit the test oracle first

Reconstruct how the original driver decides success. Inspect upstream test scripts for expected failures, custom mains, output comparisons, expected counts, unsupported switches, timing and X policies. Check whether a success marker can bypass an earlier failure, crash, nonzero exit, timeout, empty run, skipped assertions or stale output. Identify whether class methods and module code report errors consistently.

Build a standalone checker and automated tests using deliberately misleading synthetic logs and real minimal designs. Include marker after failure, marker before crash, zero exit with error text, stderr-only failure, missing or duplicate records, wrong expected output, stale binary, failed compilation followed by reuse, hang, OOM, legitimate expected diagnostic and successful positive control. Require a fresh artifact and the actual test-specific oracle. Preserve first outcomes and all retries. Demand that the checker itself fails on corrupted evidence or unexpected acceptance. Keep expected negative-test successes separate from positive simulation results.

## 5. Investigate silent semantic errors

Start with the following hypotheses. Verify reachability and actual observable behavior before assigning severity.

1. Trace the default m_randomize implementation near cpp_codegen.cpp line 5720, class inheritance and overrides, rand_mode, srandom, get_randstate/set_randstate and pre/post callbacks. Test a rand bit initialized to zero constrained to one, an impossible constraint, disabled randomization and replay after saving state. Check return values, fields and callback counts. Avoid probabilistic assertions. Determine whether another lowering path bypasses each fallback.
2. Exercise $stop, $fatal, $error and failed assertions in modules, tasks and class methods. Put a success marker after the failure. Check exit status, diagnostics, later side effects and final blocks against the configured contract. Distinguish interactive semantics from batch policy.
3. Trace resolve_path, resolve_hier, resolve_cls_hier, base_of, parse_lv, self and expression generation. Compare reads, writes, widths, signedness, $bits and method calls on the same path. Cover indexed generate scopes, modports, nested interface aliases, arrays of structs, class members, real parameters and missing names. Verify that an unresolved call cannot become a plausible zero.
4. Cover signed shifts, unsized literals, truncation, operands wider than 64 bits, real conversion and rounding, X/Z equality and case matching, unknown selects and two-state versus four-state behavior. Specify the intended mode before running. Do not change modes per failure to gain credit.
5. Check deterministic scheduling examples for blocking versus NBA reads, #0, combinational settling, multiple updates and force/release on nets versus variables. Avoid races or explicitly enumerate legal outcomes.
6. Search both repositories for dropped nodes, unsupported operations that continue, empty bodies, constant returns, swallowed diagnostics and fallback types. Follow the path from frontend to generated code and runtime. Distinguish legitimate defaults and unreachable recovery after a hard error from silent behavior.

For each confirmed issue capture a minimal source, command, expected and actual output, exit status, seed, relevant generated C++ excerpt and pinned file/line references. Include a passing control and a deliberate mutation that the oracle must catch. Use hand-derived expectations for simple cases and a pinned independent simulator where available. Document unsupported reference features and implementation-defined behavior. A simulator disagreement alone does not establish which implementation is wrong.

## 6. Replay and classify

First run the checker tests and small probes. Then replay the reported passing IDs first if known, followed by the remainder of the exact eligible suite when available. Support bounded resumable batches keyed by input and tool hashes. Record compile, link and execution separately. Repeat suspicious outcomes serially with the same seed and fresh directories. Preserve flaky and infrastructure outcomes even if a retry passes.

Emit one JSONL record per attempt with test ID and variant, run ID, hashes, commands, mode, seed, phase, duration, return code or signal, timeout, stdout/stderr hashes and paths, expected contract, observed result, original status, audit verdict, confidence and linked issue IDs. Produce a deterministic summary CSV and a cross-tab of reported versus audited outcomes. Validate counts against unique eligible IDs, including missing attempts.

Separate confirmed pass, confirmed false pass, confirmed other failure, unsupported, flaky, infrastructure failure and unverified. Count a false pass only when an original pass is linked to a demonstrated contract violation on matching inputs. A failing new probe alone cannot invalidate an existing suite pass. Report how many of the original 586 were actually checked, how many remain uncertain and why. State whether the 526 remaining cases could be classified. Avoid double counting shared causes.

## 7. Deliverables and completion

Under audit/m10-r53/ commit

- README.md with one-command quick start, Windows replay instructions, dependencies, resource limits and resume procedure.
- REPORT.md with an executive verdict, evidence table, baseline reconciliation, limitations and prioritized P0/P1/P2 findings. Distinguish demonstrated defects, static risks and blocked checks. Include a small diagram of actual compiler paths and recommend the smallest effective fixes. Evaluate incremental resolver consolidation and typed IR against the evidence.
- Reusable runner, importer, checker, automated checker tests, minimal SystemVerilog probes and expected outcomes. Use standard-library tooling where practical. Keep probes independent of production CMake.
- Compact manifest, results, affected-test mapping and reproducible evidence for every confirmed finding. Include exact command lines for unfinished integrations.

Run the delivered commands from a clean private directory. Verify the checker rejects intentionally bad evidence. Review git diff --check and the complete changed-file list against the pinned base. Verify frontend cleanliness and branch identity before every push. Commit in logical checkpoints and push only HEAD:refs/heads/codex/m10-independent-audit-r53 to the verified VeloSim origin. Verify the remote SHA. If pushing is unavailable, retain commits and provide an applicable patch.

Finish with links to the report and commits, commands actually executed, pass/fail/blocked totals, the three highest-impact findings supported by evidence, and the first recommended follow-up change. Do not implement production fixes in this audit.
