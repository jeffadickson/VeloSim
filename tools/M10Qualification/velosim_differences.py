"""Verilator v5.050 drivers that VeloSim fails on purpose. A listed driver is
"intentional-difference" or a failure, never a pass for its known difference.

DIFFERENCES starts with drivers that expect Verilator to refuse legal code, or
to complain about it, because of a choice or a gap of Verilator's own.
VeloSim's rule is to run legal code, so it can only pass by refusing code that
it can run. velosim_backend.py builds the design like any other instead of
expecting the refusal. When VeloSim does not build and run it, the row stays a
failure: the feature is missing from VeloSim too.

Then come drivers where VeloSim follows IEEE 1800-2023, or an order or a text
that it leaves open, and Verilator does something else (approved by Jeff,
2026-12-23). Section numbers in the reasons are those of the standard. The
tables at the end record exactly what differs, and anything else is a failure.

Illegal code belongs here only when VeloSim refuses it for that reason alone.
"""
from velosim_internals import absent, figure
from velosim_counts import COUNTS, COUNT_TRACES

FINISHED = "*-* All Finished *-*"
UNSUPPORTED = "expects Verilator to refuse legal code that it does not support: "
TIMING = "expects Verilator to refuse a design with timing unless an option says how to handle it"
ORDER = "initial processes of different instances run in another order, which the standard leaves open (4.7)"
LIMIT = "expects Verilator's iteration limit to stop always @* x = ~x, which waits for itself (9.2.2.2, 9.4.2)"
TEXTS = ("\\r is not an escape and a backslash joins lines (5.9), and each null argument prints a space (21.2.1); "
         "Verilator differs in all three")
ILLEGAL = "the design is illegal and VeloSim refuses it: "
COUNTING = "counts how often Verilator evaluates each process and expression; "
FOURSTATE = "expects a message that Verilator's own --fourstate option is unfinished"

# driver: (reason, messages of the driver's own checks to set aside)
DIFFERENCES = {
    "t_constraint_non_base2_pow_unsup": (UNSUPPORTED + "a constant other than 2 raised to a random power in a constraint", ()),
    "t_disable_genfor_unsup": (UNSUPPORTED + "disable of a block in a generate loop", ()),
    "t_disable_within_task_unsup": (UNSUPPORTED + "disable of a fork from inside a task", ()),
    "t_force_readwrite_unsup": (UNSUPPORTED + "force of a variable that is also passed by reference", ()),
    "t_fourstate_fourstate_hier_unsup": (FOURSTATE, ()),
    "t_fourstate_fourstate_unsup": (FOURSTATE, ()),
    "t_order_wireloop": ("expects Verilator's warning that a combinational loop is slow to simulate",
                         (r"File_grep: \S+/vlt_compile\.log: Regexp not found: %Warning-UNOPTFLAT: .*",)),
    "t_property_s_eventually_unsup": (UNSUPPORTED + "a cycle delay inside s_eventually", ()),
    "t_module_reserved_keyword": (UNSUPPORTED + "a module called interrupt, which is a word of its C++ compiler", ()),
    "t_randomize_method_with_bad": (UNSUPPORTED + "a function of the module inside a with clause (18.7)", ()),
    "t_timing_unset1": (TIMING, ()),
    "t_timing_unset2": (TIMING, ()),
    "t_timing_unset3": (TIMING, ()),
}

# These designs have no $finish or can't end well, so a clean build is all there is to check.
# t_property_s_eventually_unsup finishes while strong properties are open, which then fail (16.12.2).
# t_timing_unset1 waits for a value that nothing assigns, until its own $stop.
ENDLESS = frozenset(("t_module_reserved_keyword", "t_order_wireloop", "t_property_s_eventually_unsup", "t_randomize_method_with_bad",
                     "t_timing_unset1", "t_timing_unset3"))

# Each driver from here on has an entry in OUTPUTS, GOLDENS, TRACES or REFUSALS, except
# for the two iteration limits, which velosim_backend.py runs to its own time limit.
DIFFERENCES.update({
    "t_array_mda": ("an out-of-range row of a two-state array reads 0 (IEEE 1800-2023 7.4.5); Verilator reads row 0",
                    ()),
    "t_assert_elab_p": ("expects Verilator's own layout for the message of $info, with %m left as it is; 21.2.1.6 "
                        "makes it the name of the instance",
                        ()),
    "t_assert_nonconsec_rep": ("an attempt whose antecedent matches many times fails once, as in the Questa "
                               "counts in the driver",
                               ()),
    "t_assert_pre": ("the pass action of a negated property runs too; Verilator leaves those passes out", ()),
    "t_assert_unique_case": ("unique and priority violations are reported after the logic settles (12.4.2.1), "
                             "so the order of the lines differs",
                             ()),
    "t_assign_dff": ("two processes race at one clock edge, and both orders are legal (4.7)", ()),
    "t_config_rules": ("a configuration names the module m42alt, which does not exist (33.4.1.5)", ()),
    "t_display": (TEXTS, ()),
    "t_display_noopt": (TEXTS, ()),
    "t_emit_constw": ("the in-range bits of a partly out-of-range part-select are kept (11.5.1); Verilator "
                      "returns others",
                      ()),
    "t_force_release": ("a released variable keeps its forced value until the next assignment (10.6.2)", ()),
    "t_gen_upscope": (ORDER, ()),
    "t_genfor_signed": (ORDER, ()),
    "t_infinite_recursion": ("declares pre_randomize as a task, and it has to be a void function (18.6.2)", ()),
    "t_opt_expand_keep_widths": ("$monitor prints once for each time step (21.2.3); Verilator prints one line twice",
                                 ()),
    "t_param_avec": ("an array assigned between opposite ranges pairs elements left to right (7.6); Verilator "
                     "pairs equal indices",
                     ()),
    "t_param_in_func": ("4'(8) of a signed value is -8 (6.24.1), so the index is out of range; Verilator "
                        "reads element 8",
                        (absent(r"/Vt_param_in_func\*\.h"),)),
    "t_param_in_func_noinline": ("4'(8) of a signed value is -8 (6.24.1), so the index is out of range; "
                                 "Verilator reads element 8",
                                 (absent(r"/Vt_param_in_func_noinline\*\.h"),)),
    "t_param_type5": ("expects Verilator's own $typename text, not the one in 20.6.1", ()),
    "t_prop_followed_by": ("assertion counts equal the Questa counts in the driver; Verilator's do not", ()),
    "t_property_accept_reject_on": ("assertion counts equal the Questa counts in the driver; Verilator's do not", ()),
    "t_property_until_implication": ("every failing attempt counts; Verilator adds up those of one cycle, as "
                                     "the driver says",
                                     ()),
    "t_queue_slice": ("a queue declared [$:5] holds 6 elements (7.10.1); Verilator keeps 5", ()),
    "t_select_plus": ("the in-range bits of a partly out-of-range write are written (11.5.1); Verilator "
                      "writes others",
                      ()),
    "t_sequence_sexpr_throughout": ("assertion counts equal the Questa counts in the driver; Verilator's do not", ()),
    "t_split_var_0": ("an index outside the array has no element (7.4.5) and reads 0 in two-state mode; "
                      "Verilator returns a neighbor",
                      (figure("SplitVar,"),)),
    "t_stream_queue": ("a stream shorter than its queue elements is left-justified (11.4.14.3); Verilator "
                       "right-justifies it",
                       ()),
    "t_string_byte": ("a string shorter than its byte array is left-justified (5.9); Verilator right-justifies it",
                      ()),
    "t_timing_osc": ("a <= #delay b takes b when the statement runs (9.4.5); Verilator takes it after the delay", ()),
    "t_to_string_emitted": ("%p writes no comma after the last member (21.2.1.7); Verilator does for one class",
                            (figure("ToString emitted"),)),
    "t_typename": ("the names of enums and classes in $typename are up to the tool (20.6.1); the golden has "
                   "Verilator's",
                   ()),
    "t_constraint_global_cls_arr": (ILLEGAL + "a class handle has no order, so >= can't compare one with 8 (8.4)", ()),
    "t_cover_fsm_sel_assign": ("two processes race at one clock edge, and both orders are legal (4.7)", ()),
    "t_cover_fsm_two_proc_multi": (COUNTING + "VeloSim runs a process once for each change of what it reads", ()),
    "t_cover_line_cc_vlt": (COUNTING + "it also counts no pass of do ; while (0), which has one (12.7.5)", ()),
    "t_cover_line_expr_cc": (COUNTING + "it also expects randomize() to fail with a constraint that can hold", ()),
    "t_cover_line_trace": (COUNTING + "it also expects Verilator's names for variables of functions and generate blocks", ()),
    "t_cover_sys_line_expr": ("expects each random call to run once for the test and again for each count, which "
                              "changes the numbers that the design gets (20.14), and Verilator's text for three constant "
                              "expressions",
                              ()),
    "t_cover_trace_always": (COUNTING + "one count goes up by two at a time when no input changes", ()),
    "t_covergroup_coverpoint_method_unsup": ("expects coverage as a fraction of 1, and it is a percentage (19.8)", ()),
    "t_display_p_elab": ("expects x as the text of a queue and an associative array, not their elements (21.2.1.7)", ()),
    "t_fsm_register_wrapper_noinline": ("the first clock edge and the reset change at time 0, in an order that the "
                                        "standard leaves open (4.7)",
                                        ()),
    "t_interface_ar3": (ILLEGAL + "the slice [2:0] of an array declared [0:2] runs the wrong way (7.4.6)", ()),
    "t_interface_modport_expr_array": (ILLEGAL + "it assigns to inputs of a modport (25.5)", ()),
    "t_property_unsup": (ILLEGAL + "its assertions have no clock (16.16)", ()),
    "t_randomize_inline_var_ctl_unsup_1": (ILLEGAL + "randomize() is given members of other objects (18.11)", ()),
    "t_randsequence_svtests": (ILLEGAL + "one production is defined twice and two are missing (18.17)", ()),
    "t_sequence_within": ("assertion counts equal the Questa counts in the driver; Verilator's do not", ()),
    "t_split_var_2_trace": ("an index outside the array has no element (7.4.5) and reads 0 in two-state mode; "
                            "Verilator returns a neighbor",
                            (figure("SplitVar,"),)),
    "t_tri_assigndly_nba": ("the last nonblocking assignment to a variable wins (10.4.2), also when it writes z", ()),
    "t_unopt_converge_initial_run_bad": (LIMIT, ()),
    "t_unopt_converge_run_bad": (LIMIT, ()),
})

# All that a design prints when a copy of it goes on after each failed check.
OUTPUTS = {
    "t_array_mda": (
        "[1000] cyc==99 crc=c77bb9b3784ea091 sum=019775c1d5330620",
        "stopped at line 64",
        FINISHED,
    ),
    "t_assert_nonconsec_rep": (
        "%Error: t/t_assert_nonconsec_rep.v:59:  got=29 exp=34",
        "%Error: t/t_assert_nonconsec_rep.v:60:  got=32 exp=27",
        "%Error: t/t_assert_nonconsec_rep.v:61:  got=29 exp=25",
        FINISHED,
    ),
    "t_assert_pre": (
        "%Error: t/t_assert_pre.v:62:  got=9 exp=6 (passsInc !== 6)",
        FINISHED,
    ),
    "t_assign_dff": (
        "%Error: t/t_assign_dff.v:56:  got='h0 exp='h00000001",
        "%Error: t/t_assign_dff.v:60:  got='h1 exp='h00000000",
        "%Error: t/t_assign_dff.v:64:  got='h0 exp='h00000001",
        FINISHED,
    ),
    "t_emit_constw": (
        "[1000] cyc==99 crc=c77bb9b3784ea091 sum=8c895f9320108046",
        "stopped at line 154",
        FINISHED,
    ),
    "t_force_release": (
        "                   0 d=0,e=0",
        "                  10 d=1,e=1",
        "                  20 d=1,e=0",
        "%Error: t/t_force_release.v:34:  got='h1 exp='h00000000",
    ),
    "t_param_avec": (
        "%Error: t/t_param_avec.v:49:  got='h00000011 exp='h0000000a",
        "%Error: t/t_param_avec.v:49:  got='h0000000f exp='h0000000c",
        "%Error: t/t_param_avec.v:49:  got='h0000000a exp='h00000011",
        FINISHED,
    ),
    "t_param_in_func": (
        "stopped at line 51",
        FINISHED,
    ),
    "t_param_in_func_noinline": ("stopped at line 51", FINISHED),
    "t_param_type5": (
        "stopped at line 37",
        FINISHED,
    ),
    "t_prop_followed_by": (
        "ovl=28 novl=19 impl=9 nimp=0 wide=0",
        "%Error: t/t_prop_followed_by.v:62:  got=28 exp=29",
        "stopped at line 62",
        "%Error: t/t_prop_followed_by.v:63:  got=19 exp=20",
        "stopped at line 63",
        FINISHED,
    ),
    "t_property_accept_reject_on": (
        "%Error: t/t_property_accept_reject_on.v:97:  got=14 exp=28",
        "%Error: t/t_property_accept_reject_on.v:99:  got=14 exp=28",
        "%Error: t/t_property_accept_reject_on.v:101:  got=31 exp=45",
        "%Error: t/t_property_accept_reject_on.v:102:  got=59 exp=64",
        "%Error: t/t_property_accept_reject_on.v:103:  got=14 exp=28",
        "%Error: t/t_property_accept_reject_on.v:104:  got=10 exp=13",
        "%Error: t/t_property_accept_reject_on.v:105:  got=14 exp=28",
        "%Error: t/t_property_accept_reject_on.v:106:  got=14 exp=28",
        FINISHED,
    ),
    "t_property_until_implication": (
        "%Error: t/t_property_until_implication.v:57:  got=8 exp=7 (fail_nonoverlap !== 7)",
        "%Error: t/t_property_until_implication.v:58:  got=24 exp=22 (fail_overlap !== 22)",
        FINISHED,
    ),
    "t_queue_slice": (
        "%Error: t/t_queue_slice.v:131:  got='h00000006 exp='h00000005",
        FINISHED,
    ),
    "t_select_plus": (
        "stopped at line 65",
        FINISHED,
    ),
    "t_sequence_sexpr_throughout": (
        "%Error: t/t_sequence_sexpr_throughout.v:95:  got=36 exp=25",
        FINISHED,
    ),
    "t_split_var_0": (
        "01234567 01234567",
        "20000000 00000003",
        "in:10001110 shift:0 expc:10001110",
        "Missmatch out[          3]:00000000",
        "stopped at line 512",
        "in:10001110 shift:1 expc:01000111",
        "Missmatch out[          3]:00000000",
        "stopped at line 512",
        "in:10001110 shift:2 expc:10100011",
        "Missmatch out[          3]:00000000",
        "stopped at line 512",
        "in:10001110 shift:3 expc:11010001",
        "Missmatch out[          3]:00000000",
        "stopped at line 512",
        "in:10001110 shift:4 expc:11101000",
        "Missmatch out[          3]:00000000",
        "stopped at line 512",
        "in:10001110 shift:5 expc:01110100",
        "Missmatch out[          3]:00000000",
        "stopped at line 512",
        "in:10001110 shift:6 expc:00111010",
        "Missmatch out[          3]:00000000",
        "stopped at line 512",
        "in:10001110 shift:7 expc:00011101",
        "Missmatch out[          3]:00000000",
        "stopped at line 512",
        FINISHED,
    ),
    "t_stream_queue": (
        "%Error: t/t_stream_queue.v:291:  got='0000000180000000a0000005400000016' exp='00000000c000000050000002a0000000b'",
        "%Error: t/t_stream_queue.v:362:  got='000000000000000c000000050000002a0000000b0000000c000000050000002a' exp='0000000c000000050000002a0000000b0000000c000000050000002a00000000'",
        "%Error: t/t_stream_queue.v:363:  got='0000000c000000050000002a0000000b0000000c000000050000002a00000000' exp='000000000000000c000000050000002a0000000b0000000c000000050000002a'",
        FINISHED,
    ),
    "t_string_byte": (
        "%Error: t/t_string_byte.v:19:  got='h00 exp='h2",
        "%Error: t/t_string_byte.v:20:  got='h32 exp='hi",
        "%Error: t/t_string_byte.v:21:  got='h69 exp='hh",
        "%Error: t/t_string_byte.v:22:  got='h68 exp='h00000000",
        "%Error: t/t_string_byte.v:23:  got='h6c exp='h00000000",
        "%Error: t/t_string_byte.v:24:  got='h6f exp='hl",
        "%Error: t/t_string_byte.v:25:  got='h32 exp='ho",
        "%Error: t/t_string_byte.v:26:  got='h00 exp='h2",
        FINISHED,
    ),
}

OUTPUTS.update({
    "t_covergroup_coverpoint_method_unsup": (
        "coverage a = 93.750000",
        "coverage b = 80.000000",
        FINISHED,
    ),
    "t_display_p_elab": (
        "%Error: t/t_display_p_elab.v:39:  got='>'{1, 2}<' exp='x'",
        "%Error: t/t_display_p_elab.v:48:  got='>'{1:10, 2:20}<' exp='x'",
        FINISHED,
    ),
    "t_sequence_within": (
        "%Error: t/t_sequence_within.v:110:  got=20 exp=25",
        "%Error: t/t_sequence_within.v:111:  got=22 exp=23",
        "%Error: t/t_sequence_within.v:113:  got=16 exp=21",
        "%Error: t/t_sequence_within.v:114:  got=9 exp=15",
        "%Error: t/t_sequence_within.v:115:  got=4 exp=15",
        "%Error: t/t_sequence_within.v:116:  got=10 exp=15",
        "%Error: t/t_sequence_within.v:117:  got=15 exp=23",
        FINISHED,
    ),
    "t_tri_assigndly_nba": (
        *("%Error: t/t_tri_assigndly_nba.v:50:  got=z exp=0 (tribus !== driver1_dat)",
          "%Error: t/t_tri_assigndly_nba.v:50:  got=z exp=1 (tribus !== driver1_dat)") * 6,
        "%Error: t/t_tri_assigndly_nba.v:50:  got=z exp=0 (tribus !== driver1_dat)",
        FINISHED,
    ),
    "t_split_var_2_trace": OUTPUTS["t_split_var_0"],
})

DISPLAY = (
    "-[0] Embedded tab '\t' and <#013> return",
    "-[0] Embedded",
    "-multiline",
    "+[0] Embedded tab '\t' and r return",
    "+[0] Embeddedmultiline",
    "-         10",
    "+           10",
)

# The lines of a golden file (-) and of the log (+) that the other one lacks.
GOLDENS = {
    "t_display": DISPLAY,
    "t_display_noopt": DISPLAY,
    "t_gen_upscope": (
        "+created tag with scope = top.t.tag",
        "+created tag with scope = top.t.b.gen[0].tag",
        "-created tag with scope = top.t.b.gen[0].tag",
        "-created tag with scope = top.t.tag",
        "+mod c has scope = top.t.b.gen[0].c",
        "+mod c has tag   = top.t.b.gen[0].tag",
        "-mod c has scope = top.t.b.gen[0].c",
        "-mod c has tag   = top.t.b.gen[0].tag",
    ),
    "t_genfor_signed": (
        "-top.t.SUB_PIPE[0].u_sub.unnamedblk1 1..0 i=1",
        "-top.t.SUB_PIPE[0].u_sub.unnamedblk1 1..0 i=0",
        "+top.t.u_sub1.unnamedblk1 1..1 i=1",
        "-top.t.u_sub1.unnamedblk1 1..1 i=1",
        "+top.t.SUB_PIPE[0].u_sub.unnamedblk1 1..0 i=1",
        "+top.t.SUB_PIPE[0].u_sub.unnamedblk1 1..0 i=0",
    ),
    "t_assert_unique_case": (
        "+match_item0",
        "+[90] %Error: t_assert_unique_case_bad.v:38: Assertion failed in top.t: unique case, but multiple matches found for '12'h388'",
        "+*-* All Finished *-*",
        "-[90] %Error: t_assert_unique_case_bad.v:38: Assertion failed in top.t: unique case, but multiple matches found for '12'h388'",
        "-*-* All Finished *-*",
        "-match_item0",
    ),
    "t_opt_expand_keep_widths": (
        "-[15] in5=0 clock_10=1 clock_12=0 out18=1",
    ),
    "t_to_string_emitted": (
        "-class from interface 2: ''{derived4_a:'h0, }'",
        "+class from interface 2: ''{derived4_a:'h0}'",
    ),
    "t_typename": (
        "-\"enum{A=32'h0;B=32'h1;C=32'h63;}A::__typeimpmod1\" ==? \"enum{A=32'sd0,B=32'sd1,C=32'sd99}A::<unspecified>\"",
        '-"struct{bit A;bit B;}t.AB_t" ==? "struct{bit A;bit B;}<some_have_typename>"',
        '-"struct{bit A;bit B;}t.AB_t$[0:9]" ==? "struct{bit A;bit B;}top.AB_t$[0:9]"',
        '-"union{bit A;bit B;}t.UAB_t" ==? "union{bit A;bit B;}"',
        '-"class{}Cls" ==? "class{}t.Cls <or class t.Cls>"',
        "+\"enum{A=32'sd0,B=32'sd1,C=32'sd99}A::<unspecified>\" ==? \"enum{A=32'sd0,B=32'sd1,C=32'sd99}A::<unspecified>\"",
        '+"struct{bit A;bit B;}AB_t" ==? "struct{bit A;bit B;}<some_have_typename>"',
        '+"struct{bit A;bit B;}AB_t$[0:9]" ==? "struct{bit A;bit B;}top.AB_t$[0:9]"',
        '+"union{bit A;bit B;}UAB_t" ==? "union{bit A;bit B;}"',
        '+"class t::Cls" ==? "class{}t.Cls <or class t.Cls>"',
    ),
}

# The (time, value) changes that VeloSim records for the signals whose waveform
# is not the golden's. All other signals have to match.
TRACES = {
    "t_timing_osc": {
        "tb_osc.dco.coarse_out": ((0, "0"), (667200, "1"), (1334400, "0"), (2001600, "1"), (2668800, "0")),
        "tb_osc.dco.fine_out": ((0, "0"), (38200, "1"), (127200, "0"), (794400, "1"), (1461600, "0"), (2128800, "1"), (2796000, "0")),
        "tb_osc.dco.medium_out": ((0, "0"), (89000, "1"), (756200, "0"), (1423400, "1"), (2090600, "0"), (2757800, "1")),
        "tb_osc.dco.rf_out": ((0, "0"), (88200, "1"), (177200, "0"), (844400, "1"), (1511600, "0"), (2178800, "1"), (2846000, "0")),
        "tb_osc.dco_out": ((0, "0"), (88200, "1"), (177200, "0"), (844400, "1"), (1511600, "0"), (2178800, "1"), (2846000, "0")),
    },
}

# The only message that VeloSim may give when it refuses illegal code.
REFUSALS = {
    # The rule for m43 names a missing module too, m43alt.
    "t_config_rules": "elaboration error: unknown module 'm42'\nelaboration error: unknown module 'm43'",
    "t_constraint_global_cls_arr": ("VSIM_UNSUPPORTED t/t_constraint_global_cls_arr.v:32:11 CLASS_HANDLE_ORDER: select an integral member before ordering class handles"),
    "t_interface_ar3": ("elaboration error: VFE_INSTANCE_PORT_WIDTH t/t_interface_ar3.v:65 primsig: expected a constant slice of 3 unpacked elements of 32 bits, in declaration order"),
    "t_interface_modport_expr_array": ("elaboration error: VFE_MODPORT_INPUT_WRITE t/t_interface_modport_expr_array.v:37 cannot drive port.ch0_rd\n"
        "elaboration error: VFE_MODPORT_INPUT_WRITE t/t_interface_modport_expr_array.v:38 cannot drive port.ch1_rd"),
    "t_property_unsup": "\n".join(f"VSIM_UNSUPPORTED t/t_property_unsup.v:{line}:3 SVA_NO_CLOCK: a concurrent assertion needs a clocking event"
                                  for line in (64, 79, 89, 91, 93, 95, 97, 99, 101, 111, 113, 115, 117, 119, 121, 123)),
    "t_randomize_inline_var_ctl_unsup_1": ("VSIM_UNSUPPORTED t/t_randomize_inline_var_ctl_unsup_1.v:20:11 RAND_ARGUMENT: randomize() takes the names of the object's own variables\n"
        "VSIM_UNSUPPORTED t/t_randomize_inline_var_ctl_unsup_1.v:21:11 RAND_ARGUMENT: randomize() takes the names of the object's own variables"),
    "t_randsequence_svtests": ("elaboration error: VFE_RANDSEQUENCE_PRODUCTION t/t_randsequence_svtests.v:173 production add is defined twice\n"
        "elaboration error: VFE_RANDSEQUENCE_PRODUCTION t/t_randsequence_svtests.v:173 production sub_a is not defined\n"
        "elaboration error: VFE_RANDSEQUENCE_PRODUCTION t/t_randsequence_svtests.v:173 production sub_b is not defined"),
    "t_infinite_recursion": ("elaboration error: VFE_INVALID_RANDOM_HOOK t/t_infinite_recursion.v:11 "
                             "expected instance void function pre_randomize without arguments"),
}

GOLDENS.update(COUNTS)
TRACES.update(COUNT_TRACES)
# out[3] of t and out of shifter3 stay 0 instead of taking the neighbor's value. 176 signals lack only the change at
# time 80, which follows the assignment after $finish in the same process. 49 variables of generate blocks, named
# blocks and an unused variable are in VeloSim's waveform only.
TRACES["t_split_var_2_trace"] = "ac221174fdfce82b188aa7ed3bfd67196d65f27c9849ee5a8020bb006c5ea1bc"

# All that the front end prints while it builds a legal design.
MESSAGES = {
    "t_assert_elab_p": ("-Info: t/t_assert_elab_p.v:14: t.pipe: t.pipe test.sv:25: 4=4 2=2 "
                        "STAGE_IDS='{'{'h1, 'h1}, '{'h1, 'h1}, '{'h1, 'h1}, '{'h1, 'h1}}"),
}

# The top module, where the file also has one that is there for other simulators.
TOPS = {"t_sequence_within": "t"}
