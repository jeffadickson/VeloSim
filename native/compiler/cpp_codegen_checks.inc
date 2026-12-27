    // ---- Checks that can't fail ----
    // Two-state values have no x or z bits, so designs hold many assertions such as `(^data) !== 1'bx` that are true
    // whatever happens. They are left out, and with them the logic that only they read.

    // Whether evaluating an expression has no effect but its value.
    static bool only_a_value(Node* e, int depth = 0) {
        if (!e) return true;
        if (depth > 64) return false;
        const auto kind = e->object_type();
        if (kind == OT::SysFuncCall) {
            static const std::unordered_set<std::string_view> known{"$isunknown", "$signed", "$unsigned", "$bits", "$countones", "$onehot", "$onehot0", "$clog2",
                                                                    "$sampled", "$past", "$rose", "$fell", "$stable", "$changed"};
            if (!known.contains(e->name())) return false;
        } else if (kind == OT::Operation) {
            switch (e->get_field_int("VpiOpType")) {
                case V::VpiAssignmentOp: case V::VpiPostIncOp: case V::VpiPostDecOp: case V::VpiPreIncOp: case V::VpiPreDecOp: return false;
                default: break;
            }
        } else if (kind == OT::RefObj || kind == OT::Constant) {
            return true;
        } else if (kind != OT::BitSelect && kind != OT::PartSelect && kind != OT::IndexedPartSelect && kind != OT::VarSelect && kind != OT::HierPath) {
            return false;
        }
        for (const char* f : {"VpiIndex", "Left_range", "Right_range", "Base_expr", "VpiBaseExpr", "Width_expr"})
            if (!only_a_value(ref1(e, f), depth + 1)) return false;
        for (const char* f : {"Operands", "Path_elems", "Exprs", "Tf_call_args"})
            for (Node* child : lst(e, f))
                if (!only_a_value(child, depth + 1)) return false;
        return true;
    }

    // Whether a condition always holds or never does, if that follows from its form.
    std::optional<bool> known_condition(Node* e, int depth = 0) {
        if (!e || depth > 64) return std::nullopt;
        if (e->object_type() == OT::SysFuncCall) {
            const auto args = lst(e, "Tf_call_args");
            if (e->name() != "$isunknown" || args.size() != 1 || eval_const_4state(args[0]).ok) return std::nullopt;
            return false;
        }
        if (e->object_type() != OT::Operation) return std::nullopt;
        const auto ops = lst(e, "Operands");
        const auto part = [&](size_t i) { return known_condition(ops[i], depth + 1); };
        const int64_t op = e->get_field_int("VpiOpType");
        if (ops.size() == 1 && (op == V::VpiNotOp || op == V::VpiBitNegOp)) {
            const auto inner = part(0);
            // The complement of a one can have other bits, but that of zero is never zero.
            if (!inner || (op == V::VpiBitNegOp && *inner)) return std::nullopt;
            return !*inner;
        }
        if (ops.size() != 2) return std::nullopt;
        if (op == V::VpiCaseEqOp || op == V::VpiCaseNeqOp) {
            const ConstVal a = eval_const_4state(ops[0]), b = eval_const_4state(ops[1]);
            if (a.ok == b.ok || !const_has_xz(a.ok ? a : b)) return std::nullopt;
            return op == V::VpiCaseNeqOp;
        }
        if (op == V::VpiLogAndOp || op == V::VpiLogOrOp) {
            const bool decides = op == V::VpiLogOrOp; // The value of one side that settles it
            const auto a = part(0), b = part(1);
            if ((a && *a == decides) || (b && *b == decides)) return decides;
            if (a && b) return !decides;
        }
        return std::nullopt;
    }

    // Whether an assertion or assumption can be left out, because it never fails and has nothing to do when it passes.
    bool never_fails(Node* a) {
        if (opts_.four_state || !a || ref1(a, "Stmt")) return false;
        const auto kind = a->object_type();
        if (kind == OT::ImmediateAssert || kind == OT::ImmediateAssume) {
            Node* e = ref1(a, "Expr");
            return known_condition(e).value_or(false) && only_a_value(e);
        }
        if (kind != OT::AssertStmt && kind != OT::Assume) return false;
        Node* p = ref1(a, "VpiProperty");
        bool clocked = ref1(a, "Clocking_event") != nullptr; // One without a clock is an error
        for (int depth = 0; p && !too_deep(depth); ++depth) {
            if (p->object_type() != OT::PropertySpec && p->object_type() != OT::ClockedProperty) break;
            clocked |= ref1(p, "VpiClockingEvent") != nullptr;
            if (!only_a_value(ref1(p, "VpiDisableCondition"))) return false;
            p = ref1(p, "VpiPropertyExpr");
        }
        if (!clocked || !only_a_value(p)) return false;
        if (p && p->object_type() == OT::Operation)
            if (const int64_t op = p->get_field_int("VpiOpType"); op == V::VpiOverlapImplyOp || op == V::VpiNonOverlapImplyOp) {
                const auto ops = lst(p, "Operands");
                return ops.size() == 2 && (known_condition(ops[1]).value_or(false) || !known_condition(ops[0]).value_or(true));
            }
        return known_condition(p).value_or(false);
    }

    void drop_checks_that_hold() {
        if (!opts_.assertions || opts_.four_state) return;
        Node* const saved = cur_scope_;
        std::erase_if(sva_items_, [&](const SvaItem& item) {
            cur_scope_ = item.scope;
            return never_fails(item.node);
        });
        cur_scope_ = saved;
    }

    // Everything that holds code of the concurrent assertions, but for their clocks.
    std::array<std::string*, 13> assertion_parts() {
        return {&sva_start_, &sva_decl_, &sva_init_, &sva_tick_, &sva_tick_ev_, &sva_actions_, &sva_observe_, &sva_disable_, &sva_final_, &sva_action_tick_,
                &sva_kill_, &sva_kill_ev_, &sva_keep_};
    }
    std::string assertion_code(const std::array<size_t, 13>& from, size_t first_edge) {
        std::string code;
        for (size_t i = first_edge; i < sva_edges_.size(); ++i) code += sva_edges_[i].value + ";\n" + sva_edges_[i].edge + ";\n";
        const auto parts = assertion_parts();
        for (size_t i = 0; i < parts.size(); ++i) code.append(*parts[i], from[i]);
        return code;
    }

    // The code of all concurrent assertions, to find what they read before the names of the storage are final.
    // Nothing if it can't be generated; the error comes again with the final code.
    std::optional<std::string> preview_assertions() {
        const auto parts = assertion_parts();
        std::array<size_t, 13> written{};
        for (size_t i = 0; i < written.size(); ++i) written[i] = parts[i]->size();
        const size_t errors = res_.errors.size(), repeats = repeated_errors_, limits = calendar_limits_, past = sva_past_variables_, edges = sva_edges_.size();
        Node* const scope = cur_scope_;
        RW* const rw = cur_rw_;
        // An unsupported operator is reported when its type is first asked for. The final code must find it again.
        std::vector<Node*> typed;
        self_added_ = &typed;
        gen_sva();
        self_added_ = nullptr;
        for (Node* n : typed) self_memo_.erase(n);
        cur_scope_ = scope;
        cur_rw_ = rw;
        const bool ok = res_.errors.size() == errors && repeated_errors_ == repeats;
        std::string code = assertion_code(written, edges);
        for (size_t i = 0; i < written.size(); ++i) parts[i]->resize(written[i]);
        for (size_t i = errors; i < res_.errors.size(); ++i) errset_.erase(res_.errors[i]);
        res_.errors.resize(errors);
        repeated_errors_ = repeats;
        calendar_limits_ = limits;
        sva_past_variables_ = past;
        sva_edges_.resize(edges);
        // Which signals move, and their names, follow from what is left of the design.
        sva_late_clocks_ = sva_late_ = false;
        sva_moving_.clear();
        sva_members_.clear();
        sva_presampled_.clear();
        if (!ok) return std::nullopt;
        return code;
    }

    // Code that waits for a sequence needs its matches even without assertions.
    void keep_waited_sequences() {
        std::erase_if(sva_items_, [](const SvaItem& item) { return !item.scope || !item.scope->name().starts_with("vfe_sequence_"); });
        proc_sva_items_.clear();
    }

    // The same once for all passes that remove something. Empty without assertions, null if it can't be generated.
    const std::string* previewed_assertions() {
        if (!assertions_previewed_) {
            assertions_previewed_ = true;
            if (!opts_.assertions) keep_waited_sequences();
            if ((!sva_items_.empty() || !proc_sva_items_.empty())) assertion_preview_ = preview_assertions();
            else assertion_preview_.emplace();
        }
        return assertion_preview_ ? &*assertion_preview_ : nullptr;
    }
    bool assertions_previewed_ = false;
    std::optional<std::string> assertion_preview_;

    // The final code must not read anything that was dropped because the preview didn't name it.
    void check_dropped_logic() {
        if (unread_.empty()) return;
        std::unordered_map<std::string_view, int> ids;
        for (const auto& s : sigs_) if (unread_.contains(s->id)) ids.emplace(s->cpp, s->id);
        for (const auto& a : arrs_) if (unread_.contains(a->id)) ids.emplace(a->cpp, a->id);
        std::set<int> named;
        named_storage(assertion_code({}, 0), ids, named);
        if (!named.empty()) err("internal error: an assertion reads logic that was removed");
        if (proc_sva_items_.size() < assertions_in_processes_) err("internal error: a process with an assertion was removed");
    }
