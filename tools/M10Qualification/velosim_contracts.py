"""Exercise registration, original contracts and deliberately corrupted evidence."""
import json
from pathlib import Path
import random
import tempfile
import unittest
from unittest.mock import patch

import velosim_backend as backend
from velosim_results import classify, inventory, reconcile


class Stub:
    """Emulate only the upstream call boundary for deterministic fault injection."""
    def __init__(self, directory):
        self.obj_dir = directory
        self.py_filename = "t/t_assoc.py"
        self.name = "t_assoc"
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
        for opts in ([], ["--exe custom.cpp --binary"], ["--binary --main custom.cpp"]):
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


if __name__ == "__main__":
    unittest.main()
