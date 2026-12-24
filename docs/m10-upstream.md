# Recovering the Milestone 10 suite

The source is [Verilator](https://github.com/verilator/verilator). The
original 1,112-case selection lived on another computer. Neither the
Git branch nor the public upstream suite identifies that selection.
Keep the [release fingerprints](../verification/m10/upstream.json) and
[diagnostic screen](../verification/m10/upstream-screen.csv) separate
from qualification. All 1,112 historical results remain unverified.

## Revision evidence

The completion plan mentions 82 literal test names. Expanding the explicit
brace suffixes on t_class_static_member yields 84. Both v5.048 and v5.050
contain all 84 matching .v and .py paths. Of seven release tags examined
only those two contained all 82 literal names. Intermediate commits and
local patches remain possible. Later snapshots lost two names through
[the August rename](https://github.com/verilator/verilator/commit/1c9a9e0cce52cd5cdf3cc49d33242ca799296290)
and [the November defparam changes](https://github.com/verilator/verilator/commit/7fb8eb020b0b8d3bf00c82958e88233752605996).

Three historical pairs differ between candidates. t_case_call_count.py
changes the statistics oracle, t_enum_huge_methods.v adds enum formatting
checks and t_struct_array_assignment.v changes whitespace. Matching .v
files alone would miss the oracle change. In both releases t_interface_ar3
and t_inst_pin_realnreal specify expected failures for the Verilator
scenario. Recover the exact original scenario before assigning credit.

## Reproduce from the independent development checkout

Use WSL Linux storage for native source trees. Follow m10-qualification.md
for the compiler build and .NET tool. Use an existing private artifact
parent and absolute paths for TOOL and CC_MODEL. Git archive hashes can
vary with Git versions. Verify the commit and tree IDs first.

```bash
set -eu
test -d tools/M10Qualification && test -d docs
test -d "${ARTIFACT_ROOT:?}" && test -d /tmp
test -f "${TOOL:?}" && test -x "${CC_MODEL:?}"
work=$(mktemp -d /tmp/m10-upstream.XXXXXXXX)
archive=$(mktemp -d "$ARTIFACT_ROOT/upstream.XXXXXXXX")
test -d "$work" && test -d "$archive"
git init -q "$work/git"
test -d "$work/git"
git -C "$work/git" remote add origin https://github.com/verilator/verilator.git
for tag in v5.048 v5.050; do
  git -C "$work/git" fetch --depth 1 --no-tags origin "refs/tags/$tag:refs/tags/$tag"
  case "$tag" in
    v5.048) sha=d0aa828c217410fffc73d92077b6f4f54830357c; tree=b2945a6512dfb3105dffba6952bfd52f4ea2b32a ;;
    v5.050) sha=848d926ebd4addacacd294dc84e35d9d4ae8078c; tree=6fba430e995e581e845aabdd0ad5db0d74b08d10 ;;
  esac
  test "$(git -C "$work/git" rev-parse "$tag^{}")" = "$sha"
  test "$(git -C "$work/git" rev-parse "$tag:test_regress")" = "$tree"
  git -C "$work/git" archive --format=tar --output="$archive/$tag.tar" "$tag"
  sha256sum "$archive/$tag.tar"
  test ! -e "$work/$tag" && mkdir "$work/$tag"
  test -d "$work/$tag"
  tar -xf "$archive/$tag.tar" -C "$work/$tag"
done
test -d "$work/v5.048/test_regress/t" && test -d "$work/v5.050/test_regress/t"
dotnet "$TOOL" screen "$work/v5.048" "$work/v5.050" docs/milestone10-completion-plan.md \
  tools/M10Qualification/upstream_host.cpp "$CC_MODEL" /usr/bin/clang++-19 "$work/screen" 4
test ! -e "$work/reference" && mkdir "$work/reference"
test -d "$work/reference"
tar -xf "$archive/v5.050.tar" -C "$work/reference"
cd "$work/reference"
autoconf
timeout 120 ./configure
export VERILATOR_ROOT="$PWD"
test -d test_regress
cd test_regress
timeout 120 python3 driver.py --iv -j 2 t/t_for_loop.py t/t_for_count.py t/t_func_v.py \
  t/t_force_release_net.py t/t_gen_defparam.py t/t_param_named.py t/t_param_named_2.py
```

The final upstream command returned nonzero. Icarus 12 passed five drivers
and rejected t_for_loop line 97 and t_force_release_net line 23 at compile
time. These are reference results only. A preliminary four-driver smoke
run on 274f1a9 also saw both rejections.

## Screen boundaries and next work

The tool inventories t_*.py and same-stem .v files. It attempts only
byte-identical pairs with plain simulator drivers, a literal module t
declaration and no include directives. This syntactic filter cannot infer
all external dependencies. It does not execute the upstream Python driver
or reconstruct Claude's flags. Source bytes are copied into fresh case
directories. The separate C++ host uses the default clock cadence, 1100
ticks, seed zero and explicit abort detection. Phase deadlines are 30, 90,
30 and 5 seconds for generation, compilation, linking and execution.
No markers count as passes. The 61 markers include all three examples
from the r56 gain list. The two randomization tests were rejected at
generation. t_math_real line 207 and t_math_shortreal line 98 both stopped
on the integer versus truncated realtime comparison. See the focused
experiment below. The original screen remains unchanged.

## T01 time basis experiment

[Verilator v5.050](https://github.com/verilator/verilator/blob/848d926ebd4addacacd294dc84e35d9d4ae8078c/docs/guide/exe_verilator.rst#L1843-L1848)
defaults to 1ps/1ps. VeloSim defaults to 1ns/1ps. At 500 precision ticks
under the latter, integer time rounds 0.5 to 1 while $rtoi truncates
$realtime to 0. The initial diagnostic increased the tick spacing 1000
times in a disposable host. Both examples reached the marker. The second
experiment kept the original host and both original HDL inputs unchanged
and selected the reference default explicitly. Both exited zero and
reached the marker. Neither result establishes full real-number semantics.

Run after the screen in the original VeloSim checkout, with the same
absolute compiler and work paths. Preserve the unmodified first attempt.

```bash
set -eu
test -d "$work/screen" && test -d tools/M10Qualification
test -x "$CC_MODEL"
for id in t_math_real t_math_shortreal; do
  test -d "$work/screen/$id"
  out=$(mktemp -d "$work/$id.XXXXXXXX")
  test -d "$out"
  timeout 30 "$CC_MODEL" --cc --threads 1 --top t --timescale 1ps/1ps \
    --Mdir "$out" "$work/screen/$id/input.v"
  timeout 90 clang++-19 -std=c++20 -O3 -fvectorize -fslp-vectorize -pthread \
    -I"$out" tools/M10Qualification/upstream_host.cpp -o "$out/model"
  timeout 5 "$out/model"
done
```

The two-state CLI accepts magnitudes 1, 10 and 100 and units s through fs.
An explicit source directive takes priority. Mixed directives within a
tree remain unqualified. Four-state use and --timescale-override are
rejected. The new compiler_timescale CTest inspects generated deadlines.
Reversing precedence in a disposable main.cpp failed the 200-tick check.

The 50 NUnit tests passed under Windows Coverlet. Upstream.cs measured
57/76 lines and 26/50 branches. These totals exclude WSL execution,
generated code and the C++ host. Invalid concurrency, extra checks,
missing execution, divergent inputs and output reuse were challenged.
No new mutation or fuzz campaign was run for this screen.

Recover eligible.txt, eligible-r56.txt, the original Git HEAD and working
tree changes, run-one.ps1, run-all.ps1, classify.ps1, feat.csv and the
first-run logs from the remote workstation if it becomes available.
Preserve retries separately. Compare original source and driver hashes
against both candidates before using the importer. Never select by count.

## Release-wide screen

Use this pinned suite as the working compatibility gate. Retain the
complete driver inventory, separate missing adapters from simulator
failures, and check the applicable oracle before granting semantic
credit. A generation-only replay is a development check. Missing r56
artifacts do not block this gate.

Use the pinned v5.050 archive and fresh directories from the procedure
above. After building the .NET tool, run these commands from the independent
development checkout. Use the same tree in both slots to select that exact
release. The historical plan-based screen still compares two different trees.

```bash
set -eu
test -d "$work/v5.050/test_regress/t" && test -d tools/M10Qualification
test -f "$TOOL" && test -x "$CC_MODEL"
test ! -e "$work/all" && test ! -e "$work/all.csv"
dotnet "$TOOL" screen "$work/v5.050" "$work/v5.050" @all \
  tools/M10Qualification/upstream_host.cpp "$CC_MODEL" /usr/bin/clang++-19 "$work/all" 6
dotnet "$TOOL" screen-summary "$work/v5.050" "$work/all" "$work/all.csv"
```

The @all selector enumerates the second tree directly. It enables explicit
two-state --verilator-compat. The host exercises plain simulator drivers
with a same-name .v source, module t and no include. The remaining rows
retain the reason they were skipped. Missing-pair indicates absence of the
specific same-name input, not a defect in upstream. Each driver gets one
row, with elapsed milliseconds summed over measured phases. No row grants
historical credit. A marker does not demonstrate complete execution, and
the generic host cannot represent every upstream scenario. The summary
checks file identity and raw log consistency. It cannot independently
attest the process, its arguments or its exit status.

### First release screen

The [complete CSV](../verification/m10/release-5050.csv) records all 4,068
drivers at v5.050. The baseline compiler was 5cccf432dd43def33db620cf8db08955508539f3
with frontend 985acc6160fc0a0efcfd9ae5b320605f37f97e5a, WSL Clang 19.1.1
Release and six jobs. Of 789 plain drivers, 31 needed adapters. Other
rows were 2,361 custom drivers and 918 without matching .v files.
Among 758 attempts, 130 failed generation, two timed out in generation,
nine failed C++ compilation, 185 failed execution, two emitted diagnostics,
14 lacked markers and 416 produced markers. None are counted as qualified.
The compiler has since changed. Preserve this baseline for comparisons.

The run used the first @all implementation in the Windows .NET build
identified by oracle-integrity.json. The subsequent summary extraction
shared the same driver selection and output classification. The final
tool passed 56 NUnit tests with Coverlet lines 310/443 and branches
270/452. Raw JSONL SHA256 was
fa408f77478686aa9b935c260d12f7effa78a738788534385c16d754562e6fca.
The summary tool SHA256 was
3c909ac7aa7f0c37d840859ad1e28fbbca5ccf0dd4641dc6136d97dab17120ab.

### Follow-up diagnostics

At adeb51e with frontend f0b12f7 the two former generation timeouts,
six previous crashes and one compilation failure reached markers in
isolated [replays](../verification/m10/paired-release.json). Four
remaining class conversions or constructors still crashed on that pair.

The subsequent guard rejects those operations. To reproduce the
[generation-only replay](../verification/m10/generation-replay.csv),
select the 758 rows with nonempty stage in release-5050.csv. For each,
use a fresh directory under an existing private output parent and
copy the matching pinned .v as input.v. Run from that directory with
an absolute compiler path.

```bash
test -x "$CC_MODEL" && test -f input.v && test ! -e gen &&
  timeout 30 "$CC_MODEL" --cc --verilator-compat --threads 1 --top t --Mdir gen input.v
```

An additional rejection is not necessarily a lost valid simulation.
Two previously marked designs exercised fallback paths. In t_foreach_nested
the generated loop tested an unsigned index against a constant zero bound.
In t_math_shortcircuit_assocsel the result of dict.next was a literal zero.
The former skips required work. The latter could agree by accident on the
empty dictionary. Neither marker established method support. Keep the
original observations and follow-up results separate.
