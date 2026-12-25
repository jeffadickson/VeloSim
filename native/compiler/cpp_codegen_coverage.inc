// Members of Gen that count coverage points in the generated model.
//
// `_vcov` holds the counters. `_vcov_on` is 1 while code runs because of a real event, and 0 while combinational
// logic is evaluated again only to settle: such logic counts once for each cause of its inputs changing.

CoveragePlan cov_;
bool cov_active_ = false;
int cov_mute_ = 0;                                       ///< Generating a copy of code that already counts.
const Node* cov_stmt_ = nullptr;                         ///< Statement whose counting code is being placed.
std::unordered_map<const Item*, uint64_t> cov_causes_;   ///< Bits of `_vcov_cause` that make an item count.
std::unordered_map<int, uint64_t> cov_triggers_;         ///< Bits of clocked items.
std::map<std::string, uint64_t> cov_probes_;             ///< Signals watched for changes: C++ name and bit.
std::map<std::string, std::string> cov_probe_types_;

uint64_t cov_input_causes_ = 0;

static constexpr uint64_t kCovAll = uint64_t{1} << 63; ///< Startup: everything counts.

std::string cov_owner() const { return cur_cls_ ? "_g_top->" : ""; }

std::string cov_hit(int point) const {
    const auto owner = cov_owner();
    return owner + "_vcov[" + std::to_string(point) + "] += " + owner + "_vcov_on;";
}

void plan_coverage_points() {
    if (!opts_.coverage.any()) return;
    if (opts_.four_state || !compat()) {
        err("VSIM_UNSUPPORTED coverage requires the two-state backend and the VerilatedContext interface");
        return;
    }
    opts_.threads = 1; // Counters are plain integers.
    Node* const saved_scope = cur_scope_;
    const auto quietly = [&](auto query) {
        const size_t errors = res_.errors.size();
        const auto value = query();
        while (res_.errors.size() > errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
        return value;
    };
    CoverageTypes types;
    types.enter = [&](Node* scope) { cur_scope_ = scope; };
    types.width = [&](Node* n) {
        const auto signal = sig_by_node_.find(n);
        return signal != sig_by_node_.end() ? signal->second->w : quietly([&] { return self(n).w; });
    };
    types.is_signed = [&](Node* n) { return quietly([&] { return self(n).s; }); };
    types.is_real = [&](Node* n) { return quietly([&] { return is_real_expr(n); }); };
    types.constant = [&](Node* n, uint32_t width) -> std::optional<CoverageValue> {
        const bool named = n->object_type() == OT::EnumConst || n->object_type() == OT::Parameter;
        const ConstVal c = quietly([&] { return named ? parse_const(n) : eval_const_4state(n); });
        if (!c.ok || width == 0) return std::nullopt;
        CoverageValue value((width + 63) / 64);
        for (uint32_t bit = 0; bit < width; ++bit) {
            const uint32_t from = c.fill ? 0 : bit < c.w ? bit : c.sgn ? c.w - 1 : UINT32_MAX;
            if (from == UINT32_MAX) break;
            if (from / 64 < c.b4.size() && (c.b4[from / 64] >> (from % 64) & 1)) return std::nullopt;
            if (from / 64 < c.words.size() && (c.words[from / 64] >> (from % 64) & 1)) value[bit / 64] |= uint64_t{1} << (bit % 64);
        }
        return value;
    };
    cov_ = plan_coverage(db_, opts_.coverage, opts_.scope_root, types);
    cur_scope_ = saved_scope;
    for (const auto& message : cov_.errors) err("VSIM_INVALID_INPUT " + message);
    cov_active_ = !cov_.points.empty();
}

/// Tests one operand value. A call keeps the value it returned when the statement ran.
std::string cov_term(const CoverageTerm& term) {
    Node* const n = const_cast<Node*>(term.expr);
    ++cov_mute_;
    const SW size = self(n);
    const uint32_t width = std::max<uint32_t>(size.w, 1);
    const auto kept = cov_.captures.find(n);
    std::string code = kept != cov_.captures.end() ? cov_owner() + "_vcov_kept[" + std::to_string(kept->second) + "]" : gen(n, width, size.s);
    if (term.bit >= 0)
        code = width > 64 ? "((((" + code + ") >> " + std::to_string(term.bit) + ").low64() & 1u) != 0)"
                          : "(((" + code + ") >> " + std::to_string(term.bit) + ") & 1u)";
    else code = kept != cov_.captures.end() ? "(" + code + " != 0)" : nz(code, width);
    --cov_mute_;
    return term.value ? code : "!" + code;
}

/// Counts matches of a cover property, sequence or statement.
std::string cov_cover(const Node* n, const std::string& matches) const {
    const auto point = cov_.covers.find(n);
    if (point == cov_.covers.end()) return {};
    return cov_owner() + "_vcov[" + std::to_string(point->second) + "] += static_cast<uint32_t>(" + matches + "); ";
}

void cov_place(const std::vector<CoverageHit>& hits, std::string& o, int in) {
    for (const auto& hit : hits) {
        std::string test;
        for (const auto& term : hit.when) test += (test.empty() ? "" : " && ") + cov_term(term);
        o += ind_s(in) + (test.empty() ? "" : "if (" + test + ") ") + cov_hit(hit.point) + "\n";
    }
}

/// Lets logic that depends on clocked signals count, once their new values are in place.
std::string cov_committed(const std::string& in, bool may_wait) const {
    if (!cov_active_) return {};
    return in + (may_wait ? "if (!_coro_nba_pending) " : "") + "{ _vcov_cause |= _vcov_next; _vcov_next = 0; }\n";
}

const Sig* cov_signal(const Node* variable) const {
    const auto found = sig_by_node_.find(variable);
    return found != sig_by_node_.end() && found->second->vkind == 0 ? found->second : nullptr;
}

/// Surrounds a generated statement with its counting code. Generators may hand a statement on to each other.
template <class Generate>
void cov_statement(Node* s, std::string& o, int in, Generate generate) {
    if (!cov_active_ || !s || s == cov_stmt_) { generate(); return; }
    const auto it = cov_.statements.find(s);
    const Node* const outer = cov_stmt_;
    cov_stmt_ = s;
    if (const auto machines = cov_.clocked.find(s); machines != cov_.clocked.end() && !cov_mute_)
        for (const int m : machines->second)
            if (const Sig* state = cov_signal(cov_.machines[static_cast<size_t>(m)].variable)) {
                const auto k = std::to_string(m);
                o += ind_s(in) + "if (!_vcov_clocked" + k + ") { _vcov_clocked" + k + " = true; _vcov_state" + k + " = " + state->cpp + "; }\n";
            }
    if (it != cov_.statements.end() && !cov_mute_) cov_place(it->second.before, o, in);
    generate();
    if (it != cov_.statements.end() && !cov_mute_) cov_place(it->second.after, o, in);
    cov_stmt_ = outer;
}

/// Adds counting to a generated expression, for points that depend on its value.
std::string cov_expression(const Node* n, std::string code, uint32_t width) {
    if (cov_mute_) return code;
    if (const auto it = cov_.captures.find(n); it != cov_.captures.end() && width <= 64)
        code = "(" + cov_owner() + "_vcov_kept[" + std::to_string(it->second) + "] = static_cast<uint64_t>(" + code + "))";
    if (const auto it = cov_.choices.find(n); it != cov_.choices.end()) {
        const auto& choice = it->second;
        std::string body;
        if (choice.yes == choice.no) {
            for (const int point : choice.yes) body += cov_hit(point) + " ";
        } else {
            for (const int point : choice.yes) body += "if (" + nz("_v", width) + ") " + cov_hit(point) + " ";
            for (const int point : choice.no) body += "if (!" + nz("_v", width) + ") " + cov_hit(point) + " ";
        }
        code = "[&](auto _v) { " + body + "return _v; }(" + code + ")";
    }
    return code;
}

/// Works out which events make each combinational item count.
void cov_find_causes() {
    cov_causes_.clear();
    cov_triggers_.clear();
    cov_probes_.clear();
    cov_probe_types_.clear();
    cov_input_causes_ = 0;
    if (!cov_active_) return;
    int next = 0;
    const auto fresh = [&] { return uint64_t{1} << (next++ % 63); };
    std::map<std::string, uint64_t> triggers;
    std::unordered_map<int, uint64_t> from; // signal or array id -> causes
    std::set<int> driven, probed;
    for (const auto& it : items_)
        if (it->k == IK::Cont || it->k == IK::Bind || it->k == IK::Comb) driven.insert(it->rw.writes.begin(), it->rw.writes.end());
    for (size_t i = 0; i < items_.size(); ++i) {
        const auto& it = *items_[i];
        if (it.k != IK::Seq) continue;
        std::string name;
        for (const auto& [id, rising] : it.edge_use) name += (rising ? "+" : "-") + std::to_string(id) + ",";
        for (const int id : it.chg_use) name += "~" + std::to_string(id) + ",";
        auto [known, added] = triggers.try_emplace(name, 0);
        if (added) known->second = fresh();
        cov_triggers_[static_cast<int>(i)] = known->second;
        for (const int id : it.rw.writes) from[id] |= known->second;
        driven.insert(it.rw.writes.begin(), it.rw.writes.end());
    }
    // Everything else that combinational logic reads is set from outside, or by a process that waits.
    std::set<int> read;
    for (const auto& it : items_)
        if (it->k == IK::Cont || it->k == IK::Bind || it->k == IK::Comb) read.insert(it->rw.reads.begin(), it->rw.reads.end());
    for (const auto& s : sigs_) {
        if (s->local || s->vkind != 0 || !read.contains(s->id) || driven.contains(s->id) || s->cpp.empty()) continue;
        const uint64_t bit = fresh();
        from[s->id] |= bit;
        if (s->top_port) cov_input_causes_ |= bit;
        cov_probes_[s->cpp] = bit;
        cov_probe_types_[s->cpp] = stype(s->w);
    }
    std::map<int, RW> groups;
    for (const auto& it : items_)
        if (it->grp >= 0) {
            groups[it->grp].reads.insert(it->rw.reads.begin(), it->rw.reads.end());
            groups[it->grp].writes.insert(it->rw.writes.begin(), it->rw.writes.end());
        }
    for (bool changed = true; changed;) {
        changed = false;
        for (const auto& it : items_) {
            if (it->k != IK::Cont && it->k != IK::Bind && it->k != IK::Comb) continue;
            const RW& rw = it->grp >= 0 ? groups[it->grp] : it->rw;
            uint64_t causes = it->change_event ? 0 : kCovAll; // `always @(a)` waits for a change first.
            for (const int id : rw.reads)
                if (const auto f = from.find(id); f != from.end()) causes |= f->second;
            cov_causes_[it.get()] = causes;
            for (const int id : it->rw.writes) {
                auto& have = from[id];
                if ((have | (causes & ~kCovAll)) != have) { have |= causes & ~kCovAll; changed = true; }
            }
        }
    }
}

/// Causes that make a combinational item count, or 0 if it has nothing to count.
uint64_t cov_waits_for(const Item& it) const {
    if (!cov_active_ || it.code.find("_vcov") == std::string::npos) return 0;
    const auto causes = cov_causes_.find(&it);
    return causes == cov_causes_.end() ? kCovAll : causes->second;
}

/// Code of a combinational item, counting only if one of its causes is pending.
std::string cov_gated(const Item& it) const {
    const uint64_t causes = cov_waits_for(it);
    return causes ? "    _vcov_on = (_vcov_cause & " + lit(causes) + ") != 0;\n" + it.code : it.code;
}

/// Notes which watched signals changed since the last evaluation.
std::string cov_probe_code() const {
    std::string o;
    for (const auto& [name, bit] : cov_probes_)
        o += "    if (!(_vcov_was_" + name + " == " + name + ")) { _vcov_was_" + name + " = " + name + "; _vcov_cause |= " + lit(bit) + "; }\n";
    if (!o.empty() || cov_active_) o += "    if (_vcov_hold) _vcov_cause = 0;\n";
    return o;
}

std::string cov_members() const {
    if (!cov_active_) return {};
    const auto quoted = [](const std::string& text) {
        std::string out = "\"";
        for (const char c : text) {
            if (c == '\001') out += "\\001";
            else if (c == '\002') out += "\\002\"\""; // Keep a following digit out of the escape.
            else { if (c == '\\' || c == '"') out += '\\'; out += c; }
        }
        return out + "\"";
    };
    std::string o = "  // ---- Coverage ----\n  static inline const vsim_rt::CoveragePoint _vcov_points[] = {\n";
    for (const auto& p : cov_.points) o += "    {" + quoted(p.key) + ", " + quoted(p.hier) + "},\n";
    o += "  };\n  uint32_t* _vcov = nullptr;\n  uint32_t _vcov_on = 1, _vcov_static = 0;\n"
         "  uint64_t _vcov_cause = 0, _vcov_next = 0;\n  bool _vcov_hold = true, _vcov_done = false, _vcov_ran = false;\n";
    if (!cov_.captures.empty()) o += "  uint64_t _vcov_kept[" + std::to_string(cov_.captures.size()) + "] = {};\n";
    for (const auto& [name, type] : cov_probe_types_) o += "  " + type + " _vcov_was_" + name + "{};\n";
    return o;
}

/// Signals and arrays that can only change when a clocked process ran. A clock that moves without that leaves them alone.
std::set<int> cov_clocked_only() const {
    std::set<int> stays, moves;
    if (!skips_settle_) return stays;
    for (const auto& s : sigs_)
        if (s->top_port || s->forced) moves.insert(s->id);
    std::set<const Item*> settled;
    for (int i : parts_[0].comb) {
        settled.insert(items_[static_cast<size_t>(i)].get());
        if (const auto causes = item_causes_.find(i); causes != item_causes_.end() && causes->second)
            moves.insert(items_[static_cast<size_t>(i)]->rw.writes.begin(), items_[static_cast<size_t>(i)]->rw.writes.end());
    }
    for (const auto& it : items_)
        if (it->k != IK::Seq && !settled.contains(it.get())) moves.insert(it->rw.writes.begin(), it->rw.writes.end());
    for (bool grew = true; grew;) {
        grew = false;
        for (const Item* it : settled)
            if (intersects(it->rw.reads, moves))
                for (int w : it->rw.writes) grew |= moves.insert(w).second;
    }
    for (const auto& s : sigs_)
        if (!moves.contains(s->id)) stays.insert(s->id);
    for (const auto& a : arrs_)
        if (!moves.contains(a->id)) stays.insert(a->id);
    return stays;
}

/// The cells of settled logic that are the only place where each signal is written, as bits of each word of cells.
/// Such a signal needs no comparison unless one of its cells ran.
std::map<int, std::map<int, uint64_t>> cov_written_by_cells() const {
    std::map<int, std::map<int, uint64_t>> cells;
    if (!skips_settle_ || cell_bit_.empty()) return cells;
    std::set<int> elsewhere;
    for (const auto& s : sigs_)
        if (s->top_port || s->forced || s->alias_of) elsewhere.insert(s->id);
    const std::set<int> settled(parts_[0].comb.begin(), parts_[0].comb.end());
    for (size_t i = 0; i < items_.size(); ++i)
        for (int w : items_[i]->rw.writes) {
            const int item = static_cast<int>(i);
            if (!settled.contains(item)) elsewhere.insert(w);
            else {
                const auto [word, bit] = cell_bit_[static_cast<size_t>(cell_of_.at(item))];
                cells[w][word] |= uint64_t{1} << bit;
            }
        }
    for (const auto& f : fns_) elsewhere.insert(f->rwset.writes.begin(), f->rwset.writes.end());
    for (const auto& c : classes_)
        for (const Fn* m : c->methods) elsewhere.insert(m->rwset.writes.begin(), m->rwset.writes.end());
    for (int id : elsewhere) cells.erase(id);
    return cells;
}

/// Compares every covered signal with its last value, which is 0 at first, and follows the state machines that were clocked.
std::string cov_toggle_method() const {
    if (!cov_active_) return {};
    std::string fields, machines, body, clocked;
    const std::set<int> clocked_only = cov_clocked_only();
    const auto by_cells = cov_written_by_cells();
    std::map<std::map<int, uint64_t>, std::string> settled; // Comparisons for each set of cells
    size_t number = 0;
    for (const auto& t : cov_.toggles) {
        const auto signal = sig_by_node_.find(t.variable);
        const auto array = arr_by_node_.find(t.variable);
        const Sig* const s = signal != sig_by_node_.end() ? signal->second : nullptr;
        const Arr* const a = array != arr_by_node_.end() ? array->second : nullptr;
        if (s ? s->vkind != 0 || s->mixed_record : !a || a->akind != 0) continue;
        const uint32_t width = s ? s->w : a->ew;
        for (size_t i = 0; i < t.bits.size();) {
            // One comparison for each word that has covered bits.
            const uint32_t element = t.bits[i].element, word = t.bits[i].bit / 64;
            const size_t first = i;
            uint64_t mask = 0;
            for (; i < t.bits.size() && t.bits[i].element == element && t.bits[i].bit / 64 == word; ++i) mask |= uint64_t{1} << (t.bits[i].bit % 64);
            std::string value = s ? s->cpp : a->cpp + "[" + std::to_string(element) + "]";
            value = width > 64 ? "(" + value + ").w[" + std::to_string(word) + "]" : "static_cast<uint64_t>(" + value + ")";
            const int id = s ? s->id : a->id;
            const auto cells = by_cells.find(id);
            (cells != by_cells.end() ? settled[cells->second] : clocked_only.contains(id) ? clocked : body) +=
                    "    vsim_rt::cover_toggles(_vcov + " + std::to_string(static_cast<size_t>(t.point) + 2 * first) + ", " + value + ", _vcov_last[" +
                    std::to_string(number++) + "], " + lit(mask) + ");\n";
        }
    }
    for (size_t m = 0; m < cov_.machines.size(); ++m) {
        const auto& machine = cov_.machines[m];
        const Sig* const state = cov_signal(machine.variable);
        const Sig* const reset = machine.reset ? cov_signal(machine.reset) : nullptr;
        if (!state) continue;
        const std::string k = std::to_string(m), was = "_vcov_state" + k;
        const auto is = [&](const std::string& value, int index) {
            const auto& want = machine.states[static_cast<size_t>(index)].value;
            if (state->w <= 64) return "(static_cast<uint64_t>(" + value + ") == " + lit(want[0]) + ")";
            std::string test;
            for (size_t w = 0; w < want.size(); ++w) test += (w ? " && " : "(") + value + ".w[" + std::to_string(w) + "] == " + lit(want[w]);
            return test + ")";
        };
        machines += "  bool _vcov_clocked" + k + " = false;\n  " + stype(state->w) + " " + was + "{};\n";
        body += "    if (_vcov_clocked" + k + (use_coro_ ? " && !_coro_nba_pending" : "") + ") {\n      _vcov_clocked" + k + " = false;\n";
        std::string unknown;
        for (size_t i = 0; i < machine.states.size(); ++i) {
            const int index = static_cast<int>(i);
            body += "      if (!" + is(was, index) + " && " + is(state->cpp, index) + ") ++_vcov[" + std::to_string(machine.states[i].point) + "];\n";
            unknown += "!" + is(was, index) + " && ";
        }
        for (const auto& arc : machine.arcs) {
            std::string from;
            if (arc.source == CoverageMachine::kReset) {
                if (!reset) continue;
                from = (machine.reset_low ? "!" : "") + nz(reset->cpp, reset->w) + " && ";
            } else from = arc.source == CoverageMachine::kDefault ? unknown : is(was, arc.source) + " && ";
            body += "      if (" + from + is(state->cpp, arc.target) + ") ++_vcov[" + std::to_string(arc.point) + "];\n";
        }
        body += "    }\n";
    }
    if (number) fields = "  uint64_t _vcov_last[" + std::to_string(number) + "] = {};\n";
    for (const auto& [cells, compares] : settled) {
        std::string test;
        for (const auto& [word, bits] : cells) test += (test.empty() ? "" : " || ") + ("(_vcov_cells[" + std::to_string(word) + "] & " + lit(bits)) + ")";
        body += "    if (" + test + ") {\n" + compares + "    }\n";
    }
    if (skips_settle_) body += "    _vcov_cells.fill(0);\n";
    return fields + machines + "  bool _vcov_quiet = false;\n  void _vcov_toggles([[maybe_unused]] bool _ran = true) {\n" + body +
           (clocked.empty() ? "" : "    if (_ran) {\n" + clocked + "    }\n") + "  }\n";
}

std::string cov_constructor() const {
    if (!cov_active_) return {};
    std::string o = "    _vcov = _ctx->coveragep()->add(_vcov_points, " + std::to_string(cov_.points.size()) + ");\n";
    for (const int point : cov_.startup) o += "    ++_vcov[" + std::to_string(point) + "];\n";
    if (deferred_start()) o += cov_traced_counters();
    return o;
}

/// Shows the counters of --trace-coverage as variables of the instance they belong to. Needs `_vcov`.
std::string cov_traced_counters() const {
    std::string o;
    if (!cov_active_ || !registry()) return o;
    for (size_t i = 0; i < cov_.points.size(); ++i) {
        const auto& p = cov_.points[i];
        const auto scope = scope_index_.find(p.scope);
        if (p.trace.empty() || scope == scope_index_.end()) continue;
        o += "    vsim_rt::Runtime::instance().add_sig(" + std::to_string(scope->second) + ", \"" + cstr(p.trace) + "\"" +
             ", _vcov + " + std::to_string(i) + ", 32, 0, false, 31, 0, true);\n";
    }
    return o;
}
