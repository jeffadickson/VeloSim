"""Verilator v5.050 drivers that also check Verilator's own internals.

Each driver below builds and runs a real design, and then checks something that
only Verilator can have: a figure of one of its optimization passes, a count of
its syntax tree nodes, or the name or text of a C++ file or makefile it writes.
VeloSim has no such pass or file, so that check can neither pass nor fail.

velosim_backend.py sets aside only the messages matched here. Every other check
of the driver still applies: the design must build, run and match its golden,
and a figure that VeloSim does report must be right. A driver that passes all of
those is "not-applicable", never a pass. Anything else is a failure as before.

Add a driver only when nothing but such a check fails. A missing feature, a
VeloSim bug, a lint policy of Verilator or a use of its build tools does not
belong here. When in doubt, leave the driver out.
"""
import re


def figure(name):
    """A line of the statistics report that VeloSim has nothing to count for."""
    return r"File_grep: \S+__stats\.txt: Regexp not found: .*" + re.escape(name) + ".*"


def absent(name):
    """A file that only Verilator's C++ back end writes. `name` is a regexp."""
    return (r"File_contents file not found: \S*" + name
            + r"|glob_one: pattern '\S*" + name + "' does not match any files"
            + r"|File_contents file not found: No_file_found")


# Marks a check that passes only because VeloSim has nothing to look at.
VACUOUS = object()

HIERARCHY = "looks for the intermediate source files and block count of Verilator's hierarchical build"
TO_STRING = "looks for to_string() in Verilator's C++ file of each class, and counts how many it wrote"
UNKNOWNS = "counts the else branches that Verilator's unknown-value pass adds"
SPLIT = "counts the variables that Verilator's SplitVar pass splits"
CASES = "counts the tables and branches that Verilator turns case statements into"
SLICE = "counts the array slices that Verilator's slice pass skips"
SLICED = "counts the array assignments that Verilator's slice pass splits"
TRIGGERS = "counts the triggers in Verilator's scheduler"
LIFTED = "counts the calls that Verilator's LiftExpr pass moves"

to_string = (absent(r"__Vclpkg__0\.cpp"), figure("Class ToString emitted"))
cases = (figure("Cases table"), figure("Cases parallelized"), figure("Tables created"),
         figure("Combined CFuncs"))
triggers = (figure("Scheduling, "), figure("Procedures needing initial NBA trigger"))

# driver: (reason, messages to set aside)
INTERNALS = {
    "t_assigndly_dynamic_nofork": ("looks for a fork helper in the C++ files that Verilator writes",
                                   (absent(r"\*\\?\.h"), absent(r"\*\\?\.cpp"))),
    "t_case_call_count": (LIFTED, (figure("LiftExpr, lifted calls"),)),
    "t_case_huge": (CASES, cases),
    "t_case_huge_nocase": (CASES, cases),
    "t_case_huge_nocase_tree": (CASES, cases),
    "t_case_inside_call_count": (LIFTED, (figure("LiftExpr, lifted calls"),)),
    "t_display_merge": ("counts the $display nodes in Verilator's syntax tree after each pass",
                        (figure("Node count, DISPLAY"),)),
    "t_embed1": ("builds the inner one of its two models with Verilator's own makefile (velosim_builds.py)", ()),
    "t_event_control_expr": ("looks for temporary variables in the C++ files that Verilator writes",
                             (absent(r"/Vt_event_control_expr\*\.cpp"),)),
    "t_flag_build_jobs_and_j": ("looks for the number of parallel jobs that Verilator uses to compile its C++ files",
                                (figure("Build jobs"),)),
    "t_flag_csplit_pch": ("looks for Verilator's precompiled header, split C++ files and makefile",
                          (absent(r"\*__pch\.h"), absent(r"\*__1\.cpp"), absent(r"_classes\.mk"))),
    "t_flag_runtime_debug": ("looks for a debug setting in the makefile that Verilator writes",
                             (absent(r"\.mk"),)),
    "t_flag_verilate": ("looks for the makefile that Verilator writes when it translates without building",
                        (r"Vt_flag_verilate\.mk does not exist",)),
    "t_force_wide_sel": ("counts the forced selects that Verilator's force pass separates",
                         (figure("Non-overlapping force sels"),)),
    "t_foreach": ("expects Verilator to have unrolled the loops in the C++ files it writes",
                  (r"File_grep_not: \S+\.cpp: Regexp found: '(index_|\[\^a-zA-Z\]sum\[\^a-zA-Z\])'",)),
    "t_gate_chained": ("counts the signals that Verilator's gate pass inlines",
                       (figure("Gate signals inlined"),)),
    "t_hier_block_cmake": ("builds the design with Verilator's own CMake package, which it also inspects (velosim_builds.py)",
                           (absent(r"/Vsub[012]/sub[012]\.sv"), absent(r"/Vt_hier_block__stats\.txt"))),
    "t_hier_block_int": (HIERARCHY, (absent(r"/Vsub/sub\.sv"), figure("Hierarchical blocks"))),
    "t_hier_block_signed_logic": (HIERARCHY, (absent(r"/Vsub/sub\.sv"), figure("Hierarchical blocks"))),
    "t_hier_block_struct": (HIERARCHY, (absent(r"/VTest/Test\.sv"),)),
    "t_hier_block_type_param": (HIERARCHY, (absent(r"/VTest_1/Test_1\.sv"),)),
    "t_inst_public": ("looks for the C++ headers that Verilator writes for public modules and its symbol table",
                      (absent(r"_Pub\.h"), absent(r"__Syms\.h"))),
    "t_math_pow": ("looks for the names of 18 Verilator C++ helper functions",
                   (r"File_grep: \S+/all\.cpp: Regexp not found: VL_POW(SS)?_\w+",)),
    "t_math_real_private": ("checks that a parameter is missing from Verilator's root C++ class",
                            (absent(r"___024root\.h"),)),
    "t_math_real_public": ("looks for a parameter in the C++ header of Verilator's root class",
                           (absent(r"/Vt_math_real_public___024root\.h"),)),
    "t_nba_hier": ("counts how often Verilator picks each way to store a nonblocking assignment",
                   (figure("NBA, variables using"),)),
    "t_opt_assemble_cellarray_off": ("checks that a Verilator pass, which it turned off, reports nothing",
                                     (VACUOUS,)),
    "t_opt_cond_double": ("checks the text of the C++ files of Verilator's root class",
                          (absent(r"___024root\*\.cpp"), absent(r"___024root__0__Slow\.cpp"))),
    "t_opt_const_cond_redundant": ("counts the conditions that Verilator's constant pass removes",
                                   (figure("ond redundant expressions"),)),
    "t_opt_dead": ("looks for the C++ header that Verilator writes for a public class",
                   (absent(r"/Vt_opt_dead_Pkg_public_kpt\.h"),)),
    "t_opt_ifjumpgo": ("counts the jump nodes in Verilator's syntax tree",
                       (figure("Node count, JUMPGO"),)),
    "t_opt_redor": ("checks that a signal is missing from the C++ files of Verilator's root class",
                    (absent(r"___024root\*\.cpp"),)),
    "t_opt_slice_element_limit": (SLICE, (figure("Slice array skips due to size limit"),)),
    "t_opt_slice_element_limit_allow_all": (SLICE, (figure("Slice array skips due to size limit"),)),
    "t_opt_slice_element_limit_default": (SLICE, (figure("Slice array skips due to size limit"),)),
    "t_opt_slice": (SLICED, (figure("Slice array assignments"),)),
    "t_opt_slice_no": (SLICED, (figure("Slice array assignments"),)),
    "t_opt_table_sparse_output_split": ("counts Verilator's constant pool files and reads its makefile",
                                        (absent(r"_classes\.mk"), absent(r"/\*\.cpp"),
                                         r"__ConstPool\*\.cpp not split: 0")),
    "t_procedure_always_nba": (TRIGGERS, triggers),
    "t_procedure_initial_nba": (TRIGGERS, triggers),
    "t_select_bound4": (UNKNOWNS, (figure("Unknowns, else branches created"),)),
    "t_select_bound_side_effect": (UNKNOWNS, (figure("Unknowns, else branches created"),)),
    "t_select_bound_timing_intra": (UNKNOWNS, (figure("Unknowns, else branches created"),)),
    "t_split_var_3_wreal": (SPLIT, (figure("SplitVar,"),)),
    "t_split_var_4": (SPLIT, (figure("SplitVar,"),)),
    "t_split_var_5": (SPLIT, (figure("SplitVar,"),)),
    "t_split_var_auto": (SPLIT, (figure("SplitVar,"),)),
    "t_to_string_emitted_not": ("counts how many to_string() functions Verilator wrote",
                                (figure("Struct/union ToString emitted"), figure("Class ToString emitted"),
                                 figure("Interface ToString emitted"))),
    "t_to_string_emitted_class_hierarchy1": (TO_STRING, to_string),
    "t_to_string_emitted_class_hierarchy2": (TO_STRING, to_string),
    "t_to_string_emitted_class_hierarchy3": (TO_STRING, to_string),
    "t_to_string_emitted_class_hierarchy4": (TO_STRING, to_string),
    "t_to_string_emitted_class_hierarchy5": (TO_STRING, to_string),
    "t_to_string_emitted_class_hierarchy6": (TO_STRING, to_string),
    "t_trace_decoration": ("checks the comments in the C++ header that Verilator writes",
                           (absent(r"/Vt_trace_decoration\.h"),)),
    "t_unroll_nested_unroll": ("counts the loops that Verilator's unroll pass unrolls",
                               (figure("Loop unrolling, Unrolled"),)),
}

# driver: (C++ source, the name that its check has to find in VeloSim, the one that Verilator has made up).
# vpiDefName is the name of the module (IEEE 1800-2023 37.10). Verilator shortens a long one with a hash.
APPLICATION_NAMES = {
    "t_vpi_escape": ("t/t_vpi_escape.cpp", "sub_with_very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very__very_long_name", "sub_with_very___05Fvery_____VhshsmH6BYHIAHq4mnPF8T3lXnhhONMT1I4ouBvkJk58"),
}
INTERNALS["t_vpi_escape"] = ("compares a long module name with the hash that Verilator makes of it", ())

# These drivers never run their design. The first prints no finish message, and the program that the driver writes for
# the other two leaves their array pins unconnected, which SystemC refuses (the packed probe "systemc" runs such pins).
BUILD_ONLY = frozenset(("t_assigndly_dynamic_nofork", "t_opt_slice", "t_opt_slice_no"))


def internal_check(name, message):
    """Whether this message of this driver is only about Verilator's internals."""
    entry = INTERNALS.get(name)
    return entry is not None and any(pattern is not VACUOUS and re.fullmatch(pattern, message)
                                     for pattern in entry[1])


def vacuous(name):
    return name in INTERNALS and VACUOUS in INTERNALS[name][1]
