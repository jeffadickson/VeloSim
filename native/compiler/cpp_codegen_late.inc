// `target <= #delay value;`: the value and the place are fixed now and stored when the delay is over.
// One timer serves all stores that are due at the same time, so a clocked block needs no process for them.

bool late_stores_ = false;
std::set<int> late_writes_;        // Signals and arrays with such stores
std::string late_members_;

static bool is_number(const std::string& text) {
    const size_t digits = text.find_first_not_of("0123456789");
    return digits != 0 && (digits == std::string::npos || text.compare(digits, std::string::npos, "ULL") == 0 ||
                           text.compare(digits, std::string::npos, "LL") == 0);
}

// Whether the target is one that a late store can write: variables and elements of fixed arrays.
bool late_place(const LV& lv) const {
    if (lv.concat) return !lv.parts.empty() && std::all_of(lv.parts.begin(), lv.parts.end(), [&](const LV& p) {
        return late_place(p) && !(p.sig && p.sig->vkind != 0);
    });
    if (!lv.mixed_lval.empty() || !lv.arr_place.empty() || !lv.owner.empty()) return false;
    if (lv.sig) return !lv.sig->local && lv.sig->vkind <= 2 && !lv.sig->mixed_record;
    return lv.arr && lv.arr->akind == 0 && !lv.arr->elem_is_event && !lv.arr->elem_is_str && !lv.arr->elem_is_real && !lv.idx.empty();
}

bool has_late_delay(Node* s) const {
    Node* dc = ref1(s, "Delay_control");
    return dc && !ref1(s, "Event_control") && !s->get_field_bool("VpiBlocking") && !has_attr(dc, "vfe.cycle_delay.1");
}

// Whether emit_late_store() can take a nonblocking assignment with a delay. Leaves no trace.
bool stores_late(Node* s, Node* scope, Fn* fn = nullptr) {
    if (!has_late_delay(s) || cur_cls_ || (fn && fn->owner_cls)) return false;
    Node* lhs = ref1(s, "Lhs");
    if (!lhs || !ref1(s, "Rhs")) return false;
    const auto scope_was = std::exchange(cur_scope_, scope);
    const auto fn_was = std::exchange(cur_fn_, fn);
    const auto rw_was = std::exchange(cur_rw_, nullptr);
    const size_t errors = res_.errors.size();
    const auto through_interface = [&](auto&& again, Node* n) -> bool {
        if (n->object_type() == OT::Operation) {
            for (Node* part : lst(n, "Operands"))
                if (part && again(again, part)) return true;
            return false;
        }
        return (n->object_type() == OT::HierPath && resolve_vif_member(n, true).ok) ||
               (!clocking_blocks_.empty() && resolve_clocking_output(n, s).ok);
    };
    const bool fits = !through_interface(through_interface, lhs) && late_place(parse_lv(lhs)) && res_.errors.size() == errors;
    while (res_.errors.size() > errors) {
        errset_.erase(res_.errors.back());
        res_.errors.pop_back();
    }
    cur_scope_ = scope_was;
    cur_fn_ = fn_was;
    cur_rw_ = rw_was;
    return fits;
}

// The ticks of a delay that isn't a plain number.
std::string delay_ticks(Node* delay) {
    const uint64_t unit = scope_ticks_per_unit();
    if (is_real_expr(delay)) return real_ticks(gen_real(delay));
    const SW size = self(delay);
    const std::string value = gen(delay, std::max<uint32_t>(size.w, 1), size.s);
    return "(" + (size.s && size.w <= 64 ? "static_cast<uint64_t>(std::max<int64_t>(0, " + as_i64(delay) + "))"
                                         : "static_cast<uint64_t>(" + value + ")") + ") * " + std::to_string(unit) + "ULL";
}

bool emit_late_store(Node* s, std::string& o, int in) {
    if (!use_coro_ || !stores_late(s, cur_scope_, cur_fn_)) return false;
    Node* dc = ref1(s, "Delay_control");
    if (ref1(s, "Event_control")) return false;
    Node* lhs = ref1(s, "Lhs");
    Node* rhs = ref1(s, "Rhs");
    uint64_t literal = 0;
    std::string ticks;
    if (literal_ticks(dc, literal)) ticks = std::to_string(literal) + "ULL";
    else if (Node* delay = ref1(dc, "Delay")) ticks = delay_ticks(delay);
    else return false;
    coro_has_nba_ = true;
    if (ticks == "0ULL") {
        gen_assign(lhs, rhs, false, false, o, in, cur_scope_, cur_scope_);
        o += ind_s(in) + "_coro_nba_pending = true;\n";
        return true;
    }
    LV lv = parse_lv(lhs);
    const bool text = lv.sig && !lv.slice && lv.sig->vkind == 2;
    std::string type, value;
    if (text) {
        type = "std::string";
        value = gen_str_expr(rhs);
    } else if (lv.sig && !lv.slice && lv.sig->vkind == 1) {
        type = sig_cpp_type(lv.sig, false);
        value = real_store_expr(lv.sig->is_shortreal, gen_real(rhs));
    } else {
        const SW size = self(rhs);
        const uint32_t to = std::max<uint32_t>(lv.w, 1), wide = std::max(size.w, to);
        type = ty(to);
        value = fit(gen(rhs, wide, size.s), wide, size.s, to);
    }
    const std::string id = std::to_string(coro_helper_id_++), entry = "_Late" + id;
    std::string params, values, fields, names;
    int places = 0;
    const auto fix = [&](std::string& place) {
        if (place.empty() || is_number(place)) return;
        const std::string name = "_at" + std::to_string(places++);
        params += ", int64_t " + name;
        values += ", static_cast<int64_t>(" + place + ")";
        fields += " int64_t " + name + ";";
        names += ", " + name;
        place = "_e." + name;
    };
    const auto fix_all = [&](auto&& again, LV& to) -> void {
        for (LV& part : to.parts) again(again, part);
        if (to.arr) {
            fix(to.idx);
            to.element = nullptr;
        }
        if (to.slice) fix(to.lo);
        for (auto& select : to.inner) { fix(select.from); fix(select.at); }
    };
    fix_all(fix_all, lv);
    RW alone;
    RW* const rw_was = std::exchange(cur_rw_, &alone);
    std::string store;
    if (text) {
        note_write(lv.sig->id);
        lv.sig->nba = true;
        store = "    " + (lv.sig->shadow.empty() ? rd_raw(lv.sig) : lv.sig->shadow) + " = std::move(_texts[_e.value]);\n";
    } else emit_store(lv, "_e.value", true, false, store, 2);
    cur_rw_ = rw_was;
    for (int w : alone.writes) {
        note_write(w);
        late_writes_.insert(w);
    }
    late_stores_ = true;
    late_members_ += "  struct " + entry + " { " + (text ? "size_t" : type) + " value;" + fields + " };\n"
        "  void _late_put" + id + "(const " + entry + "& _e" + (text ? ", std::vector<std::string>& _texts" : "") + ") {\n" + store + "  }\n"
        "  void _late_add" + id + "(uint64_t _ticks, " + (text ? "std::string" : "const " + type + "&") + " _value" + params + ") {\n"
        "    using _Self = std::remove_reference_t<decltype(*this)>;\n"
        "    if (_ticks == 0) {\n" +
        (text ? "      std::vector<std::string> _texts{std::move(_value)};\n      _late_put" + id + "({0" + names + "}, _texts);\n"
              : "      _late_put" + id + "({_value" + names + "});\n") +
        "      _coro_nba_pending = true;\n      return;\n    }\n"
        "    auto& _batch = _late.at(_coro_now(), _ticks, _coro_sched, [](void* m) { static_cast<_Self*>(m)->_late_fire(); }, this);\n"
        "    _batch.add([](void* m, const std::byte* e, [[maybe_unused]] std::vector<std::string>& t) {\n"
        "      " + entry + " _e;\n      std::memcpy(&_e, e, sizeof _e);\n"
        "      static_cast<_Self*>(m)->_late_put" + id + "(_e" + (text ? ", t" : "") + ");\n    }, " + entry + "{" +
        (text ? "_batch.keep(std::move(_value))" : "_value") + names + "});\n  }\n";
    o += ind_s(in) + "_late_add" + id + "(" + ticks + ", " + value + values + ");\n";
    return true;
}

// The part of a clocking output that a target names, as the same part of the variable behind the output.
Node* part_of_output(Node* target, size_t elements, Node* name, Node* variable) {
    const auto copy = [&](Node* n) {
        synth_elems_.push_back(std::make_unique<Node>(*n));
        return synth_elems_.back().get();
    };
    if (target->object_type() == OT::HierPath) {
        const auto path = path_elems(target);
        Node* const first = part_of_output(path[elements - 1], 0, name, variable);
        if (elements == path.size()) return first;
        Node* const rest = synth_db_.create(OT::HierPath);
        rest->set_string("VpiName", target->name());
        rest->parent = target->parent;
        rest->file = target->file;
        rest->line_no = target->line_no;
        rest->column_no = target->column_no;
        if (Node* type = ref1(target, "Typespec")) rest->set_ref("Typespec", type);
        rest->add_list_ref("Path_elems", first);
        for (size_t i = elements; i < path.size(); ++i) rest->add_list_ref("Path_elems", path[i]);
        return rest;
    }
    Node* const own = copy(target);
    Node* const base = ref1(target, "Actual_group");
    const auto type = base ? base->object_type() : OT::Constant;
    const bool deeper = type == OT::HierPath || type == OT::BitSelect || type == OT::PartSelect || type == OT::IndexedPartSelect || type == OT::VarSelect;
    if (!deeper) own->set_string("VpiName", name->name());
    own->set_ref("Actual_group", deeper ? part_of_output(base, elements, name, variable) : variable);
    return own;
}

// A store through an output of a clocking block. It takes effect at the block's event, after the output's skew
// (IEEE 1800-2023 14.16), so a process of its own waits for that, also when a function drives it.
bool emit_clocking_drive(Node* s, std::string& o, int in, bool called_from_process = false) {
    if (!use_coro_ || clocking_blocks_.empty() || s->get_field_bool("VpiBlocking") || ref1(s, "Event_control")) return false;
    Node* const dc = ref1(s, "Delay_control");
    if (dc && !has_attr(dc, "vfe.cycle_delay.1")) return false;
    Node* const lhs = ref1(s, "Lhs");
    Node* const rhs = ref1(s, "Rhs");
    const ClockingOutputInfo cbo = resolve_clocking_output(lhs, cur_scope_);
    if (!cbo.ok || !rhs) return false;
    if (cbo.handle.empty()) return emit_clocking_drive(s, cbo, o, in, called_from_process);
    // Each instance of the interface has its own clocking block.
    const std::string I = ind_s(in);
    const std::string block = cbo.cb->name();
    o += I + "switch ((" + checked_instance(lhs, cbo.handle) + ")._inst) {\n";
    const auto instances = ifaces_by_def_.at(cbo.vif_def);
    for (Node* instance : instances) {
        const int index = find_iface_inst_idx(instance, cbo.vif_def);
        const auto blocks = scope_clocking_.find(instance);
        if (index < 0 || blocks == scope_clocking_.end() || !blocks->second.contains(block)) continue;
        ClockingOutputInfo own = cbo;
        own.cb = blocks->second.at(block);
        own.ci = &clocking_blocks_.at(own.cb);
        own.output_skew_ticks = own.ci->output_skew_ticks.at(cbo.io_name);
        own.target_expr = own.ci->output_target_expr.at(cbo.io_name);
        Node* part = nullptr;
        if (!cbo.target_expr) {
            Node* const scope = std::exchange(cur_scope_, own.ci->scope);
            const Ref variable = own.target_expr->object_type() == OT::RefObj ? resolve_ref(own.target_expr) : Ref{};
            cur_scope_ = scope;
            Node* node = variable.sig ? variable.sig->node : nullptr;
            if (variable.arr)
                for (const auto& [declared, array] : arr_by_node_)
                    if (array == variable.arr) node = const_cast<Node*>(declared);
            if (!node) {
                unsupported(s, "store to a part of a clocking output that isn't one variable");
                return true;
            }
            part = part_of_output(lhs, cbo.elements, own.target_expr, node);
            own.target_expr = nullptr;
        }
        o += I + "  case " + std::to_string(index) + ": {\n";
        emit_clocking_drive(s, own, o, in + 2, called_from_process, part);
        o += I + "    break;\n" + I + "  }\n";
    }
    o += I + "}\n";
    return true;
}

bool emit_clocking_drive(Node* s, const ClockingOutputInfo& cbo, std::string& o, int in, bool called_from_process, Node* part = nullptr) {
    Node* const dc = ref1(s, "Delay_control");
    Node* const lhs = ref1(s, "Lhs");
    Node* const rhs = ref1(s, "Rhs");
    const std::string I = ind_s(in), top = cur_cls_ ? "_g_top->" : "";
    LV lv;
    if (cbo.target_expr) {
        Node* save_lv_sc = cur_scope_;
        cur_scope_ = cbo.ci->scope;
        lv = parse_lv(cbo.target_expr);
        cur_scope_ = save_lv_sc;
    } else {
        lv = parse_lv(part ? part : lhs);
    }
    if (!late_place(lv) || (lv.sig && lv.sig->vkind == 2)) {
        unsupported(s, "clocking output drive of this type of variable");
        return true;
    }
    coro_has_nba_ = true;
    std::string cyc_expr = "0ULL";
    if (dc) {
        cyc_expr = "1ULL";
        if (Node* de = ref1(dc, "Delay")) {
            SW dsw = self(de);
            std::string dv = gen(de, std::max<uint32_t>(dsw.w, 1), dsw.s);
            cyc_expr = (dsw.s && dsw.w <= 64)
                ? ("static_cast<uint64_t>(std::max<int64_t>(0, " + as_i64(de) + "))")
                : ("static_cast<uint64_t>(" + dv + ")");
        }
    }
    const uint32_t target_w = std::max<uint32_t>(lv.w, 1);
    std::string val_ty, val_init;
    if (!lv.slice && lv.sig && lv.sig->vkind == 1) {
        val_ty = sig_cpp_type(lv.sig, false);
        val_init = real_store_expr(lv.sig->is_shortreal, gen_real(rhs));
    } else {
        SW rsw = self(rhs);
        const uint32_t eval_w = std::max(rsw.w, target_w);
        val_ty = ty(target_w);
        val_init = fit(gen(rhs, eval_w, rsw.s), eval_w, rsw.s, target_w);
    }
    const int hid = coro_helper_id_++;
    const std::string hname = "_coro_cb_drv_" + std::to_string(hid);
    const bool has_self = (cur_cls_ != nullptr && (!cur_fn_ || !cur_fn_->is_static));
    const bool is_static_cls = (cur_cls_ != nullptr && cur_fn_ && cur_fn_->is_static);
    std::string sig_extra = ", " + val_ty + " _val, uint64_t _cyc";
    std::string arg_extra = ", " + val_init + ", " + cyc_expr;
    // Where the value goes is known when the statement runs, not when the event comes.
    int places = 0;
    const auto fix = [&](std::string& place) {
        if (place.empty() || is_number(place)) return;
        const std::string name = "_at" + std::to_string(places++);
        sig_extra += ", int64_t " + name;
        arg_extra += ", static_cast<int64_t>(" + place + ")";
        place = name;
    };
    const auto fix_all = [&](auto&& again, LV& to) -> void {
        for (LV& part : to.parts) again(again, part);
        if (to.arr) {
            fix(to.idx);
            to.element = nullptr;
        }
        if (to.slice) fix(to.lo);
        for (auto& select : to.inner) { fix(select.from); fix(select.at); }
    };
    fix_all(fix_all, lv);
    std::string hb;
    hb += "  " + std::string(is_static_cls ? "static " : "") + "vsim_rt::VCoro " + hname + "(" +
          coro_helper_params_sig(has_self) + sig_extra + ") {\n";
    if (has_self) hb += "    (void)_self;\n";
    hb += "    vsim_rt::VProcFinishGuard _fg{_proc};\n";
    Node* ev_cond = cbo.ci->event_cond;
    Node* ev_scope = cbo.ci->scope ? cbo.ci->scope : cur_scope_;
    if (ev_cond) {
        Node* save_sc = cur_scope_;
        cur_scope_ = ev_scope;
        if (is_event_expr(ev_cond)) {
            const std::string evx = gen_event_expr(ev_cond);
            hb += "    if (_cyc == 0ULL) {\n";
            hb += "      " + top + "_coro_check_triggers();\n";
            hb += "      if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
            hb += "      if (!(" + evx + ").triggered(" + top + "_coro_now())) {\n";
            hb += "        co_await (" + evx + ").await_trigger(_proc, &" + top + "_coro_sched);\n";
            hb += "      }\n";
            hb += "    } else {\n";
            hb += "      for (uint64_t _ci = 0; _ci < _cyc; ++_ci) {\n";
            hb += "        " + top + "_coro_check_triggers();\n";
            hb += "        if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
            hb += "        co_await (" + evx + ").await_trigger(_proc, &" + top + "_coro_sched);\n";
            hb += "        if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
            hb += "      }\n";
            hb += "    }\n";
        } else {
            int tid = add_coro_trig(ev_cond, ev_scope);
            if (tid < 0) {
                cur_scope_ = save_sc;
                unsupported(s, "clocking output event cannot be lowered");
                return true;
            }
            const std::string trig = top + "_ctrig_" + std::to_string(tid);
            hb += "    if (_cyc == 0ULL) {\n";
            hb += "      " + top + "_coro_check_triggers();\n";
            hb += "      if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
            hb += "      if (" + trig + ".last_fire_time != " + top + "_coro_now()) {\n";
            hb += "        co_await " + trig + ".await_trigger(_proc.get());\n";
            hb += "      }\n";
            hb += "    } else {\n";
            hb += "      for (uint64_t _ci = 0; _ci < _cyc; ++_ci) {\n";
            hb += "        " + top + "_coro_check_triggers();\n";
            hb += "        if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
            hb += "        co_await " + trig + ".await_trigger(_proc.get());\n";
            hb += "        if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
            hb += "      }\n";
            hb += "    }\n";
        }
        cur_scope_ = save_sc;
        hb += "    if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
    }
    if (Sig* wake = cbo.ci->wake) {
        // The drive takes effect after the processes that the block wakes have run (14.16).
        clocking_waited_.insert(wake);
        const std::string event = rd_raw(wake);
        const auto at = std::ranges::find_if(clocking_order_, [&](const auto& key) { return clocking_blocks_.at(key).wake == wake; });
        const std::string hit = top + "_cb_hit_" + std::to_string(at - clocking_order_.begin()); // Set until the block wakes
        hb += "    if (" + hit + " || !" + event + ".triggered(" + top + "_coro_now())) co_await " + event + ".await_trigger(_proc, &" + top + "_coro_sched);\n";
        // Drives made before the event wait in the same queue, and the last drive wins.
        hb += "    else co_await " + top + "_coro_sched.delay(" + top + "_coro_now(), 0ULL, _proc.get());\n";
        hb += "    if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
    }
    if (cbo.output_skew_ticks > 0) {
        hb += "    co_await " + top + "_coro_sched.delay(" + top + "_coro_now(), " +
              std::to_string(cbo.output_skew_ticks) + "ULL, _proc.get());\n";
        hb += "    if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
    }
    RW alone;
    RW* const rw_was = cur_rw_;
    if (called_from_process) cur_rw_ = &alone; // The caller goes on at once: the store isn't its own.
    emit_store(lv, "_val", true, false, hb, 2);
    cur_rw_ = rw_was;
    for (int w : alone.writes) {
        note_write(w);
        late_writes_.insert(w);
    }
    hb += "    " + top + "_coro_nba_pending = true;\n";
    hb += "    co_return;\n  }\n";
    append_coro_helper(hb);
    const std::string ep = tmp();
    o += I + "{\n";
    o += I + "  auto " + ep + " = vsim_rt::VProc::spawn(nullptr, &" + top + "_coro_sched);\n";
    o += I + "  " + top + "_coro_roots.push_back(" + ep + ");\n";
    o += I + "  { vsim_rt::VProcActiveGuard _ag(" + ep + "); (void)" + hname + "(" +
         coro_helper_params_args("std::move(" + ep + ")", has_self) + arg_extra + "); }\n";
    o += I + "}\n";
    return true;
}

// Functions that drive an output of a clocking block, themselves or through others. Logic can't call them yet: it runs
// again and again, and each time would start a process that looks for the event.
std::set<std::string_view> clocking_drivers_;
void find_clocking_drivers() {
    clocking_drivers_.clear();
    if (clocking_blocks_.empty()) return;
    std::vector<std::pair<const Fn*, std::unordered_set<std::string_view>>> others;
    const auto add = [&](const Fn* f) {
        if (f->code.find("_coro_cb_drv_") != std::string::npos) clocking_drivers_.insert(f->cpp);
        else others.emplace_back(f, names_in(f->code));
    };
    for (const auto& f : fns_) add(f.get());
    for (const auto& c : classes_)
        for (const Fn* m : c->methods) add(m);
    if (clocking_drivers_.empty()) return;
    const auto calls_one = [&](const std::unordered_set<std::string_view>& names) {
        return std::ranges::any_of(clocking_drivers_, [&](std::string_view driver) { return names.contains(driver); });
    };
    for (bool more = true; more;) {
        more = false;
        for (const auto& [f, names] : others)
            if (!clocking_drivers_.contains(f->cpp) && calls_one(names)) more = clocking_drivers_.insert(f->cpp).second;
    }
    for (const auto& it : items_)
        if ((it->k == IK::Comb || it->k == IK::Cont || it->k == IK::Bind) && calls_one(names_in(it->code)))
            unsupported(it->body, "clocking output driven by combinational logic");
}

std::string late_members() const {
    if (!late_stores_) return {};
    return "  vsim_rt::LateStores _late;\n" + late_members_ +
           "  void _late_fire() {\n    _late.run(this);\n    _coro_nba_pending = true;\n" +
           (skips_settle_ ? "    _due |= " + lit(kProcessRan) + ";\n" : "") + "  }\n";
}
