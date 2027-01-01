// Net resolution for the two-state backend. Included inside class Gen.
//
// A net with several drivers, a pull, a drive strength or a high-impedance
// driver is stored as one resolved value. When some of its bits can float, a
// second signal of the same width (its drive plane) holds a one for every bit
// that is driven. Comparisons with z, and drivers copying one net to another,
// read the plane. Fully driven logic carries no plane and is unchanged.

struct NetDriver {
    Item* item = nullptr; // null for the pull of a tri0 or tri1 declaration
    Node* rhs = nullptr;
    Node* prim = nullptr;
    Node* scope = nullptr;
    int pull = 0;         // 1 pullup, -1 pulldown
    uint8_t s0 = 0, s1 = 0; // VPI strength codes, zero when unspecified
    uint32_t lo = 0, w = 1; // driven bits of the net
    uint32_t src_lo = 0;    // matching low bit of the source expression
    uint32_t ctx_w = 1;     // full width of the assignment target
};
struct ResolvedNet {
    Sig* sig = nullptr;
    std::vector<NetDriver> drivers;
    bool part = false; // The one driver of its bits. Other bits of the net are nets of their own.
};
struct NetTarget {
    Sig* sig = nullptr;
    uint32_t lo = 0, w = 1, src_lo = 0;
};
std::vector<ResolvedNet> nets_;
std::unordered_map<const Sig*, Sig*> drive_planes_;
std::unordered_map<const Sig*, Sig*> port_source_; // nets fed only by one whole signal
std::unordered_map<const Sig*, Sig*> input_planes_; // top inputs compared with z
std::unordered_set<const Sig*> floating_;
std::unordered_set<const Sig*> idle_nets_; // nets that only ever hold z
std::unordered_map<const Sig*, std::string> driven_bits_; // constant plane of a partly connected net
std::unordered_set<int> touched_net_sigs_;
std::unordered_set<int> implicit_net_ports_; // output ports declared without a data type
bool net_drivers_known_ = false;
bool plane_mode_ = false;      // gen() yields drive planes instead of values
bool z_literal_compare_ = false; // the other operand of === is a z literal
bool any_net_helper_ = false;

// Run name resolution speculatively, without leaving diagnostics behind.
template<class F> auto quietly(F&& f) {
    const size_t before = res_.errors.size();
    auto result = f();
    while (res_.errors.size() > before) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
    return result;
}

static std::string onesc(uint32_t W) { return W <= 64 ? lit(maskv(W)) : ty(W) + "::ones()"; }

static std::string limb_const(std::vector<uint64_t> limbs, uint32_t W) {
    limbs.resize((W + 63u) / 64u, 0);
    limbs_mask(limbs, W);
    if (W <= 64) return lit(limbs[0]);
    std::string words;
    for (size_t i = 0; i < limbs.size(); ++i) words += (i ? ", " : "") + lit(limbs[i]);
    // A lookup table must not be built again for each element read from it.
    if (limbs.size() >= 4 && limbs.size() <= 1024) return "vsim_rt::wide_const<" + std::to_string(W) + ", " + words + ">";
    return ty(W) + "::fromw(" + words + ")";
}

static std::string range_const(uint32_t lo, uint32_t w, uint32_t W) {
    std::vector<uint64_t> limbs((W + 63u) / 64u, 0);
    for (uint32_t b = lo; b < lo + w && b < W; ++b) limbs[b / 64] |= uint64_t{1} << (b % 64);
    return limb_const(std::move(limbs), W);
}

// A net without any driver holds high impedance.
bool is_undriven_z_net(const Sig* s) const {
    return net_drivers_known_ && s && !s->local && !s->top_port && !s->init && !s->alias_of &&
           s->vkind == 0 && !touched_net_sigs_.contains(s->id) &&
           (s->is_net ? s->net_type == V::VpiTri || s->net_type == V::VpiWire : implicit_net_ports_.contains(s->id));
}

// Variables that a process assigns. An output port declared with a type parameter can
// look like a net, but one that a process assigns is a variable.
void note_process_targets() {
    Node* const saved = cur_scope_;
    const std::function<void(Node*)> note = [&](Node* target) {
        if (target && target->object_type() == OT::Operation) {
            for (Node* part : lst(target, "Operands")) note(part);
        } else if (Sig* s = target ? quietly([&] { return z_base(target); }) : nullptr) touched_net_sigs_.insert(s->id);
    };
    const auto visit = [&](Node* stmt) {
        if (stmt->object_type() == OT::Assignment) note(ref1(stmt, "Lhs"));
    };
    for (const auto& it : items_) {
        if (it->k == IK::Cont || it->k == IK::Bind) continue;
        cur_scope_ = it->lscope;
        walk_coro_ast(it->body, visit);
        for (Node* stmt : it->segment) walk_coro_ast(stmt, visit);
    }
    cur_scope_ = saved;
}

void note_net_writes(const RW& rw, bool driver) {
    touched_net_sigs_.insert(rw.writes.begin(), rw.writes.end());
    if (!driver) std::erase_if(driven_bits_, [&](const auto& entry) { return rw.writes.contains(entry.first->id); });
}

// The model signal read by a reference, a select or a hierarchical path.
Sig* z_base(Node* n) {
    for (int depth = 0; n && !too_deep(depth); ++depth) {
        switch (n->object_type()) {
            case OT::RefObj:
                return n->name() == "this" || n->name() == "super" ? nullptr : resolve_ref(n).sig;
            case OT::HierPath:
                if (VifAccess va = resolve_vif_member(n); va.ok) return nullptr;
                if (resolve_mixed_record_hier(n).ok) return nullptr;
                if (resolve_path(n, true).kind != RK::None) return nullptr;
                return resolve_hier(n, true).sig;
            case OT::BitSelect:
            case OT::PartSelect:
            case OT::IndexedPartSelect: {
                if (n->object_type() == OT::BitSelect && resolve_mixed_rec_access(n).ok) return nullptr;
                Ref b = base_of(n);
                if (b.sig) return b.sig->vkind == 0 ? b.sig : nullptr;
                n = b.arr ? nullptr : b.expr;
                break;
            }
            default: return nullptr;
        }
    }
    return nullptr;
}

static bool const_has_z(const ConstVal& k) {
    if (!k.ok) return false;
    for (size_t i = 0; i < k.b4.size(); ++i)
        if (k.b4[i] & ~(i < k.a4.size() ? k.a4[i] : 0ULL)) return true;
    return false;
}

static bool const_has_x(const ConstVal& k) {
    if (!k.ok) return false;
    for (size_t i = 0; i < k.b4.size() && i < k.a4.size(); ++i)
        if (k.b4[i] & k.a4[i]) return true;
    return false;
}

// The host drives a top input. As in Verilator, comparing one with a z literal
// adds a public <port>__en member, which the host sets when it drives the pin.
Sig* undriven_input(Sig* s) const {
    if (!z_literal_compare_ || !compat()) return nullptr;
    for (int depth = 0; s && !too_deep(depth); ++depth) {
        if (s->top_port) return s->dir == 1 ? s : nullptr;
        auto it = port_source_.find(s);
        s = it == port_source_.end() ? nullptr : it->second;
    }
    return nullptr;
}

Sig* input_plane(Sig* s) {
    Sig*& plane = input_planes_[s];
    if (!plane) {
        plane = new_sig(nullptr, s->cpp + "__en", s->w, false, false);
        plane->is_2state = true;
        plane->dir = 1;
        plane->top_port = true;
        top_ports_.push_back(plane);
    }
    return plane;
}

// Whether any bit of an expression can be high impedance.
bool may_float(Node* n, int depth = 0) {
    if (!n || too_deep(depth)) return false;
    switch (n->object_type()) {
        case OT::Constant: return const_has_z(parse_const(n));
        case OT::RefObj:
            if (Node* k = resolve_const_node(n)) return const_has_z(parse_const(k));
            [[fallthrough]];
        case OT::HierPath:
        case OT::BitSelect:
        case OT::PartSelect:
        case OT::IndexedPartSelect: {
            Sig* s = quietly([&] { return z_base(n); });
            return s && (floating_.contains(s) || is_undriven_z_net(s) || undriven_input(s) ||
                         (z_literal_compare_ && driven_bits_.contains(s)));
        }
        case OT::Operation: {
            auto ops = lst(n, "Operands");
            switch (n->get_field_int("VpiOpType")) {
                case V::VpiConditionOp:
                    return ops.size() == 3 && (may_float(ops[1], depth + 1) || may_float(ops[2], depth + 1));
                case V::VpiMultiConcatOp:
                    return ops.size() == 2 && may_float(ops[1], depth + 1);
                case V::VpiStreamLROp:
                case V::VpiStreamRLOp:
                    if (is_unpacked_stream(n)) return false;
                    [[fallthrough]];
                case V::VpiConcatOp:
                case V::VpiCastOp:
                    return std::any_of(ops.begin(), ops.end(), [&](Node* o) { return may_float(o, depth + 1); });
                default: return false;
            }
        }
        default: return false;
    }
}

// Extend a drive plane like its value. Padding zeros are driven bits.
std::string fit_plane(const std::string& plane, uint32_t w, bool S, uint32_t W) {
    if (w >= W || S) return fit(plane, w, S, W);
    return "(" + fit(plane, w, false, W) + " | " + range_const(w, W - w, W) + ")";
}

// Bits of `n` that are driven, in the context width and signedness of gen().
std::string gen_plane(Node* n, uint32_t W, bool S) {
    const bool outer = plane_mode_;
    plane_mode_ = false;
    ++cov_mute_; // The value of the same expression already counts.
    std::string out;
    if (!may_float(n)) {
        out = onesc(W);
    } else if (Node* k = resolve_const_node(n)) {
        const ConstVal cv = parse_const(k);
        std::vector<uint64_t> driven((W + 63u) / 64u, 0);
        const bool unsized = k->get_field_int("VpiSize") == -1;
        for (uint32_t b = 0; b < W; ++b) {
            uint32_t from = b;
            if (cv.fill) from = 0;
            else if (b >= cv.w) {
                if (!S && !unsized) { driven[b / 64] |= uint64_t{1} << (b % 64); continue; }
                from = cv.w - 1;
            }
            const auto bit = [&](const std::vector<uint64_t>& v) { return from / 64 < v.size() && ((v[from / 64] >> (from % 64)) & 1); };
            if (!bit(cv.b4) || bit(cv.a4)) driven[b / 64] |= uint64_t{1} << (b % 64);
        }
        out = limb_const(std::move(driven), W);
    } else if (n->object_type() == OT::Operation) {
        auto ops = lst(n, "Operands");
        if (n->get_field_int("VpiOpType") == V::VpiConditionOp) {
            const SW sc = self(ops[0]);
            out = "(" + nz(gen(ops[0], sc.w, sc.s), sc.w) + " ? " + gen_plane(ops[1], W, S) + " : " + gen_plane(ops[2], W, S) + ")";
        } else {
            const SW sw = self(n);
            plane_mode_ = true;
            out = fit_plane(gen_self(n, sw), sw.w, S && sw.s, W);
        }
    } else {
        const SW sw = self(n);
        Sig* s = z_base(n);
        Sig* plane = nullptr;
        std::string text;
        if (auto it = drive_planes_.find(s); it != drive_planes_.end()) plane = it->second;
        else if (auto bits = driven_bits_.find(s); bits != driven_bits_.end()) text = bits->second;
        else if (!is_undriven_z_net(s))
            if (Sig* pin = undriven_input(s)) plane = input_plane(pin);
        const std::string fz = s->forced ? "fz" + std::to_string(s->id) : std::string();
        if (plane) text = plane->cpp;
        if (!fz.empty() && !(cur_cls_ && !text.empty())) text = text.empty() ? fz : "(" + text + " | " + fz + ")";
        if (text.empty()) {
            out = fit_plane(zeroc(sw.w), sw.w, S && sw.s, W);
        } else {
            // Selects and bounds checks are those of the value.
            if (plane && cur_rw_) cur_rw_->reads.insert(plane->id);
            std::swap(s->cpp, text);
            out = fit_plane(gen_self(n, sw), sw.w, S && sw.s, W);
            std::swap(s->cpp, text);
        }
    }
    --cov_mute_;
    plane_mode_ = outer;
    return out;
}

// `===` where a bit can float. Empty when ordinary comparison is sufficient.
std::string gen_floating_eq(Node* a, Node* b, uint32_t W, bool S) {
    const ConstVal ka = eval_const_4state(a), kb = eval_const_4state(b);
    if ((ka.ok && kb.ok) || const_has_x(ka) || const_has_x(kb)) return {};
    const bool saved = z_literal_compare_;
    z_literal_compare_ = const_has_z(ka) || const_has_z(kb);
    // A literal z alone never equals a value that is always driven.
    std::string out;
    if ((!ka.ok && may_float(a)) || (!kb.ok && may_float(b))) {
        const std::string pa = gen_plane(a, W, S), pb = gen_plane(b, W, S);
        out = "(((" + gen(a, W, S) + ") & " + pa + ") == ((" + gen(b, W, S) + ") & " + pb + ") && " + pa + " == " + pb + ")";
    }
    z_literal_compare_ = saved;
    return out;
}

// A z literal, or a copy of a net that nothing ever drives.
bool never_drives(const NetDriver& d) {
    if (d.pull || d.prim || !d.rhs) return false;
    cur_scope_ = d.scope;
    if (const ConstVal k = parse_const(resolve_const_node(d.rhs)); k.ok) {
        for (uint32_t b = 0; b < k.w; ++b)
            if (b / 64 >= k.b4.size() || !((k.b4[b / 64] >> (b % 64)) & 1) || (b / 64 < k.a4.size() && ((k.a4[b / 64] >> (b % 64)) & 1))) return false;
        return k.fill || k.w >= d.src_lo + d.w;
    }
    Sig* s = quietly([&] { return z_base(d.rhs); });
    return s && (idle_nets_.contains(s) || is_undriven_z_net(s)) && self(d.rhs).w >= d.src_lo + d.w;
}

// ---------------- driver collection ----------------

bool const_target(Node* e, NetTarget& t) {
    if (!e) return false;
    const auto type = e->object_type();
    if (type == OT::RefObj) {
        t.sig = resolve_ref(e).sig;
        if (t.sig) t.w = t.sig->w;
        return t.sig != nullptr;
    }
    if (type == OT::HierPath) {
        const Slice sl = resolve_hier(e, true);
        if (!sl.ok || !sl.sig) return false;
        t.sig = sl.sig;
        t.lo = sl.lo;
        t.w = sl.w;
        return true;
    }
    if (type != OT::BitSelect && type != OT::PartSelect && type != OT::IndexedPartSelect) return false;
    Ref b = base_of(e);
    if (b.sig) {
        t.sig = b.sig;
        t.w = b.sig->w;
    } else if (!b.expr || !const_target(b.expr, t)) return false;
    const auto index = [&](std::string_view field) -> std::optional<int64_t> {
        const ConstVal k = eval_const_4state(ref1(e, field));
        if (!k.ok || k.fill || k.w > 64 || const_has_xz(k)) return std::nullopt;
        return const_s64(k);
    };
    std::optional<int64_t> left, right;
    if (type == OT::BitSelect) left = right = index("VpiIndex");
    else if (type == OT::PartSelect) { left = index("Left_range"); right = index("Right_range"); }
    else if (auto at = index("Base_expr"), n = index("Width_expr"); at && n && *n > 0) {
        const bool down = e->get_field_int("VpiIndexedPartSelectType") == V::VpiNegIndexed;
        left = at;
        right = down ? *at - *n + 1 : *at + *n - 1;
    }
    if (!left || !right) return false;
    const int64_t lo = map_part_lo(b, *left, *right), w = std::llabs(*left - *right) + 1;
    if (lo < 0 || lo + w > static_cast<int64_t>(t.w)) return false;
    t.lo += static_cast<uint32_t>(lo);
    t.w = static_cast<uint32_t>(w);
    return true;
}

// Unpacked arrays have their own storage and are not resolved here.
bool array_target(Node* e) {
    for (int depth = 0; e && !too_deep(depth); ++depth) {
        if (resolve_arr_expr(e)) return true;
        const auto type = e->object_type();
        if (type == OT::HierPath) return resolve_path(e, true).kind == RK::ArrElemSlice;
        if (type != OT::BitSelect && type != OT::PartSelect && type != OT::IndexedPartSelect) return false;
        const Ref b = base_of(e);
        if (b.arr) return true;
        e = b.expr;
    }
    return false;
}

// Sources that only the assignment lowering can pack into the target.
bool needs_assignment(Node* rhs) {
    if (rhs->object_type() == OT::Operation) {
        const int64_t op = rhs->get_field_int("VpiOpType");
        if (op == V::VpiAssignmentPatternOp || op == V::VpiStreamLROp || op == V::VpiStreamRLOp) return true;
        if (op == V::VpiConditionOp) {
            auto ops = lst(rhs, "Operands");
            return ops.size() == 3 && ((ops[1] && needs_assignment(ops[1])) || (ops[2] && needs_assignment(ops[2])));
        }
        return false;
    }
    return quietly([&] { return resolve_arr_expr(rhs) != nullptr; });
}

// Split a target into constant slices. Every signal reached is recorded in
// `sigs`, even when its bits are not known here.
bool net_targets(Node* e, uint32_t& at, std::vector<NetTarget>& out, std::vector<Sig*>& sigs) {
    if (e && e->object_type() == OT::Operation && e->get_field_int("VpiOpType") == V::VpiConcatOp) {
        auto ops = lst(e, "Operands");
        bool ok = true;
        for (size_t i = ops.size(); i-- > 0;) ok = net_targets(ops[i], at, out, sigs) && ok;
        return ok;
    }
    NetTarget t;
    const bool ok = quietly([&] { return const_target(e, t); });
    if (t.sig) sigs.push_back(t.sig);
    else if (Sig* s = quietly([&] { return z_base(e); })) sigs.push_back(s);
    t.src_lo = at;
    at += t.w;
    if (ok) out.push_back(t);
    return ok;
}

static std::string prim_kind(Node* p) {
    if (p->object_type() != OT::Gate) return {};
    std::string kind = tail_name(p->def_name());
    for (char& ch : kind) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return kind;
}

static bool is_logic_gate(const std::string& kind) {
    return kind == "buf" || kind == "not" || kind == "and" || kind == "nand" ||
           kind == "or" || kind == "nor" || kind == "xor" || kind == "xnor";
}

static bool is_wired(const Sig* s) {
    return s->net_type == V::VpiWor || s->net_type == V::VpiTriOr || s->net_type == V::VpiWand || s->net_type == V::VpiTriAnd;
}

static bool default_strength(const NetDriver& d) {
    return (d.s0 == 0 || d.s0 == 64) && (d.s1 == 0 || d.s1 == 64);
}

// The operands of an expression that can pass a floating bit on, as in may_float().
static std::vector<Node*> floating_operands(Node* n) {
    auto ops = lst(n, "Operands");
    const int64_t op = n->get_field_int("VpiOpType");
    if (op == V::VpiConditionOp && ops.size() == 3) return {ops[1], ops[2]};
    if (op == V::VpiMultiConcatOp && ops.size() == 2) return {ops[1]};
    if (op == V::VpiStreamLROp || op == V::VpiStreamRLOp || op == V::VpiConcatOp || op == V::VpiCastOp) return {ops.begin(), ops.end()};
    return {};
}

// The names in operands of === and in case statements, the only places that tell a floating bit from a 0.
std::unordered_set<std::string> compared_names() {
    std::unordered_set<std::string> names;
    const auto add = [&](Node* n, auto&& again, int depth = 0) -> void {
        if (!n || too_deep(depth)) return;
        if (n->object_type() == OT::Operation) {
            for (Node* part : floating_operands(n)) again(part, again, depth + 1);
            return;
        }
        const std::string path(n->name());
        for (size_t at = 0; at < path.size();) {
            const size_t end = std::min(path.find_first_of(".[] ", at), path.size());
            if (end > at) names.insert(path.substr(at, end - at));
            at = end + 1;
        }
        if (n->object_type() == OT::HierPath)
            for (Node* part : lst(n, "Path_elems")) again(part, again, depth + 1);
    };
    for (Node* n : db_.get_factory(OT::Operation)) {
        const int64_t op = n->get_field_int("VpiOpType");
        if (op == V::VpiCaseEqOp || op == V::VpiCaseNeqOp)
            for (Node* side : lst(n, "Operands")) add(side, add);
    }
    for (Node* n : db_.get_factory(OT::CaseStmt)) {
        add(ref1(n, "VpiCondition"), add);
        for (Node* item : lst(n, "Case_items"))
            for (Node* label : lst(item, "VpiExprs")) add(label, add);
    }
    return names;
}

// Drops the drive planes that can't change a value. A floating bit reads as 0, so without a second driver, a
// pull or a comparison that sees it the net is an ordinary one. Partly connected structures often look like this.
void drop_planes(const std::vector<Sig*>& order, std::unordered_map<Sig*, std::vector<NetDriver>>& drivers,
                 const std::unordered_set<Sig*>& joined, std::unordered_set<Sig*>& resolved) {
    if (floating_.empty() || !compat()) return;
    // Whether every bit that floats in the expression has the value 0.
    const auto zero = [&](Node* n, auto&& again, int depth = 0) -> bool {
        if (!n || depth > 64) return false;
        if (!may_float(n)) return true;
        if (n->object_type() == OT::Constant || resolve_const_node(n)) return false;
        const auto parts = n->object_type() == OT::Operation ? floating_operands(n) : std::vector<Node*>{};
        return std::ranges::all_of(parts, [&](Node* part) { return again(part, again, depth + 1); });
    };
    const auto names = compared_names();
    std::unordered_set<const Sig*> aliased; // Known by a second name
    for (const auto& s : sigs_)
        if (s->alias_of) aliased.insert(s->alias_of);
    std::unordered_set<const Sig*> needed;
    std::vector<Sig*> open;
    const auto need = [&](Sig* s) { if (needed.insert(s).second) open.push_back(s); };
    for (Sig* s : order) {
        const auto& ds = drivers[s];
        std::vector<bool> driven(s->w);
        bool plain = !s->top_port && !s->forced && !s->alias_of && !aliased.contains(s) && s->node && !joined.contains(s) && !names.contains(std::string(s->node->name()));
        for (const NetDriver& d : ds) {
            cur_scope_ = d.scope;
            plain = plain && !d.pull && !d.prim && default_strength(d) && zero(d.rhs, zero);
            for (uint32_t b = d.lo; plain && b < d.lo + d.w; ++b) {
                plain = !driven[b];
                driven[b] = true;
            }
        }
        if (!plain) need(s);
    }
    while (!open.empty()) {
        Sig* const s = open.back();
        open.pop_back();
        for (const NetDriver& d : drivers[s]) {
            cur_scope_ = d.scope;
            const auto sources = [&](Node* n, auto&& again, int depth = 0) -> void {
                if (!n || too_deep(depth)) return;
                if (n->object_type() == OT::Operation) {
                    for (Node* part : floating_operands(n)) again(part, again, depth + 1);
                } else if (Sig* from = quietly([&] { return z_base(n); })) need(from);
            };
            if (d.rhs) sources(d.rhs, sources);
        }
    }
    for (Sig* s : order)
        if (!needed.contains(s)) {
            floating_.erase(s);
            resolved.erase(s);
        }
}

// Store the actual inputs of the resolver only for nets named by $countdrivers.
// The scheduler must see a change even if the resolved value stays the same.
struct DriverSample {
    Sig* value;
    Sig* enable; // Four-state values carry Z themselves.
    uint8_t s0, s1;
};
std::unordered_map<Sig*, std::vector<DriverSample>> sampled_drivers_;

void find_counted_nets() {
    Node* const saved = cur_scope_;
    for (Node* call : db_.get_factory(OT::SysFuncCall)) {
        if (!call || call->name() != "$countdrivers") continue;
        const auto args = lst(call, "Tf_call_args");
        if (args.empty()) continue;
        cur_scope_ = call->parent;
        if (Sig* s = quietly([&] { return z_base(args[0]); })) {
            sampled_drivers_.try_emplace(s);
            if (opts_.emit_vpi && !s->local && s->is_net) s->forced = any_force_ = true;
        }
    }
    cur_scope_ = saved;
}

void sample_drivers(Sig* s, const std::vector<NetDriver>& drivers) {
    const auto at = sampled_drivers_.find(s);
    if (at == sampled_drivers_.end()) return;
    for (const auto& d : drivers) {
        const auto name = "_g_drv" + std::to_string(s->id) + "_" + std::to_string(at->second.size());
        Sig* value = new_sig(nullptr, name, s->w, false, false);
        value->trace_off = true;
        Sig* enable = nullptr;
        if (!opts_.four_state) {
            enable = new_sig(nullptr, name + "_en", s->w, false, false);
            enable->trace_off = true;
        }
        at->second.push_back({value, enable, d.s0, d.s1});
    }
}

virtual std::string driver_index(Node* node, Sig*& sig) {
    const auto lv = parse_lv(node);
    if (lv.w == 1) sig = lv.sig;
    return lv.slice ? lv.lo : "0";
}
virtual std::string driver_bit(Sig* s, bool force) {
    if (force && !s->forced) return "0ULL";
    const auto value = force ? (cur_cls_ ? "_g_top->fz" : "fz") + std::to_string(s->id) : rd(s);
    return slice_read(value, s->w, "_g_bit", 1);
}
virtual std::string count_sample(const DriverSample& d) {
    return "if (" + driver_bit(d.enable, false) + ") ++_g_count[" + driver_bit(d.value, false) + "]; ";
}
virtual void driver_output(Node* n, const std::string& value, std::string& body) {
    const auto lv = parse_lv(n);
    if ((!lv.sig && !lv.arr && !lv.concat) || (lv.sig && (lv.sig->vkind || lv.sig->is_net)))
        return unsupported(n, "$countdrivers output must be an integral variable");
    emit_store(lv, fit(value, 32, false, lv.w), false, false, body, 1);
}

std::string count_drivers(Node* n) {
    const auto args = lst(n, "Tf_call_args");
    if (args.empty() || args.size() > 6 || !args[0])
        return unsupported(n, "$countdrivers requires a net and up to five outputs"), "0ULL";
    Sig* s = nullptr;
    const auto bit = driver_index(args[0], s);
    if (!s || !(s->is_net || implicit_net_ports_.contains(s->id)))
        return unsupported(n, "$countdrivers requires a scalar net or net bit"), "0ULL";
    const auto at = sampled_drivers_.find(s);
    if (at == sampled_drivers_.end() || (at->second.empty() && touched_net_sigs_.contains(s->id)))
        return unsupported(n, "$countdrivers cannot observe this driver"), "0ULL";
    if (cur_rw_) cur_rw_->reads.insert(s->id);
    std::string body = "[&]() -> uint64_t { const int64_t _g_bit = " + bit +
        "; uint32_t _g_count[3]{}; [[maybe_unused]] uint32_t _g_forced = 0; "
        "if (_g_bit >= 0 && _g_bit < " + std::to_string(s->w) + ") { _g_forced = " + driver_bit(s, true) + "; ";
    for (const auto& d : at->second) body += count_sample(d);
    body += "} const uint32_t _g_active = _g_count[0] + _g_count[1] + _g_count[2]; ";
    static constexpr const char* outputs[] = {"_g_forced", "_g_active", "_g_count[0]", "_g_count[1]", "_g_count[2]"};
    for (size_t i = 1; i < args.size(); ++i) {
        Node* arg = args[i];
        if (!arg || (arg->object_type() == OT::Operation && arg->get_field_int("VpiOpType") == V::VpiNullOp)) continue;
        driver_output(arg, outputs[i-1], body);
    }
    return body + "return _g_active > 1; }()";
}

// Specialize each combinational block for the common case of no host
// forces. The discovery pass removes SV targets, whose masks can change
// within a block. Stores outside the specialized blocks always use masks.
std::unordered_set<const Sig*> host_only_nets_;
bool flat_paths() const { return !host_only_nets_.empty(); }
std::string flat_members() const {
    return flat_paths() ? "  unsigned _g_flat_active = 0;\n  static constexpr bool _g_flat_masked = true;\n" : "";
}
std::string flat_block(const std::string& code) const {
    if (!flat_paths() || code.find("_g_flat_masked") == std::string::npos) return code;
    return "    auto _g_flat_run = [&]<bool _g_flat_masked>() {\n" + code +
           "    };\n    if (_g_flat_active) [[unlikely]] _g_flat_run.template operator()<true>();\n"
           "    else _g_flat_run.template operator()<false>();\n";
}

void resolve_nets() {
    find_counted_nets();
    struct Use { Item* item; std::vector<NetTarget> targets; std::vector<Sig*> sigs; uint32_t w = 0; bool ok = true; };
    Node* const saved_scope = cur_scope_;
    std::unordered_map<Sig*, std::vector<NetDriver>> drivers;
    std::unordered_set<Sig*> blocked, resolved;
    std::vector<Use> uses, joins;
    const bool timed = opts_.allow_delays || opts_.require_executable_timing;
    std::unordered_set<Sig*> delayed;
    for (const auto& [node, control] : net_controls_)
        if (auto it = sig_by_node_.find(node); it != sig_by_node_.end()) delayed.insert(it->second);
    net_drivers_known_ = true;
    note_process_targets();

    const auto plain_storage = [](const Sig* s) {
        return !s->local && s->vkind == 0 && !s->mixed_record && !s->is_scalar_ref && !s->string_record && (s->is_net || !s->init);
    };
    const auto collect = [&](Use& use, Node* target, Node* scope) {
        cur_scope_ = scope;
        const size_t before = use.sigs.size();
        if (!net_targets(target, use.w, use.targets, use.sigs)) {
            use.ok = false;
            // An unidentified target could be any net.
            if (use.sigs.size() == before && target && target->object_type() != OT::Constant && !quietly([&] { return array_target(target); }))
                net_drivers_known_ = false;
        }
    };
    for (auto& itp : items_) {
        Item* it = itp.get();
        if (it->k != IK::Cont && it->k != IK::Bind && !it->is_seq_udp) continue;
        Use use{it, {}, {}};
        if (it->is_inout_bind) {
            collect(use, it->rhs, it->rscope);
            joins.push_back(std::move(use));
            continue;
        }
        if (!it->prim) {
            collect(use, it->lhs, it->lscope);
            cur_scope_ = it->rscope ? it->rscope : it->lscope;
            if (!it->rhs || is_str_expr(it->rhs) || is_real_expr(it->rhs) || needs_assignment(it->rhs)) use.ok = false;
        } else {
            const auto terms = ordered_prim_terms(it->prim);
            const std::string kind = prim_kind(it->prim);
            const bool pull = kind == "pullup" || kind == "pulldown";
            if (!pull && !is_logic_gate(kind) && !is_tristate_gate_kind(kind)) use.ok = false;
            if (terms.empty() || (!pull && terms.size() < 2) || (is_tristate_gate_kind(kind) && terms.size() != 3)) use.ok = false;
            const size_t outputs = pull ? terms.size() : kind == "buf" || kind == "not" ? std::max<size_t>(terms.size(), 1) - 1 : 1;
            for (size_t i = 0; i < terms.size(); ++i) {
                Node* expr = terms[i] ? ref1(terms[i], "Expr") : nullptr;
                if (i < outputs) {
                    use.w = 0; // Each output repeats the same source bits.
                    collect(use, expr, it->lscope);
                } else if (use.ok || !expr) continue;
                else if (Use other{it, {}, {}}; true) { // An unhandled switch may drive any terminal.
                    collect(other, expr, it->lscope);
                    use.sigs.insert(use.sigs.end(), other.sigs.begin(), other.sigs.end());
                }
            }
        }
        if (timed && (ref1(it->prim, "Delay") || ref1(it->continuous, "Delay"))) use.ok = false;
        uses.push_back(std::move(use));
    }

    // Keep the ordinary lowering for every net reached by an unsupported driver.
    const auto block_shared = [&] {
        for (bool again = true; again;) {
            again = false;
            for (const Use& use : uses) {
                bool usable = use.ok;
                for (Sig* s : use.sigs) usable = usable && plain_storage(s) && !delayed.contains(s) && !blocked.contains(s);
                if (usable) continue;
                for (Sig* s : use.sigs) again = blocked.insert(s).second || again;
            }
        }
    };
    block_shared();
    // A child net whose parent slices are not known here is an ordinary input.
    std::unordered_map<Item*, NetTarget> joined;
    const auto movable = [&](const Use& join) {
        const NetTarget& child = joined[join.item];
        if (!join.ok || !child.sig || child.lo != 0 || child.w != child.sig->w) return false;
        const auto usable = [&](Sig* s) { return plain_storage(s) && !delayed.contains(s) && !blocked.contains(s); };
        return usable(child.sig) && std::all_of(join.sigs.begin(), join.sigs.end(), usable);
    };
    for (const Use& join : joins) {
        cur_scope_ = join.item->lscope;
        NetTarget child;
        if (!quietly([&] { return const_target(join.item->lhs, child); })) child.sig = nullptr;
        joined[join.item] = child;
    }
    for (bool again = true; again;) {
        again = false;
        for (const Use& join : joins)
            if (Sig* child = joined[join.item].sig; child && !blocked.contains(child) && !movable(join)) {
                blocked.insert(child);
                block_shared();
                again = true;
            }
    }
    for (const Use& use : uses) {
        for (Sig* s : use.sigs) touched_net_sigs_.insert(s->id);
        Item* it = use.item;
        Node* source = it->prim ? it->prim : it->continuous;
        const std::string kind = it->prim ? prim_kind(it->prim) : std::string();
        for (const NetTarget& t : use.targets) {
            if (blocked.contains(t.sig)) {
                // Delayed drivers still see the polarity of a pull.
                if ((kind == "pullup" || kind == "pulldown") && t.w == t.sig->w && t.sig->is_net)
                    t.sig->net_type = kind == "pullup" ? V::VpiTri1 : V::VpiTri0;
                continue;
            }
            NetDriver d;
            d.item = it;
            d.rhs = it->rhs;
            d.prim = it->prim;
            d.scope = it->rscope ? it->rscope : it->lscope;
            d.pull = kind == "pullup" ? 1 : kind == "pulldown" ? -1 : 0;
            if (source) {
                d.s0 = static_cast<uint8_t>(source->get_field_int("VpiStrength0"));
                d.s1 = static_cast<uint8_t>(source->get_field_int("VpiStrength1"));
            }
            d.lo = t.lo;
            d.w = t.w;
            d.src_lo = t.src_lo;
            d.ctx_w = use.w;
            drivers[t.sig].push_back(d);
        }
    }
    for (const auto& s : sigs_) {
        if (!s->is_net || !plain_storage(s.get()) || blocked.contains(s.get()) ||
            (s->net_type != V::VpiTri0 && s->net_type != V::VpiTri1)) continue;
        NetDriver d;
        d.pull = s->net_type == V::VpiTri1 ? 1 : -1;
        d.scope = top_node_;
        d.w = d.ctx_w = s->w;
        drivers[s.get()].push_back(d);
    }

    // An inout port joins the child net to slices of the parent. Move the
    // child's drivers there, deepest instance first, and let the child read
    // the resolved parent.
    const auto depth_of = [](Node* scope) { int depth = 0; for (; scope; scope = scope->parent) ++depth; return depth; };
    std::stable_sort(joins.begin(), joins.end(), [&](const Use& a, const Use& b) { return depth_of(a.item->lscope) > depth_of(b.item->lscope); });
    for (const Use& join : joins) {
        Sig* const child = joined[join.item].sig;
        if (child) touched_net_sigs_.insert(child->id);
        if (!child || blocked.contains(child)) {
            for (Sig* s : join.sigs) touched_net_sigs_.insert(s->id);
            continue;
        }
        const std::vector<NetDriver> moved = std::move(drivers[child]);
        for (const NetTarget& t : join.targets) {
            for (NetDriver d : moved) {
                const uint32_t lo = std::max(d.lo, t.src_lo), hi = std::min(d.lo + d.w, t.src_lo + t.w);
                if (lo >= hi) continue;
                d.src_lo += lo - d.lo;
                d.lo = t.lo + (lo - t.src_lo);
                d.w = hi - lo;
                touched_net_sigs_.insert(t.sig->id);
                drivers[t.sig].push_back(d);
                resolved.insert(t.sig);
                resolved.insert(child);
            }
        }
        NetDriver d;
        d.item = join.item;
        d.rhs = join.item->rhs;
        d.scope = join.item->rscope;
        d.w = d.ctx_w = child->w;
        drivers[child] = {d};
    }

    // Find the nets with a bit that every driver can leave floating.
    std::vector<Sig*> order;
    for (const auto& s : sigs_)
        if (auto it = drivers.find(s.get()); it != drivers.end() && !it->second.empty() && !blocked.contains(s.get())) order.push_back(s.get());
    for (Sig* s : order) {
        // A flat VPI host can force a driven net without any SV force or
        // $countdrivers call. Only mark named nets with known drivers here,
        // so release can restore their values without inventing a source.
        if (opts_.emit_vpi && s->is_net && !s->forced && !s->sv_name.empty() && !s->alias_of) {
            host_only_nets_.insert(s);
            s->forced = any_force_ = true;
        }
        const auto& ds = drivers[s];
        if (ds.size() != 1 || !ds[0].rhs || ds[0].rhs->object_type() != OT::RefObj || ds[0].w != s->w) continue;
        cur_scope_ = ds[0].scope;
        if (Sig* from = quietly([&] { return resolve_ref(ds[0].rhs).sig; }); from && from->w == s->w) port_source_[s] = from;
    }
    for (Sig* s : order)
        if (sampled_drivers_.contains(s)) resolved.insert(s);
    const std::unordered_set<Sig*> joined_nets = resolved;
    const auto floats = [&](const NetDriver& d) {
        if (d.pull) return false;
        if (d.s0 == 1 || d.s1 == 1) return true;
        if (d.prim) return is_tristate_gate_kind(prim_kind(d.prim));
        cur_scope_ = d.scope;
        return may_float(d.rhs);
    };
    // A four-state value has its floating bits in itself, so it needs no plane.
    for (bool again = !opts_.four_state; again;) {
        again = false;
        for (Sig* s : order) {
            if (floating_.contains(s)) continue;
            std::vector<bool> sure(s->w), maybe(s->w);
            bool any = false;
            for (const NetDriver& d : drivers[s]) {
                const bool f = floats(d);
                any = any || f;
                auto& bits = f ? maybe : sure;
                std::fill_n(bits.begin() + d.lo, d.w, true);
            }
            if (!any) continue;
            resolved.insert(s);
            if (s->is_2state) continue; // The conversion to bit or int drives zero.
            for (uint32_t b = 0; b < s->w; ++b)
                if (maybe[b] && !sure[b]) { floating_.insert(s); again = true; break; }
        }
    }
    if (opts_.four_state)
        for (Sig* s : order)
            if (drivers[s].size() > 1 || !default_strength(drivers[s].front())) resolved.insert(s);
    drop_planes(order, drivers, joined_nets, resolved);
    for (bool again = !opts_.four_state; again;) {
        again = false;
        for (Sig* s : order)
            if (floating_.contains(s) && s->is_net && std::all_of(drivers[s].begin(), drivers[s].end(), [&](const NetDriver& d) { return never_drives(d); }))
                again = idle_nets_.insert(s).second || again;
    }
    // Bits without a connection never change, so they need no storage. Only a
    // comparison with a z literal looks at them.
    for (Sig* s : order) {
        if (floating_.contains(s) || s->is_2state || !(s->is_net || implicit_net_ports_.contains(s->id))) continue;
        std::vector<uint64_t> bits((s->w + 63u) / 64u, 0), all = bits;
        for (const NetDriver& d : drivers[s])
            for (uint32_t b = d.lo; b < d.lo + d.w; ++b) bits[b / 64] |= uint64_t{1} << (b % 64);
        std::fill(all.begin(), all.end(), ~uint64_t{0});
        limbs_mask(all, s->w);
        if (bits != all) driven_bits_[s] = limb_const(std::move(bits), s->w);
    }
    for (Sig* s : order) {
        const auto& ds = drivers[s];
        for (const NetDriver& d : ds)
            if (d.pull || (ds.size() > 1 && (is_wired(s) || !default_strength(d)))) resolved.insert(s);
    }
    // An item is replaced as a whole.
    for (bool again = true; again;) {
        again = false;
        for (const Use& use : uses) {
            if (std::none_of(use.sigs.begin(), use.sigs.end(), [&](Sig* s) { return resolved.contains(s); })) continue;
            for (Sig* s : use.sigs) if (!blocked.contains(s)) again = resolved.insert(s).second || again;
        }
    }

    std::unordered_map<Item*, std::vector<Sig*>> replaced;
    for (Sig* s : order) {
        if (!resolved.contains(s)) continue;
        for (const NetDriver& d : drivers[s]) {
            if (d.item) replaced[d.item].push_back(s);
            if (d.item && d.item->k == IK::Cont) driven_cont_sigs_.insert(s->id);
        }
    }
    std::unordered_set<Sig*> placed;
    std::vector<std::unique_ptr<Item>> out;
    out.reserve(items_.size());
    // Drivers of separate bits don't meet, so each can be logic of its own. The bits of a wide net
    // that depend on each other, such as a selection tree in one vector, then settle in order.
    const auto separate = [&](Sig* s) {
        const auto& ds = drivers[s];
        // A four-state variable has other bits that procedures assign: storing it as a whole would set them to z.
        const bool shared = opts_.four_state && !s->is_net;
        if (((ds.size() < 2 || s->w <= 64) && !shared) || is_wired(s)) return false;
        std::vector<bool> taken(s->w);
        uint64_t bits = 0;
        for (const NetDriver& d : ds) {
            if (d.pull || !default_strength(d)) return false;
            for (uint32_t b = d.lo; b < d.lo + d.w; ++b) {
                if (taken[b]) return false;
                taken[b] = true;
            }
            bits += d.w;
        }
        return bits == s->w || s->is_net || shared;
    };
    const auto place = [&](Sig* s) {
        if (!placed.insert(s).second) return;
        const auto add = [&](std::vector<NetDriver> ds, bool part) {
            auto it = std::make_unique<Item>();
            it->net = static_cast<int>(nets_.size());
            it->lscope = it->rscope = ds.front().scope;
            nets_.push_back({s, std::move(ds), part});
            out.push_back(std::move(it));
        };
        if (floating_.contains(s)) {
            Sig* plane = new_sig(nullptr, s->cpp + "__en", s->w, false, false);
            plane->is_2state = true;
            drive_planes_[s] = plane;
        }
        const bool parts = !sampled_drivers_.contains(s) && separate(s);
        sample_drivers(s, drivers[s]);
        std::vector<NetDriver> ds = std::move(drivers[s]);
        if (!parts) return add(std::move(ds), false);
        for (NetDriver& d : ds) add({d}, true);
    };
    for (auto& it : items_) {
        const auto found = replaced.find(it.get());
        if (found == replaced.end()) { out.push_back(std::move(it)); continue; }
        // The drivers keep pointing to the syntax, not to this item.
        for (Sig* s : found->second) place(s);
    }
    for (Sig* s : order)
        if (resolved.contains(s)) place(s);
    for (auto& net : nets_)
        for (auto& d : net.drivers) d.item = nullptr;
    items_ = std::move(out);
    cur_scope_ = saved_scope;
}

// ---------------- code generation ----------------

// Value and drive plane of a primitive's single output bit.
std::pair<std::string, std::string> gate_drive(Node* prim) {
    const std::string kind = prim_kind(prim);
    const auto terms = ordered_prim_terms(prim);
    const auto bit = [&](Node* term) -> std::string {
        Node* e = term ? ref1(term, "Expr") : nullptr;
        if (!e) return "0ULL";
        const SW sw = self(e);
        const uint32_t w = std::max<uint32_t>(sw.w, 1);
        return "(static_cast<uint64_t>(" + to64(gen(e, w, sw.s), w) + ") & 1ULL)";
    };
    if (kind == "buf") return {bit(terms.back()), {}};
    if (kind == "not") return {"(" + bit(terms.back()) + " ^ 1ULL)", {}};
    if (is_tristate_gate_kind(kind)) {
        const bool low = kind == "bufif0" || kind == "notif0" || kind == "pmos" || kind == "rpmos";
        std::string value = bit(terms[1]);
        if (kind.starts_with("notif")) value = "(" + value + " ^ 1ULL)";
        return {value, "(" + bit(terms[2]) + (low ? " == 0ULL)" : " != 0ULL)")};
    }
    const char* op = kind == "and" || kind == "nand" ? " & " : kind == "or" || kind == "nor" ? " | " : " ^ ";
    std::string value;
    for (size_t i = 1; i < terms.size(); ++i) value += (i > 1 ? op : "") + bit(terms[i]);
    value = "(" + value + ")";
    if (kind == "nand" || kind == "nor" || kind == "xnor") value = "(" + value + " ^ 1ULL)";
    return {value, {}};
}

// Move source bits [src_lo, src_lo + w) of a W-bit text to `lo` of a net.
std::string place_bits(std::string text, uint32_t from_w, uint32_t src_lo, uint32_t w, uint32_t lo, uint32_t W) {
    if (src_lo != 0 || w != from_w) text = slice_read(text, from_w, std::to_string(src_lo), w);
    if (W <= 64) return lo ? "((" + text + ") << " + std::to_string(lo) + ")" : text;
    if (lo == 0 && w == W) return text;
    return ty(W) + "::zero()" + (w <= 64 ? ".put_u64(" + std::to_string(lo) + ", " + std::to_string(w) + ", " + text + ")"
                                        : ".put_wide(" + std::to_string(lo) + ", " + text + ")");
}

static int strength_rank(uint8_t code) {
    switch (code) {
        case 1: return 0;
        case 2: return 1;
        case 4: return 2;
        case 8: return 3;
        case 16: return 4;
        case 32: return 5;
        case 128: return 7;
        default: return 6;
    }
}

void emit_net(const ResolvedNet& net, bool comb, std::string& o, int in) {
    Sig* const s = net.sig;
    // Bits with a driver of their own are resolved and stored by themselves.
    const uint32_t base = net.part ? net.drivers.front().lo : 0, W = net.part ? net.drivers.front().w : s->w;
    Node* const saved = cur_scope_;
    const std::string I = ind_s(in);
    const auto sampled = sampled_drivers_.find(s);
    bool up = false, down = false, uniform = true;
    std::vector<const NetDriver*> list;
    // A pull is stronger than a weak driver, and as strong as one with the strength pull.
    const auto weak = [](uint8_t code) { const int rank = strength_rank(code); return rank > 0 && rank <= strength_rank(32); };
    const bool beaten = std::any_of(net.drivers.begin(), net.drivers.end(), [&](const NetDriver& d) { return !(d.pull && default_strength(d)) && (weak(d.s0) || weak(d.s1)); });
    for (const NetDriver& d : net.drivers) {
        // Otherwise a pull on the whole net only decides the bits nobody drives.
        if (sampled == sampled_drivers_.end() && d.pull && d.w == W && default_strength(d) && !beaten) (d.pull > 0 ? up : down) = true;
        else list.push_back(&d);
    }
    NetDriver both_low;
    if (up && down) { // Opposing pulls conflict like any other equal drivers.
        both_low.pull = -1;
        both_low.w = W;
        list.push_back(&both_low);
    }
    if (up != down && W <= 64 && compat() && std::all_of(list.begin(), list.end(), [&](const NetDriver* d) { return never_drives(*d); })) {
        cur_scope_ = saved;
        LV lv;
        lv.sig = s;
        lv.w = W;
        emit_store(lv, "vsim_rt::sv_tri_pull_u64(" + std::to_string(W) + "u, " + (up ? "true" : "false") + ")", false, comb, o, in);
        return;
    }
    struct Text { std::string value, plane; uint8_t s0, s1; bool copy = false; };
    std::vector<Text> texts;
    for (const NetDriver* d : list) {
        cur_scope_ = d->scope ? d->scope : top_node_;
        const uint32_t lo = d->lo - base;
        Text t{{}, range_const(lo, d->w, W), d->s0, d->s1};
        if (d->pull) {
            t.value = d->pull > 0 ? t.plane : zeroc(W);
            if (!t.s0) t.s0 = d->pull > 0 ? 1 : 32;
            if (!t.s1) t.s1 = d->pull > 0 ? 32 : 1;
        } else if (d->prim) {
            auto [value, enable] = gate_drive(d->prim);
            t.value = place_bits(fit(value, 1, false, d->w), d->w, 0, d->w, lo, W);
            if (!enable.empty()) t.plane = "(" + enable + " ? " + t.plane + " : " + zeroc(W) + ")";
        } else {
            const SW sw = self(d->rhs);
            const uint32_t ctx = std::max(d->ctx_w, sw.w);
            t.value = place_bits(gen(d->rhs, ctx, sw.s), ctx, d->src_lo, d->w, lo, W);
            if (may_float(d->rhs)) t.plane = place_bits(gen_plane(d->rhs, ctx, sw.s), ctx, d->src_lo, d->w, lo, W);
            t.copy = d->rhs->object_type() != OT::Operation && d->rhs->object_type() != OT::Constant;
        }
        uniform = uniform && (t.s0 == 0 || t.s0 == 64) && (t.s1 == 0 || t.s1 == 64);
        texts.push_back(std::move(t));
    }
    cur_scope_ = saved;
    const std::string T = ty(W);
    o += I + "{\n";
    for (Text& t : texts) {
        const std::string v = tmp(), p = tmp();
        o += I + "  const " + T + " " + v + " = " + t.value + ";\n" + I + "  const " + T + " " + p + " = " + t.plane + ";\n";
        t.value = v;
        t.plane = p;
        // A highz strength leaves the net alone for that value.
        if (t.s0 == 1 && t.s1 == 1) t.plane = zeroc(W);
        else if (t.s0 == 1) t.plane = "(" + p + " & " + v + ")";
        else if (t.s1 == 1) t.plane = "(" + p + " & ~" + v + ")";
    }
    if (sampled != sampled_drivers_.end()) {
        for (size_t i = 0; i < texts.size(); ++i) {
            LV target;
            target.w = W;
            target.sig = sampled->second[i].value;
            emit_store(target, texts[i].value, false, comb, o, in + 1);
            target.sig = sampled->second[i].enable;
            emit_store(target, texts[i].plane, false, comb, o, in + 1);
        }
    }
    const std::string pull = up ? "true" : "false";
    const int kind = s->net_type == V::VpiWor || s->net_type == V::VpiTriOr ? 1 : is_wired(s) ? 2 : 0;
    std::string value;
    if (kind == 0 && texts.size() == 1 && texts[0].copy && !up && !down) {
        value = texts[0].value;
    } else if (kind == 0 && compat() && W <= 64) {
        for (const Text& t : texts) {
            if (!value.empty()) value += ", ";
            if (uniform) value += "std::pair<uint64_t, uint64_t>{" + t.value + ", " + t.plane + "}";
            else value += "vsim_rt::StrengthDriver{" + t.value + ", " + t.plane + ", " + std::to_string(t.s0) + "u, " + std::to_string(t.s1) + "u}";
        }
        value = uniform ? "vsim_rt::sv_tri_resolve_u64(" + std::to_string(W) + "u, " + pull + ", {" + value + "})"
                        : "vsim_rt::sv_strength_resolve_u64({" + value + "}, " + std::to_string(W) + "u, " + pull + ")";
    } else {
        any_net_helper_ = true;
        for (const Text& t : texts)
            value += (value.empty() ? "" : ", ") + ("{" + t.value + ", " + t.plane) + ", " + std::to_string(strength_rank(t.s0)) + ", " +
                     std::to_string(strength_rank(t.s1)) + "}";
        value = "vsim_resolve_net<" + T + ">(" + std::to_string(kind) + ", " + (up ? onesc(W) : zeroc(W)) + ", {" + value + "})";
    }
    LV lv;
    lv.sig = s;
    lv.w = W;
    lv.slice = net.part;
    if (net.part) lv.lo = std::to_string(base);
    if (auto it = drive_planes_.find(s); it != drive_planes_.end()) {
        std::string plane;
        for (const Text& t : texts) plane += (plane.empty() ? "" : " | ") + t.plane;
        if (!s->is_net && !net.part) { // Unassigned bits of a variable are not high impedance.
            std::vector<uint64_t> spare((W + 63u) / 64u, ~uint64_t{0});
            for (const NetDriver& d : net.drivers)
                for (uint32_t b = d.lo; b < d.lo + d.w; ++b) spare[b / 64] &= ~(uint64_t{1} << (b % 64));
            plane += " | " + limb_const(std::move(spare), W);
        }
        LV pv;
        pv.sig = it->second;
        pv.w = W;
        pv.slice = lv.slice;
        pv.lo = lv.lo;
        emit_store(pv, plane, false, comb, o, in + 1);
    }
    emit_store(lv, value, false, comb, o, in + 1);
    o += I + "}\n";
}

// Literal and pulled nets settle before variable initializers read them.
void init_constant_nets(std::string& o) {
    for (const ResolvedNet& net : nets_) {
        const bool fixed = std::all_of(net.drivers.begin(), net.drivers.end(), [&](const NetDriver& d) {
            cur_scope_ = d.scope;
            return d.pull || (!d.prim && eval_const_4state(d.rhs).ok);
        });
        if (fixed) emit_net(net, false, o, 2);
    }
}

static const char* net_helper() {
    return R"(  // Resolve drivers level by level. Equal levels combine as OR, or as AND for
  // wand. `kind` is 0 for wire, 1 for wor and 2 for wand.
  template <class T> struct NetDrive { T value, driven; int rank0, rank1; };
  template <class T> static T vsim_resolve_net(int kind, const T& pull, std::initializer_list<NetDrive<T>> drivers) {
    const auto level = [&](int rank) { return [rank](const auto& d) { return d.rank0 == rank && d.rank1 == rank; }; };
    if (drivers.size() && drivers.begin()->rank0 > 0 && std::all_of(drivers.begin(), drivers.end(), level(drivers.begin()->rank0))) {
      T ones{}, zeros{};
      for (const auto& d : drivers) {
        ones = ones | (d.value & d.driven);
        zeros = zeros | (d.driven & ~d.value);
      }
      return (kind == 2 ? T(ones & ~zeros) : ones) | (pull & ~(ones | zeros));
    }
    T out{}, known{};
    for (int rank = 7; rank > 0; --rank) {
      T ones{}, zeros{};
      for (const auto& d : drivers) {
        if (d.rank1 == rank) ones = ones | (d.value & d.driven);
        if (d.rank0 == rank) zeros = zeros | (d.driven & ~d.value);
      }
      out = out | ((kind == 2 ? T(ones & ~zeros) : ones) & ~known);
      known = known | ones | zeros;
    }
    return out | (pull & ~known);
  }
)";
}
