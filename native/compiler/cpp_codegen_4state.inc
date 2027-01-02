// cpp_codegen_4state.inc - IEEE 1800 four-state (0/1/X/Z) back end for velosim_cc (--4state).
// Included inside the anonymous namespace of cpp_codegen.cpp after class Gen: it reuses Gen's UHDM walk, name
// resolution, constant parsing and width/sign analysis, and replaces expression/statement/assembly emission with
// vsim_rt::Lv<W> (velosim_lv.hpp) operations. The two-state fast path is not touched by this file.
class Gen4 : public Gen {
public:
    Gen4(const UhdmDatabase& db, const EmitOptions& opts) : Gen(db, opts) {}

    EmitResult run4() {
        auto designs = db_.designs();
        Node* top = nullptr;
        std::vector<Node*> tops;
        if (!designs.empty()) {
            auto tl = designs[0]->get_field_list("TopModules");
            tops.assign(tl.begin(), tl.end());
            if (!tops.empty()) top = tops[0];
        }
        if (!top) {
            err("no top module in the elaborated design");
            return std::move(res_);
        }
        for (Node* tm : tops) {
            if (!tm) continue;
            if (!tm->name().empty()) top_by_name_[tail_name(tm->name())] = tm;
            if (!tm->def_name().empty()) top_by_name_[tail_name(tm->def_name())] = tm;
        }
        std::string cls = opts_.class_name;
        if (cls.empty()) {
            std::string nm = top->def_name();
            if (nm.empty()) nm = top->name();
            auto at = nm.rfind('@');
            if (at != std::string::npos) nm = nm.substr(at + 1);
            cls = "V" + sanitize(nm);
        }
        {
            std::string dn = top->def_name();
            if (dn.empty()) dn = top->name();
            if (auto at = dn.rfind('@'); at != std::string::npos) dn = dn.substr(at + 1);
            top_def_name_ = dn;
        }
        res_.class_name = cls;
        if (!set_time_scale(top)) return std::move(res_);
        collect_classes(designs[0]);
        collect_udps(designs[0]);
        register_packages_prewalk(designs[0]);
        for (Node* f : lst(designs[0], "Task_funcs")) register_fn(f, designs[0], true);
        walk_scope(top, nullptr);
        for (size_t ti = 1; ti < tops.size(); ++ti)
            if (tops[ti]) walk_scope(tops[ti], nullptr, true);
        finalize_package_scopes(designs[0]);
        std::unordered_set<Sig*> seen_top_ports;
        auto reg_top_port4 = [&](Sig* s, const std::string& pnm, int64_t pd) {
            if (!s || !seen_top_ports.insert(s).second) return;
            s->cpp = port_identifier(pnm, cls);
            s->shadow = "n_" + s->cpp;
            s->sv_name = pnm;
            s->scope_idx = 0;
            s->dir = pd == V::VpiInput ? 1 : pd == V::VpiOutput ? 2 : 3;
            s->top_port = true;
            top_ports_.push_back(s);
            res_.stats.ports++;
        };
        for (Node* port : lst(top, "Ports")) {
            Node* low = ref1(port, "Low_conn");
            Ref r = low ? resolve_actual(low, port->name(), top) : lookup_name(port->name(), top);
            const int64_t pd = port->get_field_int("VpiDirection");
            if (r.sig) {
                reg_top_port4(r.sig, port->name(), pd);
                continue;
            }
            if (r.arr) {
                res_.stats.ports++;
                continue;
            }
            const std::string pfx = port->name() + ".";
            bool any_flat = false;
            if (auto sit = scope_names_.find(top); sit != scope_names_.end()) {
                std::vector<std::pair<std::string, Sig*>> members;
                for (const auto& [k, rf] : sit->second)
                    if (k.rfind(pfx, 0) == 0 && rf.sig) members.emplace_back(k, rf.sig);
                std::sort(members.begin(), members.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
                for (const auto& [k, ms] : members) {
                    any_flat = true;
                    reg_top_port4(ms, k, pd);
                }
                for (const auto& [k, rf] : sit->second)
                    if (k.rfind(pfx, 0) == 0 && rf.arr) { any_flat = true; break; }
            }
            if (!any_flat)
                err("top-level port '" + port->name() + "' has no resolvable signal (unpacked/aggregate ports are not supported)");
        }
        for (auto& s : sigs_)
            if (!s->local) {
                res_.stats.signals++;
                if (s->w > 64) res_.stats.wide_signals++;
            }
        res_.stats.arrays = arrs_.size();

        resolve_nets();
        // What is left are nets that resolve_nets() doesn't know, such as those of user-defined primitives.
        {
            auto is_resolvable_net = [](int nt) {
                return nt == 0 || nt == V::VpiWire || nt == V::VpiTri || nt == V::VpiWor ||
                       nt == V::VpiTriOr || nt == V::VpiWand || nt == V::VpiTriAnd ||
                       nt == V::VpiTri0 || nt == V::VpiTri1;
            };
            std::unordered_map<Sig*, Item*> merged_cont;
            std::vector<std::unique_ptr<Item>> kept;
            kept.reserve(items_.size());
            Node* saved_sc = cur_scope_;
            for (auto& it : items_) {
                bool drop = false;
                if (it->k == IK::Cont) {
                    cur_scope_ = it->lscope;
                    Node* drv_lhs = nullptr;
                    Node* drv_node = nullptr;
                    if (it->prim) {
                        auto terms = ordered_prim_terms(it->prim);
                        bool single_out = false;
                        if (it->prim->object_type() == OT::Udp) {
                            single_out = (terms.size() >= 2);
                        } else if (it->prim->object_type() == OT::Gate) {
                            std::string kind = tail_name(it->prim->def_name());
                            for (char& ch : kind) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                            if (kind == "buf" || kind == "not") single_out = (terms.size() == 2);
                            else if (kind == "pullup" || kind == "pulldown") single_out = (terms.size() == 1);
                            else single_out = (terms.size() >= 2);
                        }
                        if (single_out && !terms.empty()) {
                            Node* oe = ref1(terms[0], "Expr");
                            if (oe && oe->object_type() == OT::RefObj) {
                                drv_lhs = oe;
                                drv_node = it->prim;
                            }
                        }
                    } else if (it->lhs && it->lhs->object_type() == OT::RefObj &&
                               (!it->continuous || !ref1(it->continuous, "Delay"))) {
                        drv_lhs = it->lhs;
                        drv_node = it->rhs;
                    }
                    if (drv_lhs) {
                        Ref lr = resolve_ref(drv_lhs);
                        if (lr.sig && lr.sig->is_net && !lr.sig->local && lr.sig->vkind == 0) {
                            driven_cont_sigs_.insert(lr.sig->id);
                            if (is_resolvable_net(lr.sig->net_type)) {
                                auto mit = merged_cont.find(lr.sig);
                                if (mit != merged_cont.end()) {
                                    refuse_strength4(*it);
                                    refuse_strength4(*mit->second);
                                    mit->second->extra_drivers.emplace_back(drv_node, it->rscope);
                                    drop = true;
                                } else {
                                    if (it->prim) it->lhs = drv_lhs;
                                    merged_cont[lr.sig] = it.get();
                                }
                            }
                        }
                    }
                }
                if (!drop) kept.push_back(std::move(it));
            }
            cur_scope_ = saved_sc;
            items_ = std::move(kept);
        }

        // An output of a static subroutine keeps its value from one call to the next (13.3.1).
        for (auto& f : fns_) {
            if (!f->node || f->owner_cls || f->node->get_field_bool("VpiAutomatic") || std::ranges::find(f->param_dirs, 2) == f->param_dirs.end()) continue;
            for (size_t i = 0; i < f->params.size(); ++i) {
                Sig* const p = f->params[i];
                if (p->vkind || p->parr || f->param_dirs[i] == 4) continue;
                p->is_static_formal = true;
                p->cpp = "_sf_" + std::to_string(f->id) + "_" + std::to_string(i) + "_" + sanitize(p->sv_name);
            }
        }

        for (const auto& f : fns_) {
            for (size_t i = 0; i < f->params.size() && i < f->param_dirs.size(); ++i) {
                Sig* p = f->params[i];
                if (f->param_dirs[i] == 4 && !p->parr && !plain4(p)) p->is_scalar_ref = true;
            }
        }
        // Pass 1 discovers non-blocking targets and combinationally written state; pass 2 emits with that knowledge.
        for (const auto& f : fns_) for (const Sig* p : f->params) if (p->parr) argument_arrs4_.insert(p->parr);
        for (const auto& f : fns_) if (f->fixed_result) argument_arrs4_.insert(f->fixed_result);
        gen_all4();
        discover_sva_writes();
        gen_all4();
        std::erase_if(comb_arrs_, [&](const Arr* a) { return lasts_one_call4(a); });
        if (has_delay_ && (!compat4() || !opts_.allow_delays || !opts_.uniform_timescale ||
            opts_.emit_vpi || mixed_clock_scope_ || opts_.threads != 1 || !edge_code4_.empty() ||
            std::ranges::any_of(sigs_, [](const auto& s) { return s->nba; }) ||
            std::ranges::any_of(arrs_, [](const auto& a) { return a->nba; })))
            unsupported(top, "four-state timed startup requires single-thread blocking processes with uniform timing and no VPI or edges");
        gen_init4();
        continuous4_ = false;
        for (size_t i = 0; i < ctor_queue4_.size() && res_.ok(); ++i) gen_ctor4(ctor_queue4_[i]);
        gen_sva();
        if (res_.ok()) res_.header_source = assemble4(cls);
        return std::move(res_);
    }

private:
    // Drivers of one net are resolved as if all had the usual strength.
    void refuse_strength4(const Item& it) {
        Node* const source = it.prim ? it.prim : it.continuous;
        if (!source) return;
        const auto usual = [&](const char* field) { const auto s = source->get_field_int(field); return s == 0 || s == 64; };
        if (!usual("VpiStrength0") || !usual("VpiStrength1")) unsupported(source, "four-state drive strength");
    }

    struct LV4 {
        Sig* sig = nullptr;
        Arr* arr = nullptr;
        std::string idx;       // Idx expression selecting an array element
        bool slice = false;
        std::string lo;        // Idx expression of the slice base
        uint32_t w = 1;
        bool concat = false;
        std::vector<LV4> parts;
        std::vector<LV::Inner> inner; // As in two-state models
        bool plain = false;           // The value is that of a real or a string
    };

    std::vector<std::string> edge_code4_;
    std::unordered_map<std::string, int> edge_ids4_;
    std::set<const Sig*> comb_sigs_;
    std::set<const Arr*> comb_arrs_;
    std::set<const Fn*> fn_started4_;
    std::vector<std::pair<const Fn*, std::string>> fn_code4_;
    std::string init_code4_;
    std::set<std::string> acting_fns_;                       // Subroutines that print, stop or draw random numbers
    std::vector<std::pair<std::string, std::string>> watch4_; // Type and value of what `always @(a)` waits for
    std::map<std::string, int> watch_ids4_;
    std::map<const Item*, size_t> item_ids4_;
    std::string kept4_;                                      // Members of on_change4

    // ---------------- helpers ----------------
    static std::string LT(uint32_t w) { return "vsim_rt::Lv<" + std::to_string(w == 0 ? 1 : w) + ">"; }
    static std::string BL(bool b) { return b ? "true" : "false"; }
    static std::string fit4(const std::string& c, uint32_t w, bool S, uint32_t W) {
        if (w == W) return c;
        return "(" + c + ").template ext<" + std::to_string(W) + ">(" + BL(S) + ")";
    }
    // Two-state storage never holds X or Z, whatever is stored in it.
    static bool two_state4(const Sig* s) {
        return s->is_2state || (s->node && packed_2state(ref1(s->node, "Typespec")));
    }
    static bool two_state4(const Arr* a) { return packed_2state(a->ets); }
    static bool two_state4(const Fn* f) { return f->ret && two_state4(f->ret); }
    template <class T> static std::string stored4(const T* target, const std::string& val) {
        return two_state4(target) ? "vsim_rt::lv_two_state(" + val + ")" : val;
    }
    // Real bits, strings and mixed records have their own storage. Integral
    // fields of a mixed record still use Lv so each retains its X/Z planes.
    static bool plain4(const Sig* s) { return s->vkind == 1 || s->vkind == 2 || s->mixed_record || (s->vkind == 3 && s->cls); }
    static bool plain4(const Arr* a) { return a->elem_is_real || a->elem_is_str || a->elem_mixed_rec; }
    std::string type4(const Arr* a) const { return a->elem_mixed_rec ? mixed_rec_defs_.at(a->elem_mixed_rec).cpp_name : a->elem_is_str ? "std::string" : a->elem_is_real ? "uint64_t" : LT(a->ew); }
    std::string type4(const Sig* s) const {
        if (s->vkind == 3 && s->cls) return "std::shared_ptr<" + s->cls->cpp + ">";
        return s->mixed_record ? mixed_rec_defs_.at(s->mixed_record).cpp_name : s->vkind == 1 ? "uint64_t" : s->vkind == 2 ? "std::string" : LT(s->w);
    }
    std::string result4(const Fn* f) const { return f->fixed_result ? array_type4(f->fixed_result) : f->ret_str ? "std::string" : f->ret && f->ret->vkind == 1 ? "uint64_t" : LT(f->rw); }
    std::string initv(const Arr* a) const { return type4(a) + (plain4(a) ? "{}" : two_state4(a) ? "::zero()" : "::allx()"); }
    std::string initv(const Sig* s) const { return plain4(s) ? type4(s) + "{}" : LT(s->w) + (two_state4(s) ? "::zero()" : (s->is_net || implicit_net_ports_.contains(s->id)) && !s->local && !s->top_port ? "::allz()" : "::allx()"); }

    // ---------------- reals and strings ----------------
    // What the two-state generator evaluates: reals, strings, and the packed results that come from them.
    bool plain_value4(Node* n) {
        if (is_real_expr(n)) return true;
        if (n->object_type() == OT::Constant) return false;
        if (is_str_expr(n)) return true;
        switch (n->object_type()) {
            case OT::BitSelect: {
                const Ref b = base_of(n);
                return b.sig && b.sig->vkind == 2;
            }
            case OT::MethodFuncCall:
                if (Node* const type = enum_receiver(n)) return packed_2state(type) || (n->name() != "next" && n->name() != "prev");
                return is_str_expr(ref1(n, "Prefix")) && !resolve_scope_fn(n);
            case OT::SysFuncCall: {
                const std::string f = n->name();
                const auto args = lst(n, "Tf_call_args");
                if (f == "$countdrivers" || f == "$simparam$str" || f == "$mti_random" || f == "$mti_dist_uniform") return true;
                if (f == "$random" || f == "$urandom") return args.empty() || f == "$urandom";
                return f == "$urandom_range" || f == "$rtoi" || f == "$realtobits" || f == "$shortrealtobits";
            }
            case OT::Operation: {
                const auto ops = lst(n, "Operands");
                switch (n->get_field_int("VpiOpType")) {
                    case V::VpiEqOp: case V::VpiNeqOp: case V::VpiCaseEqOp: case V::VpiCaseNeqOp: case V::VpiWildEqOp: case V::VpiWildNeqOp:
                    case V::VpiGtOp: case V::VpiGeOp:
                    case V::VpiLtOp: case V::VpiLeOp: case V::VpiNotOp: case V::VpiLogAndOp: case V::VpiLogOrOp: case V::VpiImplyOp:
                    case V::VpiIffOp: case V::VpiCastOp:
                        return std::ranges::any_of(ops, [&](Node* o) { return is_real_expr(o) || is_str_expr(o); });
                    case V::VpiInsideOp:
                        return !ops.empty() && (is_real_expr(ops[0]) || is_str_expr(ops[0]));
                    default: return false;
                }
            }
            default: return false;
        }
    }

    std::string known_words(const std::string& value, uint32_t w) {
        if (w <= 64) return "vsim_rt::lv_two_state(" + value + ").a[0]";
        any_wide_ = true;
        return "vsim_rt::lv_wide<" + ty(w) + ">(" + value + ")";
    }
    std::string known_bits(Node* n, uint32_t W, bool S) override {
        W = std::clamp<uint32_t>(W, 1, kMaxWidth);
        if (!n || plain_value4(n)) return gen_plain(n, W, S);
        if (n->object_type() == OT::Constant && !const_has_unknown(n)) return gen_plain(n, W, S);
        return known_words(gen4(n, W, S), W);
    }
    std::string known_value(const Sig* s) override { return known_words(read4(s), s->w); }
    std::string known_call(Node* n) override {
        Fn* const f = resolve_fn(n);
        const SW sw = self(n);
        if (!f || !(f->ret_str || (f->ret && f->ret->vkind == 1))) return known_words(gen_self4(n, sw), std::max<uint32_t>(sw.w, 1));
        const std::string call = made_call4(n, f);
        return f->ret_str && !str_ret_raw_ ? "vsim_rt::sv_str_to_u64(" + call + ")" : call;
    }

    // An index with unknown bits is outside every array.
    std::string known_index(Node* n) override { return "vsim_rt::lv_index(" + idx4(n) + ")"; }

    // A real becomes an integer by rounding (6.12.1).
    std::string rounded4(Node* n, uint32_t W) {
        if (W > 64) {
            any_wide_ = true;
            return "vsim_rt::lv_words<" + std::to_string(W) + ">(" + ty(W) + "::from_double(" + gen_real(n) + ").w)";
        }
        return LT(W) + "(vsim_rt::sv_real_to_u64(" + gen_real(n) + "))";
    }
    // Use the same per-axis bounds and unknown-index checks as an ordinary store.
    std::string record_slot4(Node* select, Arr* a) override {
        const auto lv = parse_lv4(select);
        return "[&]() -> int64_t { const auto _ix = " + lv.idx +
               "; if (_ix.x) return -1; const auto _slot = static_cast<uint64_t>(_ix.v) - " +
               lit(static_cast<uint64_t>(a->lo)) + "; return _slot < " + std::to_string(a->depth) +
               "ULL ? static_cast<int64_t>(_slot) : -1; }()";
    }

    std::string record_element4(Node* select, Arr* a) {
        note_read4(a->id);
        return record_element_ref(a->cpp, record_slot4(select, a), false);
    }

    std::string record_logic4(Node* rhs, uint32_t width, Node* type) override {
        const SW from = self(rhs);
        const auto w = std::max(width, from.w);
        const auto value = fit4(gen4(rhs, w, from.s), w, false, width);
        return packed_2state(type) ? "vsim_rt::lv_two_state(" + value + ")" : value;
    }

    // Build the entire RHS before assigning. A pattern can read the previous fields.
    std::string record_value4(Node* type, Node* rhs) {
        if (rhs && rhs->object_type() == OT::RefObj)
            if (Sig* s = resolve_ref(rhs).sig; s && same_mixed_record(s->mixed_record, type)) return read4(s);
        if (rhs && rhs->object_type() == OT::BitSelect)
            if (Arr* a = base_of(rhs).arr; a && same_mixed_record(a->elem_mixed_rec, type)) return record_element4(rhs, a);
        std::string body;
        emit_mixed_record_assign("_rec", type, rhs, cur_scope_, body, "");
        return "[&]() { " + mixed_rec_defs_.at(type).cpp_name + " _rec{}; " + body + "return _rec; }()";
    }

    // Generate each reachable constructor once, including implicit base calls.
    // Drain the queue after process generation so a nested new cannot recurse
    // through the code generator or inherit a caller's scope.
    std::vector<Cls*> ctor_queue4_;
    std::unordered_set<Cls*> queued4_;
    std::string ctor_code4_;

    std::string field_value4(Sig* f, Node* rhs) {
        return plain4(f) ? plain_store4(f, rhs) : record_logic4(rhs, f->w, ref1(f->node, "Typespec"));
    }

    std::string call_ctor4(Cls* type, Node* site, std::span<Node* const> args, const std::string& object) {
        Fn* fn = type->ctor;
        if (!type->arr_fields.empty() || type->is_interface || args.size() > (fn ? fn->params.size() : 0)) {
            unsupported(site, "four-state class layout or constructor arguments");
            return {};
        }
        if (!fn && !type->base && std::ranges::none_of(type->fields, [](Sig* f) {
            return !f->static_prop && (f->init || f->mixed_record);
        })) return {};
        if (queued4_.insert(type).second) ctor_queue4_.push_back(type);
        std::string prep, actuals;
        std::vector<std::string> temps;
        for (size_t i = 0; fn && i < fn->params.size(); ++i) {
            Sig* p = fn->params[i];
            Node* arg = i < args.size() ? args[i] : ref1(p->node, "Expr");
            if (p->parr || (i < fn->param_dirs.size() && fn->param_dirs[i] != 1) || !arg ||
                (i >= args.size() && !literal_value(arg))) {
                unsupported(site, "four-state constructor requires bound inputs or literal defaults");
                return {};
            }
            const auto name = tmp();
            const auto value = constructor_marker(arg)
                ? bound_default(fn, p, arg, temps, [&](Node* expr) { return field_value4(p, expr); })
                : field_value4(p, arg);
            prep += type4(p) + " " + name + " = " + value + "; ";
            temps.push_back(name);
            actuals += ", std::move(" + name + ")";
        }
        return prep + "_construct_" + type->cpp + "(" + object + actuals + "); ";
    }

    static std::string object_fields4(Cls* type) {
        std::string o;
        std::unordered_set<std::string> visible;
        for (Cls* c = type; c; c = c->base)
            for (Sig* f : c->fields)
                if (!f->static_prop && visible.insert(f->cpp).second)
                    o += "    [[maybe_unused]] auto& " + f->cpp + " = _object->" + f->cpp + ";\n";
        return o;
    }

    void gen_ctor4(Cls* type) {
        Fn* fn = type->ctor;
        auto* cls = std::exchange(cur_cls_, type);
        auto* saved = std::exchange(cur_fn_, fn);
        auto* scope = std::exchange(cur_scope_, fn ? fn->node : type->node);
        auto& o = ctor_code4_;
        o += "  void _construct_" + type->cpp + "(const std::shared_ptr<" + type->cpp + ">& _object";
        if (fn) for (Sig* p : fn->params) o += ", " + type4(p) + " " + p->cpp;
        o += ") {\n    [[maybe_unused]] auto* _g_top = this;\n";
        o += object_fields4(type);
        Node* call = first_super(fn);
        if (type->base) {
            auto args = lst(ref1(type->node, "Extends"), "Arguments");
            if (call && !args.empty()) unsupported(call, "both extends arguments and explicit super.new");
            if (call) args = lst(call, "Tf_call_args");
            o += "    " + call_ctor4(type->base, call ? call : type->node, args, "_object") + "\n";
        } else if (call) unsupported(call, "super.new without a concrete base");
        cur_scope_ = type->node;
        for (Sig* f : type->fields) {
            if (f->static_prop) continue;
            if (f->init) o += "    " + f->cpp + " = " + field_value4(f, f->init) + ";\n";
            else if (f->mixed_record) emit_mixed_record_defaults(f->cpp, f->mixed_record, cur_scope_, o, "    ");
        }
        if (fn) {
            cur_scope_ = fn->node;
            for (Sig* l : fn->locals) o += "    " + type4(l) + " " + l->cpp + " = " + initv(l) + ";\n";
            subroutine_body4(fn, o);
        }
        o += "  }\n";
        cur_scope_ = scope;
        cur_fn_ = saved;
        cur_cls_ = cls;
    }

    std::string handle4(Cls* type, Node* rhs) {
        if (rhs && rhs->object_type() == OT::FuncCall && rhs->name() == "new") {
            const auto alloc = "std::make_shared<" + type->cpp + ">()";
            const auto name = tmp();
            const auto call = call_ctor4(type, rhs, lst(rhs, "Tf_call_args"), name);
            if (call.empty()) return alloc;
            return "[&] { auto " + name + " = " + alloc + "; " + call + "return " + name + "; }()";
        }
        if (rhs && rhs->object_type() == OT::RefObj)
            if (Sig* s = resolve_ref(rhs).sig) read4(s);
        return gen_cls_expr(rhs, type);
    }

    // The value that a real, record, handle or string variable stores.
    std::string plain_store4(const Sig* s, Node* rhs) {
        if (s->vkind == 3 && s->cls) return handle4(s->cls, rhs);
        if (s->mixed_record) return record_value4(s->mixed_record, rhs);
        return s->vkind == 2 ? gen_str_expr(rhs) : real_store_expr(s->is_shortreal, gen_real(rhs));
    }

    std::string const_expr4(const ConstVal& cv, uint32_t W, bool S) {
        if (cv.fill) {
            const unsigned av = cv.a4.empty() ? 0u : static_cast<unsigned>(cv.a4[0] & 1u);
            const unsigned bv = cv.b4.empty() ? 0u : static_cast<unsigned>(cv.b4[0] & 1u);
            return LT(W) + "::fillbit(" + std::to_string(av) + ", " + std::to_string(bv) + ")";
        }
        std::vector<uint64_t> A = cv.a4, B = cv.b4;
        const size_t n = (W + 63u) / 64u;
        if (A.empty()) A.assign(1, 0);
        if (B.empty()) B.assign(1, 0);
        A.resize(std::max(A.size(), n), 0);
        B.resize(std::max(B.size(), n), 0);
        if (cv.w > 0 && cv.w < W) {
            const unsigned ta = static_cast<unsigned>((A[(cv.w - 1) / 64] >> ((cv.w - 1) % 64)) & 1u);
            const unsigned tb = static_cast<unsigned>((B[(cv.w - 1) / 64] >> ((cv.w - 1) % 64)) & 1u);
            unsigned fa = 0, fb = 0;
            if (tb) { fa = ta; fb = 1; }          // an unknown leftmost bit extends as unknown regardless of sign
            else if (S && ta) fa = 1;             // signed known value sign-extends
            if (fa || fb)
                for (uint32_t i = cv.w; i < W; ++i) {
                    if (fa) A[i / 64] |= uint64_t{1} << (i % 64);
                    if (fb) B[i / 64] |= uint64_t{1} << (i % 64);
                }
        } else if (cv.w == 0) {
            std::fill(A.begin(), A.end(), 0);
            std::fill(B.begin(), B.end(), 0);
        }
        A.resize(n);
        B.resize(n);
        limbs_mask(A, W);
        limbs_mask(B, W);
        std::string s = LT(W) + "::from({";
        for (size_t i = 0; i < n; ++i) s += (i ? ", " : "") + lit(A[i]);
        s += "}, {";
        for (size_t i = 0; i < n; ++i) s += (i ? ", " : "") + lit(B[i]);
        return s + "})";
    }

    std::string idx4(Node* n) {
        if (checked_index(n)) return flat_index(n, true, [&](Node* axis) { return idx4(axis); });
        SW s = index_type(n);
        // As in as_sel_i64(), an unsigned `i - 6` of 32 or 64 bits can be negative: v[i - 6 +: 8] may start below bit 0.
        return "vsim_rt::lv_idx(" + gen4(n, s.w, s.s) + ", " + BL(s.s || s.w != self(n).w || s.w == 32 || s.w == 64) + ")";
    }

    // ---------------- expressions ----------------
    std::string gen4(Node* n, uint32_t W, bool S) {
        if (!n) return LT(W == 0 ? 1 : W) + "::zero()";
        if (W == 0) W = 1;
        if (W > kMaxWidth) W = kMaxWidth;
        if (n->object_type() == OT::Constant) {
            ConstVal cv = parse_const(n);
            if (cv.ok && cv.fill) return const_expr4(cv, W, false);
        }
        if (plain_value4(n)) {
            if (!compat4()) return reject_value4(n, {W, S}, "real or string without the runtime library");
            if (is_real_expr(n)) return rounded4(n, W);
            const SW own = self(n);
            const uint32_t w = std::max<uint32_t>(own.w, 1);
            if (w > 64) {
                any_wide_ = true;
                return fit4("vsim_rt::lv_words<" + std::to_string(w) + ">((" + gen_plain(n, w, own.s) + ").w)", w, S && own.s, W);
            }
            return fit4(LT(w) + "(static_cast<uint64_t>(" + gen_plain(n, w, own.s) + "))", w, S && own.s, W);
        }
        if (n->object_type() == OT::Operation) {
            auto ops = lst(n, "Operands");
            int64_t t = n->get_field_int("VpiOpType");
            auto op = [&](size_t i) { return i < ops.size() ? ops[i] : nullptr; };
            auto bin = [&](const char* f) { return std::string("vsim_rt::") + f + "(" + gen4(op(0), W, S) + ", " + gen4(op(1), W, S) + ")"; };
            switch (t) {
                case V::VpiPlusOp: return gen4(op(0), W, S);
                case V::VpiMinusOp: return "vsim_rt::lv_neg(" + gen4(op(0), W, S) + ")";
                case V::VpiBitNegOp: return "vsim_rt::lv_not(" + gen4(op(0), W, S) + ")";
                case V::VpiAddOp: return bin("lv_add");
                case V::VpiSubOp: return bin("lv_sub");
                case V::VpiMultOp: return bin("lv_mul");
                case V::VpiBitAndOp: return bin("lv_and");
                case V::VpiBitOrOp: return bin("lv_or");
                case V::VpiBitXorOp: return bin("lv_xor");
                case V::VpiBitXNorOp: return bin("lv_xnor");
                case V::VpiDivOp: return bin(S ? "lv_sdiv" : "lv_udiv");
                case V::VpiModOp: return bin(S ? "lv_smod" : "lv_umod");
                case V::VpiLShiftOp:
                case V::VpiArithLShiftOp:
                case V::VpiRShiftOp:
                case V::VpiArithRShiftOp: {
                    SW sb = self(op(1));
                    const char* f = (t == V::VpiLShiftOp || t == V::VpiArithLShiftOp) ? "lv_shl" : (t == V::VpiRShiftOp || !S) ? "lv_shr" : "lv_sar";
                    return std::string("vsim_rt::") + f + "(" + gen4(op(0), W, S) + ", " + gen4(op(1), sb.w, sb.s) + ")";
                }
                case V::VpiPowerOp: {
                    SW sb = self(op(1));
                    return "vsim_rt::lv_pow(" + gen4(op(0), W, S) + ", " + BL(S) + ", " +
                           gen4(op(1), sb.w, sb.s) + ", " + BL(sb.s) + ")";
                }
                case V::VpiAssignmentOp:
                case V::VpiPostIncOp:
                case V::VpiPostDecOp: {
                    SW lw = self(op(0));
                    const uint32_t rw = lw.w == 0u ? 1u : lw.w;
                    const bool post = (t == V::VpiPostIncOp || t == V::VpiPostDecOp);
                    std::string body;
                    if (post) body += "const auto _old = " + gen4(op(0), rw, lw.s) + ";\n";
                    gen_assign4(op(0), op(1), true, false, body, 0, cur_scope_, cur_scope_);
                    const std::string res = post ? std::string("_old") : gen4(op(0), rw, lw.s);
                    body += "return " + fit4(res, rw, S && lw.s, W) + ";\n";
                    return "[&]() -> " + LT(W) + " {\n" + body + "}()";
                }
                case V::VpiConditionOp: {
                    SW sc = self(op(0));
                    return "vsim_rt::lv_cond_lazy(" + gen4(op(0), sc.w, sc.s)
                        + ", [&]() { return " + gen4(op(1), W, S)
                        + "; }, [&]() { return " + gen4(op(2), W, S) + "; })";
                }
                default: break;
            }
        }
        SW sw = self(n);
        if (sw.w == 0) sw.w = 1;
        return fit4(gen_self4(n, sw), sw.w, S && sw.s, W);
    }

    std::string map_idx4(const Ref& b, const std::string& ix) {
        int64_t lr = 0, rr = 0;
        if (!get_packed_range(b, lr, rr) || !(lr < rr || (lr >= rr && rr != 0))) return ix;
        if (lr < rr) return "vsim_rt::lv_idx_sub_from(" + std::to_string(rr) + "LL, " + ix + ")";
        return "vsim_rt::lv_idx_add(" + ix + ", " + std::to_string(-rr) + "LL)";
    }

    std::string map_ips_lo4(const Ref& b, const std::string& bx, uint32_t w, bool neg) {
        const int64_t wm1 = w > 0 ? static_cast<int64_t>(w - 1) : 0LL;
        int64_t lr = 0, rr = 0;
        if (get_packed_range(b, lr, rr) && lr < rr) {
            std::string hi = (!neg && wm1 != 0) ? ("vsim_rt::lv_idx_add(" + bx + ", " + std::to_string(wm1) + "LL)") : bx;
            return "vsim_rt::lv_idx_sub_from(" + std::to_string(rr) + "LL, " + hi + ")";
        }
        if (get_packed_range(b, lr, rr) && lr >= rr && rr != 0) {
            const int64_t off = neg ? (-wm1 - rr) : -rr;
            return off == 0 ? bx : ("vsim_rt::lv_idx_add(" + bx + ", " + std::to_string(off) + "LL)");
        }
        return (neg && wm1 != 0) ? ("vsim_rt::lv_idx_add(" + bx + ", " + std::to_string(-wm1) + "LL)") : bx;
    }

    // Collects what a process or a subroutine reads.
    void note_read4(int id) {
        if (cur_rw_) cur_rw_->reads.insert(id);
    }
    std::string read4(const Sig* s) {
        if (s->local) reads_local4_ = true;
        else note_read4(s->id);
        return s->cpp + (s->is_scalar_ref ? ".load()" : "");
    }

    static std::string ref_type4(const Sig* p) {
        return "vsim_rt::LvRef<" + std::to_string(p->w) + ">";
    }

    std::string slice_read4(const std::string& base, uint32_t w, const std::string& idx) {
        return "(" + base + ").template slice_idx<" + std::to_string(w) + ">(" + idx + ")";
    }

    std::string base_value4(const Ref& b, Node* sel, SW& bw) {
        if (b.sig) { bw = {b.sig->w, b.sig->sgn}; return read4(b.sig); }
        if (b.expr) { bw = self(b.expr); return gen4(b.expr, bw.w, bw.s); }
        if (b.param) {
            ConstVal cv = parse_const(b.param);
            if (cv.ok) { bw = {std::max<uint32_t>(cv.w, 1), cv.sgn}; return const_expr4(cv, bw.w, false); }
        }
        err("unresolved select base '" + sel->name() + "'");
        bw = {1, false};
        return LT(1) + "::allx()";
    }

    // An unknown SV value is valid data. A missing lowering is a compiler
    // error, since substituting X can bypass a failure branch. Keep a
    // well-typed expression only to continue collecting diagnostics.
    std::string reject_value4(Node* n, SW sw, const std::string& reason) {
        unsupported(n,"four-state "+reason);
        return LT(sw.w)+"::allx()";
    }

    std::string gen_self4(Node* n, SW sw) {
        if (!mixed_rec_order_.empty()) {
            if (auto m = resolve_mixed_rec_access(n); m.stored_record()) {
                if (m.root_sig) read4(m.root_sig);
                if (m.nested_rec || m.cls) return reject_value4(n, sw, "mixed record or handle as a number");
                if (m.is_packed_slice) return slice_read4(m.expr, m.slice_w, "vsim_rt::lv_idx_const(" + std::to_string(m.slice_lo) + ")");
                return m.expr;
            }
        }
        switch (n->object_type()) {
            case OT::Constant: {
                ConstVal cv = parse_const(n);
                if (!cv.ok) return reject_value4(n,sw,"unparsed constant");
                return const_expr4(cv, sw.w, false);
            }
            case OT::RefObj: {
                Ref r = resolve_ref(n);
                if (r.sig && (r.sig->mixed_record || r.sig->vkind == 3)) return reject_value4(n, sw, "mixed record or handle as a number");
                if (r.sig) return read4(r.sig);
                if (r.param) {
                    ConstVal cv = parse_const(r.param);
                    if (cv.ok) return const_expr4(cv, sw.w, false);
                }
                return reject_value4(n,sw,"unresolved reference "+n->name());
            }
            case OT::HierPath: {
                if (!classes_.empty()) {
                    if (auto ca = resolve_cls_hier(n); ca.ok && ca.field_sig && !ca.is_slice && !plain4(ca.field_sig))
                        return ca.expr;
                }
                Slice s = resolve_hier(n);
                if (!s.ok) return reject_value4(n,sw,"unresolved hierarchy "+n->name());
                if (!s.sig) { // A parameter of another scope, or a field of one
                    const ConstVal cv = s.param ? parse_const(s.param) : ConstVal{};
                    if (!cv.ok || is_real_expr(n)) return reject_value4(n, sw, "parameter " + n->name());
                    const uint32_t whole = std::max(cv.w, s.lo + s.w);
                    return slice_read4(const_expr4(cv, whole, cv.sgn), s.w, "vsim_rt::lv_idx_const(" + std::to_string(s.lo) + ")");
                }
                return slice_read4(read4(s.sig), s.w, "vsim_rt::lv_idx_const(" + std::to_string(s.lo) + ")");
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                Node* idx = ref1(n, "VpiIndex");
                if (b.arr) {
                    note_read4(b.arr->id);
                    const char* read = two_state4(b.arr) ? "vsim_rt::lv_ard<true>(" : "vsim_rt::lv_ard(";
                    if (!b.arr->fixed_axes.empty() && idx && idx->object_type() == OT::Operation &&
                        idx->get_field_string("VpiDecompile") == "vfe.md_index") {
                        auto iops = lst(idx, "Operands");
                        if (iops.size() == b.arr->fixed_axes.size()) {
                            std::string code = "([&]() -> vsim_rt::Idx { uint64_t _off = 0; bool _valid = true, _unk = false; ";
                            for (size_t ai = 0; ai < iops.size(); ++ai) {
                                const auto [low, count] = b.arr->fixed_axes[ai];
                                code += "{ const vsim_rt::Idx _ix = " + idx4(iops[ai]) + "; _unk |= _ix.x; "
                                        "const uint64_t _axis = static_cast<uint64_t>(_ix.v) - " + lit(static_cast<uint64_t>(low)) + "; "
                                        "_valid &= (!_ix.x && _axis < " + lit(count) + "); _off = _off * " + lit(count) + " + _axis; } ";
                            }
                            code += "return _unk ? vsim_rt::Idx{0, true} : (_valid ? vsim_rt::Idx{static_cast<int64_t>(_off), false} : vsim_rt::Idx{-1, false}); }())";
                            return read + b.arr->cpp + ", " + code + ", 0)";
                        }
                    }
                    return read + b.arr->cpp + ", " + idx4(idx) + ", " + std::to_string(b.arr->lo) + ")";
                }
                SW bw;
                std::string base = base_value4(b, n, bw);
                return "vsim_rt::lv_bitsel(" + base + ", " + map_idx4(b, idx4(idx)) + ")";
            }
            case OT::PartSelect: {
                Ref b = base_of(n);
                ConstVal l = parse_const(ref1(n, "Left_range"));
                ConstVal r = parse_const(ref1(n, "Right_range"));
                int64_t lo = map_part_lo(b, const_s64(l), const_s64(r));
                SW bw;
                std::string base = base_value4(b, n, bw);
                return slice_read4(base, sw.w, "vsim_rt::lv_idx_const(" + std::to_string(lo) + ")");
            }
            case OT::IndexedPartSelect: {
                Ref b = base_of(n);
                SW bw;
                std::string base = base_value4(b, n, bw);
                int64_t type = n->get_field_int("VpiIndexedPartSelectType");
                std::string bx = idx4(ref1(n, "Base_expr"));
                std::string lo = map_ips_lo4(b, bx, sw.w, type == V::VpiNegIndexed);
                return slice_read4(base, sw.w, lo);
            }
            case OT::FuncCall: {
                Fn* f = resolve_fn(n);
                if (!f) return reject_value4(n,sw,"unresolved function "+n->name());
                return made_call4(n, f);
            }
            case OT::SysFuncCall: {
                auto args = lst(n, "Tf_call_args");
                if ((n->name() == "$countones" && args.size() == 1) ||
                    (n->name() == "$countbits" && args.size() >= 2)) {
                    // Both functions return a known integer even when the
                    // data contains X/Z. Preserve each control's low bit.
                    const SW a = self(args[0]);
                    std::string controls = args.size() == 1 ? "vsim_rt::lv_true()" : "";
                    for (size_t i = 1; i < args.size(); ++i) {
                        if (i > 1) controls += ", ";
                        const SW c = self(args[i]);
                        controls += fit4(gen4(args[i], c.w, c.s), c.w, false, 1);
                    }
                    return "vsim_rt::lv_countbits(" + gen4(args[0], a.w, a.s) + ", {" + controls + "})";
                }
                // Both follow from $countbits (20.9), so an x or z bit is no one.
                if ((n->name() == "$onehot" || n->name() == "$onehot0") && args.size() == 1) {
                    const SW a = self(args[0]);
                    return "vsim_rt::lv_bit1(vsim_rt::lv_countbits(" + gen4(args[0], a.w, a.s) + ", {vsim_rt::lv_true()}).low64() " +
                           (n->name() == "$onehot" ? "== 1" : "<= 1") + ", 0)";
                }
                if (n->name() == "$clog2" && args.size() == 1) {
                    const SW a = self(args[0]);
                    return "vsim_rt::lv_clog2(" + gen4(args[0], a.w, a.s) + ")";
                }
                if ((n->name() == "$signed" || n->name() == "$unsigned") && args.size() == 1) {
                    const SW a = self(args[0]);
                    return gen4(args[0], a.w, a.s);
                }
                if ((n->name() == "$simtime" || n->name() == "$time" || n->name() == "$stime") && args.empty())
                    return LT(sw.w) + "::from({" + time_value(n->name()) + "}, {0ULL})";
                // The size comes from the type; the argument isn't evaluated.
                if (n->name() == "$is_signed" && args.size() == 1 && args[0])
                    return LT(1) + (self(args[0]).s || is_real_expr(args[0]) ? "::from({1ULL}, {0ULL})" : "::from({0ULL}, {0ULL})");
                if ((n->name() == "$sizeof" || n->name() == "$bits") && args.size() == 1 && args[0] && !resolve_arr_expr(args[0]) &&
                    unsized_bits(args[0]).empty())
                    return LT(sw.w) + "::from({" + std::to_string(self(args[0]).w) + "ULL}, {0ULL})";
                if (const std::string past = history_call4(n, args); !past.empty()) return past;
                if (n->name() == "$sampled" && args.size() == 1 && !is_str_expr(args[0]) && !is_real_expr(args[0]) && !resolve_arr_expr(args[0])) {
                    const SW a = self(args[0]);
                    const std::string value = gen4(args[0], a.w, a.s);
                    // Both are read after the updates of the clock tick, but $sampled is the value before them.
                    return (sva_in_disable_ && !opts_.early_disable) || sva_in_action_ ? kept_sample4(LT(a.w), value) : value;
                }
                if (n->name() == "$isunknown" && args.size() == 1) {
                    const SW a = self(args[0]);
                    return "vsim_rt::lv_bit1((" + gen4(args[0], a.w, a.s) + ").has_unknown(), 0)";
                }
                if (compat4() && (n->name() == "$test$plusargs" || n->name() == "$value$plusargs")) {
                    std::string pe = gen_plusarg4(n, n->name(), args);
                    if (!pe.empty()) return pe;
                    return LT(sw.w) + "::allx()";
                }
                if (const std::string call = io_call4(n, n->name()); !call.empty()) return LT(sw.w) + "(" + call + ")";
                unsupported(n, "four-state system function " + n->name());
                return LT(sw.w) + "::allx()";
            }
            case OT::Operation:
                return gen_op_self4(n, sw);
            case OT::MethodFuncCall:
                if (Fn* const f = resolve_scope_fn(n)) return made_call4(n, f);
                if (Node* const type = enum_receiver(n)) return enum_step4(n, type);
                if (Cls* c = infer_cls(ref1(n, "Prefix")))
                    if (Fn* f = c->find_method(n->name())) return made_call4(n, f);
                return reject_value4(n,sw,is_scope_draw(n)
                    ? "std::randomize" : "method "+n->name());
            default:
                return reject_value4(n,sw,"expression "+std::string(n->class_name()));
        }
    }

    // next and prev of an enumeration whose values can be unknown. What isn't a member gives its default, x (6.19.5).
    std::string enum_step4(Node* n, Node* type) {
        const auto args = lst(n, "Tf_call_args");
        const auto members = lst(type, "Enum_consts");
        const auto width = static_cast<uint32_t>(ts_width(type));
        const std::string T = LT(width), count = std::to_string(members.size()) + "ULL";
        std::string values;
        for (Node* member : members) values += (values.empty() ? "" : ", ") + const_expr4(parse_const(member), width, false);
        return "[&]() -> " + T + " { const " + T + " _cur = " + gen4(ref1(n, "Prefix"), width, false) + "; const uint64_t _step = " +
               (args.empty() ? "1ULL" : "static_cast<uint32_t>(" + as_i64(args[0]) + ")") + " % " + count + "; const " + T + " _ev[] = {" + values + "}; for (uint64_t _i = 0; _i < " + count +
               "; ++_i) if (_ev[_i].same(_cur)) return _ev[(_i + " + (n->name() == "next" ? "_step" : count + " - _step") + ") % " + count + "]; return " + T + "::allx(); }()";
    }

    std::string gen_op_self4(Node* n, SW sw) {
        auto ops = lst(n, "Operands");
        int64_t t = n->get_field_int("VpiOpType");
        auto op = [&](size_t i) { return i < ops.size() ? ops[i] : nullptr; };
        switch (t) {
            case V::VpiNotOp: {
                SW a = self(op(0));
                return "vsim_rt::lv_lnot(" + gen4(op(0), a.w, a.s) + ")";
            }
            case V::VpiUnaryAndOp: case V::VpiUnaryNandOp: case V::VpiUnaryOrOp:
            case V::VpiUnaryNorOp: case V::VpiUnaryXorOp: case V::VpiUnaryXNorOp: {
                SW a = self(op(0));
                const char* f = t == V::VpiUnaryAndOp ? "lv_red_and" : t == V::VpiUnaryNandOp ? "lv_red_nand" : t == V::VpiUnaryOrOp ? "lv_red_or"
                              : t == V::VpiUnaryNorOp ? "lv_red_nor" : t == V::VpiUnaryXorOp ? "lv_red_xor" : "lv_red_xnor";
                return std::string("vsim_rt::") + f + "(" + gen4(op(0), a.w, a.s) + ")";
            }
            case V::VpiEqOp: case V::VpiNeqOp: case V::VpiCaseEqOp: case V::VpiCaseNeqOp: case V::VpiWildEqOp: case V::VpiWildNeqOp:
            case V::VpiGtOp: case V::VpiGeOp: case V::VpiLtOp: case V::VpiLeOp: {
                if (auto comparison = positional_comparison(n, op(0), op(1), true,
                        t == V::VpiEqOp || t == V::VpiNeqOp || t == V::VpiCaseEqOp || t == V::VpiCaseNeqOp,
                        t == V::VpiNeqOp || t == V::VpiCaseNeqOp,
                        t == V::VpiCaseEqOp || t == V::VpiCaseNeqOp); !comparison.empty())
                    return comparison;
                SW a = self(op(0)), b = self(op(1));
                const uint32_t Wc = std::max(a.w, b.w);
                const bool Sc = a.s && b.s;
                std::string x = gen4(op(0), Wc, Sc), y = gen4(op(1), Wc, Sc);
                switch (t) {
                    case V::VpiEqOp: return "vsim_rt::lv_eq(" + x + ", " + y + ")";
                    case V::VpiNeqOp: return "vsim_rt::lv_ne(" + x + ", " + y + ")";
                    case V::VpiCaseEqOp: return "vsim_rt::lv_ceq(" + x + ", " + y + ")";
                    case V::VpiCaseNeqOp: return "vsim_rt::lv_cne(" + x + ", " + y + ")";
                    case V::VpiWildEqOp: return "vsim_rt::lv_weq(" + x + ", " + y + ")";
                    case V::VpiWildNeqOp: return "vsim_rt::lv_wne(" + x + ", " + y + ")";
                    case V::VpiLtOp: return "vsim_rt::lv_rel(" + x + ", " + y + ", " + BL(Sc) + ", 0)";
                    case V::VpiLeOp: return "vsim_rt::lv_rel(" + x + ", " + y + ", " + BL(Sc) + ", 1)";
                    case V::VpiGtOp: return "vsim_rt::lv_rel(" + x + ", " + y + ", " + BL(Sc) + ", 2)";
                    default: return "vsim_rt::lv_rel(" + x + ", " + y + ", " + BL(Sc) + ", 3)";
                }
            }
            case V::VpiLogAndOp: case V::VpiLogOrOp: {
                SW a = self(op(0)), b = self(op(1));
                return std::string("vsim_rt::lv_logic_lazy<") + (t == V::VpiLogAndOp ? "true" : "false")
                    + ">(" + gen4(op(0), a.w, a.s) + ", [&]() { return " + gen4(op(1), b.w, b.s) + "; })";
            }
            case V::VpiImplyOp: {
                SW a = self(op(0)), b = self(op(1));
                return "vsim_rt::lv_imply_lazy(" + gen4(op(0), a.w, a.s) +
                       ", [&]() { return " + gen4(op(1), b.w, b.s) + "; })";
            }
            case V::VpiIffOp: {
                SW a = self(op(0)), b = self(op(1));
                return "vsim_rt::lv_iff(" + gen4(op(0), a.w, a.s) + ", " + gen4(op(1), b.w, b.s) + ")";
            }
            case V::VpiStreamLROp:
            case V::VpiConcatOp: {
                std::vector<std::pair<std::string, uint32_t>> parts;
                uint64_t total = 0;
                for (Node* o : ops) {
                    uint32_t w = self_concat_w(o);
                    if (w == 0) continue;
                    parts.emplace_back(gen4(o, w, self(o).s), w);
                    total += w;
                }
                if (total == 0) return LT(1) + "::zero()";
                std::string code = LT(static_cast<uint32_t>(total)) + "::zero()";
                uint32_t shift = 0;
                for (size_t i = parts.size(); i-- > 0;) {
                    code += ".put(" + std::to_string(shift) + ", " + parts[i].first + ")";
                    shift += parts[i].second;
                }
                return code;
            }
            case V::VpiMultiConcatOp: {
                ConstVal c = parse_const(op(0));
                uint32_t bw = self_concat_w(op(1));
                if (!c.ok || bw == 0) return reject_value4(n,sw,"invalid replication");
                const uint64_t total = c.v() * bw;
                return "vsim_rt::lv_rep<" + std::to_string(total == 0 ? 1 : total) + ">(" + gen4(op(1), bw, self(op(1)).s) + ", " + std::to_string(c.v()) + "ULL)";
            }
            case V::VpiStreamRLOp: {
                std::vector<std::pair<std::string, uint32_t>> parts;
                uint64_t total = 0;
                for (Node* o : ops) {
                    uint32_t w = self_concat_w(o);
                    if (w == 0) continue;
                    parts.emplace_back(gen4(o, w, self(o).s), w);
                    total += w;
                }
                if (total == 0) return LT(1) + "::zero()";
                if (total > kMaxWidth) return reject_value4(n, sw, "streaming concatenation exceeds kMaxWidth");
                std::string code = LT(static_cast<uint32_t>(total)) + "::zero()";
                uint32_t shift = 0;
                for (size_t i = parts.size(); i-- > 0;) {
                    code += ".put(" + std::to_string(shift) + ", " + parts[i].first + ")";
                    shift += parts[i].second;
                }
                const int64_t sw_raw = n->get_field_int("VpiSize");
                const uint32_t sliceW = sw_raw > 0 ? static_cast<uint32_t>(sw_raw) : 1u;
                return "vsim_rt::lv_stream_rl(" + code + ", " + std::to_string(sliceW) + "u)";
            }
            case V::VpiPowerOp: {
                SW a = self(op(0)), b = self(op(1));
                return "vsim_rt::lv_pow(" + gen4(op(0), a.w, a.s) + ", " + BL(a.s) + ", " +
                       gen4(op(1), b.w, b.s) + ", " + BL(b.s) + ")";
            }
            case V::VpiInsideOp: {
                if (ops.empty()) return "vsim_rt::lv_false()";
                SW sa = self(op(0));
                const uint32_t Wsub = sa.w == 0 ? 1u : sa.w;
                std::string code = "[&]() -> vsim_rt::Lv<1> {\n";
                const std::vector<SW> subjects = inside_subjects(ops, sa);
                for (size_t k = 0; k < subjects.size(); ++k)
                    code += "  const auto " + subject_name(k) + " = " + gen4(op(0), subjects[k].w, subjects[k].s) + ";\n";
                const auto subject = [&](uint32_t w, bool s) {
                    const size_t k = find_subject(subjects, w, s);
                    return fit4(subject_name(k), subjects[k].w, s, w);
                };
                code += "  vsim_rt::Lv<1> _acc = vsim_rt::lv_false();\n";
                for (size_t i = 1; i < ops.size(); ++i) {
                    Node* it = ops[i];
                    if (!it) continue;
                    if (it->object_type() == OT::Range) {
                        Node* lo = ref1(it, "Left_expr");
                        Node* hi = ref1(it, "Right_expr");
                        if (!lo && !hi) {
                            code += "  _acc = vsim_rt::lv_true();\n";
                        } else if (lo && !hi) {
                            SW slo = self(lo);
                            const uint32_t Wlo = std::max(Wsub, slo.w);
                            const bool Slo = sa.s && slo.s;
                            code += "  _acc = vsim_rt::lv_lor(_acc, vsim_rt::lv_rel(" + subject(Wlo, Slo) +
                                    ", " + gen4(lo, Wlo, Slo) + ", " + BL(Slo) + ", 3));\n";
                        } else if (!lo && hi) {
                            SW shi = self(hi);
                            const uint32_t Whi = std::max(Wsub, shi.w);
                            const bool Shi = sa.s && shi.s;
                            code += "  _acc = vsim_rt::lv_lor(_acc, vsim_rt::lv_rel(" + subject(Whi, Shi) +
                                    ", " + gen4(hi, Whi, Shi) + ", " + BL(Shi) + ", 1));\n";
                        } else {
                            SW slo = self(lo), shi = self(hi);
                            const uint32_t Wlo = std::max(Wsub, slo.w);
                            const uint32_t Whi = std::max(Wsub, shi.w);
                            const bool Slo = sa.s && slo.s;
                            const bool Shi = sa.s && shi.s;
                            // The front end writes most ranges as these two comparisons too.
                            code += "  _acc = vsim_rt::lv_lor(_acc, vsim_rt::lv_land(vsim_rt::lv_rel(" + subject(Wlo, Slo) + ", " +
                                    gen4(lo, Wlo, Slo) + ", " + BL(Slo) + ", 3), vsim_rt::lv_rel(" + subject(Whi, Shi) + ", " +
                                    gen4(hi, Whi, Shi) + ", " + BL(Shi) + ", 1)));\n";
                        }
                    } else {
                        if (resolve_arr_expr(it) || is_str_expr(it))
                            return reject_value4(n, sw, "unsupported inside item in 4-state");
                        SW si = self(it);
                        const uint32_t Wc = std::max(Wsub, si.w);
                        const bool Sc = sa.s && si.s;
                        code += "  _acc = vsim_rt::lv_lor(_acc, vsim_rt::lv_weq(" + subject(Wc, Sc) +
                                ", " + gen4(it, Wc, Sc) + "));\n";
                    }
                }
                code += "  return _acc;\n}()";
                return code;
            }
            case V::VpiCastOp: {
                SW a = self(op(0));
                int64_t sz = n->get_field_int("VpiSize");
                // As in two-state models, the operand has the width that an assignment to the cast's size gives it.
                const uint32_t to = sz > 0 ? static_cast<uint32_t>(sz) : a.w;
                const uint32_t cw = std::max<uint32_t>(a.w, to);
                std::string code = fit4(gen4(op(0), cw, a.s), cw, a.s, to);
                // A cast to a two-state type turns x and z into 0 (6.3.1).
                return packed_2state(ref1(n, "Typespec")) ? "vsim_rt::lv_two_state(" + code + ")" : code;
            }
            default:
                return reject_value4(n,sw,"operator "+std::to_string(t));
        }
    }

    bool const_has_unknown(Node* e) {
        const ConstVal value = parse_const(e);
        return !value.ok || value.fill || std::ranges::any_of(value.b4, [](uint64_t word) { return word != 0; });
    }

    // ---------------- lvalues ----------------
    LV4 lv_of_base4(const Ref& b, Node* sel) {
        LV4 lv;
        if (b.sig) { lv.sig = b.sig; lv.w = b.sig->w; return lv; }
        if (b.expr) return parse_lv4(b.expr);
        err("unresolved select base '" + sel->name() + "' in assignment target");
        return lv;
    }
    static LV4 compose_inside4(LV4 sub, const std::string& lo, uint32_t w, std::optional<std::pair<int64_t, int64_t>> range) {
        const bool known = range && range->first >= 0 && range->second + w <= sub.w;
        if (sub.slice && (!known || !sub.inner.empty())) sub.inner.push_back({sub.lo, lo, sub.w, w, false});
        return compose4(std::move(sub), lo, w);
    }
    // The call that stores a value into the selected bits.
    static std::string put4(const LV4& lv, const std::string& v) {
        if (lv.inner.empty()) return ".put_idx(" + lv.lo + ", " + v + ")";
        std::string at = lv.inner.back().at;
        for (size_t i = lv.inner.size() - 1; i-- > 0;)
            at = "vsim_rt::lv_idx_in_row(" + lv.inner[i].at + ", " + std::to_string(static_cast<int64_t>(lv.inner[i].width) - lv.inner[i].w) + ", " + at + ")";
        return ".put_inside(" + lv.inner.back().from + ", " + at + ", " + std::to_string(lv.inner.back().width) + ", " + v + ")";
    }
    static LV4 compose4(LV4 sub, const std::string& lo, uint32_t w) {
        sub.lo = sub.slice ? "vsim_rt::lv_idx_plus(" + sub.lo + ", " + lo + ")" : lo;
        sub.slice = true;
        sub.w = w;
        return sub;
    }
    LV4 parse_lv4(Node* n) {
        LV4 lv;
        if (!n) { err("missing assignment target"); return lv; }
        switch (n->object_type()) {
            case OT::Operation: {
                if (n->get_field_int("VpiOpType") != V::VpiConcatOp) break;
                lv.concat = true;
                uint32_t tot = 0;
                for (Node* o : lst(n, "Operands")) {
                    LV4 p = parse_lv4(o);
                    tot += p.w;
                    lv.parts.push_back(std::move(p));
                }
                lv.w = std::min<uint32_t>(tot, kMaxWidth);
                return lv;
            }
            case OT::RefObj: {
                Ref r = resolve_ref(n);
                if (r.sig) { lv.sig = r.sig; lv.w = r.sig->w; return lv; }
                err("unresolved assignment target '" + n->name() + "'");
                return lv;
            }
            case OT::HierPath: {
                if (const auto path = quietly([&] { return resolve_path(n); });
                    path.kind == RK::ArrElemSlice && !path.arr->akind) {
                    lv = parse_lv4(path.sel);
                    if (lv.arr != path.arr) return {};
                    lv.slice = true;
                    lv.lo = "vsim_rt::lv_idx_const(" + std::to_string(path.sl.lo) + ")";
                    lv.w = path.sl.w;
                    return lv;
                }
                Slice s = resolve_hier(n);
                if (!s.ok) return lv;
                if (!s.sig) { err("unresolved assignment target '" + n->name() + "'"); return lv; }
                if (plain4(s.sig)) { lv.sig = s.sig; lv.w = s.sig->w; return lv; }
                lv.sig = s.sig; lv.slice = true; lv.lo = "vsim_rt::lv_idx_const(" + std::to_string(s.lo) + ")"; lv.w = s.w;
                return lv;
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                Node* idx = ref1(n, "VpiIndex");
                if (b.arr) {
                    lv.arr = b.arr;
                    if (!b.arr->fixed_axes.empty() && idx && idx->object_type() == OT::Operation &&
                        idx->get_field_string("VpiDecompile") == "vfe.md_index") {
                        auto iops = lst(idx, "Operands");
                        if (iops.size() == b.arr->fixed_axes.size()) {
                            std::string code = "([&]() -> vsim_rt::Idx { uint64_t _off = 0; bool _valid = true, _unk = false; ";
                            for (size_t ai = 0; ai < iops.size(); ++ai) {
                                const auto [low, count] = b.arr->fixed_axes[ai];
                                code += "{ const vsim_rt::Idx _ix = " + idx4(iops[ai]) + "; _unk |= _ix.x; "
                                        "const uint64_t _axis = static_cast<uint64_t>(_ix.v) - " + lit(static_cast<uint64_t>(low)) + "; "
                                        "_valid &= (!_ix.x && _axis < " + lit(count) + "); _off = _off * " + lit(count) + " + _axis; } ";
                            }
                            code += "return _unk ? vsim_rt::Idx{0, true} : (_valid ? vsim_rt::Idx{static_cast<int64_t>(_off), false} : vsim_rt::Idx{-1, false}); }())";
                            lv.idx = code;
                        } else {
                            lv.idx = idx4(idx);
                        }
                    } else {
                        lv.idx = idx4(idx);
                    }
                    lv.w = b.arr->ew;
                    return lv;
                }
                return compose_inside4(lv_of_base4(b, n), map_idx4(b, idx4(idx)), 1, select_range(b, idx, 1));
            }
            case OT::PartSelect: {
                Ref b = base_of(n);
                ConstVal l = parse_const(ref1(n, "Left_range"));
                ConstVal r = parse_const(ref1(n, "Right_range"));
                const int64_t lv_b = const_s64(l), rv_b = const_s64(r);
                int64_t lo = map_part_lo(b, lv_b, rv_b);
                int64_t wd = std::llabs(lv_b - rv_b) + 1;
                return compose_inside4(lv_of_base4(b, n), "vsim_rt::lv_idx_const(" + std::to_string(lo) + ")", static_cast<uint32_t>(wd), std::pair(lo, lo));
            }
            case OT::IndexedPartSelect: {
                Ref b = base_of(n);
                ConstVal w = parse_const(ref1(n, "Width_expr"));
                std::string bx = idx4(ref1(n, "Base_expr"));
                std::string lo = map_ips_lo4(b, bx, static_cast<uint32_t>(w.v()),
                                             n->get_field_int("VpiIndexedPartSelectType") == V::VpiNegIndexed);
                const auto bits = static_cast<uint32_t>(w.v());
                const bool down = n->get_field_int("VpiIndexedPartSelectType") == V::VpiNegIndexed;
                return compose_inside4(lv_of_base4(b, n), lo, bits, select_range(b, ref1(n, "Base_expr"), down ? -static_cast<int64_t>(bits) : bits));
            }
            default: {
                Ref r = resolve_actual(n, std::string(), n);
                if (r.sig) { lv.sig = r.sig; lv.w = r.sig->w; return lv; }
            }
        }
        err(std::string("unsupported assignment target ") + std::string(n->class_name()));
        return lv;
    }

    // A variable that some statements store to at once and others schedule. Only the scheduled bits are stored later.
    bool mixed4(const Sig* s) const { return s->nba && !s->local && (s->forced || stored_at_once4_.contains(s->id)); }
    static std::string scheduled4(const Sig* s) { return "_nm" + std::to_string(s->id); }

    void store_whole4(Sig* s, const std::string& value, bool nba, bool comb, std::string& o, int in) {
        const bool shadow = nba && !s->local;
        if (comb && !s->local) comb_sigs_.insert(s);
        if (cur_rw_ && !s->local) cur_rw_->writes.insert(s->id);
        if (shadow) s->nba = true;
        if (s->forced) unsupported(s->node, "four-state force of a string or real");
        o += ind_s(in) + (shadow ? s->shadow : s->cpp) + " = " + value + ";";
        if (!nba && !s->local) stored_at_once4_.insert(s->id);
        if (shadow && mixed4(s)) o += " " + scheduled4(s) + " = " + (plain4(s) ? "true" : LT(s->w) + "::ones()") + ";";
        if (!nba && !comb && !s->local) o += follow4(s->id);
        o += "\n";
    }

    // Stores `val` (type Lv<lv.w>) into the target.
    void emit_store4(const LV4& lv, const std::string& val, bool nba, bool comb, std::string& o, int in) {
        const std::string I = ind_s(in);
        if (lv.concat) {
            const std::string cv = tmp();
            o += I + "{ const auto " + cv + " = " + val + ";\n";
            uint32_t off = 0;
            for (size_t i = lv.parts.size(); i-- > 0;) {
                const LV4& p = lv.parts[i];
                emit_store4(p, "(" + cv + ").template slice<" + std::to_string(p.w) + ">(" + std::to_string(off) + ")", nba, comb, o, in + 1);
                off += p.w;
            }
            o += I + "}\n";
            return;
        }
        if (lv.sig) {
            Sig* s = lv.sig;
            if (plain4(s)) {
                unsupported(s->node, "four-state assignment to a part of a string or from packed bits");
                return;
            }
            if (comb && !s->local) comb_sigs_.insert(s);
            if (cur_rw_ && !s->local) cur_rw_->writes.insert(s->id);
            if (nba && !s->local) s->nba = true;
            const bool shadow = nba && !s->local;
            const bool held = s->forced && !s->local && !shadow; // The value without the force changes, and shows where no bit is forced
            const bool flat = held && comb && host_only_nets_.contains(s);
            const std::string own = held ? unforced4(s) : s->cpp;
            const std::string tgt = flat ? "(_g_flat_masked ? " + own + " : " + s->cpp + ")" : shadow ? s->shadow : own;
            const std::string v = stored4(s, val);
            std::string body = lv.slice ? tgt + " = " + tgt + put4(lv, v) + ";" : tgt + " = " + v + ";";
            if (s->is_scalar_ref)
                body = tgt + ".store(" + (lv.slice ? tgt + ".load()" + put4(lv, v) : v) + ");";
            if (flat) body += " if (_g_flat_masked) " + show4(s);
            else if (held) body += " " + show4(s);
            if (continuous4_ && !s->local) continuous_sigs4_.insert(s->id);
            if (!nba && !s->local) stored_at_once4_.insert(s->id);
            if (shadow && mixed4(s)) body += " " + scheduled4(s) + " = " + (lv.slice ? scheduled4(s) + put4(lv, LT(lv.w) + "::ones()") : LT(s->w) + "::ones()") + ";";
            if (!nba && !comb && !s->local) body += follow4(s->id);
            o += I + body + "\n";
            return;
        }
        if (lv.arr) {
            Arr* a = lv.arr;
            if (plain4(a) && (lv.slice || !lv.plain)) {
                err(std::string("four-state assignment to a part of a string or from packed bits") + ": " + a->sv_name);
                return;
            }
            if (comb) comb_arrs_.insert(a);
            if (cur_rw_) cur_rw_->writes.insert(a->id);
            if (nba) a->nba = true;
            const std::string i = tmp(), k = tmp(), nv = tmp();
            const auto base = "(" + std::to_string(a->lo) + "LL)";
            o += I + "{ const vsim_rt::Idx " + i + " = " + lv.idx + "; const uint64_t " + k + " = static_cast<uint64_t>(" + i + ".v) - static_cast<uint64_t>(" + base + ");\n";
            o += I + "  if (!" + i + ".x && " + i + ".v >= " + base + " && " + k + " < " + std::to_string(a->depth) + ") {\n";
            const std::string v = plain4(a) ? val : stored4(a, val);
            const std::string elem = a->cpp + "[static_cast<size_t>(" + k + ")]";
            if (lv.slice && nba) {
                // Several of these can meet in one element, so each queues only its own bits.
                a->nba_parts = true;
                const std::string l = tmp();
                o += I + "    auto& " + nv + " = " + wide_part(a, "q_" + a->cpp, k) + ";\n";
                LV4 part = lv;
                part.lo = l;
                if (part.inner.empty()) o += I + "    const vsim_rt::Idx " + l + " = " + lv.lo + ";\n";
                o += I + "    " + nv + ".val = " + nv + ".val" + put4(part, v) + ";\n";
                o += I + "    " + nv + ".mask = " + nv + ".mask" + put4(part, LT(lv.w) + "::ones()") + ";\n";
                o += I + "  }\n" + I + "}\n";
                return;
            }
            if (lv.slice) o += I + "    const " + LT(a->ew) + " " + nv + " = " + elem + put4(lv, v) + ";\n";
            else o += I + "    const " + type4(a) + " " + nv + " = " + v + ";\n";
            if (nba) o += I + "    q_" + a->cpp + ".push_back({static_cast<uint32_t>(" + k + "), " + nv + "});\n";
            else o += I + "    " + elem + " = " + nv + ";\n";
            o += I + "  }\n" + I + "}" + (nba || comb ? "" : follow4(a->id)) + "\n";
        }
    }

    // ---------------- force and release (10.6.2) ----------------
    // A force of some bits of one variable or net that follows its expression until something else takes the bits.
    struct Force4 {
        const Sig* sig = nullptr;
        std::string value; // Of the whole variable, with other bits 0
    };
    // After a store to something that a force reads.
    std::string follow4(int id) const { return force_sources4_.contains(id) ? " _follow_forces();" : ""; }
    static std::string forced_bits4(const Sig* s) { return "_fz" + std::to_string(s->id); }
    static std::string forced_value4(const Sig* s) { return "_fv" + std::to_string(s->id); }
    static std::string unforced4(const Sig* s) { return "_fu" + std::to_string(s->id); }
    static std::string show4(const Sig* s) { return s->cpp + " = vsim_rt::lv_under(" + unforced4(s) + ", " + forced_bits4(s) + ", " + forced_value4(s) + ");"; }

    void gen_force4(Node* s, std::string& o, int in) {
        const bool starts = s->object_type() == OT::Force;
        const std::string I = ind_s(in);
        Node* const rhs = ref1(s, "Rhs");
        const LV4 all = parse_lv4(ref1(s, "Lhs"));
        std::vector<std::pair<LV4, uint32_t>> parts; // With the place of their bits in the value
        uint32_t at = 0;
        const std::function<void(const LV4&)> flat = [&](const LV4& lv) {
            if (lv.concat) for (size_t i = lv.parts.size(); i-- > 0;) flat(lv.parts[i]);
            else {
                parts.emplace_back(lv, at);
                at += lv.w;
            }
        };
        flat(all);
        for (const auto& [lv, from] : parts)
            if (!lv.sig || lv.sig->local || plain4(lv.sig) || (lv.sig->top_port && lv.sig->dir != 2) || (opts_.emit_vpi && !lv.sig->is_net)) {
                unsupported(s, !lv.sig ? "four-state force of an array element" : lv.sig->local ? "four-state force of a local variable" :
                               plain4(lv.sig) ? "four-state force of a string or real" : opts_.emit_vpi && !lv.sig->is_net ? "four-state variable force with VPI" : "four-state force of an input of the model");
                return;
            }
        std::string value;
        bool follows = false;
        if (starts) {
            follows = force_reads_state(rhs);
            reads_local4_ = false;
            RW reads;
            auto* const outer = std::exchange(cur_rw_, &reads);
            const uint32_t w = std::max(all.w, self(rhs).w);
            value = is_real_expr(rhs) ? rounded4(rhs, all.w) : fit4(gen4(rhs, w, self(rhs).s), w, false, all.w);
            cur_rw_ = outer;
            if (outer) outer->reads.insert(reads.reads.begin(), reads.reads.end());
            if (follows) force_sources4_.insert(reads.reads.begin(), reads.reads.end());
            if (follows && reads_local4_) {
                unsupported(s, "four-state force that follows a local variable");
                return;
            }
        }
        const std::string now = tmp();
        o += I + "{\n";
        if (starts) o += I + "  const " + LT(all.w) + " " + now + " = " + value + ";\n";
        for (const auto& [lv, from] : parts) {
            Sig* const sig = lv.sig;
            sig->forced = true;
            host_only_nets_.erase(sig);
            if (cur_rw_) cur_rw_->writes.insert(sig->id);
            comb_sigs_.insert(sig);
            const auto placed = [&](const std::string& v) { return lv.slice ? LT(sig->w) + "::zero()" + put4(lv, v) : v; };
            const auto bits_of = [&, from = from, w = lv.w](const std::string& v) {
                return stored4(sig, w == all.w ? v : "(" + v + ").template slice<" + std::to_string(w) + ">(" + std::to_string(from) + ")");
            };
            const std::string bits = tmp();
            o += I + "  const " + LT(sig->w) + " " + bits + " = " + placed(LT(lv.w) + "::ones()") + ";\n";
            o += I + "  _unfollow" + std::to_string(sig->id) + "(" + bits + ");\n";
            if (starts) {
                if (follows) {
                    if (lv.slice && (!lv.inner.empty() || !lv.lo.starts_with("vsim_rt::lv_idx_const("))) {
                        unsupported(s, "four-state force of bits that a variable selects");
                        return;
                    }
                    o += I + "  _fb" + std::to_string(forces4_.size()) + " = " + bits + ";\n";
                    forces4_.push_back({sig, placed(bits_of(value))});
                }
                o += I + "  " + forced_value4(sig) + " = vsim_rt::lv_under(" + forced_value4(sig) + ", " + bits + ", " + placed(bits_of(now)) + ");\n";
                o += I + "  " + forced_bits4(sig) + " = vsim_rt::lv_or(" + forced_bits4(sig) + ", " + bits + ");\n";
            } else {
                // A variable keeps the value until it is stored to again. A net or variable with drivers shows theirs.
                if (!sig->is_net && !continuous_sigs4_.contains(sig->id)) {
                    const std::string kept = "vsim_rt::lv_and(" + forced_bits4(sig) + ", " + bits + ")";
                    o += I + "  " + unforced4(sig) + " = vsim_rt::lv_under(" + unforced4(sig) + ", " + kept + ", " + forced_value4(sig) + ");\n";
                }
                o += I + "  " + forced_bits4(sig) + " = vsim_rt::lv_and(" + forced_bits4(sig) + ", vsim_rt::lv_not(" + bits + "));\n";
            }
            o += I + "  " + show4(sig) + "\n";
        }
        o += I + "}\n";
    }
    // What the forces of the model need: its members, and the start of each round of the logic.
    std::string force_members4() const {
        std::string o;
        for (size_t i = 0; i < forces4_.size(); ++i) o += "  " + LT(forces4_[i].sig->w) + " _fb" + std::to_string(i) + ";\n";
        for (const auto& s : sigs_) {
            if (s->local || !s->forced) continue;
            const std::string type = LT(s->w);
            o += "  " + type + " " + forced_bits4(s.get()) + ", " + forced_value4(s.get()) + ", " + unforced4(s.get()) + " = " + initv(s.get()) + ";\n";
            o += "  void _unfollow" + std::to_string(s->id) + "([[maybe_unused]] const " + type + "& bits) {\n";
            for (size_t i = 0; i < forces4_.size(); ++i)
                if (forces4_[i].sig == s.get()) o += "    _fb" + std::to_string(i) + " = vsim_rt::lv_and(_fb" + std::to_string(i) + ", vsim_rt::lv_not(bits));\n";
            o += "  }\n";
        }
        return o;
    }
    std::string follow_forces4() const {
        std::string o = "  void _follow_forces() {\n";
        for (size_t i = 0; i < forces4_.size(); ++i) {
            const auto& [sig, value] = forces4_[i];
            const std::string bits = "_fb" + std::to_string(i);
            o += "    if (" + bits + ".any_one()) { " + forced_value4(sig) + " = vsim_rt::lv_under(" + forced_value4(sig) + ", " + bits + ", " + value + "); " + show4(sig) + " }\n";
        }
        return forces4_.empty() ? "" : o + "  }\n";
    }

    // ---------------- whole arrays ----------------
    // A fixed array of packed elements, a row of one, or a slice of its leftmost dimension.
    struct Array4 {
        Arr* arr = nullptr;
        std::vector<std::pair<int64_t, int64_t>> bounds; // Declared, of the dimensions that are left
        std::string base;                                // Idx expression of the first element's slot
        int64_t depth() const { return bounds_depth(bounds); }
        std::string slot(int64_t ordinal) const { return std::to_string(map_fixed_ordinal_to_slot(bounds, ordinal)); }
    };

    // ---------------- arrays that last one call or one run of a block ----------------
    std::set<const Arr*> argument_arrs4_;
    bool lasts_one_call4(const Arr* a) const { return a->function_local || a->block_array || argument_arrs4_.contains(a); }
    std::string array_type4(const Arr* a) const { return "std::vector<" + type4(a) + ">"; }
    void start_array4(Arr* a, Node* scope, std::string& o, int in, bool comb) {
        const std::string I = ind_s(in), fresh = "(" + std::to_string(a->depth) + "u, " + initv(a) + ")";
        if (a->akind) {
            unsupported(scope, "four-state local queue, dynamic or associative array");
            return;
        }
        if (lasts_one_call4(a)) o += I + array_type4(a) + " " + a->cpp + fresh + ";\n";
        else o += I + a->cpp + ".assign" + fresh + ";\n";
        if (!a->init || fixed_array_start4(a, scope, o)) return;
        assign_array4(whole_array4(a), a->init, false, comb, o, in, scope);
    }
    static Array4 whole_array4(Arr* a) {
        Array4 whole;
        whole.arr = a;
        whole.base = "vsim_rt::lv_idx_const(0)";
        whole.bounds = array_bounds(a);
        return whole;
    }
    // Whether the elements of both lie in the same places.
    bool same_layout4(const Arr* a, const Arr* b) {
        return !a->akind && !b->akind && a->depth == b->depth && type4(a) == type4(b) && two_state4(a) == two_state4(b) &&
               slots4({nullptr, array_bounds(a), {}}) == slots4({nullptr, array_bounds(b), {}});
    }
    // An array argument as it is passed, or "" if its value isn't known here.
    std::string array_argument4(Arr* formal, Node* n) {
        if (const Arr* const whole = resolve_arr_expr(n); whole && same_layout4(whole, formal)) {
            note_read4(whole->id);
            return whole->cpp;
        }
        if (formal->akind) return {};
        // Under a name of its own, since the value can come from the same argument of an outer call.
        Arr passed = *formal;
        passed.cpp = tmp();
        std::string code;
        Array4 to = whole_array4(&passed);
        std::string value;
        if (!array_value4(n, to.bounds, passed.ew, "0", &passed, value)) return {};
        code = "[&] { " + array_type4(formal) + " _v(" + std::to_string(to.depth()) + "u), " + passed.cpp + "(_v.size());\n" + value;
        return code + "for (size_t _i = 0; _i < _v.size(); ++_i) " + passed.cpp + "[" + slots4(to) + "] = " + item4(formal, "_v[_i]") + "; return " + passed.cpp + "; }()";
    }
    // Copies an output argument to the array that the call names.
    bool array_result4(const Arr* formal, const std::string& from, Node* n, std::string& o, int in, bool comb) {
        const std::string I = ind_s(in);
        const auto stored = [&](Arr* a) {
            if (cur_rw_) cur_rw_->writes.insert(a->id);
            if (comb) comb_arrs_.insert(a);
            return follow4(a->id) + "\n";
        };
        if (Arr* const whole = resolve_arr_expr(n); whole && same_layout4(whole, formal)) {
            o += I + whole->cpp + " = " + from + ";";
            o += stored(whole);
            return true;
        }
        const auto to = array4(n, formal);
        const Array4 source{nullptr, array_bounds(formal), {}};
        if (!to || to->depth() != source.depth() || to->arr->ew != formal->ew) return false;
        o += I + "{ const vsim_rt::Idx _to = " + to->base + "; if (!_to.x) for (size_t _i = 0; _i < " + std::to_string(source.depth()) + "u; ++_i) " + to->arr->cpp + "[static_cast<size_t>(_to.v) + " +
             slots4(*to) + "] = " + item4(to->arr, from + "[" + slots4(source) + "]") + "; }";
        o += stored(to->arr);
        return true;
    }

    static std::string item4(const Arr* a, const std::string& value) { return plain4(a) ? value : stored4(a, value); }
    // LIKE: an array of reals or strings, if N may be one too.
    std::optional<Array4> array4(Node* n, const Arr* like = nullptr) {
        if (!n) return {};
        Array4 whole;
        whole.arr = resolve_arr_expr(n);
        whole.base = "vsim_rt::lv_idx_const(0)";
        const auto part = whole.arr ? std::nullopt : resolve_fixed_subarray(n);
        if (part && part->path) return {};
        if (part) whole.arr = part->arr;
        const Arr* a = whole.arr;
        if (a) note_read4(a->id);
        if (!a || a->akind || a->elem_is_event || a->elem_cls || a->elem_mixed_rec || !a->elem_vif_def.empty()) return {};
        if (like && plain4(like) ? type4(a) != type4(like) || a->elem_is_shortreal != like->elem_is_shortreal : plain4(a)) return {};
        whole.bounds = array_bounds(a);
        if (!part) return whole;
        std::string code = "[&]() -> vsim_rt::Idx { int64_t _off = 0; ";
        for (size_t i = 0; i < part->indices.size(); ++i) {
            const auto [left, right] = whole.bounds[i];
            const int64_t count = std::llabs(left - right) + 1;
            code += "_off *= " + std::to_string(count) + "; { const vsim_rt::Idx _ix = " + idx4(part->indices[i]) + "; const uint64_t _axis = static_cast<uint64_t>(_ix.v) - " +
                    lit(static_cast<uint64_t>(std::min(left, right))) + "; if (_ix.x || _axis >= " + lit(static_cast<uint64_t>(count)) +
                    ") return {0, true}; _off += static_cast<int64_t>(_axis); } ";
        }
        whole.bounds.assign(part->rem_bounds.begin(), part->rem_bounds.end());
        whole.base = code + "return {_off * " + std::to_string(whole.depth()) + " + " + std::to_string(part->offset) + ", false}; }()";
        return whole;
    }

    // The slots of an array's elements from the left, as an expression in _i.
    std::string slots4(const Array4& a) {
        const int64_t depth = a.depth();
        bool rising = true, falling = true;
        for (int64_t i = 0; i < depth && (rising || falling); ++i) {
            const int64_t slot = map_fixed_ordinal_to_slot(a.bounds, i);
            rising = rising && slot == i;
            falling = falling && slot == depth - 1 - i;
        }
        if (rising) return "_i";
        if (falling) return "(" + std::to_string(depth - 1) + "u - _i)";
        std::string table = "[](size_t _k) { static constexpr uint32_t _slots[] = {";
        for (int64_t i = 0; i < depth; ++i) table += (i ? ", " : "") + a.slot(i);
        return table + "}; return _slots[_k]; }(_i)";
    }

    // Statements that put the value of N into the elements of `_v` from FROM on, leftmost first. False if N is no value
    // of an array with these bounds.
    bool array_value4(Node* n, std::span<const std::pair<int64_t, int64_t>> bounds, uint32_t w, const std::string& from, const Arr* target, std::string& o, int depth = 0) {
        if (!n || depth > 32) return false;
        const bool plain = plain4(target);
        const int64_t count = bounds_depth(bounds);
        const auto each = [&](const std::string& what) {
            return "for (size_t _i = 0; _i < " + std::to_string(count) + "u; ++_i) _v[" + from + " + _i] = " + what + ";";
        };
        const auto element = [&](Node* item) {
            if (target->elem_is_str) return gen_str_expr(item);
            if (target->elem_is_real) return real_store_expr(target->elem_is_shortreal, gen_real(item));
            const SW sw = self(item);
            const uint32_t W = std::max(w, sw.w);
            return fit4(gen4(item, W, sw.s), W, false, w);
        };
        if (bounds.empty()) {
            o += "_v[" + from + "] = " + element(n) + ";\n";
            return true;
        }
        if (Fn* const made = n->object_type() == OT::FuncCall ? resolve_fn(n) : nullptr; made && made->fixed_result) {
            const Array4 source{nullptr, array_bounds(made->fixed_result), {}};
            if (made->fixed_result->ew != w || type4(made->fixed_result) != type4(target) || source.depth() != count || source.bounds.size() != bounds.size()) return false;
            o += "{ const auto _made = " + made_call4(n, made) + "; " + each("_made[" + slots4(source) + "]") + " }\n";
            return true;
        }
        if (const auto source = array4(n, target)) {
            if (source->arr->ew != w || source->depth() != count || source->bounds.size() != bounds.size()) return false;
            o += "{ const vsim_rt::Idx _from = " + source->base + "; " +
                 each("_from.x ? " + initv(source->arr) + " : " + source->arr->cpp + "[static_cast<size_t>(_from.v) + " + slots4(*source) + "]") + " }\n";
            return true;
        }
        // The front end writes '{default: value} as the value alone, or repeats it where the value is an operation.
        const auto kind = n->object_type();
        const bool alone = kind != OT::Operation && kind != OT::FuncCall && kind != OT::MethodFuncCall && kind != OT::HierPath &&
                           !resolve_arr_expr(n) && word_part(n).bounds.empty();
        Node* fill = alone ? n : default_fill(n);
        if (fill) {
            // The value is for each element, or for each row if it is one itself.
            if (bounds.size() > 1 && fill->object_type() == OT::Operation && fill->get_field_int("VpiOpType") == V::VpiAssignmentPatternOp) {
                const int64_t rows = std::llabs(bounds[0].first - bounds[0].second) + 1;
                for (int64_t i = 0; i < rows; ++i)
                    if (!array_value4(fill, bounds.subspan(1), w, from + " + " + std::to_string(i * (count / rows)), target, o, depth + 1)) return false;
                return true;
            }
            o += "{ const " + type4(target) + " _fill = " + element(fill) + "; " + each("_fill") + " }\n";
            return true;
        }
        if (n->object_type() != OT::Operation) return false;
        const int64_t op = n->get_field_int("VpiOpType");
        const auto parts = lst(n, "Operands");
        if (op == V::VpiConditionOp && parts.size() == 3 && !plain) {
            const SW sc = self(parts[0]);
            const std::string test = tmp();
            std::string yes, no;
            if (!array_value4(parts[1], bounds, w, from, target, yes, depth + 1) || !array_value4(parts[2], bounds, w, from, target, no, depth + 1)) return false;
            // With an unknown condition an element keeps its value where both arrays have the same (11.4.11).
            o += "{ const auto " + test + " = vsim_rt::lv_lnot(" + gen4(parts[0], sc.w, sc.s) + ");\n";
            o += "if (!" + test + ".has_unknown()) { if (!" + test + ".any_one()) {\n" + yes + "} else {\n" + no + "} } else {\n" + yes + "const auto _yes = _v;\n" + no;
            o += each("_v[" + from + " + _i].same(_yes[" + from + " + _i]) ? _v[" + from + " + _i] : " + LT(w) + (two_state4(target) ? "::zero()" : "::allx()")) + " } }\n";
            return true;
        }
        if (op != V::VpiAssignmentPatternOp && op != V::VpiConcatOp && op != V::VpiMultiConcatOp) return false;
        std::vector<Node*> items;
        if (op == V::VpiMultiConcatOp) {
            if (parts.size() != 2) return false;
            const ConstVal repeats = parse_const(parts[0]);
            if (!repeats.ok || repeats.fill || const_s64(repeats) < 1 || const_s64(repeats) > count) return false;
            std::vector<Node*> inner{parts[1]};
            if (const int64_t in = parts[1]->object_type() == OT::Operation ? parts[1]->get_field_int("VpiOpType") : 0; in == V::VpiConcatOp || in == V::VpiAssignmentPatternOp) {
                const auto list = lst(parts[1], "Operands");
                inner.assign(list.begin(), list.end());
            }
            for (int64_t i = 0; i < const_s64(repeats); ++i) items.insert(items.end(), inner.begin(), inner.end());
        } else items.assign(parts.begin(), parts.end());
        const int64_t rows = std::llabs(bounds[0].first - bounds[0].second) + 1;
        if (std::ranges::any_of(items, [](Node* item) { return !item || item->object_type() == OT::TaggedPattern; })) return false;
        if (bounds.size() == 1) {
            // Arrays and slices among the items stand for all of their elements (10.10).
            std::vector<int64_t> sizes;
            int64_t total = 0;
            for (Node* item : items) {
                const auto part = array4(item, target);
                sizes.push_back(part && part->bounds.size() == 1 ? part->depth() : 1);
                total += sizes.back();
            }
            if (total == count && std::cmp_not_equal(items.size(), count)) {
                int64_t at = 0;
                for (size_t i = 0; i < items.size(); at += sizes[i++]) {
                    const std::pair<int64_t, int64_t> part[] = {{0, sizes[i] - 1}};
                    if (!array_value4(items[i], array4(items[i], target) ? std::span(part) : std::span(part, 0), w, from + " + " + std::to_string(at), target, o, depth + 1)) return false;
                }
                return true;
            }
        }
        if (static_cast<int64_t>(items.size()) == rows) {
            for (int64_t i = 0; i < rows; ++i)
                if (!array_value4(items[static_cast<size_t>(i)], bounds.subspan(1), w, from + " + " + std::to_string(i * (count / rows)), target, o, depth + 1)) return false;
            return true;
        }
        if (static_cast<int64_t>(items.size()) != count) return false;
        for (int64_t i = 0; i < count; ++i) o += "_v[" + from + " + " + std::to_string(i) + "] = " + element(items[static_cast<size_t>(i)]) + ";\n";
        return true;
    }

    void assign_array4(const Array4& to, Node* rhs, bool nba, bool comb, std::string& o, int in, Node* rscope) {
        const std::string I = ind_s(in);
        Arr* a = to.arr;
        std::string value;
        Node* save = std::exchange(cur_scope_, rscope);
        const bool known = array_value4(rhs, to.bounds, a->ew, "0", a, value);
        cur_scope_ = save;
        if (!known || (nba && plain4(a))) {
            unsupported(rhs, "four-state value of a whole array");
            return;
        }
        if (comb) comb_arrs_.insert(a);
        if (nba) a->nba = true;
        const std::string depth = std::to_string(to.depth()) + "u";
        o += I + "{ std::vector<" + type4(a) + "> _v(" + depth + ");\n" + value;
        o += I + "  const vsim_rt::Idx _to = " + to.base + ";\n" + I + "  if (!_to.x) for (size_t _i = 0; _i < " + depth + "; ++_i) ";
        const std::string slot = "static_cast<size_t>(_to.v) + " + slots4(to), item = item4(a, "_v[_i]");
        if (nba) o += "q_" + a->cpp + ".push_back({static_cast<uint32_t>(" + slot + "), " + item + "});\n";
        else o += a->cpp + "[" + slot + "] = " + item + ";\n";
        o += I + "}\n";
    }

    void gen_assign4(Node* lhs, Node* rhs, bool blocking, bool comb, std::string& o, int in, Node* lscope, Node* rscope) {
        // Combinational logic settles to the same values, whether it schedules them or not.
        blocking = blocking || comb;
        Node* save = cur_scope_;
        cur_scope_ = lscope;
        if (!mixed_rec_order_.empty()) {
            if (auto m = resolve_mixed_rec_access(lhs, ElementUse::assign); m.stored_record()) {
                Sig* root = m.root_sig;
                cur_scope_ = rscope;
                if (!blocking || m.is_packed_slice) unsupported(lhs, "nonblocking or sliced four-state record member store");
                else {
                    const std::string value = m.is_str ? gen_str_expr(rhs)
                        : m.is_real ? real_store_expr(m.is_shortreal, gen_real(rhs))
                        : m.cls ? handle4(m.cls, rhs)
                        : m.nested_rec ? record_value4(m.nested_rec, rhs)
                        : record_logic4(rhs, m.w, m.leaf_ts);
                    if (m.root_array) {
                        if (comb) comb_arrs_.insert(m.root_array);
                        if (cur_rw_) cur_rw_->writes.insert(m.root_array->id);
                    } else if (root && !root->local) {
                        if (comb) comb_sigs_.insert(root);
                        if (cur_rw_) cur_rw_->writes.insert(root->id);
                    }
                    o += ind_s(in) + m.expr + " = " + value + ";";
                    if (root && !root->local) {
                        stored_at_once4_.insert(root->id);
                        if (!comb) o += follow4(root->id);
                    }
                    o += "\n";
                }
                cur_scope_ = save;
                return;
            }
        }
        if (!classes_.empty() && lhs && lhs->object_type() == OT::HierPath) {
            if (auto ca = resolve_cls_hier(lhs); ca.ok && ca.field_sig && !ca.is_slice && !ca.field_sig->static_prop) {
                Sig* f = ca.field_sig;
                cur_scope_ = rscope;
                if (!blocking || comb) unsupported(lhs, "scheduled four-state object member write");
                else {
                    const auto value = field_value4(f, rhs);
                    o += ind_s(in) + ca.expr + " = " + value + ";\n";
                }
                cur_scope_ = save;
                return;
            }
        }
        const int64_t lhs_op = (lhs && lhs->object_type() == OT::Operation) ? lhs->get_field_int("VpiOpType") : 0;
        if (lhs_op == V::VpiStreamRLOp || lhs_op == V::VpiStreamLROp) {
            LV4 lv;
            lv.concat = true;
            uint32_t tot = 0;
            for (Node* op_l : lst(lhs, "Operands")) {
                LV4 p = parse_lv4(op_l);
                tot += p.w;
                lv.parts.push_back(std::move(p));
            }
            if (lv.parts.empty() || tot == 0 || tot > kMaxWidth) {
                unsupported(lhs, "streaming unpack target width unsupported");
                cur_scope_ = save;
                return;
            }
            lv.w = tot;
            cur_scope_ = rscope;
            SW rs = self(rhs);
            const uint32_t sw = rs.w ? rs.w : 1u;
            if (sw > kMaxWidth) {
                unsupported(lhs, "streaming source width unsupported");
                cur_scope_ = save;
                return;
            }
            const int64_t sw_raw = lhs->get_field_int("VpiSize");
            const uint32_t sliceW = sw_raw > 0 ? static_cast<uint32_t>(sw_raw) : 1u;
            std::string v = gen4(rhs, sw, self(rhs).s);
            if (lhs_op == V::VpiStreamRLOp) {
                v = "vsim_rt::lv_stream_rl(" + v + ", " + std::to_string(sliceW) + "u)";
            }
            if (sw > lv.w) {
                v = "(" + v + ").template slice<" + std::to_string(lv.w) + ">(" + std::to_string(sw - lv.w) + ")";
            } else if (sw < lv.w) {
                v = "vsim_rt::lv_shl(" + fit4(v, sw, false, lv.w) + ", vsim_rt::Lv<32>(" + std::to_string(lv.w - sw) + "ULL))";
            }
            cur_scope_ = lscope;
            emit_store4(lv, v, !blocking, comb, o, in);
            cur_scope_ = save;
            return;
        }
        if (const auto to = array4(lhs, resolve_arr_expr(lhs))) {
            assign_array4(*to, rhs, !blocking, comb, o, in, rscope);
            cur_scope_ = save;
            return;
        }
        LV4 lv = parse_lv4(lhs);
        cur_scope_ = rscope;
        if (lv.sig && plain4(lv.sig) && !lv.slice) {
            const std::string value = plain_store4(lv.sig, rhs);
            cur_scope_ = lscope;
            store_whole4(lv.sig, value, !blocking, comb, o, in);
            cur_scope_ = save;
            return;
        }
        if (lv.arr && plain4(lv.arr) && !lv.slice) {
            const std::string value = lv.arr->elem_mixed_rec ? record_value4(lv.arr->elem_mixed_rec, rhs)
                : lv.arr->elem_is_str ? gen_str_expr(rhs) : real_store_expr(lv.arr->elem_is_shortreal, gen_real(rhs));
            cur_scope_ = lscope;
            lv.plain = true;
            emit_store4(lv, value, !blocking, comb, o, in);
            cur_scope_ = save;
            return;
        }
        if (lv.slice && is_real_expr(lhs)) { // A real member of an unpacked structure
            const std::string value = LT(lv.w) + "(" + real_store_expr(is_shortreal_expr(lhs), gen_real(rhs)) + ")";
            cur_scope_ = lscope;
            emit_store4(lv, value, !blocking, comb, o, in);
            cur_scope_ = save;
            return;
        }
        const int64_t rhs_op = (rhs && rhs->object_type() == OT::Operation) ? rhs->get_field_int("VpiOpType") : 0;
        if (rhs_op == V::VpiStreamLROp || rhs_op == V::VpiStreamRLOp) {
            SW rs = self(rhs);
            const uint32_t sw = rs.w ? rs.w : 1u;
            std::string v = gen4(rhs, sw, self(rhs).s);
            if (sw > lv.w) {
                v = "(" + v + ").template slice<" + std::to_string(lv.w) + ">(" + std::to_string(sw - lv.w) + ")";
            } else if (sw < lv.w) {
                v = "vsim_rt::lv_shl(" + fit4(v, sw, false, lv.w) + ", vsim_rt::Lv<32>(" + std::to_string(lv.w - sw) + "ULL))";
            }
            cur_scope_ = lscope;
            emit_store4(lv, v, !blocking, comb, o, in);
            cur_scope_ = save;
            return;
        }
        SW rs = self(rhs);
        uint32_t W = std::max(lv.w, rs.w);
        std::string v = gen4(rhs, W, rs.s);
        if (W > lv.w) v = fit4(v, W, false, lv.w);
        cur_scope_ = lscope;
        emit_store4(lv, v, !blocking, comb, o, in);
        cur_scope_ = save;
    }

    // ---------------- statements ----------------
    std::string truth4(Node* c) {
        SW sc = self(c);
        return "vsim_rt::lv_truth(" + gen4(c, sc.w, sc.s) + ")";
    }

    // ---------------- assertions ----------------
    std::string sva_value(Node* e, uint32_t w, bool sgn) override { return gen4(e, w, sgn); }
    std::string sva_true(Node* e) override { return truth4(e); }
    std::string sva_same(Node* a, Node* b, uint32_t w, bool sgn) override { return "(" + gen4(a, w, sgn) + ").same(" + gen4(b, w, sgn) + ")"; }
    std::string sva_clock_level(const std::string& value) override { return "vsim_rt::lv_edge(" + value + ")"; }
    std::string sva_edge_test(int kind, const std::string& before, const std::string& now) override {
        const std::string rises = "vsim_rt::lv_posedge(" + before + ", " + now + ")", falls = "vsim_rt::lv_negedge(" + before + ", " + now + ")";
        return kind == 1 ? rises : kind == 2 ? falls : "(" + rises + " || " + falls + ")";
    }
    std::string sva_kept_type(const Sig* s) override { return type4(s); }
    void sva_statement(Node* s, std::string& o, int in) override { gen_stmt4(s, o, in, false); }

    // A value as it was before anything ran in the present time step, for code that runs later in it.
    std::string kept_sample4(const std::string& type, const std::string& value) {
        const std::string name = "_svasample" + std::to_string(next_name_++);
        sva_decl_ += "  " + type + " " + name + "{};\n";
        sva_keep_ += "    " + name + " = " + value + ";\n";
        return name;
    }

    // $past, $rose, $fell, $stable, $changed (16.9.3), or nothing for another function.
    std::string history_call4(Node* n, std::span<Node* const> args) {
        std::string name = n->name();
        const bool global = name.ends_with("_gclk");
        if (global) name.resize(name.size() - 5);
        if (name != "$past" && name != "$rose" && name != "$fell" && name != "$stable" && name != "$changed") return "";
        if (args.empty() || is_str_expr(args[0]) || is_real_expr(args[0]) || resolve_arr_expr(args[0])) return "";
        const auto given = [&](size_t i) {
            return i < args.size() && args[i] && !(args[i]->object_type() == OT::Operation && args[i]->get_field_int("VpiOpType") == V::VpiNullOp);
        };
        const SW a = self(args[0]);
        const bool low = name == "$rose" || name == "$fell"; // These look at the lowest bit only.
        const std::string type = low ? "uint8_t" : LT(a.w);
        const std::string value = low ? "vsim_rt::lv_edge(" + gen4(args[0], a.w, a.s) + ")" : gen4(args[0], a.w, a.s);
        const std::string gate = name == "$past" && given(2) ? truth4(args[2]) : "";
        int depth = 1;
        if (name == "$past" && given(1)) {
            const ConstVal ticks = eval_const_4state(args[1]);
            if (ticks.ok && ticks.v() >= 1 && ticks.v() <= 1u << 20) depth = static_cast<int>(ticks.v());
            else unsupported(n, "$past with a number of ticks that is not a constant from 1 to 1048576");
        }
        const auto samples = [&](int count) { return "vsim_rt::Samples<" + type + ", " + std::to_string(count) + ">"; };
        const auto result = [&](const std::string& history) {
            const std::string before = history + "[" + std::to_string(depth - 1) + "]";
            if (name == "$past") return before;
            return "vsim_rt::lv_bit1(" + (name == "$rose" ? value + " == 1 && " + before + " != 1" : name == "$fell" ? value + " == 0 && " + before + " != 0" :
                                          (name == "$stable" ? "" : "!") + std::string("(") + value + ").same(" + before + ")") + ", 0)";
        };
        if (sva_in_action_) {
            // An action runs after the updates of the tick, so the tick itself works out the result.
            const std::string action = "_svact" + std::to_string(next_name_++), history = action + "h";
            sva_decl_ += "  " + samples(depth) + " " + history + ";\n  " + LT(name == "$past" ? a.w : 1) + " " + action + "{};\n";
            sva_start_ += "    " + history + ".start(" + value + ");\n";
            sva_action_tick_ += action + " = " + presampled(result(history)) + "; " + (gate.empty() ? "" : "if (" + presampled(gate) + ") ") + history + ".push(" + presampled(value) + "); ";
            return action;
        }
        if (sva_ctx_) {
            const std::string history = "_svh" + std::to_string(sva_ctx_->idx) + "_" + std::to_string(sva_ctx_->hist.size());
            sva_ctx_->hist.push_back({depth, value, 0, 64, gate, true, samples(depth)});
            return result(history);
        }
        if (clocked4_) {
            const std::string history = "_sh_" + std::to_string(next_seq_hist_id_++);
            clocked4_->seq_hists.push_back({history, depth, value, 0, 64, gate, true, samples(depth)});
            return result(history);
        }
        return "";
    }
    Item* clocked4_ = nullptr; // The clocked process whose statements are being made

    // What a clocked process samples when it starts goes into its histories when it ends.
    void sample_histories4(Item& it) {
        std::string first, last;
        for (size_t k = 0; k < it.seq_hists.size(); ++k) {
            const auto& history = it.seq_hists[k];
            const std::string now = "_shc_" + std::to_string(k);
            first += "    const auto " + now + " = " + history.expr + ";\n";
            if (!history.gate.empty()) first += "    const bool " + now + "_on = " + history.gate + ";\n";
            last += "    " + (history.gate.empty() ? "" : "if (" + now + "_on) ") + history.var + ".push(" + now + ");\n";
        }
        it.code = first + it.code + last;
    }

    std::string assertion_members4() {
        std::string o;
        for (const auto& it : items_) for (const auto& history : it->seq_hists) o += "  " + history.type + " " + history.var + ";\n";
        o += sva_decl_;
        if (!sva_kill_.empty()) o += "  uint64_t _sva_kill_seq = 0;\n";
        for (size_t i = 0; i < sva_edges_.size(); ++i) o += "  uint8_t _sva_clk" + std::to_string(i) + " = 2;\n";
        if (!sva_keep_.empty()) o += "  void _sva_keep() {\n" + sva_keep_ + "  }\n";
        if (!sva_tick_.empty()) o += "  void _sva_tick() {\n" + sva_tick_body(sva_tick_, sva_kill_, false) + "  }\n";
        if (!sva_disable_.empty()) o += "  bool _sva_ticked = false;\n  void _sva_disable() {\n    if (!_sva_ticked) return;\n    _sva_ticked = false;\n" + sva_disable_ + "  }\n";
        if (sva_observes()) o += "  void _sva_observe() {\n" + std::string(sva_disable_.empty() ? "" : "    _sva_disable();\n") + sva_observe_ + "  }\n";
        if (!sva_actions_.empty()) {
            const std::string actions = divide_actions(o);
            o += "  bool _sva_pending = false;\n  void _sva_react() {\n    _sva_pending = false;\n" + actions + "  }\n";
        }
        return o;
    }

    bool in_comb4_ = false; // Making a statement or an expression of combinational logic
    bool continuous4_ = false;        // In a continuous assignment or port connection
    bool reads_local4_ = false;
    std::set<int> continuous_sigs4_;  // Stored to by those
    std::vector<Force4> forces4_;
    std::set<int> stored_at_once4_;
    std::set<const Arr*> static_outputs4_; // Array arguments of static subroutines that are members
    std::set<int> force_sources4_;    // What they read

    // Why a subroutine can't be called from here, or null.
    static const char* refused_call4(Node* call, const Fn* f) {
        const auto args = lst(call, "Tf_call_args");
        if (f->is_dpi_import) return "call of an imported C function";
        if (f->sequence_result || f->return_map) return "function that returns a queue, a dynamic array or a map";
        if (f->interface_inputs) return "call with an interface argument";
        if (f->owner_cls && (f->is_ctor || f->is_static || f->owner_cls->is_interface ||
            f->owner_cls->find_method(call->name()) != f))
            return "unsupported class method call";
        if (args.size() != f->params.size() || std::ranges::any_of(args, [](const Node* a) { return !a; })) return "call with missing arguments";
        if (std::ranges::any_of(f->params, [](const Sig* p) { return p->parr ? p->parr->akind || !p->parr->elem_vif_def.empty() || p->parr->elem_cls || p->parr->elem_is_event || p->parr->elem_mixed_rec : p->vkind && !plain4(p); }))
            return "call with arguments that aren't packed";
        if (std::ranges::any_of(f->locals, [](const Sig* l) { return l->vkind && !plain4(l); })) return "subroutine with variables that aren't packed";
        return nullptr;
    }

    // The call of a function as an expression.
    std::string made_call4(Node* n, Fn* f) {
        if (const char* reason = refused_call4(n, f)) {
            unsupported(n, std::string("four-state ") + reason);
            return result4(f) + "{}";
        }
        std::string before, after;
        const std::string call = call4(n, f, before, after, in_comb4_, 2);
        if (before.empty() && after.empty()) return call;
        const std::string result = tmp();
        return "[&]() -> " + result4(f) + " {\n" + before + "    const auto " + result + " = " + call + ";\n" + after + "    return " + result + "; }()";
    }

    // A method remains virtual even if an override omits the keyword.
    // Keep defaults at the call site. Only the body dispatches dynamically.
    std::unordered_set<Fn*> virtual_slots4_;

    bool dispatch4(Node* call, Fn* f) {
        if (!f->owner_cls) return false;
        Node* prefix = ref1(call, "Prefix");
        if (prefix && prefix->object_type() == OT::RefObj && prefix->name() == "super") return false;
        for (Cls* c = f->owner_cls; c; c = c->base) {
            auto it = c->method_map.find(f->node->name());
            if (it != c->method_map.end() && it->second->is_virtual) return true;
        }
        return false;
    }

    // Emit a C++ virtual forwarding member for each used static signature.
    // The checked handle owns the instance for the duration of the call.
    std::string virtual_members4(Cls* c, const std::string& model) {
        std::string code;
        for (Cls* base = c; base; base = base->base) {
            for (Fn* slot : base->methods) {
                if (!virtual_slots4_.contains(slot)) continue;
                const auto it = c->method_map.find(slot->node->name());
                if (it == c->method_map.end()) continue;
                Fn* impl = it->second;
                std::string params, args;
                for (size_t i = 0; i < slot->params.size(); ++i) {
                    Sig* p = slot->params[i];
                    const bool input = i >= slot->param_dirs.size() || slot->param_dirs[i] == 1;
                    if (p->is_scalar_ref) params += ", " + ref_type4(p) + " " + p->cpp;
                    else params += (input ? ", const " : ", ") + type4(p) + "& " + p->cpp;
                    args += ", " + p->cpp;
                }
                code += "    virtual " + (slot->is_task ? std::string("void") : result4(slot)) + " _dispatch" + function_name4(slot) +
                        "(" + model + "& model, const std::shared_ptr<" + base->cpp + ">& self" + params + ")" +
                        (c == base ? "" : " override");
                if (impl->pure_method) code += " = 0;\n";
                else code += " { return model." + function_name4(impl) + "(" +
                             (c == base ? "self" : "std::static_pointer_cast<" + c->cpp + ">(self)") + args + "); }\n";
            }
        }
        return code;
    }

    // The call of a subroutine, with the statements that must run before and after it.
    std::string call4(Node* n, Fn* f, std::string& before, std::string& after, bool comb, int in) {
        const auto args = lst(n, "Tf_call_args");
        const std::string I = ind_s(in);
        const auto include_body = [&](Fn* body) {
            gen_fn4(body);
            if (cur_rw_ && cur_rw_ != &body->rwset) {
                cur_rw_->reads.insert(body->rwset.reads.begin(), body->rwset.reads.end());
                cur_rw_->writes.insert(body->rwset.writes.begin(), body->rwset.writes.end());
            }
        };
        Node* prefix = f->owner_cls ? ref1(n, "Prefix") : nullptr;
        if (f->owner_cls && !prefix && !class_assignable(cur_cls_, f->owner_cls)) {
            unsupported(n, "four-state method call without an instance");
            return "{}";
        }
        const bool dispatch = dispatch4(n, f);
        if (dispatch) {
            virtual_slots4_.insert(f);
            for (const auto& c : classes_) {
                if (!class_assignable(c.get(), f->owner_cls)) continue;
                const auto it = c->method_map.find(f->node->name());
                if (it == c->method_map.end()) continue;
                Fn* impl = it->second;
                if (refused_call4(n, impl) || impl->fixed_result || result4(impl) != result4(f) ||
                    impl->param_dirs != f->param_dirs || std::ranges::any_of(impl->param_dirs, [](int d) { return d > 4; }) ||
                    std::ranges::any_of(impl->params, [](Sig* p) { return p->parr; })) {
                    unsupported(n, "four-state virtual function requires compatible scalar inputs and result");
                    return "{}";
                }
                if (!impl->pure_method) include_body(impl);
            }
        } else if (f->pure_method) {
            unsupported(n, "direct call to a pure virtual function");
            return "{}";
        } else include_body(f);
        std::string call = function_name4(f) + "(";
        std::string receiver;
        if (f->owner_cls) {
            receiver = tmp();
            const auto instance = prefix ? checked_instance(n, handle4(f->owner_cls, prefix)) : "_object";
            before += I + "std::shared_ptr<" + f->owner_cls->cpp + "> " + receiver + " = " + instance + ";\n";
            if (dispatch) call = receiver + "->_dispatch" + function_name4(f) + "(*this, ";
            call += receiver;
            if (!args.empty()) call += ", ";
        }
        // An input sharing an actual with a ref still takes a snapshot.
        const bool bind = std::ranges::any_of(args, call_marker) ||
                          std::ranges::find(f->param_dirs, 4) != f->param_dirs.end();
        std::vector<std::string> temps;
        if (bind) temps.resize(args.size());
        for (size_t i = 0; i < args.size(); ++i) {
            const Sig* const p = f->params[i];
            const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
            if (p->parr) {
                if (i) call += ", ";
                Arr* const formal = p->parr;
                if (dir == 4) {
                    Arr* actual = resolve_arr_expr(args[i]);
                    if (!actual || !same_layout4(actual, formal)) {
                        unsupported(args[i], "four-state ref requires a matching whole array");
                        return "{}";
                    }
                    note_read4(actual->id);
                    if (cur_rw_) cur_rw_->writes.insert(actual->id);
                    call += actual->cpp;
                    continue;
                }
                const std::string given = dir == 2 ? "" : array_argument4(formal, args[i]);
                if (dir != 2 && given.empty()) {
                    unsupported(args[i], "four-state value of an array argument");
                    continue;
                }
                if (dir == 1) {
                    call += given;
                    continue;
                }
                const std::string fresh = array_type4(formal) + "(" + std::to_string(formal->depth) + "u, " + initv(formal) + ")";
                std::string place = tmp();
                if (f->node->get_field_bool("VpiAutomatic")) before += I + array_type4(formal) + " " + place + " = " + (dir == 2 ? fresh : given) + ";\n";
                else {
                    // The output of a static subroutine keeps its value from one call to the next (13.3.1).
                    place = "_sa" + std::to_string(formal->id);
                    if (static_outputs4_.insert(formal).second) kept4_ += "  " + array_type4(formal) + " " + place + " = " + fresh + ";\n";
                    if (dir != 2) before += I + place + " = " + given + ";\n";
                }
                call += place;
                if (!array_result4(formal, place, args[i], after, in, comb)) unsupported(args[i], "four-state output to this array");
                continue;
            }
            std::string value = initv(p);
            Sig* field = dir == 1 ? nullptr : task_field_default(f, p, args[i]);
            const bool indexed_default = dir != 1 && call_marker(args[i]) && !field;
            LV4 to;
            Node* dest = indexed_default ? ref1(p->node, "Expr") : args[i];
            std::string target;
            if (dir == 4 && !plain4(p) && !field && dest && dest->object_type() == OT::HierPath && !classes_.empty()) {
                if (auto ca = resolve_cls_hier(dest); ca.ok && ca.field_sig && !ca.is_slice && !plain4(ca.field_sig)) {
                    target = ca.expr;
                    if (ca.field_receiver.ends_with("->") && target.starts_with(ca.field_receiver)) {
                        const auto keep = tmp();
                        before += I + "auto " + keep + " = " + ca.field_receiver.substr(0, ca.field_receiver.size() - 2) + ";\n";
                        target = keep + "->" + target.substr(ca.field_receiver.size());
                    }
                }
            }
            if (dir != 1 && !field && target.empty()) to = parse_lv4(dest);
            if (indexed_default && to.arr && !to.arr->akind && !to.slice)
                to.idx = bound_default(f, f->params[i], args[i], temps, [&](Node*) { return to.idx; });
            if (dir == 4 && !plain4(p)) {
                if (field) target = receiver + "->" + field->cpp;
                else if (to.sig && (!to.slice || to.w == to.sig->w || dest->object_type() == OT::HierPath) && to.inner.empty()) {
                    if (cur_rw_) cur_rw_->writes.insert(to.sig->id);
                    target = read4(to.sig);
                    if (to.sig->is_scalar_ref) target = to.sig->cpp;
                } else if (to.arr && !to.arr->akind && to.inner.empty() &&
                           (!to.slice || (to.w == p->w && (dest->object_type() == OT::HierPath ||
                                                          dest->object_type() == OT::PartSelect)))) {
                    note_read4(to.arr->id);
                    if (cur_rw_) cur_rw_->writes.insert(to.arr->id);
                    const auto index = tmp(), offset = tmp(), scratch = tmp();
                    before += I + "const auto " + index + " = " + to.idx + ";\n";
                    before += I + "const auto " + offset + " = static_cast<uint64_t>(" + index + ".v) - static_cast<uint64_t>(" +
                              std::to_string(to.arr->lo) + ");\n";
                    before += I + type4(to.arr) + " " + scratch + " = " + initv(to.arr) + ";\n";
                    target = "(!" + index + ".x && " + offset + " < " + std::to_string(to.arr->depth) + "ULL ? " +
                             to.arr->cpp + "[" + offset + "] : " + scratch + ")";
                } else if (target.empty()) {
                    unsupported(args[i], "four-state ref argument requires addressable storage");
                    return "{}";
                }
                const auto name = tmp();
                before += I + ref_type4(p) + " " + name + "{" + target + (to.slice ? ", " + to.lo : "") + "};\n";
                if (bind) temps[i] = name;
                if (i) call += ", ";
                call += name;
                continue;
            }
            if (to.arr && !to.arr->akind && !to.slice && !plain4(to.arr)) {
                // Capture the selected destination once, retaining an unknown index.
                const auto index = tmp();
                before += I + "const auto " + index + " = " + to.idx + ";\n";
                to.idx = index;
                if (dir == 3) {
                    note_read4(to.arr->id);
                    const auto read = (two_state4(to.arr) ? "vsim_rt::lv_ard<true>(" : "vsim_rt::lv_ard(") +
                                      to.arr->cpp + ", " + index + ", " + std::to_string(to.arr->lo) + ")";
                    value = stored4(p, fit4(read, to.w, to.arr->esgn, p->w));
                }
            } else if (to.sig && to.slice && to.inner.empty() && !plain4(to.sig)) {
                if (indexed_default)
                    to.lo = bound_default(f, f->params[i], args[i], temps, [&](Node*) { return to.lo; });
                const auto lo = tmp();
                before += I + "const auto " + lo + " = " + to.lo + ";\n";
                to.lo = lo;
                if (dir == 3) value = stored4(p, fit4(slice_read4(read4(to.sig), to.w, lo), to.w, false, p->w));
            } else if (indexed_default) {
                unsupported(args[i], "unsupported indexed task destination");
                return "{}";
            } else if (field) {
                if (dir == 3) value = stored4(p, fit4(receiver + "->" + field->cpp, field->w, field->sgn, p->w));
            } else if (call_marker(args[i])) {
                if (dir != 1) return "{}";
                std::string aliases;
                if (f->owner_cls)
                    aliases = "auto& _object = " + receiver + "; [[maybe_unused]] auto* _g_top = this; " + object_fields4(f->owner_cls);
                auto* cls = std::exchange(cur_cls_, f->owner_cls);
                value = bound_default(f, f->params[i], args[i], temps,
                    [&](Node* expr) { return field_value4(f->params[i], expr); }, aliases);
                cur_cls_ = cls;
            } else if (plain4(p)) {
                if (dir != 1) {
                    unsupported(args[i], "four-state output argument that is a real or a string");
                    continue;
                }
                value = plain_store4(p, args[i]);
            } else if (dir != 2) {
                const SW a = self(args[i]);
                const uint32_t width = std::max(a.w, p->w);
                value = stored4(p, fit4(gen4(args[i], width, a.s), width, false, p->w));
            }
            if (i) call += ", ";
            if (dir == 1) {
                if (bind) {
                    temps[i] = tmp();
                    before += I + type4(p) + " " + temps[i] + " = " + value + ";\n";
                    call += temps[i];
                } else call += value;
                continue;
            }
            // Outputs are copied out when the subroutine returns (13.5).
            const std::string place = tmp();
            before += I + LT(p->w) + " " + place + " = " + value + ";\n";
            call += place;
            if (bind) temps[i] = place;
            const auto& result = p->is_static_formal ? p->cpp : place;
            if (field) {
                after += I + receiver + "->" + field->cpp + " = " +
                         stored4(field, fit4(result, p->w, p->sgn, field->w)) + ";\n";
            } else {
                emit_store4(to, fit4(result, p->w, p->sgn, to.w), false, comb, after, in);
            }
        }
        return call + ")";
    }

    void emit_call_stmt4(Node* s, Fn* f, std::string& o, int in, bool comb) {
        const auto I = ind_s(in);
        if (const char* reason = refused_call4(s, f)) { unsupported(s, std::string("four-state ") + reason); return; }
        std::string before, after;
        const std::string call = call4(s, f, before, after, comb, in + 1);
        if (before.empty() && after.empty()) o += I + (f->is_task ? "" : "(void)") + call + ";\n";
        else o += I + "{\n" + before + I + "  " + (f->is_task ? "" : "(void)") + call + ";\n" + after + I + "}\n";
    }

    void gen_branch4(Node* s, std::string& o, int in, bool comb) {
        Node* outer = std::exchange(branch_, in > kDeep ? s : nullptr);
        gen_stmt4(s, o, in, comb);
        branch_ = outer;
    }

    void start_plain4(Sig* s, Node* variable, std::string& o, int in, bool comb) {
        Node* const value = ref1(variable, "Expr");
        store_whole4(s, value || s->mixed_record ? plain_store4(s, value) : type4(s) + "{}", false, comb, o, in);
    }

    void gen_stmt4(Node* s, std::string& o, int in, bool comb) {
        if (!s) return;
        struct Restore {
            bool& flag;
            bool old;
            ~Restore() { flag = old; }
        } restore{in_comb4_, std::exchange(in_comb4_, comb)};
        const std::string I = ind_s(in);
        switch (s->object_type()) {
            case OT::NullStmt: return;
            case OT::Begin:
            case OT::NamedBegin: {
                const bool braces = s != branch_ || !lst(s, "Variables").empty();
                if (braces) o += I + "{\n";
                for (Node* v : lst(s, "Variables")) {
                    if (const auto array = arr_by_node_.find(v); array != arr_by_node_.end()) {
                        if (v->get_field_bool("VpiAutomatic")) start_array4(array->second, s, o, in + 1, comb);
                        continue;
                    }
                    const auto own = sig_by_node_.find(v);
                    if (own == sig_by_node_.end() || !own->second->blk_init) continue;
                    if (plain4(own->second)) start_plain4(own->second, v, o, in + 1, comb);
                    else if (Node* start = start_value(s, v)) gen_stmt4(start, o, in + 1, comb);
                    else unsupported(v, "four-state start value");
                }
                for (Node* c : lst(s, "Stmts")) gen_stmt4(c, o, in + 1, comb);
                if (braces) o += I + "}\n";
                return;
            }
            case OT::IfStmt:
            case OT::IfElse: {
                const std::string condition = truth4(ref1(s, "VpiCondition"));
                const bool asserts = stmt_has_concurrent_sva(s);
                o += I + "if (" + condition + ") {\n";
                if (asserts) proc_sva_conds_.push_back(condition);
                gen_branch4(ref1(s, "VpiStmt"), o, in + 1, comb);
                if (asserts) proc_sva_conds_.pop_back();
                o += I + "}";
                if (Node* e = ref1(s, "VpiElseStmt")) {
                    o += " else {\n";
                    if (asserts) proc_sva_conds_.push_back("!" + condition);
                    gen_branch4(e, o, in + 1, comb);
                    if (asserts) proc_sva_conds_.pop_back();
                    o += I + "}";
                }
                o += "\n";
                return;
            }
            case OT::CaseStmt: {
                if (stmt_has_concurrent_sva(s)) unsupported(s, "four-state concurrent assertion in a case statement");
                const int64_t ct = s->get_field_int("VpiCaseType");
                if (s->get_field_int("VpiRandType") == 2) {
                    unsupported(s, "four-state randcase weights");
                    return;
                }
                const int kind = ct == V::VpiCaseExact ? 0 : ct == V::VpiCaseZ ? 1 : ct == V::VpiCaseX ? 2 : -1;
                Node* c = ref1(s, "VpiCondition");
                const bool inside = ct == V::VpiCaseInside;
                if ((kind < 0 && !inside) || (inside && changes_state(c))) { unsupported(s, inside ? "four-state case inside of a value with side effects" : "four-state pattern case"); return; }
                SW sc = self(c);
                uint32_t W = sc.w;
                bool Sg = sc.s;
                for (Node* ci : lst(s, "Case_items"))
                    for (Node* e : lst(ci, "VpiExprs")) {
                        if (inside && e->object_type() == OT::Range) continue;
                        SW se = self(e);
                        W = std::max(W, se.w);
                        Sg = Sg && se.s;
                    }
                const int qual = get_stmt_qual(s);
                const std::string cv = tmp();
                o += I + "{ const auto " + cv + " = " + gen4(c, W, Sg) + ";\n";
                std::vector<std::pair<std::string, Node*>> arms;
                Node* def = nullptr;
                bool has_def = false;
                for (Node* ci : lst(s, "Case_items")) {
                    auto es = lst(ci, "VpiExprs");
                    if (es.empty()) { def = ref1(ci, "Stmt"); has_def = true; continue; }
                    std::string cond;
                    if (inside) {
                        Node* const test = synth_db_.create(OT::Operation);
                        test->set_int("VpiOpType", V::VpiInsideOp);
                        test->set_int("VpiSize", 1);
                        test->add_list_ref("Operands", c);
                        for (Node* e : es) test->add_list_ref("Operands", e);
                        test->file = ci->file;
                        test->line_no = ci->line_no;
                        test->column_no = ci->column_no;
                        test->parent = ci;
                        cond = truth4(test);
                    } else for (Node* e : es) {
                        if (!cond.empty()) cond += " || ";
                        cond += "vsim_rt::lv_case_match(" + cv + ", " + gen4(e, W, Sg) + ", " + std::to_string(kind) + ")";
                    }
                    arms.emplace_back(std::move(cond), ref1(ci, "Stmt"));
                }
                const bool sfull = has_attr(s, "vfe.synth_full_case.1");
                const bool spar = has_attr(s, "vfe.synth_parallel_case.1");
                const bool is_u0 = has_attr(s, "vfe.unique0.1");
                if ((qual != 0 || sfull || spar) && opts_.assertions && opts_.assert_case) {
                    const char* qkind = (sfull && spar) ? "synthesis full_case parallel_case"
                                      : sfull ? "synthesis full_case"
                                      : spar ? "synthesis parallel_case"
                                      : (qual == 2 ? "priority" : qual == 3 ? "unique0" : "unique");
                    const char* stop_s = opts_.stop_fail ? "true" : "false";
                    auto emit_case_violation4 = [&](std::string& dst, int d, bool multi = false) {
                        const std::string D = ind_s(d);
                        if (compat4()) {
                            dst += D + "if (_ctx->assertOn()) {\n";
                            if (multi && W <= 64) {
                                dst += D + "  _ctx->qualifierCaseMultiViolation(\"" + qkind + "\", \"" +
                                       cstr(s->file) + "\", " + std::to_string(s->line_no) + ", \"" + cstr(format_scope()) +
                                       "\", " + std::to_string(W) + "u, static_cast<uint64_t>(" + cv + ".a[0]), " + stop_s + ");\n";
                            } else if (W <= 64) {
                                dst += D + "  _ctx->qualifierCaseNoneViolation(\"" + qkind + "\", \"" +
                                       cstr(s->file) + "\", " + std::to_string(s->line_no) + ", \"" + cstr(format_scope()) +
                                       "\", " + std::to_string(W) + "u, static_cast<uint64_t>(" + cv + ".a[0]), " + stop_s + ");\n";
                            } else {
                                dst += D + "  _ctx->qualifierViolation(\"" + qkind + "\", \"case\", \"" +
                                       cstr(s->file) + "\", " + std::to_string(s->line_no) + ", \"" + cstr(format_scope()) + "\", " + stop_s + ");\n";
                            }
                            // Leave the process as $stop does, before a branch runs.
                            if (opts_.stop_fail)
                                dst += D + "  _finished = _aborted = true;\n" + D + "  _ctx->recordError();\n" +
                                       D + "  _ctx->gotFinish(true);\n" + D + "  throw ModelExit{};\n";
                            dst += D + "}\n";
                        } else if (opts_.stop_fail) {
                            dst += D + "_finished = _aborted = true;\n" + D + "throw ModelExit{};\n";
                        }
                    };
                    if (qual == 2 && !spar) {
                        for (size_t ai = 0; ai < arms.size(); ++ai) {
                            o += I + "  " + (ai == 0 ? "" : "else ") + "if (" + arms[ai].first + ") {\n";
                            gen_branch4(arms[ai].second, o, in + 2, comb);
                            o += I + "  }\n";
                        }
                        if (has_def) {
                            o += I + (arms.empty() ? "  {\n" : "  else {\n");
                            gen_branch4(def, o, in + 2, comb);
                            o += I + "  }\n";
                        } else {
                            if (!arms.empty()) o += I + "  else {\n";
                            emit_case_violation4(o, in + (arms.empty() ? 1 : 2));
                            if (!arms.empty()) o += I + "  }\n";
                        }
                    } else {
                        const std::string qm = tmp(), qpick = tmp();
                        o += I + "  int " + qm + " = 0, " + qpick + " = -1;\n";
                        for (size_t ai = 0; ai < arms.size(); ++ai)
                            o += I + "  if (" + arms[ai].first + ") { if (" + qpick + " < 0) " + qpick + " = " + std::to_string(ai) + "; ++" + qm + "; }\n";
                        if (qual == 1 || qual == 3 || spar) {
                            o += I + "  if (" + qm + " > 1) {\n";
                            emit_case_violation4(o, in + 2, true);
                            o += I + "  }";
                        }
                        if (!has_def && !is_u0 && (qual == 1 || qual == 2 || sfull)) {
                            o += (qual == 1 || spar) ? (" else if (" + qm + " == 0) {\n") : (I + "  if (" + qm + " == 0) {\n");
                            emit_case_violation4(o, in + 2, false);
                            o += I + "  }";
                        }
                        o += "\n";
                        for (size_t ai = 0; ai < arms.size(); ++ai) {
                            o += (ai == 0 ? I + "  if (" : " else if (") + qpick + " == " + std::to_string(ai) + ") {\n";
                            gen_branch4(arms[ai].second, o, in + 2, comb);
                            o += I + "  }";
                        }
                        if (has_def) {
                            o += arms.empty() ? (I + "  {\n") : " else {\n";
                            gen_branch4(def, o, in + 2, comb);
                            o += I + "  }";
                        }
                        if (!arms.empty() || has_def) o += "\n";
                    }
                } else {
                    for (size_t ai = 0; ai < arms.size(); ++ai) {
                        o += I + "  " + (ai == 0 ? "" : "else ") + "if (" + arms[ai].first + ") {\n";
                        gen_branch4(arms[ai].second, o, in + 2, comb);
                        o += I + "  }\n";
                    }
                    if (has_def) {
                        o += I + (arms.empty() ? "  {\n" : "  else {\n");
                        gen_branch4(def, o, in + 2, comb);
                        o += I + "  }\n";
                    }
                }
                o += I + "}\n";
                return;
            }
            case OT::ForStmt: {
                const std::string label = "_cont" + std::to_string(next_tmp_++);
                o += I + "{\n";
                for (Node* i0 : lst(s, "VpiForInitStmts")) gen_stmt4(i0, o, in + 1, comb);
                Node* c = ref1(s, "VpiCondition");
                o += I + "  for (;;) {\n";
                if (c) o += I + "    if (!" + truth4(c) + ") break;\n";
                loop_labels_.push_back(label);
                o += I + "    {\n";
                gen_loop_body(s, [&](Node* body) { gen_stmt4(body, o, in + 3, comb); });
                o += I + "    }\n";
                loop_labels_.pop_back();
                o += I + "    " + label + ":;\n";
                for (Node* i1 : lst(s, "VpiForIncStmts")) gen_stmt4(i1, o, in + 2, comb);
                o += I + "  }\n" + I + "}\n";
                return;
            }
            case OT::WhileStmt: {
                o += I + "while (" + truth4(ref1(s, "VpiCondition")) + ") {\n";
                loop_labels_.push_back("");
                gen_stmt4(ref1(s, "VpiStmt"), o, in + 1, comb);
                loop_labels_.pop_back();
                o += I + "}\n";
                return;
            }
            case OT::DoWhile: {
                o += I + "do {\n";
                loop_labels_.push_back("");
                gen_stmt4(ref1(s, "VpiStmt"), o, in + 1, comb);
                loop_labels_.pop_back();
                o += I + "} while (" + truth4(ref1(s, "VpiCondition")) + ");\n";
                return;
            }
            case OT::Repeat: {
                Node* c = ref1(s, "VpiCondition");
                const std::string n = tmp(), r = tmp();
                o += I + "{ const vsim_rt::Idx " + n + " = " + idx4(c) + ";\n";
                o += I + "  for (int64_t " + r + " = 0; !" + n + ".x && " + r + " < " + n + ".v; ++" + r + ") {\n";
                loop_labels_.push_back("");
                gen_stmt4(ref1(s, "VpiStmt"), o, in + 2, comb);
                loop_labels_.pop_back();
                o += I + "  }\n" + I + "}\n";
                return;
            }
            case OT::BreakStmt: o += I + "break;\n"; return;
            case OT::ContinueStmt:
                if (!loop_labels_.empty() && !loop_labels_.back().empty()) o += I + "goto " + loop_labels_.back() + ";\n";
                else o += I + "continue;\n";
                return;
            case OT::ReturnStmt: {
                if (!cur_fn_) { err("return outside of a function"); return; }
                if (cur_fn_->is_task || cur_fn_->is_ctor) {
                    if (ref1(s, "VpiCondition")) unsupported(s, "task cannot return a value");
                    else o += I + "return;\n";
                    return;
                }
                if (Arr* const result = cur_fn_->fixed_result) {
                    if (Node* v = ref1(s, "VpiCondition"); v && resolve_arr_expr(v) != result) assign_array4(whole_array4(result), v, false, comb, o, in, cur_scope_);
                    o += I + "return " + result->cpp + ";\n";
                } else if (Node* v = ref1(s, "VpiCondition"); v && cur_fn_->ret_str) {
                    o += I + "return " + gen_str_expr(v) + ";\n";
                } else if (v && cur_fn_->ret && cur_fn_->ret->vkind == 1) {
                    o += I + "return " + plain_store4(cur_fn_->ret, v) + ";\n";
                } else if (v) {
                    SW sv = self(v);
                    uint32_t W = std::max(sv.w, cur_fn_->rw);
                    o += I + "return " + stored4(cur_fn_, fit4(gen4(v, W, sv.s), W, false, cur_fn_->rw)) + ";\n";
                } else {
                    o += I + "return _ret;\n";
                }
                return;
            }
            case OT::Assignment:
                gen_assign4(ref1(s, "Lhs"), ref1(s, "Rhs"), s->get_field_bool("VpiBlocking"), comb, o, in, cur_scope_, cur_scope_);
                return;
            case OT::MethodTaskCall: {
                if (s == first_super(cur_fn_)) return;
                if (Cls* c = infer_cls(ref1(s, "Prefix"))) {
                    if (Fn* f = c->find_method(s->name()); f && !f->is_ctor) {
                        emit_call_stmt4(s, f, o, in, comb);
                        return;
                    }
                }
                static const std::map<std::string, std::string> writes = {{"putc", "putc_s"}, {"itoa", "itoa_s"}, {"hextoa", "hextoa_s"}, {"octtoa", "octtoa_s"}, {"bintoa", "bintoa_s"}, {"realtoa", "realtoa_s"}};
                Node* const text = ref1(s, "Prefix");
                const auto args = lst(s, "Tf_call_args");
                const auto write = writes.find(s->name());
                if (text && write != writes.end() && args.size() == (write->first == "putc" ? 2u : 1u) && is_str_expr(text)) {
                    LV4 to = parse_lv4(text);
                    to.plain = true;
                    const std::string name = tmp();
                    const SW own = self(args.back());
                    const std::string value = write->first == "realtoa" ? "std::bit_cast<uint64_t>(static_cast<double>(" + gen_real(args[0]) + "))"
                                            : write->first == "putc" ? as_i64(args[0]) + ", " + to64(known_bits(args[1], own.w, own.s), own.w)
                                            : write->first == "itoa" ? "static_cast<int32_t>(" + integer_argument(args[0]) + ")" : integer_argument(args[0]);
                    o += I + "{ std::string " + name + " = " + gen_str_expr(text) + ";\n" + I + "  vsim_rt::sv_str_" + write->second + "(" + name + ", " + value + ");\n";
                    if (to.sig) store_whole4(to.sig, name, false, comb, o, in + 1);
                    else emit_store4(to, name, false, comb, o, in + 1);
                    o += I + "}\n";
                    return;
                }
                unsupported(s,is_scope_draw(s) ? "four-state std::randomize" :
                            "four-state method task "+s->name());
                return;
            }
            case OT::TaskCall:
            case OT::FuncCall: {
                Fn* f = resolve_fn(s);
                if (!f) { unsupported(s,"four-state unresolved task "+s->name()); return; }
                emit_call_stmt4(s, f, o, in, comb);
                return;
            }
            case OT::Restrict: return;
            case OT::AssertStmt:
            case OT::Assume:
            case OT::Cover: {
                if (!opts_.assertions || never_fails(s) || std::ranges::any_of(proc_sva_items_, [&](const SvaItem& p) { return p.node == s; })) return;
                std::string guard;
                for (const auto& condition : proc_sva_conds_) guard = guard.empty() ? condition : "(" + guard + ") && (" + condition + ")";
                proc_sva_items_.push_back({s, cur_scope_, std::move(guard)});
                return;
            }
            case OT::ImmediateAssert:
            case OT::ImmediateAssume:
            case OT::ImmediateCover: {
                if (!opts_.assertions || never_fails(s)) return;
                Node* c = ref1(s, "Expr");
                if (!c || !compat4()) { unsupported(s, "four-state immediate assertion"); return; }
                const bool cover = s->object_type() == OT::ImmediateCover, assume = s->object_type() == OT::ImmediateAssume;
                const uint32_t kind = (s->get_field_int("VpiIsFinal") ? 8 : s->get_field_int("VpiIsDeferred") ? 4 : 2) << (cover ? 8 : assume ? 16 : 0);
                const std::string bit = "(" + std::to_string(kind) + "u)";
                // An unknown condition fails (16.3).
                o += I + "if (" + assertions() + ".enabled" + bit + ") {\n" + I + "  if (" + truth4(c) + ") {\n";
                if (Node* pass = ref1(s, "Stmt")) {
                    if (assert_actions()) o += I + "    if (" + assertions() + ".pass" + bit + ") {\n";
                    gen_stmt4(pass, o, in + 2, comb);
                    if (assert_actions()) o += I + "    }\n";
                }
                o += I + "  }";
                if (!cover) {
                    o += " else " + (assert_actions() ? "if (" + assertions() + ".fail" + bit + ") " : std::string()) + "{\n";
                    if (Node* fail = ref1(s, "Else_stmt")) gen_stmt4(fail, o, in + 2, comb);
                    else {
                        o += sva_default_fail_code(s, assume ? 1 : 0, I + "    ");
                        if (opts_.stop_fail) o += I + "    throw ModelExit{};\n";
                    }
                    o += I + "  }";
                }
                o += "\n" + I + "}\n";
                return;
            }
            case OT::SysTaskCall: {
                if (trace_task(s, o, I)) return;
                std::string nm = s->name();
                if (nm == "$printtimescale" && compat4()) {
                    Node* scope = cur_scope_;
                    while (scope && scope->object_type() != OT::ModuleInst) scope = scope->parent;
                    if (!scope) scope = top_node_;
                    std::string name = scope == top_node_ ? top_def_name_ : tail_name(scope->name());
                    const auto args = lst(s, "Tf_call_args");
                    if (!args.empty() && args[0] && args[0]->name() != name) {
                        unsupported(args[0], "nonlocal $printtimescale target");
                        return;
                    }
                    int unit = top_tunit_;
                    int precision = top_tprec_;
                    if (!opts_.timescale_override) read_node_timescale(scope, unit, precision);
                    o += I + "vsim_rt::sv_print(true, 'd', {vsim_rt::FmtArg::raw_str(std::string(\"Time scale of " +
                         cstr(name) + " is \") + vsim_rt::sv_timescale_str(" + std::to_string(unit) +
                         ") + \" / \" + vsim_rt::sv_timescale_str(" + std::to_string(precision) + "))});\n";
                    return;
                }
                const bool diagnostic = nm == "$error" || nm == "$fatal" || nm == "$stop";
                const bool info_msg = nm == "$info" || nm == "$warning";
                const char radix = nm.ends_with("yb") || nm.ends_with("eb") ? 'b' : nm.ends_with("yo") || nm.ends_with("eo") ? 'o' : nm.ends_with("yh") || nm.ends_with("eh") ? 'h' : 'd';
                const std::string plain_name = radix == 'd' ? nm : nm.substr(0, nm.size() - 1);
                if ((plain_name == "$display" || plain_name == "$write" || diagnostic || info_msg) && compat4()) {
                    std::string list;
                    const auto args = lst(s, "Tf_call_args");
                    // The finish number is not a format argument. $stop has
                    // no message, while $error starts with the format itself.
                    const size_t first = nm == "$stop" ? args.size() : nm == "$fatal" ? 1 : 0;
                    list = logic_format_list(args, first);
                    if (!diagnostic || !list.empty())
                        o += I + "vsim_rt::sv_print(" + BL(plain_name != "$write") + ", '" + radix + "', {" + list + "}, _ctx ? _ctx->time() : 0ULL, " + std::to_string(scope_ticks_per_unit()) + "ULL);\n";
                    if (!diagnostic) return;
                    // File names are data. A percent in a path must never
                    // consume an argument or change the diagnostic text.
                    const std::string file = s->file.empty() ? "<unknown>" : s->file;
                    const std::string message = std::string(nm == "$fatal" ? "%Fatal: " : "%Error: ")
                        + file + ":" + std::to_string(s->line_no) + ": Verilog " + nm;
                    o += I + "vsim_rt::sv_print(true, 'd', {vsim_rt::FmtArg::raw_str(\"" + cstr(message) + "\")});\n";
                    if (nm == "$error") {
                        // Record failure without terminating the process.
                        o += I + "_aborted = true;\n" + I + "_ctx->recordError();\n";
                        return;
                    }
                }
                if (nm == "$finish" || nm == "$stop" || nm == "$fatal") {
                    o += I + "_finished = true;\n";
                    if (nm != "$finish") o += I + "_aborted = true;\n";
                    if (compat4() && nm != "$finish") o += I + "_ctx->recordError();\n";
                    if (compat4()) o += I + "if (_ctx) _ctx->gotFinish(true);\n";
                    // The boundary can be startup, a clocked eval or final.
                    // Unwind nested generated calls without exiting the host.
                    o += I + "throw ModelExit{};\n";
                } else if (compat4() && (nm == "$test$plusargs" || nm == "$value$plusargs")) {
                    std::string pe = gen_plusarg4(s, nm, lst(s, "Tf_call_args"));
                    if (!pe.empty()) o += I + "(void)" + pe + ";\n";
                } else if (const auto args = lst(s, "Tf_call_args"); compat4() && nm == "$sformat" && args.size() >= 2) {
                    store_str(tgt_info(args[0]), "vsim_rt::sv_format_str({" + logic_format_list(args, 1) + "}, " + "(_ctx ? _ctx->time() : 0ULL), " + std::to_string(scope_ticks_per_unit()) + "ULL)", o, in, comb);
                } else if (compat4() && gen_io_print(nm, args, I, o, in, comb)) {
                } else if (const std::string call = io_call4(s, nm); !call.empty()) o += I + "(void)" + call + ";\n";
                else unsupported(s, "four-state system task " + nm);
                return;
            }
            case OT::Force:
            case OT::Release:
                gen_force4(s, o, in);
                return;
            case OT::DelayControl:
                unsupported(s, "procedural delay");
                return;
            default:
                err(std::string("unsupported statement ") + std::string(s->class_name()));
                return;
        }
    }

    Node* printed_enum4(Node* n) {
        const Ref named = n->object_type() == OT::RefObj ? resolve_ref(n) : Ref{};
        Node* type = n->object_type() == OT::HierPath ? enum_member_type(n) : unwrap_ts(ref1(named.sig ? named.sig->node : n, "Typespec"));
        if (n->object_type() == OT::BitSelect && !(type && type->object_type() == OT::EnumTypespec)) type = element_enum(n);
        return type && type->object_type() == OT::EnumTypespec && ts_width(type) <= 64 ? type : nullptr;
    }
    std::string is_unknown(Node* n) override {
        const SW sw = self(n);
        return "(" + gen4(n, sw.w, sw.s) + ").has_unknown()";
    }
    std::string logic_format_list(std::span<Node* const> args, size_t first) override {
        std::string list;
        const std::string format = first < args.size() && args[first]->object_type() == OT::Constant ? args[first]->get_field_string("VpiValue") : "";
        const bool pattern = format.find("%p") != std::string::npos || format.find("%0p") != std::string::npos ||
                             (first < args.size() && !format.starts_with("STRING:"));
        for (size_t i = first; i < args.size(); ++i) {
            Node* arg = args[i];
            if (!list.empty()) list += ", ";
            if (arg->object_type() == OT::Constant) {
                const auto value = arg->get_field_string("VpiValue");
                if (value.starts_with("STRING:")) {
                    list += "vsim_rt::FmtArg::str(\"" + clit(value.substr(7)) + "\"";
                    if (i == first && value.find('%') != std::string::npos && value.find_first_of("mM") != std::string::npos)
                        list += ", \"" + cstr(format_scope()) + "\"";
                    list += ")";
                    continue;
                }
            }
            if (is_real_expr(arg)) {
                list += "vsim_rt::FmtArg::real_bits(std::bit_cast<uint64_t>(static_cast<double>(" + gen_real(arg) + ")))";
                continue;
            }
            if (is_str_expr(arg)) {
                list += "vsim_rt::FmtArg::string_value(" + gen_str_expr(arg) + ")";
                continue;
            }
            if (!classes_.empty()) {
                if (Cls* type = infer_cls(arg)) {
                    if (arg->object_type() == OT::RefObj)
                        if (Sig* s = resolve_ref(arg).sig) read4(s);
                    for (Cls* c = type; c; c = c->base)
                        if (c->is_interface || !c->arr_fields.empty()) unsupported(arg, "four-state object layout");
                    if (auto text = integral_object_format(arg, type); !text.empty()) list += text;
                    else unsupported(arg, "four-state object layout");
                    continue;
                }
            }
            if (!mixed_rec_order_.empty()) {
                if (arg->object_type() == OT::BitSelect) {
                    if (Arr* a = base_of(arg).arr; a && a->elem_mixed_rec) {
                        list += mixed_record_format_expr(record_element4(arg, a), a->elem_mixed_rec, nullptr);
                        continue;
                    }
                }
                if (arg->object_type() == OT::RefObj) {
                    const Ref r = resolve_ref(arg);
                    if (r.sig && r.sig->mixed_record) {
                        list += mixed_record_format_expr(read4(r.sig), r.sig->mixed_record, r.sig);
                        continue;
                    }
                    if (r.arr && r.arr->elem_mixed_rec) {
                        note_read4(r.arr->id);
                        list += "vsim_rt::FmtArg::raw_str(" + array_text(r.arr, r.arr->cpp) + ")";
                        continue;
                    }
                }
                if (auto m = resolve_mixed_rec_access(arg); m.stored_record() && m.nested_rec) {
                    list += mixed_record_format_expr(m.expr, m.nested_rec, m.root_sig);
                    continue;
                }
            }
            const SW type = self(arg);
            if (pattern) {
                // Snapshot once for both numeric conversions and the member text.
                if (auto text = flat_record_text(pattern_type(arg), "_value", type.w, true); !text.empty()) {
                    list += "[&]() { const auto _value = " + gen4(arg, type.w, type.s) +
                            "; auto _arg = vsim_rt::fmt_logic(_value, " + BL(type.s) + "); _arg.r = " +
                            text + "; return _arg; }()";
                    continue;
                }
            }
            if (Node* const domain = pattern || format.find_first_of("sSP") != std::string::npos ? printed_enum4(arg) : nullptr) {
                list += "[&]() { auto _enum = vsim_rt::fmt_logic(" + gen4(arg, type.w, type.s) + ", " + BL(type.s) + "); if (_enum.k != vsim_rt::FmtArg::LogicBits) switch (_enum.u) { ";
                for (Node* member : lst(domain, "Enum_consts"))
                    list += "case " + lit(parse_const(member).v()) + ": _enum.enum_name = \"" + cstr(member->name()) + "\"; break; ";
                list += "default: _enum.enum_name = \"\"; } return _enum; }()";
                continue;
            }
            list += "vsim_rt::fmt_logic(" + gen4(arg, type.w, type.s) + ", " + BL(type.s) + ")";
        }
        return list;
    }

    std::string str_arg4(Node* a) {
        if (!a) return "std::string{}";
        if (a->object_type() == OT::Constant) {
            const auto value = a->get_field_string("VpiValue");
            if (value.starts_with("STRING:"))
                return "std::string(\"" + clit(value.substr(7)) + "\")";
        }
        const SW asw = self(a);
        const uint32_t w = std::max<uint32_t>(asw.w, 1u);
        if (w <= 64u)
            return "vsim_rt::sv_u64_to_str((" + gen4(a, w, self(a).s) + ").low64())";
        const uint32_t nb = (w + 7u) / 8u;
        return "[&]() -> std::string { const auto _lv = " + gen4(a, w, self(a).s) +
               "; std::string _s; _s.reserve(" + std::to_string(nb) + "u); "
               "for (uint32_t _bi = " + std::to_string(nb) + "u; _bi-- > 0;) { "
               "uint8_t _ch = 0; for (uint32_t _b = 0; _b < 8u; ++_b) { "
               "const uint32_t _p = _bi * 8u + _b; if (_p < " + std::to_string(w) + "u && !_lv.bit_b(_p) && _lv.bit_a(_p)) "
               "_ch |= static_cast<uint8_t>(1u << _b); } "
               "if (_ch) _s.push_back(static_cast<char>(_ch)); } return _s; }()";
    }

    // ---------------- files, scanning and text ----------------
    // Targets of system tasks. What reads and formats is shared with two-state models.
    std::vector<LV4> targets4_;
    TgtInfo tgt_info(Node* t) override {
        TgtInfo ti;
        if (Sig* const sig = named_sig(t); sig && plain4(sig)) {
            ti.str = sig->vkind == 2;
            ti.real = !ti.str;
            ti.sig = sig;
            ti.w = 64;
            return ti;
        }
        LV4 lv = parse_lv4(t);
        if (lv.arr && plain4(lv.arr) && !lv.slice) {
            ti.str = lv.arr->elem_is_str;
            ti.real = !ti.str;
            lv.plain = true;
        }
        ti.w = ti.real ? 64 : lv.w;
        targets4_.push_back(std::move(lv));
        ti.logic = targets4_.size();
        return ti;
    }
    void store_to4(const TgtInfo& ti, const std::string& value, std::string& o, int in, bool comb) {
        if (ti.logic) emit_store4(targets4_[ti.logic - 1], value, false, comb, o, in);
        else store_whole4(ti.sig, value, false, comb, o, in);
    }
    void store_str(const TgtInfo& ti, const std::string& se, std::string& o, int in, bool comb) override {
        store_to4(ti, ti.str ? se : ti.real ? "std::bit_cast<uint64_t>(static_cast<double>(vsim_rt::sv_pack64(" + se + ", 64)))" : "vsim_rt::sv_str_logic<" + LT(ti.w) + ">(" + se + ")", o, in, comb);
    }
    void store_scan(const TgtInfo& ti, const std::string& so, std::string& o, int in, bool comb) override {
        store_to4(ti, ti.str ? "vsim_rt::sv_so_str(" + so + ")" : ti.real ? "vsim_rt::sv_so_real(" + so + ")" : "vsim_rt::sv_so_logic<" + LT(ti.w) + ">(" + so + ")", o, in, comb);
    }
    // The array that a memory file or a binary file fills.
    Arr* memory4(Node* n) {
        Arr* const a = resolve_arr_expr(n);
        if (!a || a->akind || plain4(a) || a->elem_cls || a->elem_mixed_rec) return nullptr;
        note_read4(a->id);
        if (cur_rw_) cur_rw_->writes.insert(a->id);
        if (in_comb4_) comb_arrs_.insert(a);
        return a;
    }
    std::string gen_readmem(const std::string& fnm, std::span<Node* const> args) override {
        const auto have = [&](size_t i) {
            return i < args.size() && args[i] && !(args[i]->object_type() == OT::Operation && args[i]->get_field_int("VpiOpType") == V::VpiNullOp);
        };
        Arr* const a = args.size() >= 2 && args.size() <= 4 ? memory4(args[1]) : nullptr;
        if (!a) {
            unsupported(args.empty() ? nullptr : args[0], "four-state " + fnm + " of this target");
            return "0ULL";
        }
        const std::string T = LT(a->ew), depth = std::to_string(a->depth);
        const std::string common = "(" + str_arg(args[0]) + ", " + BL(fnm.back() == 'h') + ", " + std::to_string(a->ew) + ", " + std::to_string(a->lo) + ", " + depth + ", " +
                                   BL(have(2)) + ", " + (have(2) ? as_i64(args[2]) : "0") + ", " + BL(have(3)) + ", " + (have(3) ? as_i64(args[3]) : "0") + ", [&](int64_t _i";
        if (!fnm.starts_with("$readmem"))
            return "[&]() -> uint64_t { vsim_rt::sv_writemem" + common + ") { const auto& _x = " + a->cpp + "[static_cast<size_t>(_i)]; return std::pair(std::vector<uint64_t>(_x.a, _x.a + " +
                   T + "::N), std::vector<uint64_t>(_x.b, _x.b + " + T + "::N)); }); return 0ULL; }()";
        return "[&]() -> uint64_t { if (!vsim_rt::sv_readmem" + common + ", const std::vector<uint64_t>& _w, const std::vector<uint64_t>& _u) { if (_i < 0 || _i >= " + depth + ") return; " + T +
               " _t; std::ranges::copy(_w, _t.a); std::ranges::copy(_u, _t.b); _t.norm(); " + a->cpp + "[static_cast<size_t>(_i)] = " + stored4(a, "_t") + "; }, _ctx)) _record_task(true, true);" +
               follow4(a->id) + " return 0ULL; }()";
    }
    std::string gen_fread(std::span<Node* const> args) override {
        if (args.size() < 2) return "0ULL";
        const auto have = [&](size_t i) {
            return i < args.size() && args[i] && !(args[i]->object_type() == OT::Operation && args[i]->get_field_int("VpiOpType") == V::VpiNullOp);
        };
        const std::string fd = fdx(args[1]);
        const auto setter = [](const std::string& type, const std::string& size, const std::string& element) {
            return "auto _set = [&](int64_t _e, int _sh, int _c, bool _f) { if (_e < 0 || _e >= " + size + ") return; auto& _x = " + element + "; if (_f) _x = " + type +
                   "::zero(); _x.a[_sh / 64] |= static_cast<uint64_t>(_c) << (_sh % 64); _x.norm(); }; ";
        };
        if (Arr* const a = memory4(args[0]))
            return "[&]() -> uint64_t { " + setter(LT(a->ew), std::to_string(a->depth), a->cpp + "[static_cast<size_t>(_e)]") + "return vsim_rt::sv_fread(" + std::to_string(a->ew) + ", " +
                   std::to_string(a->lo) + ", " + std::to_string(a->depth) + ", " + fd + ", " + BL(have(2)) + ", " + (have(2) ? as_i64(args[2]) : "0") + ", " + BL(have(3)) + ", " +
                   (have(3) ? as_i64(args[3]) : "0") + ", _set); }()";
        const TgtInfo ti = tgt_info(args[0]);
        if (ti.str || ti.real) {
            unsupported(args[0], "four-state $fread into a string or real");
            return "0ULL";
        }
        std::string b = "[&]() -> uint64_t { " + LT(ti.w) + " _v; " + setter(LT(ti.w), "1", "_v") + "const uint64_t _r = vsim_rt::sv_fread(" + std::to_string(ti.w) + ", 0, 1, " + fd +
                        ", false, 0, false, 0, _set);\n  if (_r) {\n";
        store_to4(ti, "_v", b, 2, in_comb4_);
        return b + "  }\n  return _r;\n}()";
    }
    // System functions that the two-state generator makes, whose results have no unknown bits.
    std::string io_call4(Node* n, const std::string& name) {
        static const std::unordered_set<std::string> shared = {
            "$fopenr", "$fopenw", "$fopena", "$fputc", "$fopen", "$fclose", "$fflush", "$feof", "$fgetc", "$ungetc", "$ftell", "$rewind", "$frewind", "$fseek", "$ferror", "$fgets", "$fscanf", "$sscanf", "$fread",
            "$readmemb", "$readmemh", "$writememb", "$writememh", "$system", "$timeformat", "$stacktrace", "$timeunit", "$timeprecision", "$isunbounded", "$get_initial_random_seed",
            "$asserton", "$assertoff", "$assertkill", "$assertpasson", "$assertpassoff", "$assertfailon", "$assertfailoff", "$assertnonvacuouson", "$assertvacuousoff", "$assertcontrol",
            "$monitoron", "$monitoroff"};
        if (!compat4() || !(shared.contains(name) || name.starts_with("$dump") || name.starts_with("$coverage"))) return {};
        return gen_io_func(name, lst(n, "Tf_call_args"), n);
    }

    std::string gen_plusarg4(Node* n, const std::string& nm, std::span<Node* const> args) {
        if (!compat4() || args.empty() || !args[0]) {
            unsupported(n, "four-state system function " + nm);
            return {};
        }
        if (nm == "$test$plusargs") {
            return "(_ctx && _ctx->testPlusarg(" + str_arg4(args[0]) + ") ? vsim_rt::Lv<32>(1ULL) : vsim_rt::Lv<32>(0ULL))";
        }
        if (args.size() < 2 || !args[1]) {
            unsupported(n, "four-state $value$plusargs requires target argument");
            return {};
        }
        LV4 lv = parse_lv4(args[1]);
        if ((!lv.sig && !lv.arr && !lv.concat) || lv.w == 0 || lv.w > kMaxWidth ||
            (lv.sig && (lv.sig->vkind == 1 || lv.sig->vkind == 2))) {
            unsupported(n, "four-state $value$plusargs target unsupported");
            return {};
        }
        const std::string lvt = LT(lv.w);
        std::string b = "[&]() -> vsim_rt::Lv<32> {\n";
        b += "  std::string _vp_val, _vp_sp;\n";
        b += "  if (!(_ctx && _ctx->valuePlusarg(" + str_arg4(args[0]) + ", _vp_val, _vp_sp))) return vsim_rt::Lv<32>(0ULL);\n";
        b += "  " + lvt + " _vp_lv = " + lvt + "::zero();\n";
        b += "  if (_vp_sp == \"%s\") {\n";
        b += "    const size_t _n = _vp_val.size();\n";
        b += "    for (size_t _i = 0; _i < _n; ++_i) {\n";
        b += "      const size_t _byte = _n - 1u - _i;\n";
        b += "      const unsigned _ch = static_cast<unsigned char>(_vp_val[_i]);\n";
        b += "      for (unsigned _b = 0; _b < 8u; ++_b) {\n";
        b += "        const size_t _pos = _byte * 8u + _b;\n";
        b += "        if (_pos < " + std::to_string(lv.w) + "u) _vp_lv.set_bit(static_cast<int64_t>(_pos), (_ch >> _b) & 1u, 0u);\n";
        b += "      }\n";
        b += "    }\n";
        b += "    _vp_lv.norm();\n";
        b += "  } else {\n";
        b += "    vsim_rt::ScanSrc _src; _src.s = &_vp_val;\n";
        b += "    std::vector<uint32_t> _wd{" + std::to_string(lv.w) + "u};\n";
        b += "    std::vector<vsim_rt::ScanOut> _so(1);\n";
        b += "    (void)vsim_rt::sv_scan(_src, _vp_sp, _wd, _so);\n";
        b += "    for (unsigned _wi = 0; _wi < " + lvt + "::N && _wi < _so[0].w.size(); ++_wi) _vp_lv.a[_wi] = _so[0].w[_wi];\n";
        b += "    _vp_lv.norm();\n";
        b += "  }\n";
        emit_store4(lv, "_vp_lv", false, false, b, 1);
        b += "  return vsim_rt::Lv<32>(1ULL);\n}()";
        return b;
    }

    // Whether running code twice shows, apart from what it stores.
    bool acts4(const std::string& code) const {
        for (const char* mark : {"sv_print", "_ctx->recordError", "sv_rand", "sv_srandom", "sv_urandom", "ModelExit", "sv_f", "sv_strobe", "sv_monitor", "sv_system", "sv_readmem", "sv_writemem", "sv_ungetc", "sv_rewind"})
            if (code.find(mark) != std::string::npos) return true;
        return std::ranges::any_of(acting_fns_, [&](const std::string& name) { return code.find(name + "(") != std::string::npos; });
    }

    void subroutine_body4(Fn* f, std::string& body) {
        // Variables of the subroutine itself start with their values. Those of its blocks start where the block is entered.
        for (Node* v : lst(f->node, "Variables")) {
            if (const auto array = arr_by_node_.find(v); array != arr_by_node_.end()) {
                if (array->second->function_local) start_array4(array->second, f->node, body, 2, false);
                continue;
            }
            const auto own = sig_by_node_.find(v);
            if (own == sig_by_node_.end() || !own->second->local || !own->second->init || own->second->blk_init) continue;
            if (plain4(own->second)) start_plain4(own->second, v, body, 2, false);
            else if (Node* start = start_value(f->node, v)) gen_stmt4(start, body, 2, false);
            else unsupported(v, "four-state start value");
        }
        gen_stmt4(ref1(f->node, "Stmt"), body, 2, false);
    }

    static std::string function_name4(Fn* f) {
        return f->owner_cls ? "_method_" + f->owner_cls->cpp + "_" + f->cpp : f->cpp;
    }

    void gen_fn4(Fn* f) {
        if (fn_started4_.count(f)) return;
        fn_started4_.insert(f);
        Fn* save_fn = cur_fn_;
        Node* save_scope = cur_scope_;
        f->rwset = {};
        RW* const save_rw = std::exchange(cur_rw_, &f->rwset);
        auto save_labels = std::move(loop_labels_);
        loop_labels_.clear();
        cur_fn_ = f;
        const bool save_continuous = std::exchange(continuous4_, false);
        cur_scope_ = f->node;
        std::string body;
        auto* cls = std::exchange(cur_cls_, f->owner_cls);
        subroutine_body4(f, body);
        cur_cls_ = cls;
        std::string c = "  " + (f->is_task ? "void" : result4(f)) + " " + function_name4(f) + "(";
        if (f->owner_cls) c += "const std::shared_ptr<" + f->owner_cls->cpp + ">& _object";
        for (size_t i = 0; i < f->params.size(); ++i) {
            if (i || f->owner_cls) c += ", ";
            const auto type = f->params[i]->parr ? array_type4(f->params[i]->parr) : type4(f->params[i]);
            // A body that assigns its input works on a copy.
            const Sig* const p = f->params[i];
            const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
            const bool copied = p->parr ? f->rwset.writes.contains(p->parr->id) ||
                                         std::ranges::find(f->param_dirs, 4) != f->param_dirs.end()
                                        : f->is_task || f->rwset.writes.contains(p->id) || writes_name(body, p->cpp);
            if (p->is_static_formal) c += "const " + type + "& _in" + std::to_string(i);
            else if (p->is_scalar_ref) c += ref_type4(p) + " " + p->cpp;
            else c += (dir != 1 ? type + "& " : copied ? type + " " : "const " + type + "& ") + p->cpp;
        }
        c += ") {\n";
        if (f->owner_cls) c += "    [[maybe_unused]] auto* _g_top = this;\n" + object_fields4(f->owner_cls);
        // The arguments of a static task keep their values between calls. The caller reads its outputs from there.
        for (size_t i = 0; i < f->params.size(); ++i) {
            const Sig* const p = f->params[i];
            if (!p->is_static_formal) continue;
            c = "  " + LT(p->w) + " " + p->cpp + " = " + initv(p) + ";\n" + c;
            if (i >= f->param_dirs.size() || f->param_dirs[i] != 2) c += "    " + p->cpp + " = _in" + std::to_string(i) + ";\n";
        }
        if (f->fixed_result) c += "    " + result4(f) + " " + f->fixed_result->cpp + "(" + std::to_string(f->fixed_result->depth) + "u, " + initv(f->fixed_result) + ");\n";
        else if (!f->is_task && result4(f) != LT(f->rw)) c += "    " + result4(f) + " _ret{};\n";
        else if (!f->is_task) c += "    " + LT(f->rw) + " _ret = " + LT(f->rw) + (two_state4(f) ? "::zero();\n" : "::allx();\n");
        for (Sig* l : f->locals) c += "    " + type4(l) + " " + l->cpp + " = " + initv(l) + ";\n";
        c += body;
        if (!f->is_task) c += "    return " + (f->fixed_result ? f->fixed_result->cpp : std::string("_ret")) + ";\n";
        c += "  }\n";
        fn_code4_.emplace_back(f, std::move(c));
        if (acts4(body)) acting_fns_.insert(f->cpp);
        cur_fn_ = save_fn;
        continuous4_ = save_continuous;
        cur_rw_ = save_rw;
        cur_scope_ = save_scope;
        loop_labels_ = std::move(save_labels);
    }

    // ---------------- items ----------------
    std::string driver_index(Node* node, Sig*& sig) override {
        const LV4 lv = parse_lv4(node);
        if (lv.w == 1) sig = lv.sig;
        return lv.slice ? "vsim_rt::lv_index(" + lv.lo + ")" : "0";
    }
    std::string driver_bit(Sig* s, bool force) override {
        if (force && !s->forced) return "0u";
        return (force ? forced_bits4(s) : read4(s)) + ".bit_a(_g_bit)";
    }
    std::string count_sample(const DriverSample& d) override {
        // (a,b) is (0,1) for Z and (1,1) for X. A highz strength
        // also disconnects a driver for the corresponding polarity.
        return "{ const unsigned a = " + driver_bit(d.value, false) + ", b = " + read4(d.value) +
            ".bit_b(_g_bit); if (b) { if (a && " + (d.s0 != 1 || d.s1 != 1 ? "true" : "false") +
            ") ++_g_count[2]; } else if (a ? " + (d.s1 != 1 ? "true" : "false") + " : " +
            (d.s0 != 1 ? "true" : "false") + ") ++_g_count[a]; } ";
    }
    void driver_output(Node* n, const std::string& value, std::string& body) override {
        const auto lv = parse_lv4(n);
        if ((!lv.sig && !lv.arr && !lv.concat) || (lv.sig && (lv.sig->vkind || lv.sig->is_net)))
            return unsupported(n, "$countdrivers output must be an integral variable");
        emit_store4(lv, LT(lv.w) + "(" + value + ")", false, in_comb4_, body, 1);
    }

    // The value of a net from all its drivers and their strengths (28.12).
    void gen_net4(const ResolvedNet& net, std::string& o) {
        Sig* const s = net.sig;
        Node* const saved = cur_scope_;
        // Bits with a driver of their own are resolved and stored by themselves.
        const uint32_t base = net.part ? net.drivers.front().lo : 0, W = net.part ? net.drivers.front().w : s->w;
        std::string list;
        const auto sampled = sampled_drivers_.find(s);
        size_t index = 0;
        for (const NetDriver& d : net.drivers) {
            cur_scope_ = d.scope;
            std::string value;
            if (d.pull) value = LT(d.w) + (d.pull > 0 ? "::ones()" : "::zero()");
            else if (d.prim) value = gen_prim_rhs4(d.prim, d.scope);
            else {
                const SW own = self(d.rhs);
                const uint32_t w = std::max(d.ctx_w, own.w);
                value = is_real_expr(d.rhs) ? rounded4(d.rhs, w) : gen4(d.rhs, w, own.s);
                if (d.src_lo || d.w != w) value = "(" + value + ").template slice<" + std::to_string(d.w) + ">(" + std::to_string(d.src_lo) + ")";
            }
            if (d.lo != base || d.w != W) value = LT(W) + "::allz().put(" + std::to_string(d.lo - base) + ", " + value + ")";
            if (sampled != sampled_drivers_.end()) {
                LV4 target;
                target.w = W;
                target.sig = sampled->second[index++].value;
                emit_store4(target, value, false, true, o, 2);
                value = read4(target.sig);
            }
            const auto rank = [&](uint8_t code) { return std::to_string(d.pull && (code == 0 || code == 64) ? 5 : strength_rank(code)); };
            list += (list.empty() ? "" : ", ") + ("{" + value + ", " + rank(d.s0) + ", " + rank(d.s1) + "}");
        }
        cur_scope_ = saved;
        const int kind = s->net_type == V::VpiWand || s->net_type == V::VpiTriAnd ? 1 : s->net_type == V::VpiWor || s->net_type == V::VpiTriOr ? 2 : 0;
        LV4 to;
        to.sig = s;
        to.w = W;
        to.slice = net.part;
        to.lo = "vsim_rt::lv_idx_const(" + std::to_string(base) + ")";
        emit_store4(to, "vsim_rt::lv_net<" + std::to_string(W) + ">({" + list + "}, " + std::to_string(kind) + ")", false, true, o, 2);
    }

    int watch_id4(Node* expr, Node* scope) {
        Node* const save = std::exchange(cur_scope_, scope);
        std::pair<std::string, std::string> watch;
        if (is_str_expr(expr)) watch = {"std::string", gen_str_expr(expr)};
        else if (is_real_expr(expr)) watch = {"uint64_t", real_store_expr(false, gen_real(expr))};
        else if (const auto array = array4(expr); array && !resolve_fixed_subarray(expr)) watch = {"std::vector<" + type4(array->arr) + ">", array->arr->cpp};
        else {
            const SW s = self(expr);
            watch = {LT(s.w), gen4(expr, s.w, s.s)};
        }
        cur_scope_ = save;
        const auto [at, added] = watch_ids4_.try_emplace(watch.second, static_cast<int>(watch4_.size()));
        if (added) watch4_.push_back(std::move(watch));
        return at->second;
    }
    static std::string differs4(const std::string& type, const std::string& now, const std::string& before) {
        if (type.starts_with("vsim_rt::Lv<")) return "!" + now + ".same(" + before + ")";
        if (type.starts_with("std::vector<vsim_rt::Lv<"))
            return "!std::ranges::equal(" + now + ", " + before + ", [](const auto& x, const auto& y) { return x.same(y); })";
        return now + " != " + before;
    }

    // Combinational logic that must not run again without a change: it prints, or uses its own last result. What it
    // stores itself doesn't wake it.
    std::string on_change4(Item& it, const std::string& body) {
        const std::string id = std::to_string(item_ids4_.try_emplace(&it, item_ids4_.size()).first->second);
        std::string test = "!_ran" + id, keep;
        kept4_ += "  bool _ran" + id + " = false;\n";
        const auto watch = [&](int key, const std::string& type, const std::string& name) {
            const std::string last = "_was" + id + "_" + std::to_string(key);
            kept4_ += "  " + type + " " + last + "{};\n";
            test += " || " + differs4(type, name, last);
            keep += "        " + last + " = " + name + ";\n";
        };
        for (const auto& s : sigs_) if (!s->local && it.rw.reads.contains(s->id)) watch(s->id, type4(s.get()), s->cpp);
        for (const auto& a : arrs_) if (it.rw.reads.contains(a->id) && !lasts_one_call4(a.get())) watch(a->id, "std::vector<" + type4(a.get()) + ">", a->cpp);
        return "      if (" + test + ") {\n        _ran" + id + " = true;\n" + body + keep + "      }\n";
    }

    int edge_id4(Node* expr, Node* scope) {
        Node* save = cur_scope_;
        cur_scope_ = scope;
        SW s = self(expr);
        std::string c = "vsim_rt::lv_edge(" + gen4(expr, s.w, s.s) + ")";
        cur_scope_ = save;
        auto it = edge_ids4_.find(c);
        if (it != edge_ids4_.end()) return it->second;
        const int id = static_cast<int>(edge_code4_.size());
        edge_code4_.push_back(c);
        edge_ids4_[c] = id;
        return id;
    }

    std::string gen_prim_rhs4(Node* pr, Node* rscope) {
        if (!pr) return "vsim_rt::Lv<1>::allx()";
        Node* save_sc = cur_scope_;
        cur_scope_ = rscope;
        const auto terms = ordered_prim_terms(pr);
        auto term_lv1 = [&](Node* t) -> std::string {
            Node* e = t ? ref1(t, "Expr") : nullptr;
            if (!e) return "vsim_rt::Lv<1>::allz()";
            SW sw = self(e);
            const uint32_t w = std::max<uint32_t>(sw.w, 1);
            return fit4(gen4(e, w, sw.s), w, false, 1);
        };
        if (pr->object_type() == OT::Gate) {
            std::string kind = tail_name(pr->def_name());
            for (char& ch : kind) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            if (kind == "and" || kind == "nand" || kind == "or" || kind == "nor" || kind == "xor" || kind == "xnor") {
                if (terms.size() < 2) {
                    unsupported(pr, "four-state gate primitive requires output and inputs");
                    cur_scope_ = save_sc;
                    return "vsim_rt::Lv<1>::allx()";
                }
                const char* fn = (kind == "and" || kind == "nand") ? "vsim_rt::lv_and"
                               : (kind == "or" || kind == "nor")   ? "vsim_rt::lv_or"
                                                                   : "vsim_rt::lv_xor";
                const bool inv = (kind == "nand" || kind == "nor" || kind == "xnor");
                std::string expr = term_lv1(terms[1]);
                for (size_t i = 2; i < terms.size(); ++i)
                    expr = std::string(fn) + "(" + expr + ", " + term_lv1(terms[i]) + ")";
                if (inv) expr = "vsim_rt::lv_not(" + expr + ")";
                else if (terms.size() == 2) expr = "vsim_rt::lv_buf1(" + expr + ")";
                cur_scope_ = save_sc;
                return expr;
            }
            if (kind == "buf" || kind == "not") {
                if (terms.size() < 2) {
                    unsupported(pr, "four-state buf/not primitive requires at least two terminals");
                    cur_scope_ = save_sc;
                    return "vsim_rt::Lv<1>::allx()";
                }
                std::string expr = kind == "not"
                    ? ("vsim_rt::lv_not(" + term_lv1(terms.back()) + ")")
                    : ("vsim_rt::lv_buf1(" + term_lv1(terms.back()) + ")");
                cur_scope_ = save_sc;
                return expr;
            }
            if (kind == "bufif0" || kind == "bufif1" || kind == "notif0" || kind == "notif1" ||
                kind == "nmos" || kind == "pmos" || kind == "rnmos" || kind == "rpmos") {
                if (terms.size() != 3) {
                    unsupported(pr, "four-state tristate gate requires 3 terminals");
                    cur_scope_ = save_sc;
                    return "vsim_rt::Lv<1>::allx()";
                }
                const std::string fn = (kind == "nmos" || kind == "rnmos") ? "bufif1"
                                     : (kind == "pmos" || kind == "rpmos") ? "bufif0"
                                                                           : kind;
                std::string expr = "vsim_rt::lv_" + fn + "(" + term_lv1(terms[1]) + ", " + term_lv1(terms[2]) + ")";
                cur_scope_ = save_sc;
                return expr;
            }
            if (kind == "pullup" || kind == "pulldown") {
                cur_scope_ = save_sc;
                return kind == "pullup" ? "vsim_rt::Lv<1>(1ULL)" : "vsim_rt::Lv<1>::zero()";
            }
            unsupported(pr, "four-state gate primitive " + kind);
            cur_scope_ = save_sc;
            return "vsim_rt::Lv<1>::allx()";
        }
        if (pr->object_type() == OT::Udp) {
            Node* def = ref1(pr, "Udp_defn");
            if (!def) {
                if (auto dit = udp_defns_.find(tail_name(pr->def_name())); dit != udp_defns_.end()) def = dit->second;
            }
            if (!def) {
                unsupported(pr, "unresolved four-state UDP " + pr->def_name());
                cur_scope_ = save_sc;
                return "vsim_rt::Lv<1>::allx()";
            }
            if (def->get_field_int("VpiPrimType") != 1) {
                unsupported(pr, "four-state sequential UDP " + def->def_name());
                cur_scope_ = save_sc;
                return "vsim_rt::Lv<1>::allx()";
            }
            if (terms.size() < 2) {
                unsupported(pr, "four-state UDP requires output and input terminals");
                cur_scope_ = save_sc;
                return "vsim_rt::Lv<1>::allx()";
            }
            const size_t nin = terms.size() - 1;
            std::string lam = "[&]() -> vsim_rt::Lv<1> { ";
            for (size_t i = 0; i < nin; ++i)
                lam += "const vsim_rt::Lv<1> _u" + std::to_string(i) + " = " + term_lv1(terms[i + 1]) + "; ";
            for (Node* row : lst(def, "Table_entrys")) {
                const std::string v = row->get_field_string("VpiValue");
                const size_t colon = v.find(':');
                const size_t colon2 = (colon == std::string::npos) ? std::string::npos : v.find(':', colon + 1);
                if (colon == std::string::npos || colon2 != std::string::npos) {
                    unsupported(row, "four-state combinational UDP table row syntax");
                    cur_scope_ = save_sc;
                    return "vsim_rt::Lv<1>::allx()";
                }
                const std::string lhs_part = v.substr(0, colon);
                const std::string rhs_part = v.substr(colon + 1);
                std::vector<char> syms;
                size_t p = 0;
                while (p <= lhs_part.size()) {
                    const size_t comma = lhs_part.find(',', p);
                    const std::string tok = comma == std::string::npos ? lhs_part.substr(p) : lhs_part.substr(p, comma - p);
                    if (tok.empty()) {
                        unsupported(row, "invalid four-state UDP table input symbol");
                        cur_scope_ = save_sc;
                        return "vsim_rt::Lv<1>::allx()";
                    }
                    syms.push_back(tok[0]);
                    if (comma == std::string::npos) break;
                    p = comma + 1;
                }
                if (syms.size() != nin || rhs_part.empty()) {
                    unsupported(row, "four-state UDP table terminal count mismatch");
                    cur_scope_ = save_sc;
                    return "vsim_rt::Lv<1>::allx()";
                }
                const char outc = rhs_part[0];
                const std::string out_val = (outc == '1') ? "vsim_rt::Lv<1>(1ULL)"
                    : (outc == '0') ? "vsim_rt::Lv<1>::zero()"
                                    : "vsim_rt::Lv<1>::allx()";
                lam += "if (";
                for (size_t i = 0; i < nin; ++i) {
                    if (i) lam += " && ";
                    lam += "vsim_rt::lv_udp_match_sym(_u" + std::to_string(i) + ", '" + std::string(1, syms[i]) + "')";
                }
                lam += ") return " + out_val + "; ";
            }
            lam += "return vsim_rt::Lv<1>::allx(); }()";
            cur_scope_ = save_sc;
            return lam;
        }
        cur_scope_ = save_sc;
        return "vsim_rt::Lv<1>::allx()";
    }

    void emit_prim_item4(Item& it) {
        Node* pr = it.prim;
        if (!pr) return;
        const auto terms = ordered_prim_terms(pr);
        const std::string rhs = gen_prim_rhs4(pr, it.rscope);
        std::string kind = tail_name(pr->def_name());
        for (char& ch : kind) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        const bool multi_out = (pr->object_type() == OT::Gate) && (kind == "buf" || kind == "not" || kind == "pullup" || kind == "pulldown");
        const size_t n_out = !multi_out ? 1 : (kind == "pullup" || kind == "pulldown") ? terms.size() : (terms.size() > 1 ? terms.size() - 1 : 0);
        if (n_out == 0 || terms.size() < n_out) {
            unsupported(pr, "primitive missing output terminal");
            return;
        }
        Node* save_sc = cur_scope_;
        cur_scope_ = it.lscope;
        for (size_t i = 0; i < n_out; ++i) {
            Node* lhs = terms[i] ? ref1(terms[i], "Expr") : nullptr;
            if (!lhs) {
                unsupported(pr, "missing four-state primitive output terminal");
                continue;
            }
            LV4 lv = parse_lv4(lhs);
            emit_store4(lv, fit4(rhs, 1, false, lv.w), false, true, it.code, 2);
        }
        cur_scope_ = save_sc;
    }

    void gen_item4(Item& it) {
        in_comb4_ = it.k == IK::Cont || it.k == IK::Bind || it.k == IK::Comb;
        continuous4_ = it.k == IK::Cont || it.k == IK::Bind;
        it.code.clear();
        it.edge_use.clear();
        cur_rw_ = nullptr;
        cur_scope_ = it.lscope;
        cur_fn_ = nullptr;
        if (it.net >= 0) {
            gen_net4(nets_[static_cast<size_t>(it.net)], it.code);
            return;
        }
        loop_labels_.clear();
        switch (it.k) {
            case IK::Cont:
                if (it.prim && it.extra_drivers.empty() && !it.lhs) {
                    emit_prim_item4(it);
                    break;
                }
                if (it.lhs && it.lhs->object_type() == OT::RefObj && !resolve_arr_expr(it.lhs)) {
                    LV4 lv = parse_lv4(it.lhs);
                    if (!lv.concat && lv.sig && lv.sig->is_net && !lv.sig->local && lv.sig->vkind == 0) {
                        const int nt = lv.sig->net_type;
                        const bool is_tri = (nt == V::VpiTri0 || nt == V::VpiTri1);
                        if (!it.extra_drivers.empty() || is_tri) {
                            std::vector<std::pair<Node*, Node*>> drivers;
                            drivers.emplace_back(it.prim ? it.prim : it.rhs, it.rscope);
                            for (const auto& ed : it.extra_drivers) drivers.push_back(ed);
                            Node* save_sc = cur_scope_;
                            std::string list;
                            for (size_t di = 0; di < drivers.size(); ++di) {
                                Node* dn = drivers[di].first;
                                Node* ds = drivers[di].second ? drivers[di].second : it.rscope;
                                std::string dv;
                                if (dn && (dn->object_type() == OT::Gate || dn->object_type() == OT::Udp)) {
                                    dv = fit4(gen_prim_rhs4(dn, ds), 1, false, lv.w);
                                } else {
                                    cur_scope_ = ds;
                                    SW rs = self(dn);
                                    uint32_t W = std::max(lv.w, rs.w);
                                    dv = gen4(dn, W, rs.s);
                                    if (W > lv.w) dv = fit4(dv, W, false, lv.w);
                                }
                                if (di) list += ", ";
                                list += dv;
                            }
                            cur_scope_ = save_sc;
                            const char* fn = (nt == V::VpiWor || nt == V::VpiTriOr)  ? "lv_resolve_wor"
                                           : (nt == V::VpiWand || nt == V::VpiTriAnd) ? "lv_resolve_wand"
                                           : (nt == V::VpiTri0)                       ? "lv_resolve_tri0"
                                           : (nt == V::VpiTri1)                       ? "lv_resolve_tri1"
                                                                                      : "lv_resolve_wire";
                            emit_store4(lv, std::string("vsim_rt::") + fn + "<" + std::to_string(lv.w) + ">({" + list + "})",
                                        false, true, it.code, 2);
                            break;
                        }
                    }
                }
                if (it.prim) {
                    LV4 lv = parse_lv4(it.lhs);
                    emit_store4(lv, fit4(gen_prim_rhs4(it.prim, it.rscope), 1, false, lv.w), false, true, it.code, 2);
                    break;
                }
                [[fallthrough]];
            case IK::Bind:
                gen_assign4(it.lhs, it.rhs, true, true, it.code, 2, it.lscope, it.rscope);
                break;
            case IK::Comb: {
                it.rw = {};
                cur_rw_ = &it.rw;
                std::string body;
                gen_stmt4(it.body, body, 3, true);
                cur_rw_ = nullptr;
                const bool feedback = std::ranges::any_of(it.rw.reads, [&](int id) { return it.rw.writes.contains(id); });
                it.acts = acts4(body);
                // After a release, a variable keeps the value until something that the logic reads changes.
                const bool releases = std::ranges::any_of(sigs_, [&](const auto& s) { return s->forced && it.rw.writes.contains(s->id); });
                it.runs_once = it.acts || feedback || releases;
                const char* const begin = it.waits_first || it.acts ? "    if (_started) {\n" : "    {\n";
                it.code += begin + (it.runs_once ? on_change4(it, body) : body) + "    }\n";
                break;
            }
            case IK::Seq:
                for (auto& e : it.edges) it.edge_use.emplace_back(edge_id4(e.second, it.lscope), e.first);
                it.chg_use.clear();
                for (Node* n : it.chg_nodes) it.chg_use.push_back(watch_id4(n, it.lscope));
                it.guard4.clear();
                if (it.iff) {
                    cur_scope_ = it.lscope;
                    it.guard4 = truth4(it.iff);
                    cur_scope_ = it.rscope;
                }
                it.seq_hists.clear();
                clocked4_ = &it;
                gen_stmt4(it.body, it.code, 2, false);
                clocked4_ = nullptr;
                sample_histories4(it);
                break;
            case IK::Periodic:
                unsupported(it.body, "four-state periodic process");
                break;
            case IK::Initial: {
                // Share literal conversion, slot ordering and missed-deadline
                // checks with Gen. Keep nested suspension points unsupported.
                StartupSlot slot{};
                auto append = [&](Node* stmt) {
                    while (stmt && stmt->object_type() == OT::DelayControl) {
                        // With --no-timing a delay does not suspend, as in two-state mode.
                        if (!opts_.allow_delays && !opts_.require_executable_timing) {
                            stmt = ref1(stmt, "Stmt");
                            continue;
                        }
                        if (!advance_startup(stmt, slot) || slot.second) {
                            unsupported(stmt, "four-state procedural delay requires positive literal ticks");
                            return;
                        }
                        has_delay_ = true;
                        stmt = ref1(stmt, "Stmt");
                    }
                    if (!slot.first) gen_stmt4(stmt, it.code, 2, false);
                    else {
                        std::string body;
                        gen_stmt4(stmt, body, 3, false);
                        startup_[slot].push_back("      {\n" + body + "      }\n");
                    }
                };
                if (persistent_startup_block(it.body))
                    for (Node* stmt : lst(it.body, "Stmts")) append(stmt);
                else append(it.body);
                break;
            }
            case IK::Final:
                gen_stmt4(it.body, it.code, 2, false);
                break;
        }
    }

    void gen_all4() {
        startup_.clear();
        has_delay_ = false;
        edge_code4_.clear();
        edge_ids4_.clear();
        fn_started4_.clear();
        virtual_slots4_.clear();
        fn_code4_.clear();
        acting_fns_.clear();
        watch4_.clear();
        watch_ids4_.clear();
        kept4_.clear();
        forces4_.clear();
        static_outputs4_.clear();
        for (auto& it : items_) gen_item4(*it);
    }

    // The start value of a fixed array of packed elements: a pattern with an item per element, or one value for all.
    bool fixed_array_start4(Arr* a, Node* scope, std::string& o) {
        Node* value = a->init;
        if (!value || a->akind || a->elem_is_event || a->elem_cls) return false;
        Node* const saved = std::exchange(cur_scope_, scope);
        const auto element = [&](Node* item) {
            if (a->elem_mixed_rec) return record_value4(a->elem_mixed_rec, item);
            if (plain4(a)) return a->elem_is_str ? gen_str_expr(item) : real_store_expr(a->elem_is_shortreal, gen_real(item));
            const SW sw = self(item);
            const uint32_t W = std::max(a->ew, sw.w);
            return stored4(a, fit4(gen4(item, W, sw.s), W, false, a->ew));
        };
        const std::pair<int64_t, int64_t> single{a->left, a->right};
        const auto bounds = a->fixed_bounds.empty() ? std::span(&single, 1) : std::span<const std::pair<int64_t, int64_t>>(a->fixed_bounds);
        std::vector<Node*> items;
        bool known = true;
        if (value->object_type() == OT::Constant)
            o += "    std::fill(" + a->cpp + ".begin(), " + a->cpp + ".end(), " + element(value) + ");\n";
        else if (value->object_type() == OT::Operation && flatten_fixed_pattern(value, bounds, 0, items) && static_cast<int64_t>(items.size()) == a->depth)
            for (size_t i = 0; i < items.size(); ++i)
                o += "    " + a->cpp + "[" + std::to_string(map_fixed_ordinal_to_slot(bounds, static_cast<int64_t>(i))) + "] = " + element(items[i]) + ";\n";
        else known = false;
        cur_scope_ = saved;
        return known;
    }

    void gen_init4() {
        std::string o;
        cur_rw_ = nullptr;
        cur_fn_ = nullptr;
        for (const auto& [array, scope] : arr_inits_)
            if (literal_table(array) && !fixed_array_start4(array, scope, o)) unsupported(array->init, "four-state constant table");
        for (const auto& s : sigs_)
            if (s->mixed_record && !s->local && !s->init && s->node)
                emit_mixed_record_defaults(s->cpp, s->mixed_record, s->node->parent, o, "    ");
        for (Node* v : init_exprs_) {
            auto it = sig_by_node_.find(v);
            if (it == sig_by_node_.end()) continue;
            Sig* s = it->second;
            cur_scope_ = v->parent;
            if (plain4(s)) {
                o += "    " + s->cpp + " = " + plain_store4(s, s->init) + ";\n";
                continue;
            }
            SW sw = self(s->init);
            uint32_t W = std::max(s->w, sw.w);
            std::string val = gen4(s->init, W, sw.s);
            if (W > s->w) val = fit4(val, W, false, s->w);
            o += "    " + s->cpp + " = " + val + ";\n";
        }
        for (const auto& [array, scope] : arr_inits_)
            if (!literal_table(array) && !fixed_array_start4(array, scope, o)) unsupported(array->init, "four-state array start value");
        for (const auto& sp : sigs_) {
            if (!sp->local && sp->is_net && !sp->init && sp->vkind == 0 && !driven_cont_sigs_.contains(sp->id)) {
                if (sp->net_type == V::VpiTri0)
                    o += "    " + sp->cpp + " = " + LT(sp->w) + "::zero();\n";
                else if (sp->net_type == V::VpiTri1)
                    o += "    " + sp->cpp + " = " + LT(sp->w) + "::ones();\n";
            }
        }
        for (const auto& s : sigs_) if (!s->local && s->forced) o += "    " + unforced4(s.get()) + " = " + s->cpp + ";\n";
        init_code4_ = o;
    }

    // ---------------- assembly ----------------
    // What the two-state generator's expressions use.
    static std::string plain_helpers() {
        return "  static int64_t vsim_sext(uint64_t v, unsigned w) { return w == 0u || w >= 64u ? static_cast<int64_t>(v) : static_cast<int64_t>(v << (64u - w)) >> (64u - w); }\n"
               "  static uint64_t vsim_shl(uint64_t a, uint64_t s) { return s >= 64u ? 0ULL : a << s; }\n"
               "  static uint64_t vsim_shr(uint64_t a, uint64_t s) { return s >= 64u ? 0ULL : a >> s; }\n"
               "  template <class T> static uint64_t vsim_ard(const std::vector<T>& a, int64_t i, int64_t lo) { const uint64_t k = static_cast<uint64_t>(i) - static_cast<uint64_t>(lo); return k < a.size() ? a[k] : 0ULL; }\n"
               "  template <class T> static T vsim_ard_w(const std::vector<T>& a, int64_t i, int64_t lo) { const uint64_t k = static_cast<uint64_t>(i) - static_cast<uint64_t>(lo); return k < a.size() ? a[k] : T{}; }\n";
    }
    bool vpi4() const { return opts_.emit_vpi || opts_.emit_trace; }
    bool compat4() const { return opts_.verilator_compat || vpi4(); }

    std::string compat_members4() {
        std::string o;
        o += "  // ---- Verilator-compatible model API ----\n";
        o += "  VerilatedContext* _ctx = nullptr;\n";
        o += "  VerilatedContext* contextp() const { return _ctx; }\n";
        o += "  struct _VlSymsp {\n"
             "    VerilatedContext* _ctx = nullptr;\n"
             "    VerilatedContext* contextp() const { return _ctx; }\n"
             "  } _vlSymsp_obj;\n"
             "  _VlSymsp* vlSymsp = &_vlSymsp_obj;\n";
        if (has_delay_) o += startup_members();
        else o += "  bool eventsPending() const { return false; }\n"
                  "  uint64_t nextTimeSlot() const { return ~0ULL; }\n";
        o += "  void _record_task(bool error, bool halt) {\n    if (error) { _aborted = true; _ctx->recordError(); }\n"
             "    if (halt) { _finished = true; _ctx->gotFinish(true); throw ModelExit{}; }\n  }\n";
        o += "  void eval_step() { eval(); }\n  void eval_end_step() {}\n";
        if (!vpi4()) return o;
        o += "  void trace(VerilatedVcdC* tfp, int = 99) { if (tfp) tfp->attach(&vsim_rt::Runtime::instance(), this, sizeof *this); }\n";
        o += "  void _register_vpi(const char* nm) {\n    auto& rt = vsim_rt::Runtime::instance();\n";
        o += "    rt.attach(_ctx, [this] { eval(); }, this, \"" + cstr(opts_.vpi_product) + "\");\n    rt.model_name = nm ? nm : \"\";\n";
        Registrations names;
        for (const ScopeMeta& sm : scope_meta_)
            names.next() += "    rt.add_scope(\"" + cstr(sm.name) + "\", \"" + cstr(sm.def) + "\", " + std::to_string(sm.parent) + (sm.pkg ? ", true, " : ", false, ") + std::to_string(sm.timeunit) + ", " + std::to_string(sm.timeprec) + ");\n";
        for (auto& s : sigs_) {
            if (s->local || s->sv_name.empty() || s->mixed_record || s->vkind == 3) continue;
            const std::string value = s->vkind == 2 ? "nullptr" : "static_cast<void*>(&this->" + s->cpp + (s->vkind == 1 ? ")" : ".a[0])");
            names.next() += "    rt.add_sig(" + std::to_string(s->scope_idx) + ", \"" + cstr(s->sv_name) + "\", " + value + ", " +
                 std::to_string(s->w) + ", " + std::to_string(s->dir) + ", " + BL(s->sgn) + ", " + std::to_string(s->left_range) + ", " +
                 std::to_string(s->right_range) + ", " + BL(s->has_range) + (plain4(s.get()) ? ", nullptr);\n" : ", static_cast<void*>(&this->" + s->cpp + ".b[0]));\n");
            register_packed_ranges(names, s.get());
            if (opts_.emit_vpi && s->forced && s->is_net) {
                const std::string mask = forced_bits4(s.get()), held = forced_value4(s.get()), val = "this->" + s->cpp;
                const bool flat = host_only_nets_.contains(s.get());
                if (flat)
                    names.group += "    rt.net_forces[rt.sigs.back().ptr].capture = [this] { if (!" + mask + ".any_one()) " + unforced4(s.get()) + " = " + val + "; };\n";
                names.group += "    rt.net_forces[rt.sigs.back().ptr].apply = [this](int _op, int64_t _bit, uint32_t _count) {\n";
                if (s->w > 64)
                    names.group += "      if (_op == vpiNoDelay) {\n"
                        "        vsim_rt::restore_forced_words(" + val + ".a, " + mask + ".a, " + held + ".a, _bit, _count);\n"
                        "        vsim_rt::restore_forced_words(" + val + ".b, " + mask + ".a, " + held + ".b, _bit, _count); return; }\n";
                else
                    names.group += "      if (_op == vpiNoDelay) { " + val + " = vsim_rt::lv_under(" + val + ", " + mask + ", " + held + "); return; }\n";
                names.group +=
                    "      auto _bits = " + LT(s->w) + "::ones();\n"
                    "      if (_bit >= 0) { _bits = " + LT(s->w) + "::zero(); for (uint32_t _i = 0; _i < _count; ++_i) _bits.set_bit(_bit + _i, 1, 0); }\n"
                    "      _unfollow" + std::to_string(s->id) + "(_bits);\n";
                if (flat) names.group += "      const bool _was = " + mask + ".any_one();\n"
                                         "      if (!_was && _op == vpiReleaseFlag) return;\n";
                names.group += "      if (_op == vpiForceFlag) {\n"
                    "        " + mask + " = vsim_rt::lv_or(" + mask + ", _bits);\n"
                    "        " + held + " = vsim_rt::lv_under(" + held + ", _bits, " + val + ");\n"
                    "      } else {\n"
                    "        " + mask + " = vsim_rt::lv_and(" + mask + ", vsim_rt::lv_not(_bits));\n"
                    "        " + val + " = vsim_rt::lv_under(" + val + ", _bits, " + unforced4(s.get()) + ");\n"
                    "      }\n";
                if (flat) names.group += "      _g_flat_active += " + mask + ".any_one() - _was;\n";
                names.group += "    };\n";
            }
            if (plain4(s.get())) names.group += "    rt.sigs.back().kind = " + std::to_string(s->vkind) + ";\n";
            if (s->vkind == 2) names.group += "    rt.sigs.back().str_ptr = &this->" + s->cpp + ";\n";
            if (s->trace_off) names.group += "    rt.sigs.back().traceable = false;\n";
        }
        for (auto& a : arrs_) {
            if (a->sv_name.empty() || plain4(a.get()) || lasts_one_call4(a.get())) continue;
            names.next() += "    rt.add_arr(" + std::to_string(a->scope_idx) + ", \"" + cstr(a->sv_name) + "\", static_cast<void*>(&this->" + a->cpp + "[0].a[0]), " +
                 std::to_string(a->ew) + ", sizeof(" + LT(a->ew) + "), " + std::to_string(a->lo) + ", " + std::to_string(a->depth) + ", " + BL(a->esgn) +
                 ", sizeof(uint64_t) * " + LT(a->ew) + "::N);\n" +
                 "    rt.arrs.back().left = " + std::to_string(a->left) + "; rt.arrs.back().right = " + std::to_string(a->right) + ";\n";
            names.group += array_shape(*a);
        }
        for (const ParamMeta& pm : param_meta_) {
            names.next() += "    rt.add_param(" + std::to_string(pm.scope) + ", \"" + cstr(pm.name) + "\", " + lit(pm.val) + ", " + std::to_string(pm.w) + ", " + (pm.sgn ? "true" : "false") + ");\n";
            if (pm.real) names.group += "    rt.sigs.back().kind = 1;\n";
        }
        o += names.calls() + "  }\n" + names.functions;
        return o;
    }

    std::string assemble4(const std::string& cls) {
        std::string o;
        o += "// Generated by velosim_cc --4state (IEEE 1800 four-state model). Do not edit.\n#pragma once\n";
        o += "#include <array>\n#include <cstddef>\n#include <cstdint>\n#include <vector>\n#include \"velosim_lv.hpp\"\n";
        if (!classes_.empty()) o += "#include <memory>\n";
        if (compat4()) o += "#include \"velosim_verilated.hpp\"\n";
        if (any_wide_ && compat4()) emit_wide_runtime(o);
        o += "\nstruct " + cls + " {\n";
        if (compat4()) o += plain_helpers();
        for (const auto& c : classes_) o += "  struct " + c->cpp + ";\n";
        o += emit_mixed_record_defs();
        if (!classes_.empty()) {
            o += "  template<class H> const H& _checked_instance(const H& h, const char* file, unsigned line) {\n"
                 "    if (!h) { vsim_log::error(\"%%Error: %s:%u: Null pointer dereferenced\\n\", file, line); "
                 "_finished = _aborted = true; " + (compat4() ? std::string("_ctx->recordError(); _ctx->gotFinish(true); ") : "") +
                 "throw ModelExit{}; } return h; }\n";
            for (Cls* c : ordered_classes()) {
                if (c->is_interface) continue;
                o += "  struct " + c->cpp + (c->base ? " : public " + c->base->cpp : "") + " {\n";
                for (Sig* field : c->fields)
                    if (!field->static_prop) o += "    " + type4(field) + " " + field->cpp + " = " + initv(field) + ";\n";
                o += class_type_label_writer(c);
                if (!virtual_slots4_.empty()) o += virtual_members4(c, cls);
                if (pattern_roots_.contains(family_root(c))) o += integral_pattern_writer(c);
                o += "  };\n";
            }
        }
        o += "  // ---- ports ----\n";
        for (Sig* p : top_ports_) o += "  " + type4(p) + " " + p->cpp + " = " + initv(p) + ";\n";
        o += "  // ---- internal state ----\n";
        for (auto& s : sigs_) {
            if (s->local || s->top_port) continue;
            o += "  " + type4(s.get()) + " " + s->cpp + " = " + initv(s.get()) + ";\n";
        }
        for (auto& s : sigs_)
            if (!s->local && s->nba) {
                o += "  " + type4(s.get()) + " " + s->shadow + " = " + initv(s.get()) + ";\n";
                if (mixed4(s.get())) o += "  " + (plain4(s.get()) ? "bool" : LT(s->w)) + " " + scheduled4(s.get()) + "{};\n";
            }
        for (const Sig* s : comb_sigs_) o += "  " + type4(s) + " p_" + s->cpp + " = " + initv(s) + ";\n";
        for (auto& a : arrs_) {
            if (lasts_one_call4(a.get())) continue;
            o += "  std::vector<" + type4(a.get()) + "> " + a->cpp + ";\n";
            if (a->nba && a->nba_parts) o += wide_parts_queue(*a, LT(a->ew), "ab");
            else if (a->nba) o += "  struct NbaW_" + a->cpp + " { uint32_t idx; " + type4(a.get()) + " v; };\n  std::vector<NbaW_" + a->cpp + "> q_" + a->cpp + ";\n";
        }
        for (const Arr* a : comb_arrs_) o += "  std::vector<" + type4(a) + "> p_" + a->cpp + ";\n";
        for (size_t i = 0; i < edge_code4_.size(); ++i) o += "  uint8_t prev_e" + std::to_string(i) + " = 2;\n";
        for (size_t i = 0; i < watch4_.size(); ++i) o += "  " + watch4_[i].first + " prev_w" + std::to_string(i) + "{};\n";
        o += kept4_ + flat_members() + force_members4();
        // `always @(a)` runs when a changes. Before the host sets the inputs it would only spread their x,
        // and a clock made there would then rise at time 0.
        if (std::ranges::any_of(items_, [](const auto& it) { return it->waits_first || it->runs_once; })) o += "  bool _started = false;\n";
        o += "  bool _pending = false; // Scheduled updates that aren't stored yet\n  bool _finished = false;\n  bool _aborted = false;\n  uint64_t _sva_pass_count = 0, _sva_fail_count = 0, _sva_cover_count = 0;\n\n";
        if (compat4()) o += compat_members4();
        o += follow_forces4();
        o += ctor_code4_;
        for (auto& [f, code] : fn_code4_) o += code;
        o += assertion_members4();
        int sid = 0;
        std::unordered_map<size_t, int> seq_id;
        for (size_t i = 0; i < items_.size(); ++i)
            if (items_[i]->k == IK::Seq) {
                seq_id[i] = sid;
                o += "  void seq" + std::to_string(sid++) + "() {\n" + items_[i]->code + "  }\n";
            }
        o += "  void unsettled() {\n    vsim_log::error(\"%%Error: " + cstr(top_def_name_) + ": logic doesn't settle\\n\");\n    _finished = _aborted = true;\n" +
             (compat4() ? "    _ctx->recordError();\n    _ctx->gotFinish(true);\n" : "") + "    throw ModelExit{};\n  }\n";
        o += "  void settle() {\n    for (int _it = 0;; ++_it) {\n      if (_it > 10000) unsettled();\n";
        const auto run_logic = [&](bool acting) {
            std::string block;
            for (auto& it : items_)
                if ((it->k == IK::Cont || it->k == IK::Bind || it->k == IK::Comb) && it->acts == acting) (flat_paths() ? block : o) += it->code;
            if (flat_paths()) o += flat_block(block);
        };
        const auto note_changes = [&] {
            for (const Sig* s : comb_sigs_) o += "      if (" + (plain4(s) ? s->cpp + " != p_" + s->cpp : "!" + s->cpp + ".same(p_" + s->cpp + ")") + ") { p_" + s->cpp + " = " + s->cpp + "; _c = true; }\n";
            for (const Arr* a : comb_arrs_) {
                o += "      if (p_" + a->cpp + ".size() != " + a->cpp + ".size()) { p_" + a->cpp + " = " + a->cpp + "; _c = true; }\n";
                o += "      else for (size_t _k = 0; _k < " + a->cpp + ".size(); ++_k) if (" + (plain4(a) ? a->cpp + "[_k] != p_" + a->cpp + "[_k]" : "!" + a->cpp + "[_k].same(p_" + a->cpp + "[_k])") + ") { p_" + a->cpp + " = " + a->cpp + "; _c = true; break; }\n";
            }
        };
        if (!forces4_.empty()) o += "      _follow_forces();\n";
        run_logic(false);
        o += "      bool _c = false;\n";
        note_changes();
        // Logic that prints or stops sees only settled values.
        if (std::ranges::any_of(items_, [](const auto& it) { return it->acts; })) {
            o += "      if (_c) continue;\n";
            run_logic(true);
            note_changes();
        }
        o += "      if (!_c) break;\n    }\n  }\n";
        o += "  void snap() {\n";
        for (auto& s : sigs_) if (!s->local && s->nba && !mixed4(s.get())) o += "    " + s->shadow + " = " + s->cpp + ";\n";
        for (auto& a : arrs_) if (a->nba) o += "    q_" + a->cpp + ".clear();\n";
        o += "  }\n  void commit() {\n";
        for (const auto& owned : sigs_) {
            const Sig* const s = owned.get();
            if (s->local || !s->nba) continue;
            const std::string own = s->forced ? unforced4(s) : s->cpp, bits = scheduled4(s);
            if (!mixed4(s)) o += "    " + own + " = " + s->shadow + ";\n";
            else if (plain4(s)) o += "    if (" + bits + ") " + own + " = " + s->shadow + ";\n    " + bits + " = false;\n";
            else o += "    " + own + " = vsim_rt::lv_under(" + own + ", " + bits + ", " + s->shadow + "); " + bits + " = " + LT(s->w) + "::zero();" + (s->forced ? " " + show4(s) : "") + "\n";
        }
        for (auto& a : arrs_) if (a->nba) o += "    for (const auto& w : q_" + a->cpp + ") " + a->cpp + "[w.idx] = " + (a->nba_parts ? "w.over(" + a->cpp + "[w.idx])" : std::string("w.v")) + ";\n";
        o += "  }\n";
        if (compat4()) {
            o += "  explicit " + cls + "(const char* _vs_nm = \"TOP\") : " + cls + "(nullptr, _vs_nm) {}\n";
            o += "  " + cls + "(VerilatedContext* _vs_ctx, const char* _vs_nm = \"TOP\") {\n    (void)_vs_nm;\n    _ctx = _vs_ctx ? _vs_ctx : Verilated::threadContextp();\n    _vlSymsp_obj._ctx = _ctx;\n";
            o += "    _ctx->timeunit(" + std::to_string(top_tunit_) + "); _ctx->timeprecision(" + std::to_string(top_tprec_) + ");\n";
        } else {
            o += "  " + cls + "() {\n";
        }
        if (opts_.autoflush) o += "    vsim_rt::sv_autoflush_flag() = true;\n";
        for (auto& a : arrs_) {
            if (!lasts_one_call4(a.get())) o += "    " + a->cpp + ".assign(" + std::to_string(a->depth) + ", " + initv(a.get()) + ");\n";
        }
        // Nets carry their drivers' values before the first initial block runs.
        o += "    try {\n    settle();\n    init_var_values();\n";
        for (size_t i = 0; i < watch4_.size(); ++i) o += "    prev_w" + std::to_string(i) + " = " + watch4_[i].second + ";\n";
        o += "    settle();\n    snap();\n";
        for (const auto& it : items_) for (const auto& history : it->seq_hists) o += "    " + history.var + ".start(" + history.expr + ");\n";
        o += sva_start_ + sva_init_;
        if (!sva_kill_.empty()) o += "    _sva_kill_seq = _ctx->assertKillSeq();\n";
        o += has_delay_ ? "    resume_initial();\n" : initial_code();
        o += "    if (!_finished) settle();\n    } catch (const ModelExit&) {}\n";
        for (const Arr* a : comb_arrs_) o += "    p_" + a->cpp + " = " + a->cpp + ";\n";
        if (uses_post_) o += "    if (_finished && !_aborted) vsim_rt::sv_post_flush(_ctx->time());\n";
        for (size_t i = 0; i < edge_code4_.size(); ++i) o += "    prev_e" + std::to_string(i) + " = " + edge_code4_[i] + ";\n";
        for (size_t i = 0; i < sva_edges_.size(); ++i) o += "    _sva_clk" + std::to_string(i) + " = " + sva_edges_[i].value + ";\n";
        // What the initial blocks scheduled is stored in the first eval, when all processes wait.
        o += "    _pending = true;\n";
        if (vpi4()) o += "    _register_vpi(_vs_nm);\n";
        o += "  }\n";
        if (vpi4()) o += "  ~" + cls + "() { vsim_rt::Runtime::instance().detach(this); }\n";
        o += "  void init_var_values() {\n" + init_code4_ + "  }\n";
        // A host may call eval again after termination. Never restart a
        // stopped process or commit the interrupted edge's pending writes.
        o += "  void eval() {\n    if (_finished) return;\n    try {\n";
        if (std::ranges::any_of(items_, [](const auto& it) { return it->waits_first || it->runs_once; })) o += "    _started = true;\n";
        if (has_delay_) o += "    resume_initial(); if (_finished) return;\n";
        const std::string tick = sva_tick_.empty() ? "" : " _sva_tick();";
        if (!sva_keep_.empty()) o += "    _sva_keep();\n";
        o += "    if (!_pending) snap();\n    settle();" + tick + "\n    for (int _i = 0;; ++_i) {\n      if (_i > 10000) unsettled();\n";
        for (size_t i = 0; i < edge_code4_.size(); ++i) o += "      const uint8_t c" + std::to_string(i) + " = " + edge_code4_[i] + ";\n";
        for (size_t i = 0; i < watch4_.size(); ++i) o += "      const auto w" + std::to_string(i) + " = " + watch4_[i].second + ";\n";
        int j = 0;
        std::string any;
        std::vector<std::pair<int, int>> run;
        for (size_t ii = 0; ii < items_.size(); ++ii) {
            const Item& it = *items_[ii];
            if (it.k != IK::Seq) continue;
            std::string t;
            for (auto& [id, pos] : it.edge_use) {
                if (!t.empty()) t += " || ";
                t += std::string(pos ? "vsim_rt::lv_posedge" : "vsim_rt::lv_negedge") + "(prev_e" + std::to_string(id) + ", c" + std::to_string(id) + ")";
            }
            for (const int id : it.chg_use) t += (t.empty() ? "" : " || ") + differs4(watch4_[id].first, "w" + std::to_string(id), "prev_w" + std::to_string(id));
            if (!it.guard4.empty() && !t.empty()) t = "(" + t + ") && " + it.guard4;
            o += "      const bool t" + std::to_string(j) + " = " + (t.empty() ? "false" : t) + ";\n";
            any += (any.empty() ? "" : " || ") + std::string("t") + std::to_string(j);
            run.emplace_back(j, seq_id[ii]);
            ++j;
        }
        for (size_t i = 0; i < edge_code4_.size(); ++i) o += "      prev_e" + std::to_string(i) + " = c" + std::to_string(i) + ";\n";
        for (size_t i = 0; i < watch4_.size(); ++i) o += "      prev_w" + std::to_string(i) + " = w" + std::to_string(i) + ";\n";
        // Scheduled updates wait until no process has anything left to do (4.4.2).
        o += "      if (!(" + (any.empty() ? std::string("false") : any) + ")) {\n        if (!_pending) {\n" +
             std::string(sva_observes() ? "          _sva_observe();\n" : "") +
             (sva_actions_.empty() ? "" : "          if (_sva_pending) { _sva_react(); _pending = true; settle();" + tick + " continue; }\n") +
             "          break;\n        }\n        _pending = false;\n        commit();\n        snap();\n        settle();" + tick + "\n        continue;\n      }\n      _pending = true;\n";
        for (auto& [lj, sq] : run) o += "      if (t" + std::to_string(lj) + ") seq" + std::to_string(sq) + "();\n";
        o += "      settle();" + tick + "\n    }\n    } catch (const ModelExit&) {}\n";
        // A finish still lets the assertions that this step completed report.
        if (sva_observes() || !sva_actions_.empty())
            o += "    if (_finished && !_aborted) { try {" + std::string(sva_observes() ? " _sva_observe();" : "") + (sva_actions_.empty() ? "" : " if (_sva_pending) _sva_react();") + " } catch (const ModelExit&) {} }\n";
        o += std::string(uses_post_ ? "    vsim_rt::sv_post_flush(_ctx->time());\n" : "") + "  }\n";
        o += final_code() + "};\n";
        return o;
    }
};
