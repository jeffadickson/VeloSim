// Included inside class Gen.
//
// An assignment or a port connection often packs unrelated bits into one vector, inverts or copies
// the vector, and another one takes it apart again. As one item it makes every bit that it writes
// depend on every bit that it reads, which can close a loop that the design doesn't have. In a
// settle loop such an item is divided at the positions where the logic of the loop takes the
// vectors apart. Each part then depends only on the bits that it needs.

// Bits of a target that all come from the same place: from the bits at `sources` one by one, or from logic that
// isn't taken apart.
struct Lane {
    int64_t to = 0;    // position in the target
    uint32_t w = 0;
    bool whole = false; // can't be divided
    std::vector<std::pair<int, int64_t>> sources; // signals and positions
};

// Where each part of the target of an assignment is stored: position in the target, width, signal, position in it.
struct TargetPart { int64_t at; uint32_t w; int id; int64_t lo; };

struct Divided {
    std::vector<TargetPart> target;
    std::vector<Lane> lanes;
    Access common; // what every bit needs
};

// What a statement sets and reads, by the ids of signals and arrays.
struct Effect {
    std::set<int> sets;     // by itself and by the statements in it
    Access writes;          // the bits that an assignment sets
    Access reads;           // by itself: conditions, positions and the right-hand side
    bool assigns = false;   // an assignment
    Node* outer = nullptr;  // the statement around it
    std::optional<Divided> division; // of an assignment, if it can be divided
};
using Effects = std::unordered_map<Node*, Effect>;

static bool is_operation(Node* n) { return n && n->object_type() == OT::Operation; }

// The driver of a wire that is generated where the wire is read, if a part of its value can be asked for.
Item* divisible_driver(Sig* s) {
    Item* driver = folded_driver(s);
    if (!driver || (driver->k != IK::Cont && driver->k != IK::Bind) || driver->prim || driver->net >= 0 || driver->is_inout_bind) return nullptr;
    return whole_target(*driver) == storage(s) && !is_real_expr(driver->rhs) ? driver : nullptr;
}

// The plain variable that an item assigns as a whole, or null.
Sig* whole_target(const Item& it) {
    if (!it.lhs || it.lhs->object_type() != OT::RefObj) return nullptr;
    Node* const outer = std::exchange(cur_scope_, it.lscope);
    const Ref r = resolve_ref(it.lhs);
    cur_scope_ = outer;
    return r.sig && plain_bits(*r.sig) ? storage(r.sig) : nullptr;
}

// Whether each element of an array is a vector.
static bool plain_elements(const Arr& a) {
    return a.akind == 0 && a.ew && !a.forced && a.axes.empty() && !a.elem_is_str && !a.elem_is_real && !a.elem_is_event && !a.elem_cls && !a.function_local && !a.block_array && !a.static_prop;
}

static bool plain_bits(const Sig& s) {
    return s.vkind == 0 && !s.mixed_record && !s.string_record && !s.is_scalar_ref && !s.local && !s.parr;
}

// Runs F in the scope in which the value of a folded wire is generated.
template <class F>
auto in_driver(Item& driver, F&& f) {
    Item* const item = std::exchange(cur_item_, &driver);
    Node* const scope = std::exchange(cur_scope_, driver.rscope);
    Fn* const function = std::exchange(cur_fn_, nullptr);
    const auto wanted = std::exchange(part_of_, std::nullopt);
    auto result = f();
    part_of_ = wanted;
    cur_fn_ = function;
    cur_scope_ = scope;
    cur_item_ = item;
    return result;
}

// Bits of a wire that is generated where it is read.
std::string folded_bits(const Sig* s, Item& driver, int64_t lo, uint32_t w, unsigned depth = 0) {
    return in_driver(driver, [&] {
        const SW value = self(driver.rhs);
        return gen_bits(driver.rhs, std::max(value.w, s->w), value.s, lo, w, depth);
    });
}

// Bits LO to LO + W - 1 of an expression that is generated with the width FULL. Reads only what they need.
std::string gen_bits(Node* n, uint32_t full, bool sign, int64_t lo, uint32_t w, unsigned depth = 0) {
    if (n && n->object_type() == OT::Constant) return slice_read(gen(n, full, sign), full, std::to_string(lo), w); // '1 fills every width
    if (!sign && self(n).w < full && lo < self(n).w && lo + w > self(n).w && !is_operation(n)) { // some of the bits above it
        const uint32_t low = static_cast<uint32_t>(self(n).w - lo);
        return fit(gen_bits(n, full, sign, lo, low, depth + 1), low, false, w);
    }
    const auto of_whole = [&] { return slice_read(gen(n, full, sign), full, std::to_string(lo), w); };
    if (!n || depth > 64 || (lo == 0 && w == full)) return of_whole();
    const SW own = self(n);
    if (Access reads; !is_operation(n) && find_reads(n, reads))
        if (const auto chosen = chosen_bits(n); chosen && lo + w <= chosen->w) return choose(chosen->sig, chosen->element, chosen->lo + static_cast<uint32_t>(lo), w);
    if (is_operation(n)) {
        const auto ops = lst(n, "Operands");
        const auto part = [&](size_t i) { return gen_bits(ops[i], full, sign, lo, w, depth + 1); };
        const auto operands = parts_of(n);
        if (!operands.empty() && !(n->get_field_int("VpiOpType") == V::VpiCastOp && own.s && lo + w > own.w)) {
            std::vector<std::pair<std::string, uint32_t>> joined; // from the right
            uint32_t covered = 0;
            for (const Part& p : operands) {
                const int64_t first = std::max<int64_t>(p.at, lo), last = std::min<int64_t>(int64_t{p.at} + p.w, lo + w);
                if (first >= last) continue;
                const SW type = self(p.value);
                const auto some = static_cast<uint32_t>(last - first);
                joined.emplace_back(gen_bits(p.value, std::max(type.w, p.w), type.s, first - p.at, some, depth + 1), some);
                covered += some;
            }
            if (covered < w) joined.emplace_back(zeroc(w - covered), w - covered);
            std::ranges::reverse(joined);
            return joined.size() == 1 ? joined.front().first : joined_parts(std::move(joined), w);
        }
        const auto inverted = [&](const std::string& v) { return w > 64 ? "(~" + v + ")" : and_mask("(~" + v + ")", w); };
        switch (n->get_field_int("VpiOpType")) {
            case V::VpiBitNegOp: return inverted(part(0));
            case V::VpiBitAndOp: return "(" + part(0) + " & " + part(1) + ")";
            case V::VpiBitOrOp: return "(" + part(0) + " | " + part(1) + ")";
            case V::VpiBitXorOp: return "(" + part(0) + " ^ " + part(1) + ")";
            case V::VpiBitXNorOp: return inverted("(" + part(0) + " ^ " + part(1) + ")");
            case V::VpiConditionOp: {
                if (ops.size() != 3) break;
                if (const auto fixed = decided(ops[0])) return part(*fixed ? 1 : 2);
                const uint32_t cw = std::max<uint32_t>(self(ops[0]).w, 1);
                return "(" + nz(gen(ops[0], cw, self(ops[0]).s), cw) + " ? " + part(1) + " : " + part(2) + ")";
            }
            case V::VpiMultiConcatOp: {
                const uint32_t ow = self_concat_w(ops[1]);
                if (ow && lo / ow == (lo + w - 1) / ow && lo + w <= own.w) return gen_bits(ops[1], ow, self(ops[1]).s, lo % ow, w, depth + 1);
                break;
            }
            default: break;
        }
    }
    if (is_operation(n) && own.w != full) return of_whole(); // Its operands grow to the full width, so a carry isn't lost.
    if (lo >= own.w && !sign) return zeroc(w);
    if (lo + w > own.w) return of_whole();
    if (n->object_type() == OT::RefObj)
        if (Sig* s = resolve_ref(n).sig; s && plain_bits(*s)) {
            if (Item* driver = divisible_driver(s))
                return folded_bits(s, *driver, lo, w, depth + 1);
            return slice_read(rd_piece(s, n, std::to_string(lo), w), s->w, std::to_string(lo), w);
        }
    const auto outer = std::exchange(part_of_, std::optional<PartOf>({n, lo, w}));
    std::string value = gen(n, own.w, sign);
    part_of_ = outer;
    return slice_read(value, own.w, std::to_string(lo), w);
}

// Finds where bits LO to LO + W - 1 of an expression come from. TO is their place in the target.
void find_lanes(Node* n, uint32_t full, bool sign, int64_t lo, uint32_t w, int64_t to, Divided& found, unsigned depth = 0) {
    if (!w) return;
    auto& lanes = found.lanes;
    const auto opaque = [&] { lanes.push_back({to, w, true, {}}); };
    if (!n || depth > 64) return opaque();
    const SW own = self(n);
    if (is_operation(n)) {
        const auto ops = lst(n, "Operands");
        const auto part = [&](size_t i) { find_lanes(ops[i], full, sign, lo, w, to, found, depth + 1); };
        switch (n->get_field_int("VpiOpType")) {
            case V::VpiBitNegOp: return part(0);
            case V::VpiBitAndOp:
            case V::VpiBitOrOp:
            case V::VpiBitXorOp:
            case V::VpiBitXNorOp: part(0); return part(1);
            case V::VpiConditionOp:
                if (ops.size() != 3) return opaque();
                if (const auto fixed = decided(ops[0])) return part(*fixed ? 1 : 2);
                find_reads(ops[0], found.common);
                part(1);
                return part(2);
            case V::VpiMultiConcatOp:
                if (lo + w > own.w) return opaque();
                find_reads(ops[1], found.common);
                return lanes.push_back({to, w, false, {}});
            case V::VpiConcatOp: {
                int64_t at = 0;
                for (size_t i = ops.size(); i-- > 0;) {
                    const uint32_t ow = self_concat_w(ops[i]);
                    const int64_t from = std::max(lo, at), end = std::min<int64_t>(lo + w, at + ow);
                    if (from < end) find_lanes(ops[i], ow, false, from - at, static_cast<uint32_t>(end - from), to + from - lo, found, depth + 1);
                    at += ow;
                }
                if (lo + w > at) { // the bits above it are 0
                    const int64_t from = std::max(lo, at);
                    lanes.push_back({to + from - lo, static_cast<uint32_t>(lo + w - from), false, {}});
                }
                return;
            }
            default: break;
        }
    }
    if (n->object_type() == OT::Constant) return lanes.push_back({to, w, false, {}});
    if (is_operation(n) && own.w != full) return opaque();
    if (lo + w > own.w) {
        if (sign) return opaque();
        const int64_t from = std::max<int64_t>(lo, own.w);
        lanes.push_back({to + from - lo, static_cast<uint32_t>(lo + w - from), false, {}});
        if (lo >= own.w) return;
        w = static_cast<uint32_t>(own.w - lo);
    }
    if (n->object_type() == OT::RefObj)
        if (Sig* s = resolve_ref(n).sig; s && plain_bits(*s)) {
            if (folded_driver(s)) {
                Item* driver = divisible_driver(s);
                if (!driver) return opaque();
                in_driver(*driver, [&] {
                    const SW value = self(driver->rhs);
                    find_lanes(driver->rhs, std::max(value.w, s->w), value.s, lo, w, to, found, depth + 1);
                    return 0;
                });
                return;
            }
            return find_lanes_of(s, lo, w, to, found);
        }
    if (const auto places = read_places(n, own.w); !places.empty()) {
        Lane lane{to, w, false, {}};
        for (const auto& [id, at] : places) lane.sources.push_back({id, at + lo});
        return lanes.push_back(std::move(lane));
    }
    opaque();
}

// The same for a variable. The pieces of a split bus are variables of their own.
void find_lanes_of(Sig* s, int64_t lo, uint32_t w, int64_t to, Divided& found) {
    const auto bus = buses_.find(s->id);
    if (bus == buses_.end()) {
        found.lanes.push_back({to, w, folded_driver(s) != nullptr, {}});
        if (!found.lanes.back().whole) found.lanes.back().sources = {{storage(s)->id, lo}};
        return;
    }
    for (const BusPiece& p : bus->second) {
        const int64_t from = std::max(lo, p.lo), end = std::min<int64_t>(lo + w, p.lo + p.sig->w);
        if (from < end) find_lanes_of(p.sig, from - p.lo, static_cast<uint32_t>(end - from), to + from - lo, found);
    }
}

// These are used while split_loops() runs:
std::unordered_map<int, int64_t> plain_widths_; // of vectors and arrays that can be assigned in parts
std::unordered_map<int, uint32_t> element_widths_; // of these arrays
std::unordered_map<int, std::set<int64_t>> cuts_; // where the logic of the loops takes each vector apart

// What a select reads, as its code does.
RW select_uses(Node* n) {
    RW used;
    RW* const outer = std::exchange(cur_rw_, &used);
    const size_t errors = res_.errors.size();
    gen(n, std::max<uint32_t>(self(n).w, 1), false);
    while (res_.errors.size() > errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
    cur_rw_ = outer;
    use_sources(used);
    return used;
}

// Where the W bits of a select come from if it reads nothing else: a constant part of one vector or array, or the same
// part of several elements of an array, by the counter of a loop. Gives the variable and the first bit.
std::vector<std::pair<int, int64_t>> read_places(Node* n, uint32_t w) {
    const OT kind = n->object_type();
    if (kind != OT::BitSelect && kind != OT::PartSelect && kind != OT::IndexedPartSelect && kind != OT::HierPath) return {};
    const RW used = select_uses(n);
    if (!used.writes.empty() || used.reads.size() != 1) return {};
    const int id = *used.reads.begin();
    const auto* ranges = used.reads.ranges(id);
    if (!ranges || ranges->empty()) return {};
    const auto as_wide = [&](const auto& range) { return range.second - range.first == w; };
    if (ranges->size() == 1 && as_wide(ranges->front())) return {{id, ranges->front().first}};
    const auto each = element_widths_.find(id);
    if (each == element_widths_.end()) return {};
    std::vector<std::pair<int, int64_t>> places;
    for (const auto& [from, to] : *ranges)
        if (each->second == w && from % w == 0 && (to - from) % w == 0) {
            for (int64_t at = from; at < to; at += w) places.emplace_back(id, at);
        } else if (as_wide(std::pair(from, to))) places.emplace_back(id, from);
        else return {};
    return places;
}

std::vector<TargetPart> target_parts(const LV& lv) {
    std::vector<TargetPart> parts;
    if (lv.concat) {
        int64_t at = 0;
        for (size_t i = lv.parts.size(); i-- > 0;) {
            const LV& p = lv.parts[i];
            const auto inner = p.concat ? std::vector<TargetPart>{} : target_parts(p);
            if (inner.empty()) return {};
            for (const TargetPart& t : inner) parts.push_back({at + t.at, t.w, t.id, t.lo});
            at += p.w;
        }
        return parts;
    }
    if (lv.arr && plain_elements(*lv.arr) && lv.mixed_lval.empty() && lv.arr_place.empty()) {
        auto element = constant_index(lv.idx);
        if (element) *element -= lv.arr->lo;
        const auto lo = lv.slice ? constant_index(lv.lo) : std::optional<int64_t>(0);
        if (!element || *element < 0 || *element >= lv.arr->depth || !lo || *lo < 0 || *lo + lv.w > lv.arr->ew) return {};
        parts.push_back({0, lv.w, storage(lv.arr)->id, *element * lv.arr->ew + *lo});
        return parts;
    }
    if (!lv.sig || lv.arr || !lv.mixed_lval.empty() || !plain_bits(*lv.sig) || lv.sig->forced) return {};
    const auto lo = lv.slice ? constant_index(lv.lo) : std::optional<int64_t>(0);
    if (!lo || *lo < 0 || *lo + lv.w > lv.sig->w) return {};
    if (buses_.contains(lv.sig->id)) { // Each piece of it is a variable of its own.
        for (const BusPiece& p : buses_.at(lv.sig->id)) {
            const int64_t from = std::max(*lo, p.lo), to = std::min<int64_t>(*lo + lv.w, p.lo + p.sig->w);
            if (from < to) parts.push_back({from - *lo, static_cast<uint32_t>(to - from), storage(p.sig)->id, from - p.lo});
        }
        return parts;
    }
    parts.push_back({0, lv.w, storage(lv.sig)->id, *lo});
    return parts;
}

// The bits that a function uses of an argument, or null if it may use all of them.
const std::vector<std::pair<int64_t, int64_t>>* used_ranges(const Sig* param) const {
    if (!known_arguments_.contains(param->id) || !known_uses_.contains(param->id)) return nullptr;
    return known_uses_.ranges(param->id);
}

// Notes what a call reads for an argument. ALL has everything that the code of the argument names. Of that, the
// function may use only some bits, such as a field of a structure.
void note_argument(const Sig* param, Node* arg, Access& all, Access& reads) {
    const auto* ranges = used_ranges(param);
    Divided used;
    if (ranges && !is_real_expr(arg)) {
        const SW value = self(arg);
        for (const auto& [from, to] : *ranges)
            find_lanes(arg, std::max(value.w, param->w), value.s, from, static_cast<uint32_t>(to - from), 0, used);
    }
    if (used.lanes.empty() || std::ranges::any_of(used.lanes, &Lane::whole)) return reads.merge(all);
    for (const Lane& lane : used.lanes)
        for (const auto& [id, lo] : lane.sources) reads.insert_bits(id, lo, lane.w);
    reads.merge(used.common);
    for (int id : all)
        if (!reads.contains(id)) reads.insert_bits(id, 0, 0); // named, but of no effect
}

// An array, or a row of one at a constant position, whose elements are vectors.
struct ArrayPlace {
    Arr* arr;
    int64_t first; // element
    std::vector<std::pair<int64_t, int64_t>> bounds;
};
std::optional<ArrayPlace> array_place(Node* n) {
    if (!n) return std::nullopt;
    std::optional<ArrayPlace> place;
    if (n->object_type() == OT::RefObj) {
        if (Arr* a = resolve_ref(n).arr) {
            place = ArrayPlace{a, 0, a->fixed_bounds};
            if (place->bounds.empty()) place->bounds.emplace_back(a->left, a->right);
        }
    } else if (const auto sub = resolve_fixed_subarray(n); sub && !sub->path)
        if (const auto first = first_element(*sub)) place = ArrayPlace{sub->arr, *first, {sub->rem_bounds.begin(), sub->rem_bounds.end()}};
    // An array that only renames another one has the same elements in the same order.
    if (place) place->arr = storage(place->arr);
    if (!place || !plain_elements(*place->arr) || !element_widths_.contains(place->arr->id)) return std::nullopt;
    return place;
}

// The elements that an assignment of one array to another stores and reads, in pairs.
struct ElementCopy { Arr* target; Arr* source; std::vector<std::pair<int64_t, int64_t>> elements; };
std::optional<ElementCopy> element_copy(Node* lhs, Node* rhs, Node* lscope, Node* rscope) {
    Node* const scope = std::exchange(cur_scope_, lscope);
    const auto to = array_place(lhs);
    cur_scope_ = rscope;
    const auto from = to ? array_place(rhs) : std::nullopt;
    cur_scope_ = scope;
    if (!from || to->arr == from->arr || to->arr->ew != from->arr->ew || to->arr->esgn != from->arr->esgn || to->bounds.size() != from->bounds.size()) return std::nullopt;
    const auto depth = [](const ArrayPlace& p) {
        int64_t n = 1;
        for (const auto& [l, r] : p.bounds) n *= std::llabs(l - r) + 1;
        return n;
    };
    if (depth(*to) != depth(*from) || depth(*to) > 1024) return std::nullopt;
    ElementCopy copy{to->arr, from->arr, {}};
    for (int64_t n = 0; n < depth(*to); ++n)
        copy.elements.emplace_back(to->first + map_fixed_ordinal_to_slot(to->bounds, n), from->first + map_fixed_ordinal_to_slot(from->bounds, n));
    return copy;
}

// How an assignment can be divided. Runs in the scope of the target.
std::optional<Divided> find_division(Node* lhs, Node* rhs, Node* value_scope) {
    std::optional<Divided> result;
    Node* const scope = cur_scope_;
    const size_t errors = res_.errors.size();
    if (const auto copy = element_copy(lhs, rhs, scope, value_scope)) {
        Divided d;
        const uint32_t w = copy->target->ew;
        int64_t at = 0;
        for (const auto& [to, from] : copy->elements) {
            d.target.push_back({at, w, copy->target->id, to * w});
            d.lanes.push_back({at, w, false, {{copy->source->id, from * w}}});
            at += w;
        }
        return d;
    }
    if (const LV lv = parse_lv(lhs); lv.w && lv.w <= kMaxWidth) {
        Divided d;
        d.target = target_parts(lv);
        cur_scope_ = value_scope;
        Access reads;
        if (!d.target.empty() && find_reads(rhs, reads) && !resolve_arr_expr(rhs) && !is_real_expr(rhs) && !is_unpacked_stream(rhs)) {
            const SW value = self(rhs);
            const int64_t op = is_operation(rhs) ? rhs->get_field_int("VpiOpType") : 0;
            if (value.w && value.w <= kMaxWidth && op != V::VpiStreamLROp && op != V::VpiStreamRLOp) {
                find_lanes(rhs, std::max(lv.w, value.w), value.s, 0, lv.w, 0, d);
                for (Lane& lane : d.lanes)
                    if (lane.whole) d.common = reads; // Rare enough to not tell them apart
                result = std::move(d);
            }
        }
    }
    while (res_.errors.size() > errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
    cur_scope_ = scope;
    return result;
}

// The same for an item that is a piece of an assignment. See split_buses().
std::optional<Divided> find_piece_division(const Item& it) {
    Divided d;
    d.target = target_parts(piece_target(it));
    if (d.target.empty()) return std::nullopt;
    if (it.piece_to) {
        find_lanes_of(it.piece_from, it.piece_lo, it.piece_w, 0, d);
        if (std::ranges::any_of(d.lanes, &Lane::whole)) return std::nullopt;
        return d;
    }
    const uint32_t target = fixed_bits(it.lhs, it.lscope)->w;
    Node* const scope = std::exchange(cur_scope_, it.rscope);
    Access reads;
    const bool possible = find_reads(it.rhs, reads);
    if (possible) {
        const SW value = self(it.rhs);
        find_lanes(it.rhs, std::max(target, value.w), value.s, it.piece_lo, it.piece_w, 0, d);
        if (std::ranges::any_of(d.lanes, &Lane::whole)) d.common = reads;
    }
    cur_scope_ = scope;
    return possible ? std::optional(std::move(d)) : std::nullopt;
}

// What split_item() needs to know about an item.
struct Division {
    Effects effects;                                      // of the statements of a block
    std::unordered_map<const Node*, Divided> assignments; // by statement, or by null for an item that is an assignment
};

// Looks at the items of loops, and finds where their vectors have to be divided.
std::unordered_map<size_t, Division> divide_vectors() {
    plain_widths_.clear();
    element_widths_.clear();
    cuts_.clear();
    for (const auto& a : arrs_)
        if (plain_elements(*a)) {
            plain_widths_[a->id] = a->depth * a->ew;
            element_widths_[a->id] = a->ew;
        }
    for (const auto& s : sigs_)
        if (plain_bits(*s) && !s->forced && !s->copy_of) plain_widths_[s->id] = s->w;
    std::unordered_map<size_t, Division> plans;
    std::vector<const Divided*> all;
    std::unordered_map<int, std::vector<size_t>> users;
    std::vector<int> changed;
    const auto cut = [&](int id, int64_t at) {
        if (cuts_[id].insert(at).second) changed.push_back(id);
    };
    const auto cut_around = [&](const Access& access) { // Bits that are used together stay together.
        for (int id : access) {
            const auto* ranges = access.ranges(id);
            if (!ranges) continue;
            auto sorted = *ranges;
            std::ranges::sort(sorted);
            for (size_t k = 0; k < sorted.size();) {
                const int64_t from = sorted[k].first;
                int64_t end = sorted[k].second;
                for (++k; k < sorted.size() && sorted[k].first <= end; ++k) end = std::max(end, sorted[k].second);
                cut(id, from);
                cut(id, end);
            }
        }
    };
    for (size_t i = 0; i < items_.size(); ++i) {
        if (!loop_of_.contains(static_cast<int>(i))) continue;
        Item& it = *items_[i];
        Division plan;
        Item* const item = std::exchange(cur_item_, &it);
        Node* const scope = std::exchange(cur_scope_, it.lscope);
        RW ignored;
        RW* const rw = std::exchange(cur_rw_, &ignored);
        bool possible = false;
        if (it.k == IK::Comb) {
            possible = find_effects(it.body, plan.effects);
            if (possible)
                for (auto& [statement, effect] : plan.effects) {
                    if (effect.division) {
                        plan.assignments.emplace(statement, std::move(*effect.division));
                        continue;
                    }
                    cut_around(effect.reads);
                    cut_around(effect.writes);
                }
        } else if ((it.k == IK::Cont || it.k == IK::Bind) && !it.prim && it.net < 0 && !it.is_inout_bind && !(it.continuous && ref1(it.continuous, "Delay")))
            if (auto d = it.piece_w ? find_piece_division(it) : find_division(it.lhs, it.rhs, it.rscope)) {
                plan.assignments.emplace(nullptr, std::move(*d));
                possible = true;
            }
        cur_rw_ = rw;
        cur_scope_ = scope;
        cur_item_ = item;
        if (!possible) {
            cut_around(it.rw.reads);
            cut_around(it.rw.writes);
        } else plans.emplace(i, std::move(plan));
    }
    for (const auto& [i, plan] : plans)
        for (const auto& [statement, d] : plan.assignments) {
            for (const TargetPart& t : d.target) { users[t.id].push_back(all.size()); cut(t.id, t.lo); cut(t.id, t.lo + t.w); }
            for (const Lane& lane : d.lanes)
                for (const auto& [id, lo] : lane.sources) users[id].push_back(all.size());
            cut_around(d.common);
            all.push_back(&d);
        }
    // Carries the cuts from targets to sources and back until nothing changes.
    std::vector<size_t> open(all.size());
    std::iota(open.begin(), open.end(), size_t{0});
    std::vector<char> queued(all.size(), 1);
    changed.clear();
    while (!open.empty()) {
        const size_t i = open.back();
        open.pop_back();
        queued[i] = 0;
        const Divided& d = *all[i];
        std::set<int64_t> mine;
        const auto gather = [&](int id, int64_t lo, int64_t to, uint32_t w) {
            const auto& c = cuts_[id];
            for (auto p = c.lower_bound(lo); p != c.end() && *p <= lo + w; ++p) mine.insert(to + *p - lo);
        };
        for (const TargetPart& t : d.target) gather(t.id, t.lo, t.at, t.w);
        for (const Lane& lane : d.lanes) {
            mine.insert({lane.to, lane.to + lane.w});
            for (const auto& [id, lo] : lane.sources) gather(id, lo, lane.to, lane.w);
        }
        for (const Lane& lane : d.lanes)
            if (lane.whole) mine.erase(mine.upper_bound(lane.to), mine.lower_bound(lane.to + lane.w));
        const auto spread = [&](int id, int64_t lo, int64_t to, uint32_t w) {
            for (auto p = mine.lower_bound(to); p != mine.end() && *p <= to + w; ++p) cut(id, lo + *p - to);
        };
        for (const TargetPart& t : d.target) spread(t.id, t.lo, t.at, t.w);
        for (const Lane& lane : d.lanes)
            for (const auto& [id, lo] : lane.sources) spread(id, lo, lane.to, lane.w);
        for (int id : changed)
            for (size_t user : users[id])
                if (!queued[user]) { queued[user] = 1; open.push_back(user); }
        changed.clear();
    }
    return plans;
}

// The bits of an assigned value that this copy of an item stores, each run within one variable: the first bit and the width.
std::vector<std::pair<int64_t, uint32_t>> owned_runs(const std::vector<TargetPart>& targets, uint32_t width) const {
    if (!cur_item_ || std::ranges::none_of(targets, [&](const TargetPart& t) { return cur_item_->owned.contains(t.id); })) return {{0, width}};
    std::vector<std::pair<int64_t, uint32_t>> runs;
    for (const TargetPart& t : targets) {
        if (cur_item_->moved.contains(t.id)) continue; // Another item stores it.
        const auto owned = cur_item_->owned.find(t.id);
        const auto whole = std::vector<std::pair<int64_t, int64_t>>{{t.lo, t.lo + t.w}};
        for (const auto& [from, to] : owned == cur_item_->owned.end() ? whole : owned->second) {
            const int64_t lo = std::max(from, t.lo), hi = std::min<int64_t>(to, t.lo + t.w);
            if (lo < hi) runs.emplace_back(t.at + lo - t.lo, static_cast<uint32_t>(hi - lo));
        }
    }
    return runs;
}

// Stores only the parts of a target that this copy of an item assigns. False if it assigns all of it.
bool gen_owned_bits(Node* rhs, const LV& lv, bool comb, std::string& o, int in, Node* lscope) {
    if (!cur_item_ || cur_item_->owned.empty() || cur_fn_) return false;
    const auto targets = target_parts(lv);
    if (std::ranges::none_of(targets, [&](const TargetPart& t) { return cur_item_->owned.contains(t.id); })) return false;
    const SW value = self(rhs);
    const uint32_t full = std::max(lv.w, value.w);
    for (const auto& [at, w] : owned_runs(targets, lv.w)) {
        const LV* target = &lv;
        int64_t start = 0; // of the target in a concatenation
        for (size_t i = lv.concat ? lv.parts.size() : 0; i-- > 0; start += target->w) {
            target = &lv.parts[i];
            if (at < start + target->w) break;
        }
        const std::string part = gen_bits(rhs, full, value.s, at, w);
        Node* const scope = std::exchange(cur_scope_, lscope);
        emit_store(w == target->w ? *target : compose(*target, std::to_string(at - start), w), part, false, comb, o, in);
        cur_scope_ = scope;
    }
    return true;
}

// The same for the elements of an array that is copied from another one.
bool gen_owned_elements(Node* lhs, Node* rhs, bool comb, std::string& o, int in, Node* lscope, Node* rscope) {
    if (!cur_item_ || cur_item_->owned.empty() || cur_fn_) return false;
    const auto copy = element_copy(lhs, rhs, lscope, rscope);
    if (!copy) return false;
    const auto owned = cur_item_->owned.find(copy->target->id);
    if (owned == cur_item_->owned.end()) return false;
    const uint32_t each = copy->target->ew;
    for (const auto& [to, from] : copy->elements)
        for (const auto& [first, end] : owned->second) {
            const int64_t lo = std::max(first - to * each, int64_t{0}), hi = std::min<int64_t>(end - to * each, each);
            if (lo >= hi) continue;
            const auto w = static_cast<uint32_t>(hi - lo);
            if (cur_rw_) note_element(cur_rw_->reads, copy->source, std::to_string(from + copy->source->lo), lo, w);
            std::string value = acc_arr(copy->source) + "[" + std::to_string(from) + "]";
            if (each <= 64) value = "static_cast<uint64_t>(" + value + ")";
            LV target;
            target.arr = copy->target;
            target.idx = std::to_string(to + copy->target->lo);
            target.w = each;
            emit_store(w == each ? target : compose(target, std::to_string(lo), w), slice_read(value, each, std::to_string(lo), w), false, comb, o, in);
        }
    return true;
}
