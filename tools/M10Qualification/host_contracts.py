"""Check the actual host against independent time/clock traces, without HDL lowering."""
from pathlib import Path
import subprocess
import tempfile
import unittest

# The fake model publishes an interior event and a coincident edge. Its
# output exposes scheduling independently of generated display functions.
MODEL = r"""
#include <cstdio>
namespace vsim_rt { void sv_srandom(int) {} }
struct VerilatedContext {
    unsigned long long now = 0;
    bool done = false;
    void commandArgs(int, char**) {}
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

    def test_schedules(self):
        timed = ("VS_TIMING_LOOP=1", "VS_SIM_TIME=3ULL", "VS_MULT=10ULL")
        self.trace("0/0 3/0 10/1 20/0 final", *timed, "CLOCK", "FINISH=20")
        self.trace("0/0 3/0 10/0 20/0 final", *timed, "FINISH=20")
        self.trace("0/0 3/0 10/1 20/0", *timed, "CLOCK", "FINISH=30", status=3)
        self.trace("0/0 3/0 10/0 20/0", *timed, "FINISH=30", status=3)
        self.trace("0/0", *timed, "STUCK", "FINISH=30", status=4)
        self.trace("0/0 10/1 15/0 final", "CLOCK", "FINISH=15")
        self.trace("0/0 100/1 150/0 final", "VS_TIMING_LOOP=0", "VS_SIM_TIME=20ULL",
                   "VS_MULT=10ULL", "CLOCK", "FINISH=150")


if __name__ == "__main__":
    unittest.main()
