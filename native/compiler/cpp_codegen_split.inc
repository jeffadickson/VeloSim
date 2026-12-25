// Included inside class Gen.
//
// One if or case statement may set several unrelated variables. As one item it links the
// inputs of each variable to the readers of all the others, which can close a loop that the
// design doesn't have. Such a statement is emitted once per variable instead, and each copy
// leaves out whatever only concerns the others. That evaluates the conditions more than once,
// so it is done only where it takes logic out of a settle loop. Variables that the statement
// itself reads after setting them stay with what they are used for.

// What a statement sets and reads, by the ids of signals and arrays.
struct Effect {
    std::set<int> sets;     // by itself and by the statements in it
    std::set<int> reads;    // by itself: conditions, positions and the right-hand side
    bool assigns = false;   // an assignment
    bool loops = false;
};
using Effects = std::unordered_map<Node*, Effect>;

// Collects the variables that an expression reads. False if evaluating it does more than that.
bool find_reads(Node* n, std::set<int>& reads, unsigned depth = 0) {
    if (!n) return true;
    if (depth > 64) return false;
    const auto from = [&](const Ref& r) {
        if (r.sig) reads.insert(r.sig->id);
        else if (r.arr) reads.insert(r.arr->id);
        else if (r.expr) return r.expr != n && find_reads(r.expr, reads, depth + 1);
        else return !r.fn;
        return true;
    };
    const auto all = [&](const auto& nodes) {
        return std::ranges::all_of(nodes, [&](Node* o) { return find_reads(o, reads, depth + 1); });
    };
    switch (n->object_type()) {
        case OT::Constant:
            return true;
        case OT::RefObj:
            return from(resolve_ref(n)); // A name that is no variable is a constant.
        case OT::Operation: {
            const int64_t op = n->get_field_int("VpiOpType");
            if (op == V::VpiAssignmentOp || op == V::VpiPreIncOp || op == V::VpiPreDecOp || op == V::VpiPostIncOp || op == V::VpiPostDecOp)
                return false;
            return all(lst(n, "Operands"));
        }
        case OT::Range:
            return find_reads(ref1(n, "Left_expr"), reads, depth + 1) && find_reads(ref1(n, "Right_expr"), reads, depth + 1);
        case OT::BitSelect:
            return from(base_of(n)) && find_reads(ref1(n, "VpiIndex"), reads, depth + 1);
        case OT::PartSelect:
            return from(base_of(n));
        case OT::IndexedPartSelect:
            return from(base_of(n)) && find_reads(ref1(n, "Base_expr"), reads, depth + 1);
        case OT::HierPath: { // A field of a packed record
            const size_t errors = res_.errors.size();
            const Resolved path = resolve_path(n);
            while (res_.errors.size() > errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
            if (path.kind != RK::SigSlice || !path.sl.sig) return false;
            reads.insert(path.sl.sig->id);
            return std::ranges::all_of(path_elems(n), [&](Node* e) {
                return find_reads(ref1(e, "VpiIndex"), reads, depth + 1) && find_reads(ref1(e, "Base_expr"), reads, depth + 1);
            });
        }
        case OT::FuncCall: { // A function that only computes its result
            const Fn* f = implicit_random(n) ? nullptr : resolve_fn(n);
            return f && !f->is_task && !f->is_dpi_import && !f->owner_cls && f->generated && f->rwset.writes.empty() &&
                   std::ranges::all_of(f->param_dirs, [](int dir) { return dir == 1; }) && only_computes(reached_code(f->code)) &&
                   (reads.insert(f->rwset.reads.begin(), f->rwset.reads.end()), all(lst(n, "Tf_call_args")));
        }
        case OT::SysFuncCall:
            return (n->name() == "$signed" || n->name() == "$unsigned") && all(lst(n, "Tf_call_args"));
        default:
            return false;
    }
}

// The variables that the target of an assignment names, and what finding them reads.
bool find_targets(Node* lhs, std::set<int>& sets, std::set<int>& reads) {
    if (!lhs) return false;
    if (lhs->object_type() == OT::Operation)
        return lhs->get_field_int("VpiOpType") == V::VpiConcatOp &&
               std::ranges::all_of(lst(lhs, "Operands"), [&](Node* o) { return find_targets(o, sets, reads); });
    std::set<int> named;
    Ref r;
    switch (lhs->object_type()) {
        case OT::RefObj: r = resolve_ref(lhs); break;
        case OT::BitSelect: case OT::PartSelect: case OT::IndexedPartSelect: r = base_of(lhs); break;
        default: return false;
    }
    while (r.expr && !r.sig && !r.arr) { // a select of a select
        if (r.expr->object_type() != OT::BitSelect && r.expr->object_type() != OT::PartSelect && r.expr->object_type() != OT::IndexedPartSelect) return false;
        r = base_of(r.expr);
    }
    if (r.sig ? r.sig->vkind != 0 || r.sig->forced || r.sig->mixed_record || r.sig->string_record || r.sig->is_scalar_ref
              : !r.arr || r.arr->akind != 0 || r.arr->elem_is_str || r.arr->elem_cls || r.arr->elem_is_event) return false;
    const int id = r.sig ? r.sig->id : r.arr->id;
    if (!find_reads(lhs, named)) return false;
    named.erase(id);
    reads.insert(named.begin(), named.end());
    sets.insert(id);
    return true;
}

// False if a statement does anything that a copy of it would repeat.
bool find_effects(Node* s, Effects& found, unsigned depth = 0) {
    if (!s) return true;
    if (depth > 64) return false;
    Effect own;
    const auto child = [&](Node* c) {
        if (!find_effects(c, found, depth + 1)) return false;
        if (c) own.sets.insert(found[c].sets.begin(), found[c].sets.end());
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
        case OT::ForStmt:
            own.loops = true;
            for (Node* step : lst(s, "VpiForInitStmts"))
                if (step->object_type() != OT::Assignment || !child(step)) return false;
            for (Node* step : lst(s, "VpiForIncStmts"))
                if (step->object_type() != OT::Assignment || !child(step)) return false;
            own.reads = own.sets; // The counters
            if (!find_reads(ref1(s, "VpiCondition"), own.reads) || !child(ref1(s, "VpiStmt"))) return false;
            break;
        case OT::Assignment: {
            const int64_t op = s->get_field_int("VpiOpType");
            own.assigns = true;
            if (!s->get_field_bool("VpiBlocking") || (op != 0 && op != V::VpiAssignmentOp) || ref1(s, "Delay_control") || ref1(s, "Event_control") ||
                !find_targets(ref1(s, "Lhs"), own.sets, own.reads) || !find_reads(ref1(s, "Rhs"), own.reads)) return false;
            break;
        }
        default:
            return false;
    }
    found[s] = std::move(own);
    return true;
}
// Every variable whose value decides what the variables in `needed` get, as far as the statement sets them.
static void close_needed(const Effects& effects, const std::set<int>& set_here, std::set<int>& needed) {
    for (bool grown = true; grown;) {
        grown = false;
        for (const auto& [statement, effect] : effects) {
            if (!intersects(effect.sets, needed)) continue;
            for (const std::set<int>* ids : {&effect.reads, effect.assigns ? &effect.sets : nullptr})
                if (ids)
                    for (int id : *ids)
                        if (set_here.contains(id)) grown |= needed.insert(id).second;
        }
    }
}

// The copies of an item, each for variables that have nothing to do with the others', or nothing if it can't be split.
std::vector<std::unique_ptr<Item>> split_item(const Item& it) {
    std::vector<std::unique_ptr<Item>> copies;
    if (it.k != IK::Comb || it.rw.writes.size() < 2 || it.no_checks || !it.left_out.empty()) return copies;
    Effects effects;
    Node* const scope = std::exchange(cur_scope_, it.lscope);
    const bool possible = find_effects(it.body, effects);
    cur_scope_ = scope;
    if (!possible) return copies;
    const std::set<int>& all = effects[it.body].sets;
    std::vector<std::set<int>> groups; // variables of the model that belong together, with the local ones they need
    const auto shared = [&](int id) { return it.rw.writes.contains(id); };
    for (int target : it.rw.writes) {
        if (!all.contains(target)) return copies;
        std::set<int> needed{target};
        close_needed(effects, all, needed);
        for (size_t g = 0; g < groups.size();) {
            const bool common = std::any_of(needed.begin(), needed.end(), [&](int id) { return shared(id) && groups[g].contains(id); });
            if (!common) { ++g; continue; }
            needed.insert(groups[g].begin(), groups[g].end());
            groups.erase(groups.begin() + static_cast<std::ptrdiff_t>(g));
        }
        groups.push_back(std::move(needed));
    }
    if (groups.size() < 2) return copies;
    const auto copy_for = [&](const std::set<int>& needed) {
        auto copy = std::make_unique<Item>(it);
        copy->no_checks = true;
        for (const auto& [statement, effect] : effects)
            if (!intersects(effect.sets, needed)) copy->left_out.insert(statement);
        return copy;
    };
    for (const auto& needed : groups) copies.push_back(copy_for(needed));
    // `unique` and `priority` report a violation once, from a copy that sets nothing.
    std::set<int> decisive;
    bool checks = false, loops = false;
    for (const auto& [statement, effect] : effects) {
        checks |= statement->object_type() != OT::ForStmt && get_stmt_qual(statement) != 0;
        loops |= effect.loops;
        if (!effect.assigns) decisive.insert(effect.reads.begin(), effect.reads.end());
    }
    if (checks) {
        if (loops || intersects(decisive, all)) return {};
        auto copy = std::make_unique<Item>(it);
        for (const auto& [statement, effect] : effects)
            if (effect.assigns) copy->left_out.insert(statement);
        copies.push_back(std::move(copy));
    }
    return copies;
}

// Copies of an item that can run at the same time again without closing a loop become one, so that their conditions
// are evaluated once. PIECES has the first copy and their number for every original item.
bool join_copies(const std::vector<std::pair<size_t, size_t>>& pieces) {
    std::vector<std::set<int>> next(items_.size()), before(items_.size());
    for (const auto& [from, to] : feeds_) next[static_cast<size_t>(from)].insert(to.begin(), to.end());
    std::vector<int> waiting(items_.size(), 0);
    for (size_t i = 0; i < items_.size(); ++i)
        for (int j : next[i]) {
            before[static_cast<size_t>(j)].insert(static_cast<int>(i));
            ++waiting[static_cast<size_t>(j)];
        }
    std::vector<int> into(items_.size()); // the item that took over each one
    std::iota(into.begin(), into.end(), 0);
    // An order in which every item follows those that feed it. An item in or after a loop has no place in it.
    std::vector<int> order;
    for (size_t i = 0; i < items_.size(); ++i)
        if (!waiting[i]) order.push_back(static_cast<int>(i));
    for (size_t n = 0; n < order.size(); ++n)
        for (int j : next[static_cast<size_t>(order[n])])
            if (--waiting[static_cast<size_t>(j)] == 0) order.push_back(j);
    std::vector<size_t> place(items_.size(), items_.size());
    for (size_t n = 0; n < order.size(); ++n) place[static_cast<size_t>(order[n])] = n;
    bool any = false;
    for (const auto& [first, count] : pieces) {
        if (count < 2) continue;
        const auto copy_of_this = [first, count](int i) { return static_cast<size_t>(i) >= first && static_cast<size_t>(i) < first + count; };
        // Only what lies between the copies can be on a path from one to another.
        size_t from = items_.size(), to = 0;
        for (size_t i = first; i < first + count; ++i)
            if (place[i] < items_.size()) {
                from = std::min(from, place[i]);
                to = std::max(to, place[i]);
            }
        if (from >= to) continue;
        // How often a path to each item has left the copies and come back. Along an edge this never falls.
        std::unordered_map<int, int> back;
        std::map<int, std::vector<int>> together;
        for (size_t n = from; n <= to; ++n) {
            const int i = order[n];
            if (into[static_cast<size_t>(i)] != i) continue;
            const bool copy = copy_of_this(i);
            const auto own = back.find(i);
            const int rank = own == back.end() ? 0 : own->second;
            if (copy) together[rank].push_back(i);
            // Past an outside item, `back` counts the return ahead of time.
            for (int j : next[static_cast<size_t>(i)])
                if (const int after = rank + (copy && !copy_of_this(j) ? 1 : 0); after && place[static_cast<size_t>(j)] <= to)
                    back[j] = std::max(back[j], after);
        }
        bool joined = false;
        for (auto& [rank, copies] : together) {
            if (copies.size() < 2) continue;
            any = joined = true;
            const int kept = *std::ranges::min_element(copies);
            Item& it = *items_[static_cast<size_t>(kept)];
            for (int i : copies) {
                if (i == kept) continue;
                const Item& other = *items_[static_cast<size_t>(i)];
                std::erase_if(it.left_out, [&](const Node* s) { return !other.left_out.contains(s); });
                it.no_checks = it.no_checks && other.no_checks;
                into[static_cast<size_t>(i)] = kept;
                for (int j : next[static_cast<size_t>(i)]) {
                    before[static_cast<size_t>(j)].erase(i);
                    before[static_cast<size_t>(j)].insert(kept);
                    next[static_cast<size_t>(kept)].insert(j);
                }
                for (int j : before[static_cast<size_t>(i)]) {
                    next[static_cast<size_t>(j)].erase(i);
                    next[static_cast<size_t>(j)].insert(kept);
                    before[static_cast<size_t>(kept)].insert(j);
                }
                next[static_cast<size_t>(i)].clear();
                before[static_cast<size_t>(i)].clear();
            }
            next[static_cast<size_t>(kept)].erase(kept);
            before[static_cast<size_t>(kept)].erase(kept);
            it.code.clear();
            it.rw = RW{};
            gen_item(it);
            use_sources(it.rw);
        }
        if (!joined) continue;
        // Joining moves items only between the first copy and the last.
        std::unordered_map<int, int> left;
        std::vector<int> ready;
        for (size_t n = from; n <= to; ++n) {
            const int i = order[n];
            if (into[static_cast<size_t>(i)] != i) continue;
            const auto& feeding = before[static_cast<size_t>(i)];
            const auto inside = std::ranges::count_if(feeding, [&](int b) { return place[static_cast<size_t>(b)] >= from && place[static_cast<size_t>(b)] <= to; });
            if (inside) left[i] = static_cast<int>(inside);
            else ready.push_back(i);
        }
        for (size_t n = 0; n < ready.size(); ++n)
            for (int j : next[static_cast<size_t>(ready[n])])
                if (const auto l = left.find(j); l != left.end() && --l->second == 0) ready.push_back(j);
        // The items that were taken over fill the rest of the range.
        for (size_t n = from; n <= to; ++n)
            if (into[static_cast<size_t>(order[n])] != order[n]) ready.push_back(order[n]);
        for (size_t n = 0; n < ready.size(); ++n) {
            order[from + n] = ready[n];
            place[static_cast<size_t>(ready[n])] = from + n;
        }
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

std::vector<std::unique_ptr<Item>> split_items_; // The blocks that parts have replaced, which folds_ still names
// Splits the statements in settle loops, and keeps the result if it takes logic out of a loop.
void split_loops() {
    if (!cyclic_ || cov_active_ || process_type_ || opts_.four_state || opts_.threads != 1 || any_force_) return;
    const size_t before = loop_of_.size();
    std::vector<std::unique_ptr<Item>> whole = std::move(items_);
    items_.clear();
    std::vector<std::pair<size_t, size_t>> pieces; // first copy and count, per original item
    std::unordered_map<int, int> shift;            // of the position within a block
    bool any = false;
    for (size_t i = 0; i < whole.size(); ++i) {
        auto copies = loop_of_.contains(static_cast<int>(i)) ? split_item(*whole[i]) : std::vector<std::unique_ptr<Item>>{};
        const int gidx = whole[i]->gidx;
        const int grp = whole[i]->grp;
        pieces.emplace_back(items_.size(), copies.size());
        if (copies.empty()) {
            if (grp >= 0) whole[i]->gidx += shift[grp];
            items_.push_back(std::move(whole[i]));
            continue;
        }
        any = true;
        const int block = grp >= 0 ? grp : next_grp_++;
        for (size_t c = 0; c < copies.size(); ++c) {
            copies[c]->grp = block;
            copies[c]->split_from = whole[i].get(); // It reads the wires that are folded into the block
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
    if (any && loop_of_.size() < before) {
        if (join_copies(pieces)) order_again();
        for (auto& item : whole)
            if (item) split_items_.push_back(std::move(item));
        return;
    }
    for (size_t i = 0; i < whole.size(); ++i)
        if (!pieces[i].second) whole[i] = std::move(items_[pieces[i].first]);
    items_ = std::move(whole);
    if (any) order_again();
}
