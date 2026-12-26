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

std::string late_members() const {
    if (!late_stores_) return {};
    return "  vsim_rt::LateStores _late;\n" + late_members_ +
           "  void _late_fire() {\n    _late.run(this);\n    _coro_nba_pending = true;\n" +
           (skips_settle_ ? "    _due |= " + lit(kProcessRan) + ";\n" : "") + "  }\n";
}
