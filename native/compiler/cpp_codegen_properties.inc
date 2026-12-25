// Included inside Gen. Writes a property that has property operators inside other ones as a
// vsim_rt::sva::Formula. gen_sva() comes here only for properties that its own forms refuse.
    struct FormulaCode {
        std::string id;                  // The C++ name of the formula.
        std::string build;               // Statements that make its nodes.
        std::vector<std::string> values; // The sampled Boolean expressions.
        int nodes = 0;
        bool ok = true;
    };

    std::string formula_node(FormulaCode& code, const std::string& call) {
        if (++code.nodes > 4096) code.ok = false;
        const std::string name = "n" + std::to_string(code.nodes);
        if (code.ok) code.build += "      const int " + name + " = " + code.id + "." + call + ";\n";
        return name;
    }
    std::string formula_refuse(FormulaCode& code, Node* n, const std::string& what) {
        if (code.ok) unsupported(n, what + " inside a nested property");
        code.ok = false;
        return "0";
    }
    std::string formula_leaf(FormulaCode& code, Node* n) {
        const uint32_t w = std::max<uint32_t>(self(n).w, 1);
        code.values.push_back(nz(gen(n, w, false), w));
        return formula_node(code, "leaf(" + std::to_string(code.values.size() - 1) + ")");
    }

    static bool is_sequence(Node* n) {
        if (!n) return false;
        if (n->object_type() == OT::SequenceInst) return true;
        if (n->object_type() != OT::Operation) return false;
        switch (n->get_field_int("VpiOpType")) {
            case V::VpiCycleDelayOp: case V::VpiConsecRepeatOp: case V::VpiGotoRepeatOp: case V::VpiNonConsecRepeatOp:
            case V::VpiThroughoutOp: case V::VpiIntersectOp: case V::VpiFirstMatchOp: case V::VpiWithinOp:
                return true;
            case V::VpiLogAndOp: case V::VpiLogOrOp:
                for (Node* part : lst(n, "Operands")) if (is_sequence(part)) return true;
                return false;
            default:
                return false;
        }
    }

    // The bounds of a delay, a repetition or a range of ticks.
    std::pair<int, int> formula_range(FormulaCode& code, Node* range, int first) {
        const bool pair = range && range->object_type() == OT::Range;
        Node* right = pair ? ref1(range, "Right_expr") : nullptr;
        const int lo = sva_const(pair ? ref1(range, "Left_expr") : range, first);
        const int hi = right ? sva_const(right, lo) : lo;
        if (lo < 0 || hi < lo || lo == kSvaUnbounded || (hi > (1 << 20) && hi != kSvaUnbounded)) formula_refuse(code, range, "this range of ticks");
        return {lo, hi};
    }

    // `then` has to hold where the sequence matches: for each match (every), or for one of them.
    std::string formula_matches(FormulaCode& code, Node* n, const std::string& then, bool every, bool strong) {
        if (!n || !code.ok) return "0";
        const std::string mode = strong ? "true" : "false";
        const auto join = [&](const std::string& a, const std::string& b) {
            return formula_node(code, std::string(every ? "both(" : "either(") + a + ", " + b + ")");
        };
        if (n->object_type() == OT::SequenceInst) {
            Node* decl = ref1(n, "Sequence_decl");
            Node* body = decl ? ref1(decl, "Sequence_expr_multiclock_group") : nullptr;
            if (!body || !lst(decl, "Variables").empty() || !expanding_sequences_.insert(decl).second) return formula_refuse(code, n, "this sequence");
            const std::string result = formula_matches(code, body, then, every, strong);
            expanding_sequences_.erase(decl);
            return result;
        }
        if (is_sequence(n)) {
            const int64_t t = n->get_field_int("VpiOpType");
            auto ops = lst(n, "Operands");
            if (t == V::VpiLogOrOp && ops.size() == 2) {
                const std::string a = formula_matches(code, ops[0], then, every, strong);
                return join(a, formula_matches(code, ops[1], then, every, strong));
            }
            if (t == V::VpiCycleDelayOp && (ops.size() == 2 || ops.size() == 3)) {
                const auto [lo, hi] = formula_range(code, ops[ops.size() - 2], 1);
                std::string rest = formula_matches(code, ops.back(), then, every, strong);
                if (hi) {
                    const std::string bounds = std::to_string(lo) + ", " + (lo == hi ? "" : std::to_string(hi) + ", ");
                    rest = formula_node(code, std::string(lo == hi ? "next(" : every ? "always(" : "eventually(") + bounds + rest + ", " +
                                              (every ? "false" : mode) + ")");
                }
                return ops.size() == 3 ? formula_matches(code, ops[0], rest, every, strong) : rest;
            }
            if (t == V::VpiConsecRepeatOp && ops.size() == 2 && !is_sequence(ops[0])) {
                const auto [lo, hi] = formula_range(code, ops[1], 1);
                if (lo < 1) return formula_refuse(code, n, "a repetition that can be empty");
                const std::string value = formula_leaf(code, ops[0]);
                const auto here = [&](const std::string& rest) {
                    return formula_node(code, std::string(every ? "when(" : "both(") + value + ", " + rest + ")");
                };
                std::string rest;
                if (hi == kSvaUnbounded)
                    rest = every ? formula_node(code, "until(" + here(then) + ", " + formula_node(code, "when(" + value + ", 0)") + ", false, false)")
                                 : formula_node(code, "until(" + value + ", " + then + ", " + mode + ", true)");
                else if (hi > 1024) return formula_refuse(code, n, "this long repetition");
                else rest = here(then);
                for (int count = hi == kSvaUnbounded ? lo : hi; --count > 0 && code.ok;) {
                    rest = formula_node(code, "next(1, " + rest + ", " + (every ? "false" : mode) + ")");
                    rest = here(count >= lo && hi != kSvaUnbounded ? join(then, rest) : rest);
                }
                return rest;
            }
            return formula_refuse(code, n, "this sequence operator");
        }
        if (has_property_op(n) || has_attr(n, "vfe.sva.match_item")) return formula_refuse(code, n, "this sequence operand");
        return formula_node(code, std::string(every ? "when(" : "both(") + formula_leaf(code, n) + ", " + then + ")");
    }

    // An operator that only a property has. `and`, `or`, `not` and a delay are in sequences and expressions too.
    static bool is_property_op(Node* n) {
        if (!n || n->object_type() != OT::Operation) return n && (n->object_type() == OT::PropertyInst || n->object_type() == OT::CaseProperty);
        const int64_t t = n->get_field_int("VpiOpType");
        return t == V::VpiIfOp || t == V::VpiIfElseOp || t == V::VpiStrongOp || t == V::VpiWeakOp || t == V::VpiAcceptOnOp ||
               t == V::VpiRejectOnOp || t == V::VpiSyncAcceptOnOp || t == V::VpiSyncRejectOnOp ||
               (t != V::VpiCycleDelayOp && temporal_op(t));
    }
    static bool has_property_op(Node* n) {
        if (is_property_op(n)) return true;
        if (n && n->object_type() == OT::Operation)
            for (Node* part : lst(n, "Operands")) if (has_property_op(part)) return true;
        return false;
    }
    static bool has_sequence(Node* n) {
        if (is_sequence(n)) return true;
        if (n && n->object_type() == OT::Operation)
            for (Node* part : lst(n, "Operands")) if (has_sequence(part)) return true;
        return false;
    }
    std::string two_parts(FormulaCode& code, const char* call, std::span<Node* const> ops, const char* rest) {
        const std::string a = formula_property(code, ops[0]), b = formula_property(code, ops[1]);
        return formula_node(code, std::string(call) + "(" + a + ", " + b + rest);
    }

    std::string formula_property(FormulaCode& code, Node* n) {
        if (!n || !code.ok) return "0";
        if (n->object_type() == OT::PropertyInst || n->object_type() == OT::PropertySpec || n->object_type() == OT::ClockedProperty) {
            Node* decl = n->object_type() == OT::PropertyInst ? ref1(n, "Property_decl") : nullptr;
            Node* spec = decl ? ref1(decl, "Property_spec") : n;
            if (n->object_type() == OT::PropertyInst && !decl) return formula_refuse(code, n, "this property");
            if (!spec || ref1(spec, "VpiClockingEvent") || ref1(spec, "VpiDisableCondition") || (decl && !lst(decl, "Variables").empty()))
                return formula_refuse(code, n, "a clock, a disable condition or a variable");
            if (decl && !expanding_sequences_.insert(decl).second) return formula_refuse(code, n, "recursion");
            const std::string result = formula_property(code, ref1(spec, "VpiPropertyExpr"));
            if (decl) expanding_sequences_.erase(decl);
            return result;
        }
        if (n->object_type() == OT::CaseProperty) return formula_refuse(code, n, "a case");
        if (is_sequence(n)) {
            bool property = false;
            if (n->object_type() == OT::Operation)
                for (Node* part : lst(n, "Operands")) property |= has_property_op(part);
            if (!property) return formula_matches(code, n, "1", false, false);
        }
        if (n->object_type() != OT::Operation || !(has_property_op(n) || has_sequence(n))) return formula_leaf(code, n);
        const int64_t t = n->get_field_int("VpiOpType");
        auto ops = lst(n, "Operands");
        const auto within = [&](const char* call, bool strong) {
            const auto [lo, hi] = ops.size() == 2 ? formula_range(code, ops[1], 0) : std::pair(0, kSvaUnbounded);
            return formula_node(code, std::string(call) + "(" + std::to_string(lo) + ", " + std::to_string(hi) + ", " +
                                      formula_property(code, ops[0]) + (strong ? ", true)" : ", false)"));
        };
        if (ops.size() == 2) switch (t) {
            case V::VpiLogAndOp: return two_parts(code, "both", ops, ")");
            case V::VpiLogOrOp: return two_parts(code, "either", ops, ")");
            case V::VpiIffOp: return two_parts(code, "same", ops, ")");
            case V::VpiUntilOp: return two_parts(code, "until", ops, ", false, false)");
            case V::VpiSUntilOp: return two_parts(code, "until", ops, ", true, false)");
            case V::VpiUntilWithOp: return two_parts(code, "until", ops, ", false, true)");
            case V::VpiSUntilWithOp: return two_parts(code, "until", ops, ", true, true)");
            case V::VpiImplyOp: {
                const std::string a = formula_node(code, "negate(" + formula_property(code, ops[0]) + ")");
                return formula_node(code, "either(" + a + ", " + formula_property(code, ops[1]) + ")");
            }
            case V::VpiOverlapImplyOp: case V::VpiNonOverlapImplyOp:
            case V::VpiOverlapFollowedByOp: case V::VpiNonOverlapFollowedByOp: {
                const bool every = t == V::VpiOverlapImplyOp || t == V::VpiNonOverlapImplyOp;
                std::string then = formula_property(code, ops[1]);
                if (t == V::VpiNonOverlapImplyOp || t == V::VpiNonOverlapFollowedByOp)
                    then = formula_node(code, "next(1, " + then + (every ? ", false)" : ", true)"));
                return formula_matches(code, ops[0], then, every, true);
            }
            default: break;
        }
        switch (ops.empty() ? 0 : t) {
            case V::VpiNotOp: return formula_node(code, "negate(" + formula_property(code, ops[0]) + ")");
            case V::VpiStrongOp: return formula_matches(code, ops[0], "1", false, true);
            case V::VpiWeakOp: return formula_matches(code, ops[0], "1", false, false);
            case V::VpiAlwaysOp: return within("always", false);
            case V::VpiSAlwaysOp: return within("always", true);
            case V::VpiEventuallyOp: return within("eventually", false);
            case V::VpiSEventuallyOp: return within("eventually", true);
            case V::VpiNexttimeOp: case V::VpiSNexttimeOp: {
                const int ticks = ops.size() == 2 ? formula_range(code, ops[1], 1).first : 1;
                return formula_node(code, "next(" + std::to_string(ticks) + ", " + formula_property(code, ops[0]) +
                                          (t == V::VpiSNexttimeOp ? ", true)" : ", false)"));
            }
            case V::VpiIfOp: case V::VpiIfElseOp: {
                const std::string choice = formula_leaf(code, ops[0]);
                const std::string yes = formula_node(code, "when(" + choice + ", " + formula_property(code, ops[1]) + ")");
                if (ops.size() == 2) return yes;
                const std::string other = formula_node(code, "negate(" + choice + ")");
                return formula_node(code, "both(" + yes + ", " + formula_node(code, "when(" + other + ", " + formula_property(code, ops[2]) + ")") + ")");
            }
            default: return formula_refuse(code, n, "this operator");
        }
    }

    // Whether gen_sva() would check parts of this property as assertions of their own.
    static bool splits_attempts(Node* n) {
        if (!n || n->object_type() != OT::Operation) return false;
        const int64_t t = n->get_field_int("VpiOpType");
        auto ops = lst(n, "Operands");
        if (t == V::VpiLogOrOp) return ops.size() == 2 && sva_has_unbounded(n);
        if (t == V::VpiAlwaysOp || t == V::VpiSAlwaysOp) return ops.size() == 2 && (has_temporal_op(ops[0]) || has_sequence(ops[0]));
        return false;
    }

    // Writes assertion `a` with property `pe`. False when a part of it can't be written.
    bool gen_formula(Node* a, Node* pe, const SvaClkTerm& clock, const std::string& dis, int idx) {
        const std::string I = std::to_string(idx);
        FormulaCode code;
        code.id = "_svform" + I;
        if (opts_.four_state || a->object_type() == OT::Cover || assert_actions()) return false;
        const std::string root = formula_property(code, pe);
        if (!code.ok || !sva_ctx_->ok || !sva_ctx_->hist.empty()) return false;

        const std::string& f = code.id;
        const std::string kseq = f + "_kseq", values = f + "_values", passed = f + "_passed", failed = f + "_failed";
        std::string pass, fail;
        if (Node* stmt = ref1(a, "Stmt")) gen_stmt(stmt, pass, 5, false);
        if (Node* stmt = ref1(a, "Else_stmt")) {
            fail = "      ++_sva_fail_count;\n";
            gen_stmt(stmt, fail, 5, false);
        } else fail = sva_default_fail_code(a, a->object_type() == OT::Assume || has_attr(a, "vfe.assume.1") ? 1 : 0, "      ");
        sva_decl_ += "  vsim_rt::sva::Formula " + f + ";\n  uint64_t " + kseq + " = 0, " + passed + " = 0, " + failed + " = 0;\n"
                     "  bool " + values + "[" + std::to_string(std::max<size_t>(code.values.size(), 1)) + "] = {};\n";
        sva_init_ += "    {\n" + code.build + "      " + f + ".root = " + root + ";\n" + (pass.empty() ? "" : "      " + f + ".counts_vacuous = true;\n") + "      " + kseq + " = _ctx ? _ctx->assertKillSeq() : 0ULL;\n    }\n";
        std::vector<std::pair<std::string, std::string>> sampled;
        for (size_t i = 0; i < code.values.size(); ++i) {
            const std::string name = f + "_v" + std::to_string(i);
            sva_decl_ += "  bool " + name + " = false;\n";
            sampled.emplace_back(name, code.values[i]);
        }
        sva_clock(clock, f, sampled);
        std::string copy;
        for (size_t i = 0; i < sampled.size(); ++i) copy += values + "[" + std::to_string(i) + "] = " + sampled[i].first + "; ";
        const std::string disabled = dis == "nullptr" ? "false" : "(" + dis + ")()";
        // Actions wait for the design to settle again. An attempt that holds without one needs no such pass.
        const std::string ended = !pass.empty() ? "_sva_pending = true;"
            : "{ _sva_pass_count += " + f + ".passes - " + passed + "; " + passed + " = " + f + ".passes; if (" + f + ".fails != " + failed + ") _sva_pending = true; }";
        sva_observe_ += "    if (_ctx && _ctx->assertKillSeq() != " + kseq + ") { " + kseq + " = _ctx->assertKillSeq(); " + f + ".clear(); }\n"
                        "    if (" + disabled + ") " + f + ".clear();\n"
                        "    else if (" + f + "_sample) { " + copy + "if (" + f + ".tick(" + values + ")) " + ended + " }\n"
                        "    " + f + "_sample = false;\n";
        const auto actions = [&](const std::string& done, const std::string& count, const std::string& body) {
            return "    while (" + done + " != " + f + "." + count + ") {\n      ++" + done + ";\n" + body + "    }\n";
        };
        sva_actions_ += actions(passed, "passes", "      ++_sva_pass_count;\n" + pass) + kActionEnd + actions(failed, "fails", fail) + kActionEnd;
        sva_final_ += "    if (" + f + ".finish()) {\n" + actions(failed, "fails", fail) + "    }\n";
        return true;
    }
