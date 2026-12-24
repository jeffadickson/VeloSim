"""Verilator v5.050 drivers that VeloSim fails on purpose.

Each driver below expects Verilator to refuse legal code, or to complain about
it, because of a choice or a gap of Verilator's own. VeloSim's rule is to run
legal code, so it can only pass by refusing code that it can run.

velosim_backend.py builds the design like any other instead of expecting the
refusal. When VeloSim builds and runs it, the row is "intentional-difference",
never a pass. When it does not, the row stays a failure: the feature is missing
from VeloSim too. Illegal code never belongs here.
"""
UNSUPPORTED = "expects Verilator to refuse legal code that it does not support: "
TIMING = "expects Verilator to refuse a design with timing unless an option says how to handle it"
FOURSTATE = "expects a message that Verilator's own --fourstate option is unfinished"

# driver: (reason, messages of the driver's own checks to set aside)
DIFFERENCES = {
    "t_disable_genfor_unsup": (UNSUPPORTED + "disable of a block in a generate loop", ()),
    "t_disable_within_task_unsup": (UNSUPPORTED + "disable of a fork from inside a task", ()),
    "t_force_readwrite_unsup": (UNSUPPORTED + "force of a variable that is also passed by reference", ()),
    "t_fourstate_fourstate_hier_unsup": (FOURSTATE, ()),
    "t_fourstate_fourstate_unsup": (FOURSTATE, ()),
    "t_order_wireloop": ("expects Verilator's warning that a combinational loop is slow to simulate",
                         (r"File_grep: \S+/vlt_compile\.log: Regexp not found: %Warning-UNOPTFLAT: .*",)),
    "t_property_s_eventually_unsup": (UNSUPPORTED + "a cycle delay inside s_eventually", ()),
    "t_property_unsup": (UNSUPPORTED + "eventually with a range", ()),
    "t_timing_unset1": (TIMING, ()),
    "t_timing_unset2": (TIMING, ()),
    "t_timing_unset3": (TIMING, ()),
}

# These designs have no $finish, so a clean build is all there is to check.
ENDLESS = frozenset(("t_order_wireloop", "t_timing_unset3"))
