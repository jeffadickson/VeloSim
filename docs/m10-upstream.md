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
on the integer versus truncated realtime comparison. Investigate the
default time unit and precision with the reference host before classifying.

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
