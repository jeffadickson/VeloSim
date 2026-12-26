"""Check the actual host against independent time/clock traces, without HDL lowering."""
from pathlib import Path
import subprocess
import tempfile
import unittest

# The fake model publishes an interior event and a coincident edge. Its
# output exposes scheduling independently of generated display functions.
MODEL = r"""
#include <cstdio>
namespace vsim_rt { unsigned long long run_seed = 0; void sv_srandom(int) {} }
struct VerilatedContext {
    unsigned long long now = 0;
    bool done = false;
    bool halt_cast = false;
    void fatalOnCastFailure(bool enabled) { halt_cast = enabled; }
    void commandArgs(int, char**) {}
    bool gotError() const {
#ifdef BAD_OPTIONS
        return true;
#else
        return false;
#endif
    }
    void timeInc(unsigned long long n) { now += n; }
    void time(unsigned long long n) { now = n; }
    auto time() const { return now; }
    bool gotFinish() const { return done; }
};
struct Vt {
    VerilatedContext* c;
    bool _aborted = false;
#ifdef CLOCK
    bool clk = true;
#else
    static constexpr bool level = false;
#endif
    bool eventsPending() const { return c->now < 20; }
    auto nextTimeSlot() const {
#ifdef STUCK
        return c->now;
#else
        return c->now < 3 ? 3ULL : c->now < 10 ? 10ULL : 20ULL;
#endif
    }
    void eval() {
        // Fail even a clockless trace if the assertion policy was lost.
        if (!c->halt_cast) { std::puts("NO_ASSERT_POLICY"); c->done = true; return; }
#ifdef CLOCK
        const bool level = clk;
#endif
        std::printf("%llu/%d ", c->now, level);
        c->done = c->now >= FINISH;
    }
    void final() { std::puts("final"); }
};
"""


class Host(unittest.TestCase):
    def trace(self, expected, *defines, status=0):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "Vt.h").write_text(MODEL)
            exe = root / "host"
            subprocess.run(["clang++-19", "-std=c++20", "-I", tmp,
                            *["-D" + d for d in defines], "upstream_host.cpp",
                            "-o", exe], check=True, timeout=30)
            result = subprocess.run([exe], capture_output=True, text=True, timeout=3)
            self.assertEqual(result.returncode, status, result.stderr)
            self.assertEqual(result.stdout.strip(), expected)

    def test_finish_with_ready_peer(self):
        # The marker cannot certify a check in another process that is still
        # runnable at finish. Peers without a $finish run first since wave 244,
        # so their failures are seen. If both may finish, the peer still runs
        # to the end of the step. A later deadline is not reached.
        done = "*-* All Finished *-*"
        stop = "%Error: {src}:3: Verilog $stop\nAborting..."
        failed = "[1] %Error: race.sv:3: Assertion failed in top.t.u: 'assert' failed.\n" + stop
        for check, output, status in (
                ("#1 $stop;", stop, 1),
                ("#1 assert (0);", failed, 1),
                ("#1 if ($time == 0) $finish; else $stop;", done + "\n" + stop, 1),
                ("#2 $stop;", done, 0)):
            with self.subTest(check=check), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                source = root / "race.sv"
                source.write_text(f"""
module child;
  initial {check}
endmodule
module t;
  initial begin
    #1;
    $display("*-* All Finished *-*");
    $finish;
  end
  child u();
endmodule
""")
                subprocess.run(["./velosim_cc", "--cc", "--verilator-compat", "--top", "t",
                                "--prefix", "Vt", "--Mdir", tmp, str(source)],
                               check=True, timeout=30)
                exe = root / "race"
                subprocess.run(["clang++-19", "-std=c++20", "-I", tmp, "-pthread",
                                "-DVS_TIMING_LOOP=1", "-DVS_SELF_DRIVEN=1",
                                "-DVS_SIM_TIME=1100ULL", "-DVS_MULT=1ULL",
                                "upstream_host.cpp", "-o", exe], check=True, timeout=90)
                result = subprocess.run([exe], capture_output=True, text=True, timeout=5)
                self.assertEqual(result.stdout.strip(), output.replace("{src}", str(source)))
                self.assertEqual(result.returncode, status, result.stderr)
                self.assertEqual("VSIM_ORACLE" in result.stderr, status == 5)

    def test_invalid_options_prevent_startup(self):
        self.trace("", "FINISH=20", "BAD_OPTIONS", status=1)

    def test_schedules(self):
        timed = ("VS_TIMING_LOOP=1", "VS_SIM_TIME=3ULL", "VS_MULT=10ULL")
        self.trace("0/0 3/0 10/1 20/0 final", *timed, "CLOCK", "FINISH=20")
        self.trace("0/0 3/0 10/0 20/0 final", *timed, "FINISH=20")
        # --binary must not inject clock edges even if the port exists.
        self.trace("0/0 3/0 10/0 20/0 final", *timed, "CLOCK", "VS_SELF_DRIVEN=1", "FINISH=20")
        self.trace("0/0 3/0 10/1 20/0", *timed, "CLOCK", "FINISH=30", status=3)
        self.trace("0/0 3/0 10/0 20/0", *timed, "FINISH=30", status=3)
        self.trace("0/0", *timed, "STUCK", "FINISH=30", status=4)
        self.trace("0/0 10/1 15/0 final", "CLOCK", "FINISH=15")
        self.trace("0/0 100/1 150/0 final", "VS_TIMING_LOOP=0", "VS_SIM_TIME=20ULL",
                   "VS_MULT=10ULL", "CLOCK", "FINISH=150")


if __name__ == "__main__":
    unittest.main()
