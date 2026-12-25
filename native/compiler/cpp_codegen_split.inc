// Included inside class Gen.
//
// One if or case statement may set several unrelated variables. As one item it links the
// inputs of each variable to the readers of all the others, which can close a loop that the
// design doesn't have. Such a statement is emitted once per variable instead, and each copy
// leaves out whatever only concerns the others. That evaluates the conditions more than once,
// so it is done only where it takes logic out of a settle loop. Variables that the statement
// itself reads after setting them stay with what they are used for.

// Collects the variables that an expression reads. False if evaluating it does more than that.
bool find_reads(Node* n, Access& reads, unsigned depth = 0) {
    if (!n) return true;
    if (depth > 64) return false;
    Access used; // of a select, as whole variables
    const auto from = [&](const Ref& r) {
        if (r.sig) used.insert(storage(r.sig)->id);
        else if (r.arr) used.insert(storage(r.arr)->id);
        else if (r.expr) return r.expr != n && find_reads(r.expr, used, depth + 1);
        else return !r.fn;
        return true;
    };
    const auto note_select = [&](bool possible) { // Its code tells which bits it needs. Local variables are missing there.
        if (!possible) return false;
        RW exact = select_uses(n);
        for (int id : used)
            if (!exact.reads.contains(id)) exact.reads.insert(id);
        reads.merge(exact.reads);
        return true;
    };
    const auto all = [&](const auto& nodes) {
        return std::ranges::all_of(nodes, [&](Node* o) { return find_reads(o, reads, depth + 1); });
    };
    switch (n->object_type()) {
        case OT::Constant:
            return true;
        case OT::RefObj:
            if (!from(resolve_ref(n))) return false;
            if (const Sig* s = resolve_ref(n).sig; s && buses_.contains(s->id))
                for (const BusPiece& p : buses_.at(s->id)) used.insert(storage(p.sig)->id);
            reads.merge(used);
            return true; // A name that is no variable is a constant.
        case OT::Operation: {
            const int64_t op = n->get_field_int("VpiOpType");
            if (op == V::VpiAssignmentOp || op == V::VpiPreIncOp || op == V::VpiPreDecOp || op == V::VpiPostIncOp || op == V::VpiPostDecOp)
                return false;
            const auto ops = lst(n, "Operands");
            if (op == V::VpiConditionOp && ops.size() == 3)
                if (const auto fixed = decided(ops[0])) return find_reads(ops[*fixed ? 1 : 2], reads, depth + 1);
            if ((op == V::VpiLogAndOp || op == V::VpiLogOrOp) && ops.size() == 2) {
                if (decided(n)) return true;
                for (size_t i : {size_t{0}, size_t{1}})
                    if (const auto fixed = decided(ops[i])) return find_reads(ops[1 - i], reads, depth + 1);
            }
            return all(ops);
        }
        case OT::Range:
            return find_reads(ref1(n, "Left_expr"), reads, depth + 1) && find_reads(ref1(n, "Right_expr"), reads, depth + 1);
        case OT::BitSelect:
        case OT::PartSelect:
        case OT::IndexedPartSelect:
            return note_select(from(base_of(n)) && find_reads(ref1(n, "VpiIndex"), used, depth + 1) && find_reads(ref1(n, "Base_expr"), used, depth + 1));
        case OT::HierPath: { // A field of a packed record
            const size_t errors = res_.errors.size();
            const Resolved path = resolve_path(n);
            while (res_.errors.size() > errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
            if (path.kind != RK::SigSlice || !path.sl.sig) return false;
            used.insert(storage(path.sl.sig)->id);
            return note_select(std::ranges::all_of(path_elems(n), [&](Node* e) {
                return find_reads(ref1(e, "VpiIndex"), used, depth + 1) && find_reads(ref1(e, "Base_expr"), used, depth + 1);
            }));
        }
        case OT::FuncCall: { // A function that only computes its result
            const Fn* f = implicit_random(n) ? nullptr : resolve_fn(n);
            return f && !f->is_task && !f->is_dpi_import && !f->owner_cls && f->generated && f->rwset.writes.empty() &&
                   std::ranges::all_of(f->param_dirs, [](int dir) { return dir == 1; }) && only_computes(reached_code(f->code)) &&
                   note_call(n, *f, reads, depth);
        }
        case OT::SysFuncCall:
            return (n->name() == "$signed" || n->name() == "$unsigned") && all(lst(n, "Tf_call_args"));
        default:
            return false;
    }
}

// What the value of a function depends on: the variables that it reads, and the bits of its arguments that it uses.
bool note_call(Node* call, const Fn& f, Access& reads, unsigned depth) {
    for (int id : f.rwset.reads) reads.join(f.rwset.reads, id, id);
    const auto args = lst(call, "Tf_call_args");
    for (size_t i = 0; i < args.size(); ++i) {
        Access all;
        if (!find_reads(args[i], all, depth + 1)) return false;
        if (i < f.params.size()) note_argument(f.params[i], args[i], all, reads);
        else reads.merge(all);
    }
    return true;
}

// The variables that the target of an assignment names, and what finding them reads.
bool find_targets(Node* lhs, std::set<int>& sets, Access& writes, Access& reads) {
    if (!lhs) return false;
    if (lhs->object_type() == OT::Operation)
        return lhs->get_field_int("VpiOpType") == V::VpiConcatOp &&
               std::ranges::all_of(lst(lhs, "Operands"), [&](Node* o) { return find_targets(o, sets, writes, reads); });
    const size_t errors = res_.errors.size();
    const auto forget_errors = [&] {
        while (res_.errors.size() > errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
    };
    const LV place = parse_lv(lhs);
    const auto parts = target_parts(place); // at constant positions, also in fields of packed records
    forget_errors();
    for (const TargetPart& t : parts) {
        sets.insert(t.id);
        writes.insert_bits(t.id, t.lo, t.w);
    }
    if (!parts.empty()) return true;
    Access named;
    Ref r;
    switch (lhs->object_type()) {
        case OT::RefObj: r = resolve_ref(lhs); break;
        case OT::BitSelect: case OT::PartSelect: case OT::IndexedPartSelect: r = base_of(lhs); break;
        default: return false;
    }
    while (r.expr && !r.sig && !r.arr) { // a select of a select
        if (r.expr->object_type() == OT::HierPath) {
            const Resolved path = resolve_path(r.expr);
            forget_errors();
            if (path.kind != RK::SigSlice || !path.sl.sig) return false;
            r.sig = path.sl.sig;
            break;
        }
        if (r.expr->object_type() != OT::BitSelect && r.expr->object_type() != OT::PartSelect && r.expr->object_type() != OT::IndexedPartSelect) return false;
        r = base_of(r.expr);
    }
    if (r.sig ? r.sig->vkind != 0 || r.sig->forced || r.sig->mixed_record || r.sig->string_record || r.sig->is_scalar_ref
              : !r.arr || r.arr->akind != 0 || r.arr->elem_is_str || r.arr->elem_cls || r.arr->elem_is_event) return false;
    const int id = r.sig ? storage(r.sig)->id : storage(r.arr)->id;
    if (!find_reads(lhs, named)) return false;
    named.erase(id);
    reads.merge(named);
    sets.insert(id);
    RW set;
    if (r.sig && place.sig && storage(place.sig)->id == id) {
        RW* const outer = std::exchange(cur_rw_, &set);
        note_store(place);
        cur_rw_ = outer;
        use_sources(set);
    }
    if (set.writes.contains(id)) writes.merge(set.writes);
    else writes.insert(id);
    return true;
}

// False if a statement does anything that a copy of it would repeat.
bool find_effects(Node* s, Effects& found, unsigned depth = 0) {
    if (!s) return true;
    if (depth > 64) return false;
    Effect own;
    const auto child = [&](Node* c) {
        if (!find_effects(c, found, depth + 1)) return false;
        if (!c) return true;
        found[c].outer = s;
        own.sets.insert(found[c].sets.begin(), found[c].sets.end());
        return true;
    };
    switch (s->object_type()) {
        case OT::NullStmt:
            break;
        case OT::NamedBegin:
        case OT::Begin:
            for (Node* v : lst(s, "Variables"))
                if (ref1(v, "Expr")) return false; // a value of its own at every entry
            if (!std::ranges::all_of(lst(s, "Stmts"), child)) return false;
            break;
        case OT::IfStmt:
        case OT::IfElse:
            if (!find_reads(ref1(s, "VpiCondition"), own.reads) || !child(ref1(s, "VpiStmt")) || !child(ref1(s, "VpiElseStmt"))) return false;
            break;
        case OT::CaseStmt:
            if (!find_reads(ref1(s, "VpiCondition"), own.reads)) return false;
            for (Node* item : lst(s, "Case_items"))
                if (!std::ranges::all_of(lst(item, "VpiExprs"), [&](Node* e) { return find_reads(e, own.reads); }) || !child(ref1(item, "Stmt"))) return false;
            break;
        case OT::ForStmt: {
            const auto counted = counted_loop(s);
            std::string name;
            bool local = false;
            if (counted) { // Positions that hang on the counter are known.
                const std::string index = "_i" + std::to_string(next_tmp_++);
                name = std::exchange(counted->index->cpp, index);
                local = std::exchange(counted->index->local, true);
                loop_indices_[counted->index] = {index, std::min(counted->first, counted->last), std::max(counted->first, counted->last), std::llabs(counted->step)};
            }
            const bool possible = child(ref1(s, "VpiStmt"));
            if (counted) {
                loop_indices_.erase(counted->index);
                counted->index->cpp = name;
                counted->index->local = local;
            }
            if (!possible) return false;
            const auto body = std::exchange(own.sets, {});
            for (Node* step : lst(s, "VpiForInitStmts"))
                if (step->object_type() != OT::Assignment || !child(step)) return false;
            for (Node* step : lst(s, "VpiForIncStmts"))
                if (step->object_type() != OT::Assignment || !child(step)) return false;
            own.reads.insert(own.sets.begin(), own.sets.end()); // The counters
            if (!find_reads(ref1(s, "VpiCondition"), own.reads)) return false;
            own.sets.insert(body.begin(), body.end());
            break;
        }
        case OT::Assignment: {
            const int64_t op = s->get_field_int("VpiOpType");
            own.assigns = true;
            if (!s->get_field_bool("VpiBlocking") || (op != 0 && op != V::VpiAssignmentOp) || ref1(s, "Delay_control") || ref1(s, "Event_control") ||
                !find_targets(ref1(s, "Lhs"), own.sets, own.writes, own.reads) || !find_reads(ref1(s, "Rhs"), own.reads)) return false;
            own.division = find_division(ref1(s, "Lhs"), ref1(s, "Rhs"), cur_scope_); // here, where the counters of the loops are known
            break;
        }
        default:
            return false;
    }
    found[s] = std::move(own);
    return true;
}
static std::unique_ptr<Item> copy_item(const Item& it) {
    auto copy = std::make_unique<Item>(it);
    if (!copy->origin) copy->origin = &it;
    return copy;
}

// The copies of an item, each for variables or parts of vectors that have nothing to do with the others', or
// nothing if it can't be split.
std::vector<std::unique_ptr<Item>> split_item(const Item& it, const Division& plan) {
    std::vector<std::unique_ptr<Item>> copies;
    if (it.no_checks || !it.left_out.empty() || !it.owned.empty()) return copies;
    const Effects& effects = plan.effects;
    const bool block = it.k == IK::Comb;
    // Everything that the item sets as numbers: a variable by its id, a part of a divided vector by a negative number.
    struct Vector { std::vector<int64_t> cuts; int first; };
    std::map<int, Vector> vectors;
    std::unordered_map<int, std::pair<int, size_t>> parts; // the vector and the index of each negative number
    std::set<int> all;
    if (block) all = effects.at(it.body).sets;
    else for (int id : it.rw.writes) all.insert(id);
    for (int id : it.rw.writes) {
        if (!all.contains(id)) return copies;
        const auto known = cuts_.find(id);
        const auto width = plain_widths_.find(id);
        if (known == cuts_.end() || width == plain_widths_.end()) continue;
        Vector v{{0}, -static_cast<int>(parts.size()) - 1};
        for (int64_t at : known->second)
            if (at > 0 && at < width->second) v.cuts.push_back(at);
        if (v.cuts.size() == 1) continue;
        v.cuts.push_back(width->second);
        for (size_t k = 0; k + 1 < v.cuts.size(); ++k) parts[v.first - static_cast<int>(k)] = {id, k};
        vectors.emplace(id, std::move(v));
    }
    const auto add = [&](std::set<int>& to, int id, int64_t lo, int64_t hi) {
        const auto v = vectors.find(id);
        if (v == vectors.end()) { to.insert(id); return; }
        const auto& cuts = v->second.cuts;
        size_t k = lo <= 0 ? 0 : static_cast<size_t>(std::ranges::upper_bound(cuts, lo) - cuts.begin()) - 1;
        for (; k + 1 < cuts.size() && cuts[k] < hi; ++k) to.insert(v->second.first - static_cast<int>(k));
    };
    const auto add_all = [&](std::set<int>& to, int id) { add(to, id, 0, INT64_MAX); };
    const auto add_reads = [&](std::set<int>& to, const Access& reads) {
        for (int id : reads) {
            if (!all.contains(id)) continue;
            if (const auto* ranges = reads.ranges(id)) for (const auto& [lo, hi] : *ranges) add(to, id, lo, hi);
            else add_all(to, id);
        }
    };
    // What each number needs: what its value and the conditions around its assignments read.
    std::unordered_map<int, std::set<int>> needs;
    std::unordered_map<const Node*, std::set<int>> sets; // of every statement
    std::set<int> targets; // variables that a divided assignment sets
    const auto note = [&](const Node* statement, const std::set<int>& set, const std::set<int>& reads) {
        const int first = *set.begin();
        needs[first].insert(reads.begin(), reads.end());
        for (int u : set) { needs[first].insert(u); needs[u].insert(first); }
        if (!statement) return;
        for (const Node* s = statement; s;) {
            const Effect& e = effects.at(const_cast<Node*>(s));
            sets[s].insert(set.begin(), set.end());
            if (s != statement) add_reads(needs[first], e.reads);
            s = e.outer;
        }
    };
    const auto note_division = [&](const Node* statement, const Divided& d) {
        std::set<int64_t> places;
        for (const TargetPart& t : d.target) {
            targets.insert(t.id);
            places.insert({t.at, t.at + t.w});
            if (const auto v = vectors.find(t.id); v != vectors.end())
                for (int64_t at : v->second.cuts)
                    if (at > t.lo && at < t.lo + t.w) places.insert(t.at + at - t.lo);
        }
        for (const Lane& lane : d.lanes)
            if (lane.whole) places.erase(places.upper_bound(lane.to), places.lower_bound(lane.to + lane.w));
        std::set<int> common;
        if (block) add_reads(common, d.common);
        for (auto p = places.begin(); std::next(p) != places.end(); ++p) {
            const int64_t from = *p, to = *std::next(p);
            std::set<int> set, reads = common;
            for (const TargetPart& t : d.target)
                if (from < t.at + t.w && t.at < to) add(set, t.id, t.lo + std::max(from, t.at) - t.at, t.lo + std::min<int64_t>(to, t.at + t.w) - t.at);
            if (block)
                for (const Lane& lane : d.lanes)
                    if (from < lane.to + lane.w && lane.to < to)
                        for (const auto& [id, lo] : lane.sources)
                            if (all.contains(id)) add(reads, id, lo + std::max(from, lane.to) - lane.to, lo + std::min<int64_t>(to, lane.to + lane.w) - lane.to);
            note(statement, set, reads);
        }
    };
    if (!block) {
        const auto d = plan.assignments.find(nullptr);
        if (d == plan.assignments.end()) return copies;
        note_division(nullptr, d->second);
    } else
        for (const auto& [statement, effect] : effects) {
            if (!effect.assigns) continue;
            if (const auto d = plan.assignments.find(statement); d != plan.assignments.end()) { note_division(statement, d->second); continue; }
            std::set<int> set, reads;
            add_reads(set, effect.writes);
            add_reads(reads, effect.reads);
            note(statement, set, reads);
        }
    // Joins the variables of the model that need each other. Local ones are set again in every copy that needs them.
    const auto shared = [&](int u) { return u < 0 || it.rw.writes.contains(u); };
    std::unordered_map<int, int> leader;
    const auto find = [&](int u) {
        if (!leader.contains(u)) leader[u] = u;
        while (leader[u] != u) u = leader[u] = leader[leader[u]];
        return u;
    };
    std::map<int, std::set<int>> local; // by first member of a group: the local variables that it needs
    const auto collect = [&](int from) { // the shared variables that one needs; adds the local ones to its own list
        std::vector<int> open{from};
        std::set<int> seen{from};
        while (!open.empty()) {
            const int u = open.back();
            open.pop_back();
            if (u != from && shared(u)) { leader[find(u)] = find(from); continue; }
            if (const auto n = needs.find(u); n != needs.end())
                for (int v : n->second)
                    if (seen.insert(v).second) open.push_back(v);
        }
        return seen;
    };
    std::vector<int> units;
    for (int id : it.rw.writes) {
        std::set<int> of;
        add_all(of, id);
        units.insert(units.end(), of.begin(), of.end());
    }
    for (int u : units)
        for (int v : collect(u))
            if (!shared(v)) local[u].insert(v);
    // `unique` and `priority` report a violation once, in one copy, which also has what they look at.
    std::unordered_set<const Node*> checked;
    std::set<int> looked_at;
    for (const auto& [statement, effect] : effects)
        if (!effect.assigns && statement->object_type() != OT::ForStmt && get_stmt_qual(statement) != 0)
            for (Node* s = statement; s && checked.insert(s).second; s = effects.at(s).outer) add_reads(looked_at, effects.at(s).reads);
    int checker = 0;
    if (!looked_at.empty()) {
        std::set<int> extra;
        for (int u : looked_at) {
            const auto seen = collect(u);
            for (int v : seen) {
                if (!shared(v)) { extra.insert(v); continue; }
                if (!checker) checker = v;
                leader[find(v)] = find(checker);
            }
        }
        if (!checker) checker = units.front();
        local[checker].insert(extra.begin(), extra.end());
    }
    std::map<int, std::set<int>> groups;
    for (int u : units) {
        auto& group = groups[find(u)];
        group.insert(u);
        if (const auto l = local.find(u); l != local.end()) group.insert(l->second.begin(), l->second.end());
    }
    if (groups.size() < 2) return copies;
    for (const auto& [first, group] : groups) {
        auto copy = copy_item(it);
        const bool checks = checker && find(checker) == first;
        copy->no_checks = !checks;
        for (const auto& [statement, effect] : effects)
            if (!intersects(sets[statement], group) && !(checks && checked.contains(statement))) copy->left_out.insert(statement);
        for (int id : targets) {
            const auto v = vectors.find(id);
            if (v == vectors.end()) {
                if (!group.contains(id)) copy->owned[id];
                continue;
            }
            std::vector<std::pair<int64_t, int64_t>> ranges;
            const auto& cuts = v->second.cuts;
            for (size_t k = 0; k + 1 < cuts.size(); ++k) {
                if (!group.contains(v->second.first - static_cast<int>(k))) continue;
                if (!ranges.empty() && ranges.back().second == cuts[k]) ranges.back().second = cuts[k + 1];
                else ranges.emplace_back(cuts[k], cuts[k + 1]);
            }
            if (ranges.size() != 1 || ranges.front() != std::pair(cuts.front(), cuts.back())) copy->owned[id] = std::move(ranges);
        }
        copies.push_back(std::move(copy));
    }
    if (!checked.empty() && !checker) { // a copy that sets nothing
        auto copy = copy_item(it);
        for (const auto& [statement, effect] : effects)
            if (!checked.contains(statement)) copy->left_out.insert(statement);
        for (int id : targets) copy->owned[id];
        copies.push_back(std::move(copy));
    }
    return copies;
}

// Adds the parts of vectors that another copy of an item assigns.
static void join_owned(Item& it, const Item& other, const std::unordered_map<int, int64_t>& widths) {
    for (auto at = it.owned.begin(); at != it.owned.end();) {
        const auto more = other.owned.find(at->first);
        auto& mine = at->second;
        bool whole = more == other.owned.end();
        if (!whole) {
            mine.insert(mine.end(), more->second.begin(), more->second.end());
            std::ranges::sort(mine);
            size_t last = 0;
            for (size_t k = 1; k < mine.size(); ++k)
                if (mine[k].first <= mine[last].second) mine[last].second = std::max(mine[last].second, mine[k].second);
                else mine[++last] = mine[k];
            if (!mine.empty()) mine.resize(last + 1);
            const auto width = widths.find(at->first);
            whole = mine.size() == 1 && mine[0].first == 0 && width != widths.end() && mine[0].second == width->second;
        }
        at = whole ? it.owned.erase(at) : std::next(at);
    }
}

// Copies of an item that can run at the same time again without closing a loop become one, so that their conditions
// are evaluated once. PIECES has the first copy and their number for every original item.
bool join_copies(const std::vector<std::pair<size_t, size_t>>& pieces) {
    std::vector<std::set<int>> next(items_.size());
    // A loop counts as one item here, its first.
    std::unordered_map<int, int> first_of_loop;
    for (size_t i = 0; i < items_.size(); ++i)
        if (const auto loop = loop_of_.find(static_cast<int>(i)); loop != loop_of_.end()) first_of_loop.emplace(loop->second, static_cast<int>(i));
    const auto place_of = [&](int i) {
        const auto loop = loop_of_.find(i);
        return loop == loop_of_.end() ? i : first_of_loop.at(loop->second);
    };
    for (const auto& [from, to] : feeds_)
        for (int j : to)
            if (place_of(from) != place_of(j)) next[static_cast<size_t>(place_of(from))].insert(place_of(j));
    std::vector<int> waiting(items_.size(), 0);
    for (const auto& to : next)
        for (int j : to) ++waiting[static_cast<size_t>(j)];
    std::vector<int> into(items_.size()); // the item that took over each one
    std::iota(into.begin(), into.end(), 0);
    bool any = false;
    const auto take_over = [&](int kept, const std::vector<int>& copies) {
        Item& it = *items_[static_cast<size_t>(kept)];
        for (int i : copies) {
            if (i == kept) continue;
            const Item& other = *items_[static_cast<size_t>(i)];
            std::erase_if(it.left_out, [&](const Node* s) { return !other.left_out.contains(s); });
            join_owned(it, other, plain_widths_);
            it.no_checks = it.no_checks && other.no_checks;
            into[static_cast<size_t>(i)] = kept;
        }
        it.code.clear();
        it.rw = RW{};
        gen_item(it);
        use_sources(it.rw);
        any = true;
    };
    for (const auto& [first, count] : pieces) { // Copies in one loop
        if (count < 2 || feeds_itself(*items_[first]->origin)) continue;
        std::map<int, std::vector<int>> together;
        for (size_t i = first; i < first + count; ++i)
            if (const auto loop = loop_of_.find(static_cast<int>(i)); loop != loop_of_.end()) together[loop->second].push_back(static_cast<int>(i));
        for (const auto& [loop, copies] : together)
            if (copies.size() > 1) take_over(copies.front(), copies);
    }
    // Goes through the items in an order in which each follows those that feed it, and lets copies wait for the other
    // copies of their item. Copies that can run at the same time become one, which this order then shows to close no loop.
    struct Copies {
        size_t left = 0; // still to come
        std::vector<int> ready;
    };
    std::vector<Copies> groups;
    std::vector<int> group_of(items_.size(), -1);
    for (const auto& [first, count] : pieces) {
        if (count < 2 || feeds_itself(*items_[first]->origin)) continue;
        for (size_t i = first; i < first + count; ++i)
            if (!loop_of_.contains(static_cast<int>(i))) group_of[i] = static_cast<int>(groups.size());
        groups.emplace_back();
        for (size_t i = first; i < first + count; ++i) groups.back().left += group_of[i] >= 0;
    }
    std::vector<int> ready;                    // items that have no copies
    std::set<std::pair<size_t, int>> gathered; // groups with ready copies, by the number of copies that aren't ready
    const auto arrive = [&](int i) {
        const int g = group_of[static_cast<size_t>(i)];
        if (g < 0) { ready.push_back(i); return; }
        Copies& copies = groups[static_cast<size_t>(g)];
        if (!copies.ready.empty()) gathered.erase({copies.left - copies.ready.size(), g});
        copies.ready.push_back(i);
        gathered.emplace(copies.left - copies.ready.size(), g);
    };
    const auto leave = [&](int i) {
        for (int j : next[static_cast<size_t>(i)])
            if (--waiting[static_cast<size_t>(j)] == 0) arrive(j);
    };
    for (size_t i = 0; i < items_.size(); ++i)
        if (!waiting[i] && place_of(static_cast<int>(i)) == static_cast<int>(i)) arrive(static_cast<int>(i));
    while (!ready.empty() || !gathered.empty()) {
        if (!ready.empty()) {
            const int i = ready.back();
            ready.pop_back();
            leave(i);
            continue;
        }
        Copies& copies = groups[static_cast<size_t>(gathered.begin()->second)];
        gathered.erase(gathered.begin());
        const std::vector<int> now = std::exchange(copies.ready, {});
        copies.left -= now.size();
        if (now.size() > 1) take_over(*std::ranges::min_element(now), now);
        for (int i : now) leave(i);
    }
    if (!any) return false;
    size_t kept = 0;
    for (size_t i = 0; i < items_.size(); ++i)
        if (into[i] == static_cast<int>(i)) {
            if (kept != i) items_[kept] = std::move(items_[i]);
            ++kept;
        }
    items_.resize(kept);
    return true;
}

std::vector<std::unique_ptr<Item>> originals_; // the items that were divided, which copies and folded wires refer to

// Splits the statements in settle loops, and keeps the result if it takes logic out of a loop.
void split_loops() {
    if (!cyclic_ || cov_active_ || (process_type_ && !use_coro_) || opts_.four_state || opts_.threads != 1) return;
    const auto in_loops = [&] { // how much code runs in loops
        size_t size = 0;
        for (const auto& [i, loop] : loop_of_) size += items_[static_cast<size_t>(i)]->code.size();
        return size;
    };
    const size_t before = in_loops();
    const auto plans = divide_vectors();
    std::vector<std::unique_ptr<Item>> whole = std::move(items_);
    items_.clear();
    std::vector<std::pair<size_t, size_t>> pieces; // first copy and count, per original item
    std::unordered_map<int, int> shift;            // of the position within a block
    bool any = false;
    for (size_t i = 0; i < whole.size(); ++i) {
        const auto plan = plans.find(i);
        auto copies = plan == plans.end() ? std::vector<std::unique_ptr<Item>>{} : split_item(*whole[i], plan->second);
        const int gidx = whole[i]->gidx;
        const int grp = whole[i]->grp;
        pieces.emplace_back(items_.size(), copies.size());
        if (copies.empty()) {
            if (grp >= 0) whole[i]->gidx += shift[grp];
            items_.push_back(std::move(whole[i]));
            continue;
        }
        any = true;
        const int block = grp >= 0 || whole[i]->k != IK::Comb ? grp : next_grp_++;
        for (size_t c = 0; c < copies.size(); ++c) {
            copies[c]->grp = block;
            copies[c]->gidx = gidx + shift[block] + static_cast<int>(c);
            gen_item(*copies[c]);
            use_sources(copies[c]->rw);
            items_.push_back(std::move(copies[c]));
        }
        shift[block] += static_cast<int>(copies.size()) - 1;
    }
    const auto order_again = [&] {
        cyclic_ = false;
        cyc_left_.clear();
        loop_of_.clear();
        res_.stats.static_items = 0;
        for (size_t i = 0; i < items_.size(); ++i) items_[i]->idx_or_id = static_cast<int>(i);
        topo_order();
    };
    if (any) order_again();
    if (any && in_loops() < before) {
        for (size_t i = 0; i < whole.size(); ++i)
            if (whole[i]) originals_.push_back(std::move(whole[i]));
        if (join_copies(pieces)) order_again();
        return;
    }
    for (size_t i = 0; i < whole.size(); ++i)
        if (!pieces[i].second) whole[i] = std::move(items_[pieces[i].first]);
    items_ = std::move(whole);
    if (any) order_again();
}
