"""Exercise registration, original contracts and deliberately corrupted evidence."""
import hashlib
import json
import os
from pathlib import Path
import random
import shutil
import tempfile
import unittest
from unittest.mock import patch

import velosim_backend as backend
from velosim_differences import DIFFERENCES, ENDLESS, FINISHED, GOLDENS, MESSAGES, OUTPUTS, REFUSALS, TOPS, TRACES
from velosim_internals import APPLICATION_NAMES, BUILD_ONLY, INTERNALS, VACUOUS, internal_check
from velosim_results import classify, inventory, reconcile, verdicts


class Stub:
    """Emulate only the upstream call boundary for deterministic fault injection."""
    def __init__(self, directory):
        self.obj_dir = directory
        self.py_filename = "t/t_assoc.py"
        self.name = "t_assoc"
        self.vm_prefix = "Vt_assoc"
        self.make_main = self.make_top_shell = self.main_time_multiplier = 1
        self.make_pli = self._force_pass = False
        self.sim_time = 1100
        self.v_flags = ["-f input.vc"]
        self.v_flags2 = ["+define+TEST=2"]
        self.v_other_filenames = []
        self.all_run_flags = ["+seed=1"]
        self.top_filename = "t/custom.v"
        self.trace_filename = "trace.vcd"
        self.compile_log_filename = "compile.log"
        self.run_log_filename = "run.log"
        self.errors = self._skips = None
        self.ok = True
        self._start_time = 0
        self.rc = 0
        self._read()

    def _read(self):
        pass

    def _write_status(self):
        pass

    def error(self, message):
        raise RuntimeError(message)

    def passes(self, is_ok=True):
        self.ok = is_ok

    def skip(self, message):
        self._skips, self.ok = message, False
        raise InterruptedError(message)

    def run(self, **kwargs):
        self.velosim_status = self.rc


class Contracts(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        scope = dict(All_Scenarios={}, VlTest=Stub)
        backend.install(scope)
        self.assertEqual(scope["All_Scenarios"]["velosim"], ["simulator", "simulator_st"])
        directory = self.root / "t_assoc"
        directory.mkdir()
        self.test = scope["VlTest"](str(directory))

    def test_missing_wavediff(self):
        message = "VCD miscompares a.vcd b.out"
        with patch.dict(os.environ, WAVEDIFF="no-such-wavediff"):
            with self.assertRaisesRegex(RuntimeError, "VSIM_TOOL: no-such-wavediff isn't installed"):
                self.test.error(message)
        with patch.dict(os.environ, WAVEDIFF="sh"):
            with self.assertRaisesRegex(RuntimeError, "^VCD miscompares"):
                self.test.error(message)

    def test_standalone_rejection_evidence(self):
        # Rejected compiles have no phase events. Reconstruct the exact token
        # sequence without converting any unsupported operation into a pass.
        rng = random.Random(509001)
        t = self.test
        with patch.dict(backend.os.environ, VELOSIM_CSHARP_CLI="cli.dll"):
            for _ in range(40):
                value = "".join(rng.choices("xy Z-:01", k=13))
                with self.assertRaisesRegex(RuntimeError, "standalone driver contract"):
                    t.compile(verilator_flags2=["--assert --bad", "'" + value + "'", "--bad"])
                t._write_status()
                req = json.loads(Path(t.obj_dir, "velosim.json").read_text())["standalone_rejection"]
                self.assertEqual(req["options"], ["--assert", "--bad", value, "--bad"])
                self.assertEqual(req["unsupported"], ["--bad", value, "--bad"])
                self.assertEqual(req["reason"], "unsupported-options")
                self.assertEqual(t.events, [])
                self.assertIsNone(t.binary)
                self.assertFalse(Path(t.obj_dir, "build0").exists())
            # Attempting a different compile must clear earlier evidence.
            with self.assertRaisesRegex(RuntimeError, "identifier protection"):
                t.compile(verilator_flags2=["--protect-key placeholder"])
            t._write_status()
            self.assertNotIn("standalone_rejection", json.loads(Path(t.obj_dir, "velosim.json").read_text()))
            with self.assertRaisesRegex(RuntimeError, "standalone driver contract"):
                t.compile(expect_filename="t/sample.out")
            t._write_status()
            req = json.loads(Path(t.obj_dir, "velosim.json").read_text())["standalone_rejection"]
            self.assertEqual(req["reason"], "compile-golden")
            self.assertEqual(req["expect_filename"], "t/sample.out")
            self.assertEqual(req["flags"][:2], ["-f", "input.vc"])
            self.assertEqual(t.events, [])

    def test_coverage_options(self):
        """Coverage options choose what the reader counts, and never reach another phase."""
        rules = self.root / "rules.vlt"
        rules.write_text("`verilator_config\ncoverage_off -file \"*.v\" -lines 3\n")
        split = backend.split_coverage_options
        every = ["--coverage-" + kind for kind in backend.COVERAGE_KINDS]
        for words, expected in {
            "": ([], [], False),
            "-O3 --coverage-line": (["-O3"], ["--coverage-line"], False),
            "--coverage --no-coverage-toggle": ([], [k for k in every if "toggle" not in k], False),
            "--coverage --coverage-per-instance": ([], every, True),
            "--coverage-expr --coverage-expr-max 8": ([], ["--coverage-expr", "--coverage-expr-max", "8"], False),
            "--coverage-toggle --coverage-max-width=4": ([], ["--coverage-toggle", "--coverage-max-width", "4"], False),
            "--coverage-fsm -fno-inline": (["-fno-inline"], ["--coverage-fsm", "--coverage-keep-modules"], False),
            f"--coverage-user {rules}": ([], ["--coverage-user", "--coverage-rules", str(rules)], False),
        }.items():
            with self.subTest(words=words):
                self.assertEqual(split(words.split()), expected)
        # A file with any other directive is not ours to drop.
        rules.write_text("`verilator_config\ncoverage_off -file \"*.v\"\nforceable -module \"t\" -var \"v\"\n")
        self.assertEqual(split(["--coverage-line", str(rules)]), ([str(rules)], ["--coverage-line"], False))

    def test_tool_only_options(self):
        """Dropping a tool option must never hide one that affects results."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        safe = self.root / "safe.vlt"
        safe.write_text("// comment\n`verilator_config\nno_inline -module \"l*\"\n/* x */ public -module \"l*\"\n"
                        "split_var -module \"l*\" -var \"v\"\n")
        accepted = [*sorted(backend.TOOL_FLAGS), "--compiler msvc", "--make gmake", "--output-split 10",
                    "--output-split-cfuncs 1", "--reloop-limit 63", "-CFLAGS -Wno-unused", "--expand-limit 5",
                    "-CFLAGS -ggdb", "-LDFLAGS -ggdb", "-LDFLAGS -rdynamic",
                    "--output-split-ctrace -1", "--debugi 3", "--dumpi-tree 0", "--debugi-V3Width 9", str(safe)]
        with patch.dict(backend.os.environ, env):
            for group in ("verilator_flags2", "v_flags2"):
                for option in accepted:
                    with self.subTest(group=group, option=option):
                        t.ignored_options = []
                        start = len(t.events)
                        t.compile(**{group: ["+define+KEPT=1 " + option]})
                        self.assertEqual(t.ignored_options, option.split())
                        calls = t.events[start:]
                        self.assertEqual([e["phase"] for e in calls], ["elaborate", "generate", "native"])
                        self.assertIn("KEPT=1", calls[0]["argv"])
                        for event in calls:
                            self.assertNotIn(option.split()[0], event["argv"])
            t._write_status()
            row = json.loads(Path(t.obj_dir, "velosim.json").read_text())
            self.assertEqual(row["ignored_options"], accepted[-1].split())
            # Case and timing directives change results, so they go to the front end and are not ignored.
            cases = self.root / "cases.vlt"
            cases.write_text("`verilator_config\nfull_case -file \"t.v\"\nparallel_case -file \"t.v\" -lines 3\n"
                             "timing_off -file \"t.v\"\n")
            for group in ("verilator_flags2", "v_flags2"):
                with self.subTest(group=group, option="cases.vlt"):
                    t.ignored_options = []
                    start = len(t.events)
                    t.compile(**{group: [str(cases)]})
                    self.assertEqual(t.ignored_options, [])
                    self.assertTrue(any(arg.endswith("cases.vlt") for arg in t.events[start]["argv"]))
            unsafe = []
            for index, text in enumerate(("`verilator_config\nfull_case -file \"t.v\"\nlint_off -rule WIDTH\n",
                                          "`verilator_config\ntiming_off -file \"t.v\"\nlint_off -file \"t.v\"\n",
                                          "inline -module \"a\"\n", "")):
                path = self.root / f"unsafe{index}.vlt"
                path.write_text(text)
                unsafe.append(str(path))
            for option in ("--converge-limit 5", "--sc --savable", "-Werror-WIDTH", "-Wno-fatal", "--dumpi-tree x",
                           "--compiler other", "--compiler", "--output-split -1", "-CFLAGS -DX=1", "-LDFLAGS -lother",
                           "--stats --unknown", str(self.root / "missing.vlt"), *unsafe):
                for group in ("verilator_flags2", "v_flags2"):
                    with self.subTest(group=group, option=option), self.assertRaises(RuntimeError):
                        t.compile(**{group: [option]})
            # Reports are written by the generator, never recorded as ignored.
            for options, option, name in ((["--stats", "+define+KEPT=1"], "--stats", "__stats.txt"),
                                          (["--make json +define+KEPT=1"], "--make-json", ".json")):
                for group in ("verilator_flags2", "v_flags2"):
                    with self.subTest(group=group, option=option):
                        t.ignored_options = []
                        start = len(t.events)
                        t.compile(**{group: options})
                        elaborate, generate, _ = t.events[start:]
                        self.assertEqual(t.ignored_options, [])
                        self.assertIn("KEPT=1", elaborate["argv"])
                        path = generate["argv"][generate["argv"].index(option) + 1]
                        self.assertEqual(Path(path), Path(t.obj_dir, t.vm_prefix + name))
            # Without the C# path the native compiler still rejects them.
            backend.os.environ.pop("VELOSIM_CSHARP_CLI")
            with self.assertRaises(RuntimeError):
                t.compile(v_flags2=["--stats"])

    def test_run_placement(self):
        """Only processor and memory placement may wrap a simulation."""
        t = self.test
        Path(t.run_log_filename).write_text("*-* All Finished *-*\n")
        t.compile()
        t.execute(run_env="numactl -m 0 -C 0,0-3")
        self.assertEqual(t.events[-1]["argv"][:5], ["numactl", "-m", "0", "-C", "0,0-3"])
        for text in ("LD_LIBRARY_PATH=x", "numactl -C", "numactl -C 0 true", "numactl --show x", "env -m 0",
                     "VERILATOR_NUMA_STRATEGY=none"):
            with self.subTest(text=text), self.assertRaises(RuntimeError):
                t.execute(run_env=text)

    def listed(self, name="t_case_call_count"):
        """A driver whose statistics check can't apply, after a clean run."""
        t = self.test
        t.name = name
        Path(t.run_log_filename).write_text("*-* All Finished *-*\n")
        t.compile()
        t.execute()
        return t

    def row(self):
        with patch.object(backend, "digest", return_value="x"):
            self.test._write_status()
        return json.loads(Path(self.test.obj_dir, "velosim.json").read_text())

    MISSING = "File_grep: obj/Vt__stats.txt: Regexp not found: LiftExpr, lifted calls\\s+(\\d+)\n"

    def test_internal_check_is_not_a_pass(self):
        """The rest of a listed driver still runs, and the row is never a pass."""
        t = self.listed()
        t.error(self.MISSING)
        with self.assertRaises(InterruptedError):
            t.passes()
        row = self.row()
        self.assertEqual(classify(row), "not-applicable")
        self.assertIs(row["driver_ok"], False)
        self.assertEqual(row["verilator_internals"], [self.MISSING.strip()])
        self.assertEqual(row["not_applicable"], INTERNALS[t.name][0])
        for change in (dict(driver_ok=True), dict(events=row["events"][:0]),
                       dict(events=[dict(row["events"][-1], status=1)])):
            self.assertNotEqual(classify(dict(row, **change)), "not-applicable")
        self.assertEqual(classify(dict(row, events=[dict(row["events"][-1], signal=11)])), "signal-termination")

    def test_internal_check_hides_nothing_else(self):
        """Other messages, other drivers and a wrong design stay failures."""
        t = self.listed()
        for message in ("File_contents file not found: obj/Vt__stats.txt",
                        "File_grep: obj/Vt__stats.txt: Got='2' Expected='3' in regexp: 'LiftExpr, lifted calls'",
                        "File_grep: obj/Vt__stats.txt: Regexp not found: Assertions, $past variables",
                        "File_grep: obj/vlt_sim.log: Regexp not found: LiftExpr, lifted calls"):
            with self.subTest(message=message), self.assertRaises(RuntimeError):
                t.error(message)
        t.phase = "simulate"
        with self.assertRaises(RuntimeError):
            t.error(self.MISSING)
        t.phase = "driver"
        t.error(self.MISSING)
        t.errors_keep_going = "Line 2 miscompares"
        with self.assertRaisesRegex(RuntimeError, "miscompares"):
            t.passes()
        t.errors_keep_going = None
        t.rc = 1
        with self.assertRaises(RuntimeError):
            t.execute()
        t.name = "t_assoc"
        with self.assertRaises(RuntimeError):
            t.error(self.MISSING)

    def test_internal_check_needs_a_model(self):
        """A driver that never runs its design gets run, and needs a build."""
        t = self.test
        t.name = "t_opt_assemble_cellarray_off"
        with self.assertRaisesRegex(RuntimeError, "no model"):
            t.passes()
        t.compile()
        t.rc = 1
        with self.assertRaises(RuntimeError):
            t.passes()
        t.rc = 0
        Path(t.run_log_filename).write_text("*-* All Finished *-*\n")
        with self.assertRaises(InterruptedError):
            t.passes()
        self.assertEqual(t.events[-1]["phase"], "simulate")

    def test_internals_list(self):
        """Every entry is an inventory driver with a reason and real patterns."""
        self.assertLessEqual(INTERNALS.keys(), inventory().keys())
        self.assertLessEqual(BUILD_ONLY, INTERNALS.keys())
        for name, (reason, patterns) in INTERNALS.items():
            with self.subTest(name=name):
                self.assertTrue(reason and (patterns or name in backend.velosim_builds.BUILDS or name in APPLICATION_NAMES))
                for text in ("", "Unexpected simulate status 1", "VSIM_ORACLE: %Error: x",
                             "File_grep: obj/vlt_sim.log: Regexp not found: x"):
                    self.assertFalse(internal_check(name, text))
        self.assertEqual([n for n in INTERNALS if VACUOUS in INTERNALS[n][1]], ["t_opt_assemble_cellarray_off"])

    def test_verdict_counts(self):
        rows = [dict(kind="driver-ok-other", driver_ok=True), dict(kind="no-simulation", driver_ok=True),
                dict(kind="not-applicable", driver_ok=False), dict(kind="skip", driver_ok=False),
                dict(kind="simulate-failure", driver_ok=False), dict(kind="missing"),
                dict(kind="intentional-difference", driver_ok=False)]
        self.assertEqual(verdicts(rows), dict(passed=2, failed=2, skipped=1, not_applicable=1,
                                              intentional_difference=1))

    def test_accepted_legal_code_is_not_a_pass(self):
        """A listed refusal is replaced by a build and a run of the design."""
        t = self.test
        t.name = "t_force_readwrite_unsup"
        Path(t.run_log_filename).write_text("*-* All Finished *-*\n")
        t.rc = 1
        with self.assertRaises(RuntimeError):
            t.compile(fails=True, expect_filename="t/x.out")
        t.rc, t.events, t.accepted = 0, [], []
        shutil.rmtree(Path(t.obj_dir, "build0"), ignore_errors=True)
        t.compile(fails=True, expect_filename="t/x.out")
        with self.assertRaises(InterruptedError):
            t.passes()
        row = self.row()
        self.assertEqual(t.events[-1]["phase"], "simulate")
        self.assertEqual(classify(row), "intentional-difference")
        self.assertIs(row["driver_ok"], False)
        self.assertEqual(classify(dict(row, events=[dict(row["events"][-1], status=1)])), "unexpected-status")
        self.assertNotEqual(classify(dict(row, error="x")), "intentional-difference")

    def test_differences_list(self):
        self.assertLessEqual(DIFFERENCES.keys(), inventory().keys())
        self.assertLessEqual(ENDLESS, DIFFERENCES.keys())
        self.assertFalse(DIFFERENCES.keys() & INTERNALS.keys())
        self.assertTrue(all(reason for reason, _ in DIFFERENCES.values()))
        tables = (OUTPUTS, GOLDENS, TRACES, REFUSALS)
        listed = [name for table in tables for name in table]
        # A failed check of the design and a waveform can differ together.
        self.assertEqual({name for name in listed if listed.count(name) > 1}, set(OUTPUTS) & set(TRACES))
        self.assertLessEqual(set(listed), DIFFERENCES.keys())
        self.assertTrue(all(entry for table in (*tables, MESSAGES) for entry in table.values()))
        self.assertLessEqual(set(MESSAGES) | set(TOPS), DIFFERENCES.keys())
        self.assertFalse(backend.EARLY_DISABLE & (DIFFERENCES.keys() | INTERNALS.keys()))
        self.assertLessEqual(set(backend.velosim_builds.BUILDS) | set(APPLICATION_NAMES), INTERNALS.keys())

    def test_known_refusal(self):
        """Illegal code counts only while its own fault is the only message."""
        t = self.test
        t.name = "t_infinite_recursion"
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        fault = REFUSALS[t.name]
        for status, text in ((2, fault), (1, fault + "\nelaboration error: more"), (1, ""), (1, fault + "\n")):

            def run(**kwargs):
                t.velosim_status = status
                Path(kwargs["logfile"]).write_text(text)

            shutil.rmtree(t.obj_dir)
            Path(t.obj_dir).mkdir()
            t.events, t.accepted = [], []
            with (self.subTest(status=status, text=text), patch.dict(backend.os.environ, env),
                  patch.object(t, "run", run)):
                if (status, text) != (1, fault + "\n"):
                    with self.assertRaises(RuntimeError):
                        t.compile()
                    continue
                t.compile()
                with self.assertRaises(InterruptedError):
                    t.passes()
                self.assertEqual(classify(self.row()), "intentional-difference")

    def test_known_refusal_of_the_reader(self):
        """The reader refuses with status 4, and a first line that counts its input is no message."""
        t = self.test
        t.name = "t_property_unsup"
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        for status, text, known in ((4, "classes=0\n" + REFUSALS[t.name], True), (139, REFUSALS[t.name], False),
                                    (4, "another message", False)):

            def run(**kwargs):
                t.velosim_status = status if t.phase == "generate" else 0
                Path(kwargs["logfile"]).write_text(text if t.phase == "generate" else "")
                if t.phase == "elaborate":
                    Path(t.obj_dir, "build0", "source.uhdm").write_bytes(b"graph")

            shutil.rmtree(t.obj_dir)
            Path(t.obj_dir).mkdir()
            t.events, t.accepted = [], []
            with (self.subTest(status=status, text=text), patch.dict(backend.os.environ, env), patch.object(t, "run", run)):
                if not known:
                    with self.assertRaises(RuntimeError):
                        t.compile()
                    continue
                t.compile()
                with self.assertRaises(InterruptedError):
                    t.passes()
                self.assertEqual(classify(self.row()), "intentional-difference")

    def test_known_messages(self):
        """Recorded messages of the front end replace the golden file, and any other text is an error."""
        t = self.test
        t.name = "t_assert_elab_p"
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        for text, known in ((MESSAGES[t.name] + "\n", True), (MESSAGES[t.name] + "\nmore", False)):

            def run(**kwargs):
                t.velosim_status = 0
                Path(kwargs["logfile"]).write_text(text if t.phase == "elaborate" else "")

            shutil.rmtree(t.obj_dir)
            Path(t.obj_dir).mkdir()
            t.events, t.accepted = [], []
            with (self.subTest(known=known), patch.dict(backend.os.environ, env), patch.object(t, "run", run)):
                if known:
                    t.compile(expect_filename="t/none.out")
                    self.assertEqual(t.accepted, [MESSAGES[t.name]])
                else:
                    with self.assertRaisesRegex(RuntimeError, "not the recorded message"):
                        t.compile(expect_filename="t/none.out")

    def test_left_out_builds(self):
        """Only the named build commands of a listed driver are left out, and only while the driver runs."""
        builds, t = backend.velosim_builds, self.test
        t.name = "t_hier_block_cmake"
        command = [f'cd "{t.obj_dir}" && cmake ..']
        with patch.object(builds.HierarchyWithCmake, "prepare") as prepare:
            t.phase = "driver"
            self.assertFalse(builds.leave_out(t, ["cat x"]))
            self.assertTrue(builds.leave_out(t, command))
            self.assertTrue(builds.leave_out(t, command))
            prepare.assert_called_once()
            t.phase = "simulate"
            self.assertFalse(builds.leave_out(t, command))
            t.name, t.phase = "t_queue_slice", "driver"
            self.assertFalse(builds.leave_out(t, command))
        self.assertEqual(builds.without_archives(t, ["a.cpp V__ALL.a"]), ["a.cpp V__ALL.a"])
        t.name = "t_embed1"
        self.assertEqual(builds.without_archives(t, ["a.cpp V__ALL.a"]), ["a.cpp"])

    def test_application_names(self):
        t = self.test
        t.name = "t_vpi_escape"
        source, ours, theirs = APPLICATION_NAMES[t.name]
        self.assertEqual(t.application_source("t/other.cpp"), "t/other.cpp")
        copy = t.application_source(source)
        self.assertNotEqual(copy, source)
        self.assertEqual(Path(copy).read_text(encoding="utf-8"), Path(source).read_text(encoding="utf-8").replace(theirs, ours))

    def test_trace_spelling(self):
        """Leading zeros and the brackets of a split variable's index are no difference."""
        ours, theirs = self.root / "ours.vcd", self.root / "theirs.vcd"
        ours.write_text("$scope module m $end\n$var wire 4 # x[-1] [3:0] $end\n$upscope $end\n#0\nb0010 #\n#5\nb0000 #\n")
        theirs.write_text("$scope module m $end\n$var wire 4 # x(-1) [3:0] $end\n$upscope $end\n#0\nb10 #\n#5\nb0 #\n")
        self.assertEqual(backend.trace_difference(ours, theirs), {})
        theirs.write_text(theirs.read_text().replace("b10 ", "b11 "))
        found = backend.trace_difference(ours, theirs)
        self.assertEqual(list(found), ["m.x[-1].[3:0]"])
        digest = hashlib.sha256(repr(sorted(found.items())).encode()).hexdigest()
        for known, expected in ((digest, True), ("0" * 64, False), (found, True)):
            with patch.dict(TRACES, m=known):
                self.assertIs(backend.recorded_trace("m", ours, theirs), expected)

    def test_known_trace_difference(self):
        """Every signal has to match the golden or its own recorded changes."""
        t = self.test
        t.name = "t_timing_osc"
        t.trace_filename, t.golden_filename = str(self.root / "a.vcd"), str(self.root / "b.vcd")
        vcd = "$scope module m $end\n$var wire 1 # x $end\n$var wire 8 $ y [7:0] $end\n$upscope $end\n"
        Path(t.golden_filename).write_text(vcd + "#0\n0#\nb1 $\n#5\n1#\n")
        with patch.dict(TRACES, t_timing_osc={"m.x": ((0, "0"), (7, "1"))}):
            Path(t.trace_filename).write_text(vcd + "#0\nb1 $\n0#\n#7\n1#\n")
            t.error("VCD miscompares a.vcd b.vcd")
            self.assertEqual(len(t.accepted), 1)
            for changes in ("#0\nb1 $\n0#\n#8\n1#\n", "#0\nb0 $\n0#\n#7\n1#\n", "#0\n0#\n#7\n1#\n"):
                Path(t.trace_filename).write_text(vcd + changes)
                with self.subTest(changes=changes), self.assertRaisesRegex(RuntimeError, "miscompares"):
                    t.error("VCD miscompares a.vcd b.vcd")

    def past_stops(self, printed, codes, first="%Error: t/t_queue_slice.v:131: x\n"):
        """Run t_queue_slice with these exit codes for its own design and for the copy."""
        t = self.test
        t.name, t.top_filename = "t_queue_slice", str(self.root / "t_queue_slice.v")
        t.events, t.accepted = [], []
        shutil.rmtree(t.obj_dir)
        Path(t.obj_dir).mkdir()
        Path(t.top_filename).write_text("`define stop $stop\nif (x) $stop;\n")
        t.run_log_filename = str(self.root / "run.log")
        copy = Path(t.obj_dir, "past_stops", "t_queue_slice.v")
        lines = "\n".join(printed).replace("t/t_queue_slice.v", str(copy)) + "\n"
        codes = iter(codes)

        def run(**kwargs):
            t.velosim_status = next(codes) if t.phase == "simulate" else 0
            if t.phase == "simulate":
                Path(kwargs["logfile"]).write_text(lines if "past_stops" in kwargs["logfile"] else first)

        recorded = tuple(line.replace("t/t_queue_slice.v", t.top_filename) for line in OUTPUTS["t_queue_slice"])
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        with (patch.dict(backend.os.environ, env), patch.object(t, "run", run),
              patch.dict(OUTPUTS, t_queue_slice=recorded)):
            t.compile()
            t.execute()
            t.passes()
        return copy

    def test_known_difference(self):
        """Only the exact recorded output, up to the end, is accepted."""
        known = OUTPUTS["t_queue_slice"]
        with self.assertRaises(InterruptedError):
            self.past_stops(known, (1, 0))
        copy = Path(self.test.obj_dir, "past_stops", "t_queue_slice.v").read_text()
        self.assertEqual(copy, '`define stop\nif (x) $write("stopped at line %0d\\n", `__LINE__);\n')
        row = self.row()
        self.assertEqual(classify(row), "intentional-difference")
        self.assertIs(row["driver_ok"], False)
        for event in row["events"]:
            event.pop("known_difference", None)
        self.assertEqual(classify(row), "unexpected-status")
        for printed, codes in ((known[:-1], (1, 0)), (("%Error: y", *known), (1, 0)), ((FINISHED,), (1, 0)),
                               (known, (1, 3)), (known, (124, 0))):
            with self.subTest(printed=printed, codes=codes), self.assertRaises(RuntimeError):
                self.past_stops(printed, codes)
        # Without a failed check it is an ordinary pass.
        self.test.ok = False
        self.past_stops(known, (0,), first=FINISHED + "\n")
        self.assertTrue(self.test.ok)

    def test_known_golden_difference(self):
        t = self.test
        t.name = "t_to_string_emitted"
        t.golden_filename, t.run_log_filename = str(self.root / "x.out"), str(self.root / "run.log")
        minus, plus = GOLDENS[t.name]
        Path(t.golden_filename).write_text(f"same\n{minus[1:]}\n{FINISHED}\n")
        message = "Line 2 miscompares; run.log != x.out"
        with (patch.dict(backend.os.environ, VELOSIM_CSHARP_CLI="cli.dll"),
              patch.object(Stub, "error_keep_going", Stub.error, create=True)):
            Path(t.run_log_filename).write_text(f"same\n{plus[1:]}\n{FINISHED}\n")
            t.error_keep_going(message)
            self.assertEqual(t.accepted, [message])
            Path(t.run_log_filename).write_text(f"other\n{plus[1:]}\n{FINISHED}\n")
            with self.assertRaisesRegex(RuntimeError, "not the recorded difference"):
                t.error_keep_going(message)

    def test_four_state_is_limited_to_named_drivers(self):
        """Only the listed X checks leave two-state mode, and their status records it."""
        self.assertLessEqual(backend.FOUR_STATE, inventory().keys())
        for name in ("t_assoc", "t_inside"):
            self.test.name, start = name, len(self.test.events)
            with patch.dict(backend.os.environ, VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_READER="reader",
                            VELOSIM_CSHARP_RUNTIME="runtime"):
                self.test.compile()
            generate = self.test.events[start + 1]["argv"]
            self.assertEqual("--four-state" in generate, name in backend.FOUR_STATE)
            self.assertEqual(self.test.four_state, name in backend.FOUR_STATE)

    def test_golden_stop(self):
        """A recorded fatal stop requires status 1 and cannot be skipped."""
        t = self.test
        stop, clean = self.root / "stop.out", self.root / "clean.out"
        stop.write_text("%Error: t/x.v:1: Verilog $stop\nAborting...\n")
        clean.write_text("%Error: printed\n*-* All Finished *-*\n")
        t.compile()
        with patch.dict(backend.os.environ, VELOSIM_CSHARP_CLI="cli.dll"):
            t.golden_filename = str(stop)
            with self.assertRaisesRegex(RuntimeError, "never simulated"):
                t.passes()
            for t.rc in (0, 2, 124, 139):
                with self.assertRaises(RuntimeError):
                    t.execute(expect_filename=str(stop))
            t.rc = 1
            t.execute(expect_filename=str(stop))
            event = t.events[-1]
            self.assertEqual(event["expected_stop"], "golden")
            self.assertTrue(event["checks"]["fails"])
            self.assertEqual(event["checks"]["expect_filename"], str(stop))
            t.passes()
            with self.assertRaises(RuntimeError):
                t.execute(expect_filename=str(clean))
            t.rc = 0
            t.execute(expect_filename=str(clean))
            self.assertNotIn("expected_stop", t.events[-1])
            t.golden_filename = str(clean)
            t.passes()
            # fails=test.vlt_all without a golden still asks for a stop.
            with self.assertRaises(RuntimeError):
                t.execute(fails=backend.VltAll())
            t.rc = 1
            t.execute(fails=backend.VltAll())
            self.assertEqual(t.events[-1]["expected_stop"], "driver")

    def test_verilator_bug_golden(self):
        """A golden that records a Verilator bug asks for the correct result instead."""
        t = self.test
        t.name = "t_tri_struct_packed"
        stop = self.root / "stop.out"
        stop.write_text("%Error: t/x.v:1: Verilog $stop\nAborting...\n")
        t.golden_filename = str(stop)
        t.compile()
        with patch.dict(backend.os.environ, VELOSIM_CSHARP_CLI="cli.dll"):
            t.rc = 1
            with self.assertRaises(RuntimeError):
                t.execute(expect_filename=str(stop))
            t.rc = 0
            t.execute(expect_filename=str(stop))
            event = t.events[-1]
            self.assertIn("4925", event["verilator_bug_golden"])
            self.assertFalse(event["checks"]["fails"])
            self.assertTrue(event["checks"]["check_finished"])
            self.assertIsNone(event["checks"]["expect_filename"])
            t.passes()

    def test_standalone_manifest_mismatch(self):
        with patch.dict(backend.os.environ, VELOSIM_CSHARP_CLI="cli.dll"), patch.object(
                backend, "digest", return_value="bad"):
            with self.assertRaisesRegex(RuntimeError, "standalone driver contract"):
                self.test.compile()
            self.assertEqual(self.test.standalone_rejection["reason"], "input-digest")
            self.assertIsNone(self.test.binary)

    def test_csharp_source_spelling(self):
        # Source identity is observable in diagnostics and __FILE__. An
        # absolute Linux path still needs conversion for Windows dotnet.
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet.exe",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        rng = random.Random(277001)
        names = ["t/custom.v", "./relative path/test.sv", "dir/../file.sv"]
        names.extend("t/" + "".join(rng.choices("abZ 1._-", k=12)) + ".sv" for _ in range(32))
        absolute = str(self.root / "absolute input.sv")
        with patch.dict(backend.os.environ, env), patch.object(
                backend.subprocess, "check_output", side_effect=lambda cmd, **kw: "host:" + cmd[-1]):
            for source in [*names, absolute]:
                with self.subTest(source=source):
                    start = len(self.test.events)
                    self.test.compile(top_filename=source)
                    call = self.test.events[start]
                    self.assertEqual(call["phase"], "elaborate")
                    self.assertEqual(call["argv"][-1], "host:" + absolute if source == absolute else source)
                    self.assertTrue(call["argv"][call["argv"].index("--uhdm") + 1].startswith("host:"))

    def test_protection_requires_a_protected_backend(self):
        # Never publish plain source or echo the key when protection was requested.
        for group in ("verilator_flags", "verilator_flags2", "verilator_flags3",
                      "driver_verilator_flags", "v_flags", "v_flags2"):
            for option in ("--protect-ids", "-protect-ids", "--protect-lib name",
                           "--protect-key placeholder", "-protect-key=placeholder"):
                with self.subTest(group=group, option=option):
                    with self.assertRaisesRegex(RuntimeError, "identifier protection") as caught:
                        self.test.compile(**{group: [option]})
                    self.assertNotIn("placeholder", str(caught.exception))
                    self.assertIsNone(self.test.binary)
                    self.assertEqual(self.test.phase, "unsupported")
                    self.assertEqual(self.test.events, [])
        # A literal containing the option in a macro is still an ordinary flag.
        self.test.compile(v_flags2=["+define+LABEL=--protect-ids"])
        self.assertTrue(self.test.binary)

    def test_csharp_protection_is_scoped_to_elaboration(self):
        # The upstream worker runs one driver in its own process. The opaque
        # key may reach the managed export only, including on a failed build.
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet.exe",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader",
                   VFE_PROTECT_KEY="previous", WSLENV="OLD")
        flags = ["--protect-ids", "--protect-key example-token"]
        def observe(**kw):
            if self.test.phase == "elaborate":
                self.assertIn("--protect-ids", kw["cmd"][0])
                self.assertEqual(backend.os.environ["VFE_PROTECT_KEY"], "example-token")
                self.assertIn("VFE_PROTECT_KEY", backend.os.environ["WSLENV"].split(":"))
            else:
                self.assertEqual(backend.os.environ["VFE_PROTECT_KEY"], "previous")
            self.assertNotIn("example-token", str(kw))
            self.test.velosim_status = self.test.rc

        with patch.dict(backend.os.environ, env), patch.object(
                backend.subprocess, "check_output", side_effect=lambda cmd, **kw: "host:" + cmd[-1]), patch.object(
                self.test, "run", side_effect=observe):
            self.test.compile(verilator_flags2=flags)
            self.assertTrue(self.test.binary)
            self.assertEqual(len(self.test.events), 3)
            self.test.rc = 1
            with self.assertRaisesRegex(RuntimeError, "Unexpected elaborate status"):
                self.test.compile(verilator_flags2=flags)
            self.assertIsNone(self.test.binary)
            self.assertEqual(backend.os.environ["VFE_PROTECT_KEY"], "previous")
            self.assertEqual(backend.os.environ["WSLENV"], "OLD")
            self.assertNotIn("example-token", json.dumps(self.test.events))
            for malformed in (flags[:1], flags[1:], flags + flags, flags + ["--protect-lib x"],
                              ["--protect-ids", "--protect-key ''"], ["--protect-ids", "--protect-key --binary"]):
                with self.assertRaisesRegex(RuntimeError, "identifier protection"):
                    self.test.compile(verilator_flags2=malformed)
                self.assertEqual(len(self.test.events), 4)

    def test_busy_host_timeouts(self):
        # Check both the enforced shell deadline and the recorded evidence.
        log = self.root / "simulation.log"
        log.write_text("clean run\n")
        with patch.object(self.test, "run", wraps=self.test.run) as calls:
            self.test.compile()
            self.test.execute(logfile=str(log))
        self.assertEqual([e["timeout_seconds"] for e in self.test.events], [300, 900, 120])
        self.assertEqual([c.kwargs["cmd"][0].split()[:4] for c in calls.call_args_list],
                         [["timeout", "-k", "3", s] for s in ("300", "900", "120")])

    def test_library_deck(self):
        flags = ["-y", "rtl", "-v", "cells.v", "+libext+.vi+.v"]
        self.test.compile(v_flags2=flags)
        argv = self.test.events[-2]["argv"]
        start = argv.index("-y")
        self.assertEqual(argv[start:start + len(flags)], flags)
        for group in ("-v", "-y --timing", "-f unpinned.f"):
            with self.assertRaisesRegex(RuntimeError, "compile argument"):
                self.test.compile(v_flags2=[group])

    def test_gate_dependencies(self):
        # Both programs must actually run in the scheduler's environment.
        for solver, jq, missing in [
            ("Usage: z3", "jq-1.7", None),
            ("", "jq-1.7", "z3"),
            ("Usage: z3", "missing", "jq"),
            ("broken", "jq-.", "z3, jq"),
        ]:
            with self.subTest(solver=solver, jq=jq), patch.object(
                    backend.subprocess, "check_output", side_effect=[solver, jq]):
                if missing:
                    with self.assertRaisesRegex(SystemExit, "VSIM_INFRA_DEPENDENCY " + missing):
                        backend.require_gate_dependencies()
                else:
                    backend.require_gate_dependencies()
        for failure in [FileNotFoundError(), backend.subprocess.TimeoutExpired("z3", 5),
                        backend.subprocess.CalledProcessError(1, "jq")]:
            with patch.object(backend.subprocess, "check_output", side_effect=failure):
                with self.assertRaisesRegex(SystemExit, "VSIM_INFRA_DEPENDENCY z3, jq"):
                    backend.require_gate_dependencies()

    def test_inventory(self):
        self.assertEqual(len(inventory()), 2238)
        with self.assertRaises(FileExistsError):
            backend.prepare()
        with patch.object(backend, "digest", return_value="wrong"), self.assertRaises(ValueError):
            backend.prepare()

    def test_host_and_timescale_contract(self):
        for arg in ("--sc --exe", "--binary --sc --timing", "-sc"):
            with self.assertRaisesRegex(RuntimeError, "SystemC"):
                self.test.compile(verilator_flags2=[arg])
        for arg in ("--timescale", "--timescale --timing", "--timescale=",
                    "--timescale-override 1ns/1ps", "--timescale 1ns/1ps --timescale=1ns/1ns"):
            with self.assertRaisesRegex(RuntimeError, "timescale"):
                self.test.compile(verilator_flags2=[arg])
        self.assertEqual(self.test.events, [])
        for option in ("--timescale 10ps/1ps", "--timescale=10ps/1ps"):
            self.test.compile(verilator_flags2=[option])
            args = self.test.events[-2]["argv"]
            self.assertEqual(args[args.index("--timescale")+1], "10ps/1ps")

    def test_wrapper_timing_flags(self):
        for option in ("--timing", "--no-timing"):
            self.test.compile(verilator_flags2=[option])
            self.assertIn(option, self.test.events[-2]["argv"])

    def test_contract(self):
        t = self.test
        t.compile()
        t.execute(expect_filename="reference.out", check_finished=True)
        t._write_status()
        row, = reconcile({t.name: backend.digest(t.py_filename)}, self.root)
        self.assertEqual(row["kind"], "driver-ok-golden")
        self.assertFalse(row["qualified"])
        gen, native, run = row["events"]
        self.assertIn("+define+TEST=2", gen["argv"])
        self.assertIn("t/custom.v", gen["argv"])
        self.assertIn("-f", gen["argv"])
        self.assertEqual(gen["argv"][gen["argv"].index("-f") + 1], "input.vc")
        self.assertNotIn("--top", gen["argv"])
        self.assertEqual(gen["argv"][gen["argv"].index("--prefix") + 1], "Vt")
        self.assertIn("-O3", native["argv"])
        self.assertIn("TMPDIR=" + str(Path(t.obj_dir, "build0").resolve()), native["argv"])
        self.assertEqual(run["argv"], [native["argv"][-1], "+seed=1"])
        self.assertEqual(run["checks"]["expect_filename"], "reference.out")
        self.assertTrue(run["checks"]["check_finished"])
        with self.assertRaises(RuntimeError):
            t.compile(make_main=False)
        with self.assertRaises(RuntimeError):
            t.execute()

    def test_timing_contract(self):
        self.test.compile(timing_loop=True, sim_time=2100, main_time_multiplier=1e-6 / 1e-9)
        gen, native = self.test.events
        self.assertIn("--timing", gen["argv"])
        for flag in ("-DVS_TIMING_LOOP=1", "-DVS_SIM_TIME=2100ULL", "-DVS_MULT=1000ULL"):
            self.assertIn(flag, native["argv"])

    def test_csharp_ascending_range_preference(self):
        """A Verilator lint preference cannot change scheduling or disable C# checks."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        with patch.dict(backend.os.environ, env):
            t.compile(verilator_flags2=["--binary", "-Wno-ASCRANGE"])
            elab, gen, native = t.events[-3:]
            self.assertEqual(elab["range_policy"], "verilator-only-preference")
            self.assertIn("-DVS_SELF_DRIVEN=1", native["argv"])
            for event in (elab, gen, native):
                self.assertNotIn("-Wno-ASCRANGE", event["argv"])
            # Lint options are dropped since wave 268 and trace ones since PR 65. They
            # never change simulation, so they must not reach any phase either.
            for flags in (["--binary", "-Wno-ASCRANGE -Wno-ASCRANGE"], ["-Wno-ASCRANGE"],
                          ["--binary", "-Wno-ASCRANGE --trace-fst"]):
                t.compile(verilator_flags2=flags)
                self.assertEqual([event["phase"] for event in t.events[-3:]],
                                 ["elaborate", "generate", "native"])
                for event in t.events[-3:]:
                    self.assertFalse({"-Wno-ASCRANGE", "--trace-fst"} & set(event["argv"]))
            with self.assertRaises(RuntimeError):
                t.compile(verilator_flags2=["--binary", "-Wno-ASCRANGE --unknown"])

    def test_csharp_constraint_diagnostic_policy(self):
        """Upstream warning preferences must never disable semantic checks."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        with patch.dict(backend.os.environ, env):
            t.compile(verilator_flags2=["-Wno-CONSTRAINTIGN"])
            self.assertEqual([event["phase"] for event in t.events[-3:]], ["elaborate", "generate", "native"])
            self.assertEqual(t.events[-3]["constraint_policy"], "reject-unsupported")
            for event in t.events[-3:]:
                self.assertNotIn("-Wno-CONSTRAINTIGN", event["argv"])
            # A flag that only starts like this one is ordinary lint, not the policy.
            t.compile(verilator_flags2=["-Wno-CONSTRAINTIGNX"])
            self.assertNotIn("constraint_policy", t.events[-3])
            with self.assertRaises(RuntimeError):
                t.compile(verilator_flags2=["-Wno-CONSTRAINTIGN --unknown"])

    def test_reduction_contract(self):
        """Only the upstream golden and the exact rejection together can pass."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        t.compile_log_filename = str(self.root / "compile.log")
        golden = self.root / "reference.out"
        golden.write_text("%Warning-CONSTRAINTIGN: probe")
        config = dict(fails=True, expect_filename=str(golden))
        with patch.dict(backend.os.environ, env):
            for value in ("-1", "", "12x", "0x20", "2147483648", "16 --timing"):
                with self.assertRaises(RuntimeError):
                    t.compile(verilator_flags2=["--constraint-array-limit", value], **config)
            options = ["--constraint-array-limit", "16"]
            with self.assertRaisesRegex(RuntimeError, "Unexpected diagnostic status"):
                t.compile(verilator_flags2=options, **config)
            t.rc = 1
            Path(t.compile_log_filename).write_text("parser failed")
            with self.assertRaisesRegex(RuntimeError, "Missing fatal"):
                t.compile(verilator_flags2=options, **config)
            Path(t.compile_log_filename).write_text(golden.read_text())
            t.compile(verilator_flags2=options, **config)
            event = t.events[-1]
            self.assertEqual(event["phase"], "diagnostic")
            self.assertEqual(event["checks"], config)
            self.assertEqual(event["argv"][-2:], options)
            self.assertEqual(event["golden_sha256"], backend.digest(golden))

    def test_golden_refusals(self):
        """Only faults in the source count, never features Verilator lacks."""
        golden = self.root / "refusal.out"

        def faults(*lines):
            golden.write_text("\n".join([*lines, "%Error: Exiting due to 1 error(s)"]) + "\n")
            return backend.golden_refusals(golden)
        self.assertEqual(faults("%Error: t/a.v:3:1: bad", "    3 | code", "%Error-NOTIMING: t/a.v:4:1: worse"),
                         {("t/a.v", 3): ["bad"], ("t/a.v", 4): ["worse"]})
        self.assertEqual(faults("%Warning-WIDTH: t/a.v:3:1: narrow"), {("t/a.v", 3): ["narrow"]})
        self.assertEqual(faults("%Warning-WIDTH: t/a.v:3:1: narrow", "%Error: no top"), {None: ["no top"]})
        # Follow-on errors on an unsupported line are dropped with it.
        self.assertEqual(faults("%Error-UNSUPPORTED: t/a.v:3:1: Unsupported: x", "%Error: t/a.v:3:9: not found"), {})
        self.assertEqual(faults("%Error: Internal Error: t/a.v:3:1: broke"), {})
        golden.write_text("%Error: t/a.v:3:1: printed by a run\n")
        self.assertEqual(backend.golden_refusals(golden), {})
        self.assertEqual(backend.golden_refusals(self.root / "missing.out"), {})

    def test_golden_limits(self):
        """A golden is set aside only if every error in it is a Verilator limit."""
        golden = self.root / "limit.out"
        unsupported, internal = "%Error-UNSUPPORTED: t/a.v:3:1: Unsupported: x", "%Error: Internal Error: t/a.v:3:1: broke"
        illegal, policy, end = "%Error: t/a.v:4:1: bad", "%Error-NEEDTIMINGOPT: t/a.v:4:1: which", "%Error: Exiting due to 1 error(s)"
        for lines, expected in (((unsupported, end), True), ((internal,), True), ((unsupported, internal), True),
                                ((unsupported, illegal, end), False), ((illegal, internal), False),
                                ((policy, internal), False), ((policy, end), False), ((illegal, end), False),
                                (("%Warning-WIDTH: t/a.v:3:1: narrow", end), False),
                                ((unsupported,), False), (("plain text",), False),
                                (("%Warning-UNOPTFLAT: t/a.v:3:1: Signal unoptimizable: x", end), True),
                                (("%Warning-UNOPTFLAT: t/a.v:3:1: Signal unoptimizable: x", illegal, end), False),
                                (("%Error: t/a.v:4:1: Expecting a data type, not DOT: ''", end), True),
                                (("%Error-UNSUPPORTED: t/a.v:3:1: Unsupported: Force / release statement with complex select expression", end), False),
                                ((unsupported, "%Error: t/a.v:3:1: Modport item not found: 'p'",
                                  "%Error: t/a.v:9:1: Can't find definition of 'p' in dotted variable/method: 'i.p'", end), True),
                                ((unsupported, "%Error: t/a.v:9:1: Can't find definition of 'p' in dotted variable/method: 'i.p'", end), False)):
            golden.write_text("\n".join(lines) + "\n")
            with self.subTest(lines=lines):
                self.assertIs(backend.golden_limit(golden), expected)
        self.assertFalse(backend.golden_limit(None))
        self.assertFalse(backend.golden_limit(self.root / "missing.out"))

    def test_limit_contract(self):
        """Legal code that only Verilator refuses must build, and is recorded."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        golden = self.root / "limit.out"
        golden.write_text("%Error-UNSUPPORTED: t/a.v:3:1: Unsupported: x\n%Error: Exiting due to 1 error(s)\n")
        with patch.dict(backend.os.environ, env):
            t.compile(fails=False, expect_filename=str(golden))
            self.assertIsNotNone(t.binary)
            self.assertFalse(t.refused)
            self.assertEqual(t.limit_golden, backend.digest(golden))
            self.assertFalse(any(event["checks"].get("expect_filename") for event in t.events))
            # A front end that refuses the code too must fail the driver.
            t.rc = 1
            with self.assertRaisesRegex(RuntimeError, "Unexpected elaborate status"):
                t.compile(fails=False, expect_filename=str(golden))

    def test_refusal_contract(self):
        """A refusal passes only on the golden's lines and for the golden's reasons."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        t.compile_log_filename = str(self.root / "compile.log")
        log = Path(t.compile_log_filename)
        golden = self.root / "refusal.out"
        fork, wait = (f"elaboration error: VFE_NO_TIMING t/a.v:{n} a wait cannot be built with --no-timing\n" for n in (3, 5))
        golden.write_text("%Error-NOTIMING: t/a.v:3:1: Fork statements require --timing\n"
                          "%Error-NOTIMING: t/a.v:5:1: Wait statements require --timing\n%Error: Exiting due to 2 error(s)\n")
        with patch.dict(backend.os.environ, env):
            for fails in (True, False):
                config = dict(fails=fails, expect_filename=str(golden), verilator_flags2=["--no-timing"])
                t.rc = 0
                log.write_text(fork + wait)
                with self.assertRaisesRegex(RuntimeError, "Unexpected diagnostic status"):
                    t.compile(**config)
                t.rc = 1
                for text, reason in ((fork, "not reported"), ("", "accepted"), ("t/a.v:3:1: error: expected\n", "unrelated"),
                                     (fork + wait + wait.replace(":5 ", ":6 "), "not in the golden"),
                                     (fork + wait + "elaboration error: unknown module 'x'\n", "unrelated"),
                                     (fork + wait.replace("NO_TIMING", "STREAM_WIDTH"), "not in the golden")):
                    log.write_text(text)
                    with self.subTest(text=text), self.assertRaisesRegex(RuntimeError, "VSIM_REFUSAL.*" + reason):
                        t.compile(**config)
                log.write_text(fork + wait)
                t.compile(**config)
                event = t.events[-1]
                self.assertEqual((event["phase"], event["diagnostic"]), ("diagnostic", "illegal-source"))
                self.assertIn("--no-timing", event["argv"])
                self.assertEqual(event["golden_sha256"], backend.digest(golden))
                count = len(t.events)
                t.execute()
                self.assertEqual(len(t.events), count)
            # Without a golden, only errors that call the source illegal count.
            t.compile(fails=True)
            log.write_text("elaboration error: VFE_STREAM_SLICE t/a.v:3 unknown width\n")
            with self.assertRaisesRegex(RuntimeError, "unrelated"):
                t.compile(fails=True)
            golden.write_text("%Error-UNSUPPORTED: t/a.v:3:1: Unsupported: x\n%Error: Exiting due to 1 error(s)\n")
            with self.assertRaises(RuntimeError):
                t.compile(fails=True, expect_filename=str(golden))
            t.rc = 0
            t.compile()
            self.assertIsNotNone(t.binary)
            self.assertFalse(t.refused)

    def test_lint_and_private_goldens(self):
        """Warnings are looked for only on request, and a golden kept for Verilator still counts."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        t.compile_log_filename = str(self.root / "compile.log")
        log = Path(t.compile_log_filename)
        golden = self.root / "refusal.out"
        end = "%Error: Exiting due to 1 error(s)\n"
        with patch.dict(backend.os.environ, env):
            golden.write_text("%Warning-UNOPTFLAT: t/a.v:3:1: Signal unoptimizable: Circular combinational logic: 't.x'\n" + end)
            t.rc = 1
            log.write_text("%Warning-UNOPTFLAT: t/a.v:3: Circular combinational logic: 'x'\n")
            t.compile(fails=True, expect_filename=str(golden), verilator_flags2=["-fno-dfg"])
            self.assertIn("--lint", t.events[-1]["argv"])
            for text, reason in (("%Warning-UNOPTFLAT: t/a.v:4: Circular combinational logic: 'x'\n", "not in the golden"),
                                 ("%Warning-STMTDLY: t/a.v:3: Ignoring delay\n", "not in the golden"), ("", "accepted")):
                log.write_text(text)
                with self.subTest(text=text), self.assertRaisesRegex(RuntimeError, "VSIM_REFUSAL.*" + reason):
                    t.compile(fails=True, expect_filename=str(golden), verilator_flags2=["-fno-dfg"])
            # The parser gives up at a syntax error, so later faults are not in the golden.
            method = "elaboration error: VFE_COVERGROUP_METHOD t/a.v:{} illegal method\n"
            faults = {("t/a.v", 9): ["syntax error, unexpected function"]}
            self.assertIsNone(backend.refusal_mismatch(method.format(9) + method.format(11), faults))
            self.assertIn("not in the golden", backend.refusal_mismatch(method.format(8) + method.format(9), faults))
            self.assertIn("not reported", backend.refusal_mismatch(method.format(11), faults))

    def test_csharp_function_and_public_options(self):
        """Keep function calls and VPI independent of process splitting."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        with patch.dict(backend.os.environ, env):
            for wrong in ("--public-flat-rwx", "--public-flat-rw --public-flat-rw",
                          "--public-flat-rw -fno-inline",
                          "-fno-inline-funcs --fno-inline-funcs"):
                with self.assertRaises(RuntimeError):
                    t.compile(verilator_flags2=[wrong])
            t.compile(verilator_flags2=["--public-flat-rw"])
            self.assertEqual(t.events[-2]["argv"][-1], "--public-flat-rw")
            self.assertNotIn("-fno-inline", t.events[-1]["argv"])
            t.compile(v_flags2=["-fno-inline-funcs"])
            self.assertNotIn("--no-inline", t.events[-2]["argv"])
            self.assertEqual(t.events[-2]["function_inlining"], "disabled")
            self.assertIn("-fno-inline", t.events[-1]["argv"])

    def test_csharp_startup_contract(self):
        """Require separate compiled startup names for successive builds."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        with patch.dict(backend.os.environ, env):
            for _ in range(2):
                i = len(t.events)  # build directory is keyed by the next event
                t.compile()
                suffix = f"Vt_assoc___024root__build{i}__Slow.cpp"
                self.assertEqual(t.events[-2]["argv"][-3:], ["--split-initial", suffix, t.obj_dir])
                self.assertIn("-I" + t.obj_dir, t.events[-1]["argv"])

    def test_csharp_positive_lint(self):
        """Pinned positive lint checks the model without providing an executable."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        lint = dict(make_main=False, make_top_shell=False, verilator_make_gmake=False,
                    verilator_flags=["--lint-only", "-Mdir", t.obj_dir, "--debug-check"])
        with patch.dict(backend.os.environ, env):
            t.compile()
            self.assertTrue(t.binary)
            t.compile(**lint)
            self.assertIsNone(t.binary)
            self.assertEqual([e["phase"] for e in t.events[-3:]], ["elaborate", "generate", "lint"])
            self.assertIn("-fsyntax-only", t.events[-1]["argv"])
            with self.assertRaises(RuntimeError):
                t.execute()
            for wrong in (dict(fails=True), dict(expect_filename="expected"), dict(make_pli=True),
                          dict(make_main=True), dict(verilator_flags=["--lint-only"]),
                          dict(verilator_flags2=["--binary"]), dict(timing_loop=True)):
                with self.assertRaises(RuntimeError):
                    t.compile(**{**lint, **wrong})

    def test_csharp_dpi_headers(self):
        """Header-only and unlinked DPI drivers get the generated header and no executable."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        t = self.test
        target = self.root / "headers"
        step = t.step

        def generate(phase, limit, argv, *rest, **options):
            step(phase, limit, argv, *rest, **options)
            if phase == "generate" and "--dpi-hdr" in argv:
                Path(argv[argv.index("--dpi-hdr") + 1]).write_text("// Imports: defined in C\n")

        with patch.dict(backend.os.environ, env), patch.object(t, "step", generate):
            t.compile(verilator_make_gmake=False,
                      verilator_flags=["-Mdir", str(target), "--dpi-hdr-only"])
            self.assertEqual([e["phase"] for e in t.events], ["elaborate", "generate"])
            self.assertEqual([f.name for f in target.iterdir()], [t.vm_prefix + "__Dpi.h"])
            self.assertIsNone(t.binary)
            t.compile(verilator_make_gmake=False)
            self.assertEqual(t.events[-1]["phase"], "lint")
            self.assertTrue(Path(t.obj_dir, t.vm_prefix + "__Dpi.h").is_file())
            self.assertIsNone(t.binary)
            t.compile()
            self.assertEqual(t.events[-1]["phase"], "native")
            self.assertNotIn("--dpi-hdr", t.events[-2]["argv"])
            self.assertNotIn("VERILATOR", t.events[-3]["argv"])
            t.compile(v_flags2=["t/t_assoc.cpp"])
            front = next(e for e in t.events[-4:] if e["phase"] == "elaborate")
            self.assertIn("VERILATOR", front["argv"])

    def test_csharp_binary_schedule(self):
        """The executable owns time in either upstream binary flag channel."""
        env = dict(VELOSIM_CSHARP_CLI="cli.dll", VELOSIM_CSHARP_DOTNET="dotnet",
                   VELOSIM_CSHARP_RUNTIME="runtime", VELOSIM_CSHARP_READER="reader")
        with patch.dict(backend.os.environ, env):
            for key in ("v_flags2", "verilator_flags2"):
                self.test.compile(**{key: ["--binary"]})
                front, generate, native = self.test.events[-3:]
                self.assertIn("-y", front["argv"])
                self.assertIn("+libext+.v", front["argv"])
                self.assertNotIn("--binary", front["argv"])
                self.assertNotIn("--binary", generate["argv"])
                self.assertIn("-DVS_TIMING_LOOP=1", native["argv"])
                self.assertIn("-DVS_SELF_DRIVEN=1", native["argv"])
            for opts in (dict(timing_loop=True), dict(make_pli=True),
                         dict(verilator_flags2=["--binary"]), dict(verilator_flags2=["--sc"])):
                with self.assertRaises(RuntimeError):
                    self.test.compile(v_flags2=["--binary"], **opts)
            with self.assertRaises(RuntimeError):
                self.test.compile(v_flags2=["-v --binary"])

    def test_self_driven_binary(self):
        self.test.compile(verilator_flags2=["--binary --assert"])
        gen, native = self.test.events
        self.assertIn("--timing", gen["argv"])
        self.assertIn("-DVS_SELF_DRIVEN=1", native["argv"])
        self.test.compile(verilator_flags2=["--binary --no-timing"])
        self.assertIn("--no-timing", self.test.events[2]["argv"])

    def test_noninline_generation(self):
        for key in ("v_flags2", "verilator_flags2"):
            self.test.compile(**{key: ["-fno-inline"]})
            self.assertEqual(self.test.events[-2]["argv"].count("-fno-inline"), 1)

    def test_self_driven_without_external_main(self):
        self.test.compile(make_main=False, verilator_flags2=["--binary"])
        self.assertIn("-DVS_SELF_DRIVEN=1", self.test.events[-1]["argv"])
        for opts in ([], ["--main"], ["--exe custom.cpp --binary"], ["--binary --main custom.cpp"]):
            with self.assertRaises(RuntimeError):
                self.test.compile(make_main=False, verilator_flags2=opts)

    def test_rejected(self):
        for options in (dict(v_flags2=["--ignored"]), dict(fails=True),
                        dict(timing_loop=True, verilator_flags2=["--binary"]),
                        dict(make_pli=True), dict(sim_time=0), dict(sim_time=True),
                        dict(main_time_multiplier=0.25), dict(main_time_multiplier=float("nan")),
                        dict(sim_time=2**63, main_time_multiplier=2), dict(timing_loop="no")):
            with self.assertRaises(RuntimeError):
                self.test.compile(**options)
        Path(self.test.obj_dir, "build0").mkdir()
        with self.assertRaises(FileExistsError):
            self.test.compile()

    def test_uvm_verdict(self):
        """A UVM run passes only with a clean report summary and the testbench's own message."""
        import velosim_uvm as uvm
        clean = "UVM_ERROR :    0\nUVM_FATAL :    0\n"
        self.assertEqual(uvm.verdict(clean + uvm.PASSED), "")
        self.assertIn("didn't print", uvm.verdict(clean))
        self.assertIn("no report summary for UVM_ERROR", uvm.verdict(uvm.PASSED))
        self.assertIn("no report summary for UVM_FATAL", uvm.verdict("UVM_ERROR :    0\n" + uvm.PASSED))
        self.assertIn("no report summary for UVM_ERROR", uvm.verdict(clean + clean + uvm.PASSED))
        for kind in ("UVM_ERROR", "UVM_FATAL"):
            text = kind + " tb.sv(3) @ 5: top [T] wrong\n" + clean.replace(kind + " :    0", kind + " :    1") + uvm.PASSED
            self.assertEqual(uvm.verdict(text), f"1 {kind}: {kind} tb.sv(3) @ 5: top [T] wrong")

    def test_uvm_exit_status(self):
        """One failed step or verdict fails the whole UVM run, and so does a run that can't start."""
        import contextlib
        import io
        import velosim_uvm as uvm
        clean = "UVM_ERROR :    0\nUVM_FATAL :    0\n" + uvm.PASSED
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()):
            root = Path(tmp)
            (root / "verilator/test_regress/t/uvm").mkdir(parents=True)
            (root / "velosim_verilated.hpp").write_text("")
            base = ["--verilator", str(root / "verilator"), "--cli", __file__, "--reader", __file__, "--runtime", tmp,
                    "--dotnet", "sh", "--cxx", "sh", "--only", "^hello-2017-"]
            def steps(kind, *_):
                if kind == broken:
                    raise uvm.Failed("crash", kind)
                return "" if broken == "verdict" else clean
            for broken, status in [(None, 0), ("elaborate", 1), ("generate", 1), ("native", 1), ("simulate", 1), ("verdict", 1)]:
                with patch.object(uvm, "step", steps), patch.object(uvm, "checks", lambda: [("hello-2017-nodpi", "2017", False, None)]):
                    self.assertEqual(uvm.main([*base, "--out", str(root / str(broken))]), status, broken)
            self.assertEqual(uvm.main([*base, "--out", str(root / "none"), "--only", "no such check"]), 2)
            self.assertEqual(uvm.main([*base, "--out", str(root / "gone"), "--cxx", "no-such-compiler"]), 2)

    def test_uvm_steps(self):
        """A step that exits with an error, dies or hangs ends its check."""
        import velosim_uvm as uvm
        with tempfile.TemporaryDirectory() as tmp:
            log = Path(tmp, "log")
            self.assertEqual(uvm.step("ok", ["sh", "-c", "echo fine"], log, 20), "fine\n")
            for command, kind in [("exit 3", "run"), ("kill -SEGV $$", "crash"), ("sleep 20", "run-timeout")]:
                with self.assertRaises(uvm.Failed) as caught:
                    uvm.step("run", ["sh", "-c", command], log, 1)
                self.assertEqual(caught.exception.args[0], kind)

    def test_wait_word_through_driver(self):
        # Exercise the generated sibling driver's actual PTY and waitpid.
        # Signal only its disposable bash child, never the test runner.
        import types
        import velosim_driver as driver
        t = self.test
        t._uses_asan = False
        t._run_output = lambda *_: None
        args = types.SimpleNamespace(benchmark=False, interactive_debugger=False)
        with patch.object(driver, "Args", args, create=True):
            for command, status, sig in [("exit 1", 1, None), ("kill -HUP $$", 1, 1),
                                         ("kill -KILL $$", 9, 9), ("exit 9", 9, None)]:
                driver.VlTest.run(t, cmd=[command], fails=True)
                self.assertEqual((t.velosim_status, t.velosim_signal), (status, sig))

    def test_wait_signal(self):
        # The PTY wait word for SIGHUP is 1, the same integer as the
        # upstream normalized status of an ordinary expected failure.
        t = self.test
        t.compile()
        t.rc = 1
        t.execute(fails=True)
        event = t.events[-1]
        row = dict(events=[event], forced=False, driver_ok=True, error=None, skip=None)
        self.assertEqual(classify(row), "driver-ok-negative")
        for signal, expected in [(1, "signal-termination"), (9, "timeout-or-kill")]:
            event.update(status=signal, signal=signal)
            self.assertEqual(classify(row), expected)
        event.update(status=9, signal=None)
        row["phase"], row["error"] = "simulate", "exit 9"
        self.assertEqual(classify(row), "simulate-failure")

        def signalled(**kwargs):
            t.velosim_status = t.velosim_signal = 1

        with patch.object(t, "run", side_effect=signalled), self.assertRaisesRegex(RuntimeError, "signal"):
            t.execute(fails=True)
        self.assertEqual(t.events[-1]["signal"], 1)
        t.execute(fails=True)
        self.assertIsNone(t.events[-1]["signal"])

    def test_negative(self):
        t = self.test
        t.compile()
        for t.rc in (0, 2, 3, 124, 137, 139):
            with self.assertRaises(RuntimeError):
                t.execute(fails=True)
        t.rc = 1
        t.execute(fails=True)
        t._write_status()
        row = json.loads(Path(t.obj_dir, "velosim.json").read_text())
        self.assertEqual(classify(row), "timeout-or-kill")
        row["events"] = row["events"][-1:]
        self.assertEqual(classify(row), "driver-ok-negative")
        row["events"][0]["status"] = 0
        self.assertEqual(classify(row), "unexpected-status")
        row["forced"] = True
        self.assertEqual(classify(row), "forced")

    def test_diagnostic_before_finish(self):
        t = self.test
        t.compile()
        log = Path(t.obj_dir, "sim.log")
        t.run_log_filename = str(log)
        for prefix in (b"%Error:", b"  %Fatal:"):
            log.write_bytes(prefix + b" mismatch\n*-* All Finished *-*\n")
            with self.assertRaisesRegex(RuntimeError, "VSIM_ORACLE"):
                t.execute()
            self.assertIn("mismatch", t.events[-1]["unexpected_diagnostic"])
        log.write_bytes(b"*-* All Finished *-*\n")
        t.execute()
        self.assertNotIn("unexpected_diagnostic", t.events[-1])

    def test_provenance(self):
        t = self.test
        expected = {t.name: backend.digest(t.py_filename)}
        def result():
            row, = reconcile(expected, self.root)
            return row["kind"]
        self.assertEqual(result(), "missing")
        t._write_status()
        self.assertEqual(result(), "no-simulation")
        with self.assertRaises(ValueError):
            list(reconcile({}, self.root))
        path = Path(t.obj_dir, "velosim.json")
        data = json.loads(path.read_text())
        for key, value in (("id", "other"), ("driver_sha256", ""), ("qualified", True)):
            path.write_text(json.dumps({**data, key: value}))
            self.assertEqual(result(), "invalid")
        rng = random.Random(2238)
        for _ in range(100):
            path.write_bytes(rng.randbytes(rng.randrange(64)))
            self.assertEqual(result(), "invalid")


class VpiRequests(unittest.TestCase):
    """velosim_vpi accepts a closed list of options and refuses the rest."""

    @staticmethod
    def request(*flags):
        import velosim_vpi
        return velosim_vpi.Request(dict(make_flags=[], v_flags=["-f input.vc"], verilator_flags2=list(flags),
                                        v_flags2=[], v_other_filenames=[]))

    def test_selection(self):
        import velosim_vpi
        self.assertTrue(velosim_vpi.wanted(dict(verilator_flags2=["--exe --vpi x.cpp"], v_flags2=[])))
        self.assertFalse(velosim_vpi.wanted(dict(verilator_flags2=["x.cpp"], v_flags2=["+define+vpi"])))
        # The driver's own main program needs no VPI, but a generated one is not the driver's.
        own = dict(verilator_flags2=["--exe x.cpp"], v_flags2=[], make_main=False)
        self.assertTrue(velosim_vpi.wanted(own))
        self.assertFalse(velosim_vpi.wanted({**own, "make_main": True}))
        self.assertFalse(velosim_vpi.wanted({**own, "verilator_flags2": ["--exe --main x.cpp"]}))

    def test_options(self):
        made = self.request("--exe --vpi --public-depth 1 -LDFLAGS '-ldl -rdynamic' +define+A=1 -Wno-WIDTH t/a.cpp t/a.cpp")
        self.assertTrue(made.exe and not made.binary)
        self.assertEqual(made.reader, ["--public-depth", "1"])
        self.assertEqual(made.frontend, ["-D", "A=1"])
        self.assertEqual((made.sources, made.link), (["t/a.cpp"], ["-ldl", "-rdynamic"]))

    def test_refusals(self):
        import velosim_vpi
        for flags in ("--vpi --converge-limit 5", "--vpi -Wno-fatal", "--vpi --public-depth x", "--vpi -LDFLAGS -lm",
                      "--vpi --CFLAGS -DX", "--vpi --prefix 1a", "--vpi --public-depth", "--vpi notes.txt"):
            with self.subTest(flags), self.assertRaises(velosim_vpi.Refused):
                self.request(flags)

    def test_cpu_setting(self):
        import velosim_vpi
        for cpu, flags in ((None, []), ("", []), ("portable", []), ("native", ["-march=native"]), ("x86-64-v3", ["-march=x86-64-v3"])):
            with self.subTest(cpu), patch("platform.machine", return_value="x86_64"), \
                    patch.dict(os.environ, {} if cpu is None else {"VELOSIM_CPU": cpu}):
                if cpu is None:
                    os.environ.pop("VELOSIM_CPU", None)
                self.assertEqual(velosim_vpi.cpu_flags(), flags)
        for cpu, flags in (("native", ["-mcpu=native"]), ("apple-m1", ["-mcpu=apple-m1"]), ("armv8.4-a", ["-march=armv8.4-a"])):
            with self.subTest(cpu), patch("platform.machine", return_value="arm64"), patch.dict(os.environ, {"VELOSIM_CPU": cpu}):
                self.assertEqual(velosim_vpi.cpu_flags(), flags)
        with patch.dict(os.environ, {"VELOSIM_CPU": "-O0"}), self.assertRaises(SystemExit):
            velosim_vpi.cpu_flags()

    def test_implementation_text(self):
        import velosim_vpi
        self.assertEqual(velosim_vpi.unescape(r"a\nb\\n\"c"), 'a\nb\\n"c')

    def test_control_file(self):
        import velosim_vpi
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "a.vlt"
            path.write_text('`verilator_config // note\npublic_flat_rw -module "t" -var "a*" @(posedge t.clk)\npublic_module -module "sub"\n')
            self.assertEqual(velosim_vpi.control_rules(path), ["rule\tflat_rw\tt\ta*", "rule\tmodule\tsub\t"])
            path.write_text('`verilator_config\nsformat -task "show" -var "text"\n')
            formats = []
            self.assertEqual((velosim_vpi.control_rules(path, formats), formats), ([], ["show.text"]))
            self.assertEqual(self.request("--exe --vpi " + str(path)).frontend, ["--format-argument", "show.text"])
            with self.assertRaises(velosim_vpi.Refused):
                velosim_vpi.control_rules(path)
            path.write_text('`verilator_config\nlint_off -rule WIDTH\n')
            with self.assertRaises(velosim_vpi.Refused):
                velosim_vpi.control_rules(path)


class SystemCRequests(unittest.TestCase):
    """velosim_sc adds SystemC's options to the closed list, and nothing else."""

    def request(self, *flags):
        import velosim_sc
        return velosim_sc.Request(dict(make_flags=[], v_flags=["-f input.vc"], verilator_flags2=list(flags),
                                       v_flags2=[], v_other_filenames=[]))

    def test_selection(self):
        import velosim_sc
        self.assertTrue(velosim_sc.wanted(dict(verilator_flags2=["--vpi --sc"], v_flags2=[])))
        self.assertTrue(velosim_sc.wanted(dict(verilator_flags2=[], v_flags2=["-sc"])))
        self.assertFalse(velosim_sc.wanted(dict(verilator_flags2=["+define+sc --binary"], v_flags2=[])))

    def test_options(self):
        made = self.request("--sc --pins-bv 2 --timescale=10ps/1ps", "--trace-vcd -notrace --vpi --stats")
        self.assertEqual(made.reader, ["--pins-bv", "2", "--timescale", "10ps/1ps"])
        self.assertEqual(made.frontend, ["--timescale", "10ps/1ps"])
        self.assertEqual((made.trace, made.vpi, made.stats, made.exe), (False, True, True, False))

    def test_coverage(self):
        made = self.request("--sc --coverage-line")
        self.assertEqual((made.coverage, made.reader), (True, ["--coverage-line"]))
        self.assertFalse(self.request("--sc").coverage)

    def test_refusals(self):
        from velosim_vpi import Refused
        for flags in ("--sc --binary", "--sc --prefix A", "--sc --pins-bv", "--sc --coverage-expr", "--sc --savable",
                      "--sc --pins-inout-enables", "--sc -Wno-fatal"):
            with self.subTest(flags), self.assertRaises(Refused):
                self.request(flags)

    def test_library(self):
        import velosim_sc
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "include").mkdir()
            (root / "lib").mkdir()
            (root / "include" / "systemc").write_text("")
            (root / "lib" / "libsystemc.a").write_bytes(b"\0_ZN7sc_core30sc_api_version_2_3_4_cxx201402L\0")
            found = velosim_sc.Library(dict(SYSTEMC=tmp))
            self.assertEqual(found.path, root / "lib" / "libsystemc.a")
            self.assertEqual(found.defines, ["-DSC_CPLUSPLUS=201402L"])


class Comparison(unittest.TestCase):
    """Probe campaign accounting with one driver and deliberately stale evidence."""

    def test_front_end_program(self):
        """vfe-cs starts by itself, vfe-cs.dll through .NET."""
        front_end = backend.velosim_builds.front_end
        with patch.dict(backend.os.environ, VELOSIM_CSHARP_CLI="cli/vfe-cs.dll", VELOSIM_CSHARP_DOTNET="dotnet.exe"):
            self.assertEqual(front_end(), ("dotnet.exe", ["cli/vfe-cs.dll"]))
        for name in ("vfe-cs", "vfe-cs.exe"):
            with patch.dict(backend.os.environ, VELOSIM_CSHARP_CLI="cli/" + name, VELOSIM_CSHARP_DOTNET="dotnet"):
                self.assertEqual(front_end(), (str(Path("cli", name).resolve()), []))

    def test_native_snapshot(self):
        """A campaign with the native front end records that one program, and not the files of vfe-cs.dll."""
        from velosim_results import campaign_backend, front_end_files
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "csharp/cli").mkdir(parents=True)
            cli = root / "csharp/cli/vfe-cs"
            cli.write_text("program")
            self.assertEqual(front_end_files(root), ("csharp/cli/vfe-cs",))
            env = dict(VELOSIM_CSHARP_CLI=str(cli), VELOSIM_CSHARP_READER=str(root / "csharp/reader"),
                       VELOSIM_CSHARP_RUNTIME=str(root / "csharp/runtime"))
            self.assertEqual(campaign_backend(root, env), "csharp")
            # Beside vfe-cs.dll, vfe-cs is only its starter, so the snapshot must name the library.
            (root / "csharp/cli/vfe-cs.dll").write_text("library")
            self.assertEqual(len(front_end_files(root)), 5)
            with self.assertRaises(ValueError):
                campaign_backend(root, env)

    def test_csharp_snapshot(self):
        from velosim_results import campaign_hashes, campaign_backend
        from velosim_compare import load_run
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            root = base / "test_regress"
            files = ("driver.py", "input.vc", "velosim_backend.py", "velosim_driver.py", "velosim_vpi.py", "velosim_sc.py",
                     "csharp/runtime/velosim_vpi_objects.hpp", "csharp/runtime/velosim_systemc.hpp", "upstream_host.cpp", "csharp/reader", "csharp/cli/Vfe.dll",
                     "csharp/cli/RailwayForge.dll", "csharp/cli/vfe-cs.dll",
                     "csharp/cli/vfe-cs.deps.json", "csharp/cli/vfe-cs.runtimeconfig.json",
                     "csharp/runtime/velosim_lv.hpp", "csharp/runtime/velosim_vpi_decls.h", "csharp/runtime/velosim_verilated.hpp")
            for name in files:
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(name)
            env = dict(VELOSIM_CSHARP_CLI=str(root / "csharp/cli/vfe-cs.dll"),
                       VELOSIM_CSHARP_READER=str(root / "csharp/reader"),
                       VELOSIM_CSHARP_RUNTIME=str(root / "csharp/runtime"))
            self.assertEqual(campaign_backend(root, {}), "native")
            self.assertEqual(campaign_backend(root, env), "csharp")
            hashes = campaign_hashes(root, "csharp")
            self.assertEqual(set(files), set(hashes))
            with self.assertRaises(ValueError):
                campaign_hashes(root, "other")
            for key in env:
                with self.assertRaises(ValueError):
                    campaign_backend(root, {**env, key: str(base)})
            summary = dict(selected=0, qualified=0, driver_ok=0, simulated=0,
                           counts={}, backend="csharp", hashes=hashes)
            (base / "summary.json").write_text(json.dumps(summary))
            (base / "drivers.jsonl").write_text("")
            load_run(base, {})
            for name in files:
                path = root / name
                path.write_text("changed")
                with self.assertRaises(ValueError):
                    load_run(base, {})
                path.write_text(name)
            (root / "csharp/cli/Vfe.dll").unlink()
            with self.assertRaises(FileNotFoundError):
                campaign_hashes(root, "csharp")

    def test_integrity(self):
        from velosim_compare import load_run
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            root = base / "test_regress"
            root.mkdir()
            hashes = {}
            for name in ("driver.py", "input.vc", "velosim_backend.py", "velosim_driver.py",
                         "velosim_cc", "upstream_host.cpp"):
                (root / name).write_text(name)
                hashes[name] = backend.digest(root / name)
            summary = dict(selected=1, qualified=0, driver_ok=1, simulated=0,
                           counts={"no-simulation": 1}, hashes=hashes)
            (base / "summary.json").write_text(json.dumps(summary))
            row = dict(id="t_demo", driver_sha256="abc", qualified=False, forced=False,
                       driver_ok=True, events=[], skip=False, error=None, kind="no-simulation")
            ledger = base / "drivers.jsonl"

            def load(*entries):
                ledger.write_text("".join(json.dumps(x) + "\n" for x in entries))
                return load_run(base, {"t_demo": "abc"})

            self.assertEqual(load(row)[0]["t_demo"], row)
            for bad in [(), (row, row), (dict(row, driver_sha256="wrong"),),
                        (dict(row, qualified=True),), (dict(row, kind="driver-ok-other"),),
                        (dict(row, driver_ok=1),),
                        (dict(row, driver_ok=False, kind="no-verdict"),)]:
                with self.assertRaises(ValueError):
                    load(*bad)
            (root / "velosim_cc").write_text("another compiler")
            with self.assertRaises(ValueError):
                load(row)

    def test_delta(self):
        from velosim_compare import compare
        no_sim = dict(driver_sha256="same", driver_ok=True, kind="no-simulation", events=[])
        failed = dict(no_sim, driver_ok=False, kind="generate-failure")
        success = dict(no_sim, kind="driver-ok-other", events=[dict(phase="simulate", timeout_seconds=120)])
        delta = compare(dict(a=no_sim, b=success, c=failed), dict(a=success, b=failed, c=no_sim))
        self.assertEqual((delta["newSimulations"], delta["lostSimulations"]), (1, 1))
        self.assertEqual([v["framework"] for v in delta["changes"]], [0, -1, 1])
        self.assertEqual(delta["phaseLimits"], {"simulate": [120]})
        self.assertEqual(delta["qualified"], 0)
        with self.assertRaises(ValueError):
            compare(dict(a=failed), {})
        with self.assertRaises(ValueError):
            compare(dict(a=failed), dict(a=dict(success, driver_sha256="new")))


class Reachability(unittest.TestCase):
    """Exercise original-driver coverage replay independently of pass credit."""

    def test_guards(self):
        from velosim_reach import guards
        marker = 'vsim_rt::sv_print("Verilog $stop");'
        self.assertEqual(guards("if (ok) {\n} else {\n  " + marker + "\n}"), [(3, 1)])
        # A closed sibling must never inherit an earlier guard. Vary indentation.
        rng = random.Random(2238)
        for _ in range(100):
            gap = " " * rng.randint(1, 15)
            text = "\n".join(["if (enabled) {", gap + "if (bad) {", gap * 2 + marker,
                              gap + "}", gap + marker, "}", marker])
            self.assertEqual(guards(text), [(3, 2), (5, 1), (7, None)])

    def test_failure_guards(self):
        """Fatal calls and explicit failure displays can guard separate checks."""
        from velosim_reach import guards
        for marker in ("%%Fatal: test:3: Verilog $fatal", "FAIL: mismatch"):
            emit = 'vsim_rt::sv_print(true, \'d\', {vsim_rt::FmtArg::str("' + marker + '")});'
            self.assertEqual(guards("if (bad) {\n  " + emit + "\n}"), [(2, 1)])
            self.assertEqual(guards(emit), [(1, None)])
        self.assertEqual(guards('vsim_rt::sv_print("Expected FAIL: text");'), [])
        self.assertEqual(guards('auto label = "Verilog $fatal";'), [])

    def test_multiline_draw(self):
        """A call per element can execute more often than its outer branch."""
        from velosim_reach import guards
        marker = 'vsim_rt::sv_print("Verilog $stop");'
        rng = random.Random(2238)
        for _ in range(100):
            outer = " " * rng.randint(1, 16)
            body = " " * rng.randint(1, 16)
            suffix = rng.choice(("== 0x0ULL", "!= 0x1ULL"))
            opening = outer + "if ((static_cast<uint64_t>([&]() -> uint64_t {"
            if rng.getrandbits(1):
                opening += " auto& _rng=vsim_rt::sv_rng();"
            lines = ["if (enabled) {", opening, body + "if (limit) {",
                     body + rng.choice(("  auto x = [&]() { return draw(); }();",
                                        "  auto x=([&]() { return ix(); }()); if (x<0) return 0;")),
                     body + "}",
                     body + "return 1ULL; }() " + suffix + ") != 0)) {",
                     outer + "  " + marker, outer + "}", outer + marker, "}"]
            self.assertEqual(guards("\n".join(lines)), [(7, 2), (9, 1)])
            # A damaged end must never attribute the site to the parent.
            lines[5] = body + "return 1ULL; }() ??? {"
            self.assertEqual(guards("\n".join(lines))[0], (7, None))

    def test_multiline_diagnostic(self):
        """A failed-check macro may repeat the draw in its diagnostic."""
        from velosim_reach import guards
        marker = 'vsim_rt::sv_print("Verilog $stop");'
        lines = ["    if ((static_cast<uint64_t>([&]() -> uint64_t {",
                 "  return 1ULL; }() != 0x1ULL) != 0)) {",
                 "      vsim_rt::sv_print(false, [&]() -> uint64_t {",
                 "  auto x = [&]() { return draw(); }();",
                 "  return 1ULL; }());",
                 "      " + marker, "    }", marker]
        self.assertEqual(guards("\n".join(lines)), [(6, 1), (8, None)])

    def test_companion_sources(self):
        from velosim_companions import variants

        def source(path):
            if "interface_gen" in path.name:
                return 'assign my_intf.val = \'1;\n$display("%m %d", sig);\n$write("*-* All Finished");'
            alias = ("cc_index_t" if "mpkg" in path.name else
                     "bus_rq_t" if "mod1" in path.name else
                     "rq_t" if "nested6" in path.name else "p0_rq2_t")
            return "localparam type " + alias + " = foo.bar;"

        with patch.object(Path, "read_text", autospec=True, side_effect=source):
            items = list(variants())
            self.assertEqual(len(items), 12)
            self.assertTrue(all("$bits(sample_width)" in body for _, body, _, _ in items[:5]))
            self.assertTrue(all("#2;" in body and "bit=%d" in body for _, body, _, _ in items[5:]))
        with patch.object(Path, "read_text", return_value="missing anchor"):
            with self.assertRaises(ValueError):
                list(variants())

    def test_replay(self):
        from velosim_reach import observe
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            name = "t_sample"
            build = base / "obj_velosim" / name / "build0"
            build.mkdir(parents=True)
            (base / "t").mkdir()
            source = base / "t" / (name + ".py")
            source.write_bytes(b"sample")
            (build.parent / "vlt_sim.log").write_bytes(b"same")
            events = [dict(phase=p, checks={}, status=0) for p in ("generate", "native", "simulate")]
            row = dict(id=name, driver_sha256=backend.digest(source), events=events,
                       forced=False, error=None, skip=False, driver_ok=True)
            with self.assertRaises(ValueError):
                observe(dict(row, id="../bad"), base, base)
            with self.assertRaises(ValueError):
                observe(dict(row, driver_sha256="bad"), base, base)
            with self.assertRaises(ValueError):
                observe(dict(row, forced=True), base, base)
            self.assertEqual(observe(dict(row, events=events * 2), base, base)["status"], "multiple-builds")
            header = build / "Vt.h"
            header.write_text("")
            self.assertEqual(observe(row, base, base)["status"], "no-stop-sites")
            (base / "t" / "input.mem").write_bytes(b"11")
            header.write_text('if (bad) {\n  sv_print("Verilog $stop");\n}\nload("t/input.mem");')
            events[1]["argv"] = []
            with self.assertRaises(ValueError):
                observe(row, base, base)
            events[1]["argv"] = ["-DVS_TIMING_LOOP=0", "-DVS_SELF_DRIVEN=0",
                                  "-DVS_SIM_TIME=1100ULL", "-DVS_MULT=1ULL"]
            events[2]["argv"] = ["alternate"]
            self.assertEqual(observe(row, base, base)["status"], "custom-arguments")
            events[2]["argv"] = [str(Path("obj_velosim", name, "build0", "Vt"))]

            def simulate(args, local, timeout, log):
                if log == "run.log":
                    (local / log).write_bytes(b"same")
                if log == "lines.log":
                    (local / log).write_text("   1|   0|if (bad) {\n   2|   |unknown")
            with patch("velosim_reach.run", side_effect=simulate):
                result = observe(row, base, base)
                self.assertEqual(result["hits"], ["0"])
                self.assertTrue(result["output_match"])
                self.assertNotIn("qualified", result)
                self.assertEqual((base / name / "t" / "input.mem").read_bytes(), b"11")

            managed = dict(row, events=[dict(phase="elaborate", checks={}, status=0), *events])
            with self.assertRaisesRegex(ValueError, "C# runtime"):
                observe(managed, base, base)
            runtime = base / "runtime"
            runtime.mkdir()
            (runtime / "velosim_verilated.hpp").touch()
            events[1]["argv"].append("-I" + str(runtime))
            with patch("velosim_reach.run", side_effect=simulate) as replay:
                result = observe(managed, base, runtime)
                self.assertTrue(result["output_match"])
                self.assertIn("-I" + str(runtime), replay.call_args_list[0].args[0])
            # A startup guard at the same line as a header guard must
            # carry the hit count for the correct source, even on replay.
            part = build.parent / "Vt_assoc___024root__build0__Slow.cpp"
            original = header.read_text()
            part.write_text(original)
            header.write_text(original + '\n#include "' + part.name + '"\n')
            parent = str(Path("obj_velosim", name))
            events[0]["argv"] = ["reader", "--split-initial", part.name, parent]
            events[1]["argv"].append("-I" + parent)
            events[0]["initial_source_sha256"] = backend.digest(part)
            def separate(args, local, timeout, log):
                if log == "initial.log":
                    (local / log).write_text("   1|   9|if (bad) {")
                else:
                    simulate(args, local, timeout, log)
            with patch("velosim_reach.run", side_effect=separate):
                split = observe(managed, base, build.parent)
                self.assertEqual(split["sources"], ["Vt.h", part.name])
                self.assertEqual(split["hits"], ["0", "9"])
            part.write_text("")
            with self.assertRaisesRegex(ValueError, "changed initial"):
                observe(managed, base, base)
            del events[0]["initial_source_sha256"]
            events[0]["argv"] = ["reader"]
            events[1]["argv"].pop()
            header.write_text(original)
            # Replay exactly one deterministic, nonzero C# seed. Extra
            # arguments, overflow, duplicates and other paths remain unknown.
            seed = "+verilator+seed+"
            executable = events[2]["argv"][0]
            for flags in ([seed+"0"], [seed+"-1"], [seed+"1", seed+"2"],
                          [seed+"2147483648"], ["+other"], [seed+"1x"]):
                events[2]["argv"] = [executable, *flags]
                self.assertEqual(observe(managed, base, base)["status"], "custom-arguments")
            events[2]["argv"] = [executable, seed+"42"]
            self.assertEqual(observe(row, base, base)["status"], "custom-arguments")
            with patch("velosim_reach.run", side_effect=simulate) as replay:
                result = observe(managed, base, base / "t")
                self.assertEqual(result["seed"], 42)
                self.assertEqual(replay.call_args_list[1].args[0][-2:], ["./probe", seed+"42"])
            events[1]["argv"].append("-fno-inline")
            self.assertEqual(observe(managed, base, base)["status"], "split-classes")
            events[0]["function_inlining"] = "disabled"
            events[0]["argv"] = ["reader", "--no-inline"]
            self.assertEqual(observe(managed, base, base)["status"], "split-classes")
            events[0]["argv"] = ["reader"]
            with patch("velosim_reach.run", side_effect=simulate) as replay:
                result = observe(managed, base, build)
                self.assertTrue(result["output_match"])
                self.assertIn("-fno-inline", replay.call_args_list[0].args[0])
            events[1]["argv"].pop()
            with self.assertRaisesRegex(ValueError, "inlining flag"):
                observe(managed, base, base)
            managed["events"][0]["status"] = 1
            with self.assertRaisesRegex(ValueError, "positive simulation"):
                observe(managed, base, base)


class DiagnosticTests(unittest.TestCase):
    """Keep failing-stage evidence distinct even in multi-error logs."""

    def test_messages(self):
        from velosim_diagnostics import diagnostic
        self.assertEqual(diagnostic(""), "empty log")
        self.assertEqual(diagnostic("notice\nt/x.sv:3:2: error: expected 'x'"), "parser: expected")
        self.assertEqual(diagnostic("codegen error: unresolved function call 'new'"),
                         "codegen error: unresolved function call 'new'")
        rng = random.Random(162)
        for _ in range(100):
            tag = f"t/v{rng.randrange(100)}.v:{rng.randrange(999)}:7"
            self.assertEqual(diagnostic(f"codegen error: VSIM_UNSUPPORTED {tag} delay\nerror: later"),
                             "unsupported: delay")

    def test_managed_generation_banner(self):
        from velosim_diagnostics import diagnostic
        rng = random.Random(496001)
        for _ in range(128):
            count = rng.randrange(1000)
            prefix = f"classes={count} calls={count+1} tasks={count+2}\r\n"
            path = rf"C:\work space\hdl\unit{count}.sv:{count}:5"
            msg = f"VSIM_UNSUPPORTED {path} FORK_FRAME: nested fork"
            self.assertEqual(diagnostic(prefix + msg + "\nerror: secondary"), "FORK_FRAME: nested fork")
            self.assertEqual(diagnostic(prefix + f"unsupported hierarchical reference 'u{count}' at line {count}"),
                             "unsupported hierarchical reference <name>")
        self.assertEqual(diagnostic(prefix), "missing generation diagnostic")
        self.assertEqual(diagnostic(prefix + "unsupported operator (VpiOpType=58)"),
                         "unsupported operator (VpiOpType=58)")
        self.assertEqual(diagnostic("classes=x calls=0 tasks=0"), "classes=x calls=0 tasks=0")
        self.assertEqual(diagnostic(prefix + "VSIM_UNSUPPORTED invalid location"),
                         "VSIM_UNSUPPORTED invalid location")

    def test_evidence(self):
        from velosim_diagnostics import group
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            log = Path("obj_velosim/t_a/a.log")
            (root / log.parent).mkdir(parents=True)
            (root / log).write_text("error: primary")
            event = dict(phase="generate", status=1, log=str(log))
            rows = dict(t_a=dict(kind="generate-failure", events=[event]),
                        t_b=dict(kind="simulate-failure"))
            self.assertEqual(group(root, rows), [dict(message="error: primary", count=1, drivers=["t_a"])])
            event["log"] = "obj_velosim/t_b/b.log"
            with self.assertRaises(ValueError):
                group(root, rows)
            event["status"] = 0
            with self.assertRaises(ValueError):
                group(root, rows)


if __name__ == "__main__":
    unittest.main()
