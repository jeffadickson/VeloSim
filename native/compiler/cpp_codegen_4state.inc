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
        collect_udps(designs[0]);
        register_packages_prewalk(designs[0]);
        for (Node* f : lst(designs[0], "Task_funcs")) register_fn(f, designs[0], true);
        walk_scope(top, nullptr);
        for (size_t ti = 1; ti < tops.size(); ++ti)
            if (tops[ti]) walk_scope(tops[ti], nullptr, true);
        finalize_package_scopes(designs[0]);
        std::unordered_set<Sig*> seen_top_ports;
        std::unordered_set<std::string> used_port_cpp;
        auto reg_top_port4 = [&](Sig* s, const std::string& pnm, int64_t pd) {
            if (!s || !seen_top_ports.insert(s).second) return;
            std::string cname = sanitize(pnm);
            if (!used_port_cpp.insert(cname).second) cname += "_" + std::to_string(s->id);
            s->cpp = std::move(cname);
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
                if (p->vkind || p->parr) continue;
                p->is_static_formal = true;
                p->cpp = "_sf_" + std::to_string(f->id) + "_" + std::to_string(i) + "_" + sanitize(p->sv_name);
            }
        }

        // Pass 1 discovers non-blocking targets and combinationally written state; pass 2 emits with that knowledge.
        gen_all4();
        gen_all4();
        if (has_delay_ && (!compat4() || !opts_.allow_delays || !opts_.uniform_timescale ||
            opts_.emit_vpi || mixed_clock_scope_ || opts_.threads != 1 || !edge_code4_.empty() ||
            std::ranges::any_of(sigs_, [](const auto& s) { return s->nba; }) ||
            std::ranges::any_of(arrs_, [](const auto& a) { return a->nba; })))
            unsupported(top, "four-state timed startup requires single-thread blocking processes with uniform timing and no VPI or edges");
        if (!sva_items_.empty())
            unsupported(sva_items_.front().node, "four-state concurrent assertion");
        gen_init4();
        if (res_.ok()) res_.header_source = assemble4(cls);
        return std::move(res_);
    }

private:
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
    };

    std::vector<std::string> edge_code4_;
    std::unordered_map<std::string, int> edge_ids4_;
    std::set<const Sig*> comb_sigs_;
    std::set<const Arr*> comb_arrs_;
    std::set<const Fn*> fn_started4_;
    std::vector<std::pair<const Fn*, std::string>> fn_code4_;
    std::string init_code4_;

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
    static std::string initv(const Sig* s) { return LT(s->w) + (two_state4(s) ? "::zero()" : "::allx()"); }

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
        return "vsim_rt::lv_idx(" + gen4(n, s.w, s.s) + ", " + BL(s.s || s.w != self(n).w) + ")";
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

    std::string slice_read4(const std::string& base, uint32_t w, const std::string& idx) {
        return "(" + base + ").template slice_idx<" + std::to_string(w) + ">(" + idx + ")";
    }

    std::string base_value4(const Ref& b, Node* sel, SW& bw) {
        if (b.sig) { bw = {b.sig->w, b.sig->sgn}; return b.sig->cpp; }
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
        switch (n->object_type()) {
            case OT::Constant: {
                ConstVal cv = parse_const(n);
                if (!cv.ok) return reject_value4(n,sw,"unparsed constant");
                return const_expr4(cv, sw.w, false);
            }
            case OT::RefObj: {
                Ref r = resolve_ref(n);
                if (r.sig) return r.sig->cpp;
                if (r.param) {
                    ConstVal cv = parse_const(r.param);
                    if (cv.ok) return const_expr4(cv, sw.w, false);
                }
                return reject_value4(n,sw,"unresolved reference "+n->name());
            }
            case OT::HierPath: {
                Slice s = resolve_hier(n);
                if (!s.ok) return reject_value4(n,sw,"unresolved hierarchy "+n->name());
                return slice_read4(s.sig->cpp, s.w, "vsim_rt::lv_idx_const(" + std::to_string(s.lo) + ")");
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                Node* idx = ref1(n, "VpiIndex");
                if (b.arr) {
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
                            return "vsim_rt::lv_ard(" + b.arr->cpp + ", " + code + ", 0)";
                        }
                    }
                    return "vsim_rt::lv_ard(" + b.arr->cpp + ", " + idx4(idx) + ", " + std::to_string(b.arr->lo) + ")";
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
                if (const char* reason = refused_call4(n, f)) return reject_value4(n, sw, reason);
                std::string before, after;
                const std::string call = call4(n, f, before, after, in_comb4_, 2);
                if (after.empty()) return call;
                const std::string result = tmp();
                return "[&]() -> " + LT(f->rw) + " {\n" + before + "    const auto " + result + " = " + call + ";\n" + after + "    return " + result + "; }()";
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
                if ((n->name() == "$time" || n->name() == "$stime") && args.empty())
                    return LT(sw.w) + "::from({" + time_value(n->name()) + "}, {0ULL})";
                // The size comes from the type; the argument isn't evaluated.
                if (n->name() == "$bits" && args.size() == 1 && args[0] && !resolve_arr_expr(args[0]) &&
                    unsized_bits(args[0]).empty())
                    return LT(sw.w) + "::from({" + std::to_string(self(args[0]).w) + "ULL}, {0ULL})";
                if (n->name() == "$isunknown" && args.size() == 1) {
                    const SW a = self(args[0]);
                    return "vsim_rt::lv_bit1((" + gen4(args[0], a.w, a.s) + ").has_unknown(), 0)";
                }
                if (compat4() && (n->name() == "$test$plusargs" || n->name() == "$value$plusargs")) {
                    std::string pe = gen_plusarg4(n, n->name(), args);
                    if (!pe.empty()) return pe;
                    return LT(sw.w) + "::allx()";
                }
                unsupported(n, "four-state system function " + n->name());
                return LT(sw.w) + "::allx()";
            }
            case OT::Operation:
                return gen_op_self4(n, sw);
            case OT::MethodFuncCall:
                return reject_value4(n,sw,is_scope_draw(n)
                    ? "std::randomize" : "method "+n->name());
            default:
                return reject_value4(n,sw,"expression "+std::string(n->class_name()));
        }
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
                if (is_real_expr(op(0)) || is_real_expr(op(1))) {
                    const char* f = t == V::VpiNeqOp || t == V::VpiCaseNeqOp || t == V::VpiWildNeqOp ? "!="
                                  : t == V::VpiGtOp ? ">" : t == V::VpiGeOp ? ">=" : t == V::VpiLtOp ? "<" : t == V::VpiLeOp ? "<=" : "==";
                    return gen_real_compare4(n, sw, op(0), op(1), f);
                }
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
                if (is_str_expr(op(0))) return reject_value4(n, sw, "string inside unsupported in 4-state");
                if (is_real_expr(op(0))) return gen_real_inside4(n, sw, ops);
                SW sa = self(op(0));
                const uint32_t Wsub = sa.w == 0 ? 1u : sa.w;
                std::string code = "[&]() -> vsim_rt::Lv<1> {\n";
                code += "  const auto _sub = " + gen4(op(0), Wsub, sa.s) + ";\n";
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
                            code += "  _acc = vsim_rt::lv_lor(_acc, vsim_rt::lv_rel(" + fit4("_sub", Wsub, Slo, Wlo) +
                                    ", " + gen4(lo, Wlo, Slo) + ", " + BL(Slo) + ", 3));\n";
                        } else if (!lo && hi) {
                            SW shi = self(hi);
                            const uint32_t Whi = std::max(Wsub, shi.w);
                            const bool Shi = sa.s && shi.s;
                            code += "  _acc = vsim_rt::lv_lor(_acc, vsim_rt::lv_rel(" + fit4("_sub", Wsub, Shi, Whi) +
                                    ", " + gen4(hi, Whi, Shi) + ", " + BL(Shi) + ", 1));\n";
                        } else {
                            SW slo = self(lo), shi = self(hi);
                            const uint32_t Wlo = std::max(Wsub, slo.w);
                            const uint32_t Whi = std::max(Wsub, shi.w);
                            const uint32_t Wlh = std::max(slo.w, shi.w);
                            const bool Slo = sa.s && slo.s;
                            const bool Shi = sa.s && shi.s;
                            const bool Slh = slo.s && shi.s;
                            code += "  { const auto _lo = " + gen4(lo, slo.w, slo.s) + "; const auto _hi = " + gen4(hi, shi.w, shi.s) + ";\n";
                            code += "    const auto _valid = vsim_rt::lv_rel(" + fit4("_lo", slo.w, Slh, Wlh) + ", " +
                                    fit4("_hi", shi.w, Slh, Wlh) + ", " + BL(Slh) + ", 1);\n";
                            code += "    const auto _in = vsim_rt::lv_land(vsim_rt::lv_rel(" + fit4("_sub", Wsub, Slo, Wlo) + ", " +
                                    fit4("_lo", slo.w, Slo, Wlo) + ", " + BL(Slo) + ", 3), vsim_rt::lv_rel(" +
                                    fit4("_sub", Wsub, Shi, Whi) + ", " + fit4("_hi", shi.w, Shi, Whi) + ", " + BL(Shi) + ", 1));\n";
                            code += "    _acc = vsim_rt::lv_lor(_acc, vsim_rt::lv_land(_valid, _in)); }\n";
                        }
                    } else {
                        if (resolve_arr_expr(it) || is_str_expr(it))
                            return reject_value4(n, sw, "unsupported inside item in 4-state");
                        SW si = self(it);
                        const uint32_t Wc = std::max(Wsub, si.w);
                        const bool Sc = sa.s && si.s;
                        code += "  _acc = vsim_rt::lv_lor(_acc, vsim_rt::lv_weq(" + fit4("_sub", Wsub, Sc, Wc) +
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

    // Constant operands of a comparison that involves a real. The others become
    // real too (11.8.1). A four-state variable has no real conversion here.
    bool real_comparable4(Node* e) {
        return e && e->object_type() == OT::Constant && (is_real_expr(e) || !const_has_unknown(e));
    }
    std::string gen_real_compare4(Node* n, SW sw, Node* x, Node* y, const char* op) {
        if (!real_comparable4(x) || !real_comparable4(y)) return reject_value4(n, sw, "real comparison with an operand that is not constant");
        return "vsim_rt::lv_bit1(" + gen_real(x) + " " + op + " " + gen_real(y) + ", 0)";
    }
    std::string gen_real_inside4(Node* n, SW sw, std::span<Node* const> ops) {
        std::string test = "false";
        for (size_t i = 0; i < ops.size(); ++i) {
            const bool range = i && ops[i]->object_type() == OT::Range;
            Node* lo = range ? ref1(ops[i], "Left_expr") : ops[i];
            Node* hi = range ? ref1(ops[i], "Right_expr") : lo;
            if (!real_comparable4(lo) || !real_comparable4(hi)) return reject_value4(n, sw, "real inside with an operand that is not constant");
            if (!i) continue;
            const std::string v = gen_real(ops[0]);
            test += range ? " || (" + v + " >= " + gen_real(lo) + " && " + v + " <= " + gen_real(hi) + ")" : " || " + v + " == " + gen_real(lo);
        }
        return "vsim_rt::lv_bit1(" + test + ", 0)";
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
                Slice s = resolve_hier(n);
                if (!s.ok) return lv;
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
            if (comb && !s->local) comb_sigs_.insert(s);
            if (nba && !s->local) s->nba = true;
            const bool shadow = nba && !s->local;
            const std::string tgt = shadow ? s->shadow : s->cpp;
            const std::string v = stored4(s, val);
            std::string body = lv.slice ? tgt + " = " + tgt + put4(lv, v) + ";" : tgt + " = " + v + ";";
            if (!s->local && s->nba && !nba && !comb) body += " " + s->shadow + " = " + s->cpp + ";";
            o += I + body + "\n";
            return;
        }
        if (lv.arr) {
            Arr* a = lv.arr;
            if (comb) comb_arrs_.insert(a);
            if (nba) a->nba = true;
            const std::string i = tmp(), k = tmp(), nv = tmp();
            const auto base = "(" + std::to_string(a->lo) + "LL)";
            o += I + "{ const vsim_rt::Idx " + i + " = " + lv.idx + "; const uint64_t " + k + " = static_cast<uint64_t>(" + i + ".v) - static_cast<uint64_t>(" + base + ");\n";
            o += I + "  if (!" + i + ".x && " + i + ".v >= " + base + " && " + k + " < " + std::to_string(a->depth) + ") {\n";
            const std::string v = stored4(a, val);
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
            else o += I + "    const " + LT(a->ew) + " " + nv + " = " + v + ";\n";
            if (nba) o += I + "    q_" + a->cpp + ".push_back({static_cast<uint32_t>(" + k + "), " + nv + "});\n";
            else o += I + "    " + elem + " = " + nv + ";\n";
            o += I + "  }\n" + I + "}\n";
        }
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

    std::optional<Array4> array4(Node* n) {
        if (!n) return {};
        Array4 whole;
        whole.arr = resolve_arr_expr(n);
        whole.base = "vsim_rt::lv_idx_const(0)";
        const auto part = whole.arr ? std::nullopt : resolve_fixed_subarray(n);
        if (part) whole.arr = part->arr;
        const Arr* a = whole.arr;
        if (!a || a->akind || a->elem_is_str || a->elem_is_real || a->elem_is_event || a->elem_cls || a->elem_mixed_rec || !a->elem_vif_def.empty()) return {};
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
        const int64_t count = bounds_depth(bounds);
        const auto each = [&](const std::string& what) {
            return "for (size_t _i = 0; _i < " + std::to_string(count) + "u; ++_i) _v[" + from + " + _i] = " + what + ";";
        };
        const auto element = [&](Node* item) {
            const SW sw = self(item);
            const uint32_t W = std::max(w, sw.w);
            return fit4(gen4(item, W, sw.s), W, false, w);
        };
        if (bounds.empty()) {
            o += "_v[" + from + "] = " + element(n) + ";\n";
            return true;
        }
        if (const auto source = array4(n)) {
            if (source->arr->ew != w || source->depth() != count || source->bounds.size() != bounds.size()) return false;
            o += "{ const vsim_rt::Idx _from = " + source->base + "; " +
                 each("_from.x ? " + LT(w) + (two_state4(source->arr) ? "::zero()" : "::allx()") + " : " + source->arr->cpp + "[static_cast<size_t>(_from.v) + " + slots4(*source) + "]") + " }\n";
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
            o += "{ const " + LT(w) + " _fill = " + element(fill) + "; " + each("_fill") + " }\n";
            return true;
        }
        if (n->object_type() != OT::Operation) return false;
        const int64_t op = n->get_field_int("VpiOpType");
        const auto parts = lst(n, "Operands");
        if (op == V::VpiConditionOp && parts.size() == 3) {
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
                const auto part = array4(item);
                sizes.push_back(part && part->bounds.size() == 1 ? part->depth() : 1);
                total += sizes.back();
            }
            if (total == count && std::cmp_not_equal(items.size(), count)) {
                int64_t at = 0;
                for (size_t i = 0; i < items.size(); at += sizes[i++]) {
                    const std::pair<int64_t, int64_t> part[] = {{0, sizes[i] - 1}};
                    if (!array_value4(items[i], array4(items[i]) ? std::span(part) : std::span(part, 0), w, from + " + " + std::to_string(at), target, o, depth + 1)) return false;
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
        if (!known) {
            unsupported(rhs, "four-state value of a whole array");
            return;
        }
        if (comb) comb_arrs_.insert(a);
        if (nba) a->nba = true;
        const std::string depth = std::to_string(to.depth()) + "u";
        o += I + "{ std::vector<" + LT(a->ew) + "> _v(" + depth + ");\n" + value;
        o += I + "  const vsim_rt::Idx _to = " + to.base + ";\n" + I + "  if (!_to.x) for (size_t _i = 0; _i < " + depth + "; ++_i) ";
        const std::string slot = "static_cast<size_t>(_to.v) + " + slots4(to), item = stored4(a, "_v[_i]");
        if (nba) o += "q_" + a->cpp + ".push_back({static_cast<uint32_t>(" + slot + "), " + item + "});\n";
        else o += a->cpp + "[" + slot + "] = " + item + ";\n";
        o += I + "}\n";
    }

    void gen_assign4(Node* lhs, Node* rhs, bool blocking, bool comb, std::string& o, int in, Node* lscope, Node* rscope) {
        Node* save = cur_scope_;
        cur_scope_ = lscope;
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
        if (const auto to = array4(lhs)) {
            assign_array4(*to, rhs, !blocking, comb, o, in, rscope);
            cur_scope_ = save;
            return;
        }
        LV4 lv = parse_lv4(lhs);
        cur_scope_ = rscope;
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

    bool in_comb4_ = false; // Making a statement or an expression of combinational logic

    // Why a subroutine can't be called from here, or null.
    static const char* refused_call4(Node* call, const Fn* f) {
        const auto args = lst(call, "Tf_call_args");
        if (f->owner_cls || f->interface_inputs) return "call of a method or with an interface argument";
        if (args.size() != f->params.size() || std::ranges::any_of(args, [](const Node* a) { return !a; })) return "call with missing arguments";
        if (std::ranges::any_of(f->params, [](const Sig* p) { return p->vkind || p->parr; })) return "call with arguments that aren't packed";
        if (std::ranges::any_of(f->locals, [](const Sig* l) { return l->vkind; })) return "subroutine with variables that aren't packed";
        return nullptr;
    }

    // The call of a subroutine, with the statements that must run before and after it.
    std::string call4(Node* n, Fn* f, std::string& before, std::string& after, bool comb, int in) {
        const auto args = lst(n, "Tf_call_args");
        const std::string I = ind_s(in);
        gen_fn4(f);
        std::string call = f->cpp + "(";
        for (size_t i = 0; i < args.size(); ++i) {
            const Sig* const p = f->params[i];
            const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
            std::string value = initv(p);
            if (dir != 2) {
                const SW a = self(args[i]);
                const uint32_t width = std::max(a.w, p->w);
                value = stored4(p, fit4(gen4(args[i], width, a.s), width, false, p->w));
            }
            if (i) call += ", ";
            if (dir == 1) {
                call += value;
                continue;
            }
            // Outputs are copied out when the subroutine returns (13.5).
            const std::string place = tmp();
            before += I + LT(p->w) + " " + place + " = " + value + ";\n";
            call += place;
            const LV4 to = parse_lv4(args[i]);
            emit_store4(to, fit4(p->is_static_formal ? p->cpp : place, p->w, p->sgn, to.w), false, comb, after, in);
        }
        return call + ")";
    }

    void gen_branch4(Node* s, std::string& o, int in, bool comb) {
        Node* outer = std::exchange(branch_, in > kDeep ? s : nullptr);
        gen_stmt4(s, o, in, comb);
        branch_ = outer;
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
                    const auto own = sig_by_node_.find(v);
                    if (own == sig_by_node_.end() || !own->second->blk_init) continue;
                    if (Node* start = start_value(s, v)) gen_stmt4(start, o, in + 1, comb);
                    else unsupported(v, "four-state start value");
                }
                for (Node* c : lst(s, "Stmts")) gen_stmt4(c, o, in + 1, comb);
                if (braces) o += I + "}\n";
                return;
            }
            case OT::IfStmt:
            case OT::IfElse: {
                o += I + "if (" + truth4(ref1(s, "VpiCondition")) + ") {\n";
                gen_branch4(ref1(s, "VpiStmt"), o, in + 1, comb);
                o += I + "}";
                if (Node* e = ref1(s, "VpiElseStmt")) {
                    o += " else {\n";
                    gen_branch4(e, o, in + 1, comb);
                    o += I + "}";
                }
                o += "\n";
                return;
            }
            case OT::CaseStmt: {
                const int64_t ct = s->get_field_int("VpiCaseType");
                if (s->get_field_int("VpiRandType") == 2) {
                    unsupported(s, "four-state randcase weights");
                    return;
                }
                const int kind = ct == V::VpiCaseExact ? 0 : ct == V::VpiCaseZ ? 1 : ct == V::VpiCaseX ? 2 : -1;
                if (kind < 0) { err("unsupported case statement kind (inside / pattern)"); return; }
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                uint32_t W = sc.w;
                bool Sg = sc.s;
                for (Node* ci : lst(s, "Case_items"))
                    for (Node* e : lst(ci, "VpiExprs")) {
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
                    for (Node* e : es) {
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
                if (cur_fn_->is_task) {
                    if (ref1(s, "VpiCondition")) unsupported(s, "task cannot return a value");
                    else o += I + "return;\n";
                    return;
                }
                if (Node* v = ref1(s, "VpiCondition")) {
                    SW sv = self(v);
                    uint32_t W = std::max(sv.w, cur_fn_->rw);
                    o += I + "return " + fit4(gen4(v, W, sv.s), W, false, cur_fn_->rw) + ";\n";
                } else {
                    o += I + "return _ret;\n";
                }
                return;
            }
            case OT::Assignment:
                gen_assign4(ref1(s, "Lhs"), ref1(s, "Rhs"), s->get_field_bool("VpiBlocking"), comb, o, in, cur_scope_, cur_scope_);
                return;
            case OT::MethodTaskCall:
                unsupported(s,is_scope_draw(s) ? "four-state std::randomize" :
                            "four-state method task "+s->name());
                return;
            case OT::TaskCall: {
                Fn* f = resolve_fn(s);
                if (!f) { unsupported(s,"four-state unresolved task "+s->name()); return; }
                const auto args = lst(s, "Tf_call_args");
                if (const char* reason = refused_call4(s, f)) { unsupported(s, std::string("four-state ") + reason); return; }
                std::string before, after;
                const std::string call = call4(s, f, before, after, comb, in + 1);
                if (after.empty()) o += I + (f->is_task ? "" : "(void)") + call + ";\n";
                else o += I + "{\n" + before + I + "  " + (f->is_task ? "" : "(void)") + call + ";\n" + after + I + "}\n";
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
                if ((nm == "$display" || nm == "$write" || diagnostic || info_msg) && compat4()) {
                    std::string list;
                    const auto args = lst(s, "Tf_call_args");
                    // The finish number is not a format argument. $stop has
                    // no message, while $error starts with the format itself.
                    const size_t first = nm == "$stop" ? args.size() : nm == "$fatal" ? 1 : 0;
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
                        const SW type = self(arg);
                        list += "vsim_rt::fmt_logic(" + gen4(arg, type.w, type.s) + ", " + BL(type.s) + ")";
                    }
                    if (!diagnostic || !list.empty())
                        o += I + "vsim_rt::sv_print(" + BL(nm != "$write") + ", 'd', {" + list + "}, _ctx ? _ctx->time() : 0ULL);\n";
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
                } else unsupported(s, "four-state system task " + nm);
                return;
            }
            case OT::DelayControl:
                unsupported(s, "procedural delay");
                return;
            default:
                err(std::string("unsupported statement ") + std::string(s->class_name()));
                return;
        }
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

    void gen_fn4(Fn* f) {
        if (fn_started4_.count(f)) return;
        fn_started4_.insert(f);
        Fn* save_fn = cur_fn_;
        Node* save_scope = cur_scope_;
        auto save_labels = std::move(loop_labels_);
        loop_labels_.clear();
        cur_fn_ = f;
        cur_scope_ = f->node;
        std::string body;
        // Variables of the subroutine itself start with their values. Those of its blocks start where the block is entered.
        for (Node* v : lst(f->node, "Variables")) {
            const auto own = sig_by_node_.find(v);
            if (own == sig_by_node_.end() || !own->second->local || !own->second->init || own->second->blk_init) continue;
            if (Node* start = start_value(f->node, v)) gen_stmt4(start, body, 2, false);
            else unsupported(v, "four-state start value");
        }
        gen_stmt4(ref1(f->node, "Stmt"), body, 2, false);
        std::string c = "  " + (f->is_task ? "void" : LT(f->rw)) + " " + f->cpp + "(";
        for (size_t i = 0; i < f->params.size(); ++i) {
            if (i) c += ", ";
            const auto type = LT(f->params[i]->w);
            // A body that assigns its input works on a copy.
            const Sig* const p = f->params[i];
            const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
            const bool copied = f->is_task || writes_name(body, p->cpp);
            if (p->is_static_formal) c += "const " + type + "& _in" + std::to_string(i);
            else c += (dir != 1 ? type + "& " : copied ? type + " " : "const " + type + "& ") + p->cpp;
        }
        c += ") {\n";
        // The arguments of a static task keep their values between calls. The caller reads its outputs from there.
        for (size_t i = 0; i < f->params.size(); ++i) {
            const Sig* const p = f->params[i];
            if (!p->is_static_formal) continue;
            c = "  " + LT(p->w) + " " + p->cpp + " = " + initv(p) + ";\n" + c;
            if (i >= f->param_dirs.size() || f->param_dirs[i] != 2) c += "    " + p->cpp + " = _in" + std::to_string(i) + ";\n";
        }
        if (!f->is_task) c += "    " + LT(f->rw) + " _ret = " + LT(f->rw) + (two_state4(f) ? "::zero();\n" : "::allx();\n");
        for (Sig* l : f->locals) c += "    " + LT(l->w) + " " + l->cpp + " = " + initv(l) + ";\n";
        c += body;
        if (!f->is_task) c += "    return _ret;\n";
        c += "  }\n";
        fn_code4_.emplace_back(f, std::move(c));
        cur_fn_ = save_fn;
        cur_scope_ = save_scope;
        loop_labels_ = std::move(save_labels);
    }

    // ---------------- items ----------------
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
        it.code.clear();
        it.edge_use.clear();
        cur_rw_ = nullptr;
        cur_scope_ = it.lscope;
        cur_fn_ = nullptr;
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
            case IK::Comb:
                it.code += it.waits_first ? "    if (_started) {\n" : "    {\n";
                gen_stmt4(it.body, it.code, 3, true);
                it.code += "    }\n";
                break;
            case IK::Seq:
                for (auto& e : it.edges) it.edge_use.emplace_back(edge_id4(e.second, it.lscope), e.first);
                gen_stmt4(it.body, it.code, 2, false);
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
        fn_code4_.clear();
        for (auto& it : items_) gen_item4(*it);
    }

    // The start value of a fixed array of packed elements: a pattern with an item per element, or one value for all.
    bool fixed_array_start4(Arr* a, Node* scope, std::string& o) {
        Node* value = a->init;
        if (!value || a->akind || a->elem_is_str || a->elem_is_real || a->elem_is_event || a->elem_cls || a->elem_mixed_rec) return false;
        Node* const saved = std::exchange(cur_scope_, scope);
        const auto element = [&](Node* item) {
            const SW sw = self(item);
            const uint32_t W = std::max(a->ew, sw.w);
            return fit4(gen4(item, W, sw.s), W, false, a->ew);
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
        for (Node* v : init_exprs_) {
            auto it = sig_by_node_.find(v);
            if (it == sig_by_node_.end()) continue;
            Sig* s = it->second;
            cur_scope_ = v->parent;
            SW sw = self(s->init);
            uint32_t W = std::max(s->w, sw.w);
            std::string val = gen4(s->init, W, sw.s);
            if (W > s->w) val = fit4(val, W, false, s->w);
            o += "    " + s->cpp + " = " + val + ";\n";
        }
        for (const auto& [array, scope] : arr_inits_)
            if (!fixed_array_start4(array, scope, o)) unsupported(array->init, "four-state array start value");
        for (const auto& sp : sigs_) {
            if (!sp->local && sp->is_net && !sp->init && sp->vkind == 0 && !driven_cont_sigs_.contains(sp->id)) {
                if (sp->net_type == V::VpiTri0)
                    o += "    " + sp->cpp + " = " + LT(sp->w) + "::zero();\n";
                else if (sp->net_type == V::VpiTri1)
                    o += "    " + sp->cpp + " = " + LT(sp->w) + "::ones();\n";
            }
        }
        init_code4_ = o;
    }

    // ---------------- assembly ----------------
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
        o += "  void eval_step() { eval(); }\n  void eval_end_step() {}\n";
        if (!vpi4()) return o;
        o += "  void trace(VerilatedVcdC* tfp, int = 99) { if (tfp) tfp->attach(&vsim_rt::Runtime::instance(), this, sizeof *this); }\n";
        o += "  void _register_vpi(const char* nm) {\n    auto& rt = vsim_rt::Runtime::instance();\n";
        o += "    rt.attach(_ctx, [this] { eval(); }, this, \"" + cstr(opts_.vpi_product) + "\");\n    rt.model_name = nm ? nm : \"\";\n";
        Registrations names;
        for (const ScopeMeta& sm : scope_meta_)
            names.next() += "    rt.add_scope(\"" + cstr(sm.name) + "\", \"" + cstr(sm.def) + "\", " + std::to_string(sm.parent) + (sm.pkg ? ", true, " : ", false, ") + std::to_string(sm.timeunit) + ", " + std::to_string(sm.timeprec) + ");\n";
        for (auto& s : sigs_) {
            if (s->local || s->sv_name.empty()) continue;
            names.next() += "    rt.add_sig(" + std::to_string(s->scope_idx) + ", \"" + cstr(s->sv_name) + "\", static_cast<void*>(&" + s->cpp + ".a[0]), " +
                 std::to_string(s->w) + ", " + std::to_string(s->dir) + ", " + BL(s->sgn) + ", " + std::to_string(s->left_range) + ", " +
                 std::to_string(s->right_range) + ", " + BL(s->has_range) + ", static_cast<void*>(&" + s->cpp + ".b[0]));\n";
            if (s->trace_off) names.group += "    rt.sigs.back().traceable = false;\n";
        }
        for (auto& a : arrs_) {
            if (a->sv_name.empty()) continue;
            names.next() += "    rt.add_arr(" + std::to_string(a->scope_idx) + ", \"" + cstr(a->sv_name) + "\", static_cast<void*>(&" + a->cpp + "[0].a[0]), " +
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
        if (compat4()) o += "#include \"velosim_verilated.hpp\"\n";
        o += "\nstruct " + cls + " {\n";
        o += "  // ---- ports ----\n";
        for (Sig* p : top_ports_) o += "  " + LT(p->w) + " " + p->cpp + " = " + initv(p) + ";\n";
        o += "  // ---- internal state ----\n";
        for (auto& s : sigs_) {
            if (s->local || s->top_port) continue;
            o += "  " + LT(s->w) + " " + s->cpp + " = " + initv(s.get()) + ";\n";
        }
        for (auto& s : sigs_)
            if (!s->local && s->nba) o += "  " + LT(s->w) + " " + s->shadow + " = " + initv(s.get()) + ";\n";
        for (const Sig* s : comb_sigs_) o += "  " + LT(s->w) + " p_" + s->cpp + " = " + initv(s) + ";\n";
        for (auto& a : arrs_) {
            o += "  std::vector<" + LT(a->ew) + "> " + a->cpp + ";\n";
            if (a->nba && a->nba_parts) o += wide_parts_queue(*a, LT(a->ew), "ab");
            else if (a->nba) o += "  struct NbaW_" + a->cpp + " { uint32_t idx; " + LT(a->ew) + " v; };\n  std::vector<NbaW_" + a->cpp + "> q_" + a->cpp + ";\n";
        }
        for (const Arr* a : comb_arrs_) o += "  std::vector<" + LT(a->ew) + "> p_" + a->cpp + ";\n";
        for (size_t i = 0; i < edge_code4_.size(); ++i) o += "  uint8_t prev_e" + std::to_string(i) + " = 2;\n";
        // `always @(a)` runs when a changes. Before the host sets the inputs it would only spread their x,
        // and a clock made there would then rise at time 0.
        if (std::ranges::any_of(items_, [](const auto& it) { return it->waits_first; })) o += "  bool _started = false;\n";
        o += "  bool _finished = false;\n  bool _aborted = false;\n  uint64_t _sva_fail_count = 0;\n\n";
        if (compat4()) o += compat_members4();
        for (auto& [f, code] : fn_code4_) o += code;
        int sid = 0;
        std::unordered_map<size_t, int> seq_id;
        for (size_t i = 0; i < items_.size(); ++i)
            if (items_[i]->k == IK::Seq) {
                seq_id[i] = sid;
                o += "  void seq" + std::to_string(sid++) + "() {\n" + items_[i]->code + "  }\n";
            }
        o += "  void settle() {\n    for (int _it = 0; _it < 100; ++_it) {\n";
        for (auto& it : items_)
            if (it->k == IK::Cont || it->k == IK::Bind || it->k == IK::Comb) o += it->code;
        o += "      bool _c = false;\n";
        for (const Sig* s : comb_sigs_) o += "      if (!" + s->cpp + ".same(p_" + s->cpp + ")) { p_" + s->cpp + " = " + s->cpp + "; _c = true; }\n";
        for (const Arr* a : comb_arrs_) {
            o += "      if (p_" + a->cpp + ".size() != " + a->cpp + ".size()) { p_" + a->cpp + " = " + a->cpp + "; _c = true; }\n";
            o += "      else for (size_t _k = 0; _k < " + a->cpp + ".size(); ++_k) if (!" + a->cpp + "[_k].same(p_" + a->cpp + "[_k])) { p_" + a->cpp + " = " + a->cpp + "; _c = true; break; }\n";
        }
        o += "      if (!_c) break;\n    }\n  }\n";
        o += "  void snap() {\n";
        for (auto& s : sigs_) if (!s->local && s->nba) o += "    " + s->shadow + " = " + s->cpp + ";\n";
        for (auto& a : arrs_) if (a->nba) o += "    q_" + a->cpp + ".clear();\n";
        o += "  }\n  void commit() {\n";
        for (auto& s : sigs_) if (!s->local && s->nba) o += "    " + s->cpp + " = " + s->shadow + ";\n";
        for (auto& a : arrs_) if (a->nba) o += "    for (const auto& w : q_" + a->cpp + ") " + a->cpp + "[w.idx] = " + (a->nba_parts ? "w.over(" + a->cpp + "[w.idx])" : std::string("w.v")) + ";\n";
        o += "  }\n";
        if (compat4()) {
            o += "  explicit " + cls + "(const char* nm = \"TOP\") : " + cls + "(nullptr, nm) {}\n";
            o += "  " + cls + "(VerilatedContext* ctx, const char* nm = \"TOP\") {\n    (void)nm;\n    _ctx = ctx ? ctx : Verilated::threadContextp();\n    _vlSymsp_obj._ctx = _ctx;\n";
            o += "    _ctx->timeunit(" + std::to_string(top_tunit_) + "); _ctx->timeprecision(" + std::to_string(top_tprec_) + ");\n";
        } else {
            o += "  " + cls + "() {\n";
        }
        if (opts_.autoflush) o += "    vsim_rt::sv_autoflush_flag() = true;\n";
        for (auto& a : arrs_) {
            o += "    " + a->cpp + ".assign(" + std::to_string(a->depth) + ", " + LT(a->ew) + (two_state4(a.get()) ? "::zero());\n" : "::allx());\n");
        }
        // Nets carry their drivers' values before the first initial block runs.
        o += "    try {\n    init_var_values();\n    settle();\n";
        o += has_delay_ ? "    resume_initial();\n" : initial_code();
        o += "    if (!_finished) settle();\n    } catch (const ModelExit&) {}\n";
        for (const Arr* a : comb_arrs_) o += "    p_" + a->cpp + " = " + a->cpp + ";\n";
        for (size_t i = 0; i < edge_code4_.size(); ++i) o += "    prev_e" + std::to_string(i) + " = " + edge_code4_[i] + ";\n";
        if (vpi4()) o += "    _register_vpi(nm);\n";
        o += "  }\n";
        if (vpi4()) o += "  ~" + cls + "() { vsim_rt::Runtime::instance().detach(this); }\n";
        o += "  void init_var_values() {\n" + init_code4_ + "  }\n";
        // A host may call eval again after termination. Never restart a
        // stopped process or commit the interrupted edge's pending writes.
        o += "  void eval() {\n    if (_finished) return;\n    try {\n";
        if (std::ranges::any_of(items_, [](const auto& it) { return it->waits_first; })) o += "    _started = true;\n";
        if (has_delay_) o += "    resume_initial(); if (_finished) return;\n";
        o += "    settle();\n    for (int _i = 0; _i < 8; ++_i) {\n";
        for (size_t i = 0; i < edge_code4_.size(); ++i) o += "      const uint8_t c" + std::to_string(i) + " = " + edge_code4_[i] + ";\n";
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
            o += "      const bool t" + std::to_string(j) + " = " + (t.empty() ? "false" : t) + ";\n";
            any += (any.empty() ? "" : " || ") + std::string("t") + std::to_string(j);
            run.emplace_back(j, seq_id[ii]);
            ++j;
        }
        for (size_t i = 0; i < edge_code4_.size(); ++i) o += "      prev_e" + std::to_string(i) + " = c" + std::to_string(i) + ";\n";
        o += "      if (!(" + (any.empty() ? std::string("false") : any) + ")) break;\n      snap();\n";
        for (auto& [lj, sq] : run) o += "      if (t" + std::to_string(lj) + ") seq" + std::to_string(sq) + "();\n";
        o += "      commit();\n      settle();\n    }\n    } catch (const ModelExit&) {}\n  }\n";
        o += final_code() + "};\n";
        return o;
    }
};
